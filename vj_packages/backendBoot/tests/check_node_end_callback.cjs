'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && inputPath && executablePath,
  'expected source|vjp, Node addon, VJ input, and compiler')

const host = mode === 'source'
  ? loadSource(path.resolve(addonPath), path.resolve(inputPath), path.resolve(executablePath))
  : mode === 'vjp'
    ? load(path.resolve(addonPath), path.resolve(inputPath), path.resolve(executablePath))
    : null
assert.ok(host, `unsupported mode: ${mode}`)

function listen(handler) {
  const server = http.createServer(handler)
  return new Promise(resolve => server.listen(0, '127.0.0.1', () => resolve(server)))
}

function close(server) {
  if (!server?.listening) return Promise.resolve()
  return new Promise(resolve => {
    server.close(() => resolve())
    server.closeAllConnections()
  })
}

function collect(port) {
  return new Promise((resolve, reject) => {
    const request = http.request({
      host: '127.0.0.1', port, path: '/write-then-end', agent: false,
    }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        rawHeaders: response.rawHeaders,
        body: Buffer.concat(chunks),
      }))
    })
    request.setTimeout(3000, () => request.destroy(new Error('end callback probe timed out')))
    request.once('error', reject)
    request.end()
  })
}

function describeValue(value) {
  if (value === null) return { type: 'null' }
  if (value === undefined) return { type: 'undefined' }
  if (value instanceof Error) return { type: 'Error', name: value.name, code: value.code ?? null, message: value.message }
  return { type: typeof value, value: typeof value === 'string' ? value : undefined }
}

function installEndProbe(app) {
  const observation = {
    events: [],
    endBytes: null,
    callbackCount: 0,
    callbackThisKind: 'not-called',
    callbackArgumentCount: -1,
    callbackArguments: [],
  }
  let resolveClosed
  observation.closed = new Promise(resolve => { resolveClosed = resolve })
  const originalHandle = app.handle
  app.handle = function observeEndCompletion(request, response, next) {
    response.once('finish', () => observation.events.push('finish'))
    response.once('close', () => {
      observation.events.push('close')
      resolveClosed()
    })
    const originalWrite = response.write
    response.write = function observeWrite(chunk, ...args) {
      observation.events.push(`write:${Buffer.from(chunk).toString('hex')}`)
      return originalWrite.call(this, chunk, ...args)
    }
    const originalEnd = response.end
    response.end = function observeEnd(chunk, ...args) {
      if (chunk !== undefined && chunk !== null && typeof chunk !== 'function') {
        observation.endBytes = Buffer.from(chunk).toString('hex')
      }
      observation.events.push(`end:${observation.endBytes ?? ''}`)
      const endArguments = [chunk, ...args]
      const callbackIndex = endArguments.findIndex(argument => typeof argument === 'function')
      const callback = callbackIndex === -1 ? null : endArguments[callbackIndex]
      const monitor = function observeEndCallback(...callbackArgs) {
        observation.callbackCount += 1
        observation.callbackThisKind = this === response ? 'response'
          : this === undefined ? 'undefined'
            : Array.isArray(this) ? 'array'
              : typeof this
        observation.callbackArgumentCount = callbackArgs.length
        observation.callbackArguments = callbackArgs.map(describeValue)
        observation.events.push('end-callback')
        if (callback) return callback.apply(this, callbackArgs)
        return undefined
      }
      if (callbackIndex === -1) endArguments.push(monitor)
      else endArguments[callbackIndex] = monitor
      return originalEnd.apply(this, endArguments)
    }
    return originalHandle.call(this, request, response, next)
  }
  return observation
}

function normalizeRawHeaders(headers) {
  const output = []
  for (let index = 0; index < headers.length; index += 2) {
    output.push(headers[index], headers[index].toLowerCase() === 'date' ? '<date>' : headers[index + 1])
  }
  return output
}

async function main() {
  assert.equal(process.versions.node, '26.13.0')
  const modules = path.resolve('zig-out/backendBootExpressReference/node_modules')
  const express = rootRequire(path.join(modules, 'express'))
  const expressVersion = rootRequire(path.join(modules, 'express/package.json')).version
  const routerVersion = rootRequire(path.join(modules, 'router/package.json')).version
  assert.equal(expressVersion, '5.3.0')
  assert.equal(routerVersion, '2.3.0')

  const expected = express()
  expected.get('/write-then-end', (_request, response) => {
    response.setHeader('Content-Type', 'text/plain; charset=utf-8')
    response.write('a')
    response.end('bc', () => {})
  })

  let actualServer
  let expectedServer
  try {
    const router = host.invokeResult('callableAppListenProbe')
    const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', router)
    const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', router)
    const actual = host.liveApp(handler, routerHandler)
    const actualProbe = installEndProbe(actual)
    const expectedProbe = installEndProbe(expected)
    actualServer = await listen(actual)
    expectedServer = await listen(expected)
    const [actualResponse, expectedResponse] = await Promise.all([
      collect(actualServer.address().port),
      collect(expectedServer.address().port),
    ])
    await Promise.all([actualProbe.closed, expectedProbe.closed])

    const actualHeaders = normalizeRawHeaders(actualResponse.rawHeaders)
    const expectedHeaders = normalizeRawHeaders(expectedResponse.rawHeaders)
    const callbacksMatch = actualProbe.callbackThisKind === expectedProbe.callbackThisKind &&
      actualProbe.callbackArgumentCount === expectedProbe.callbackArgumentCount &&
      JSON.stringify(actualProbe.callbackArguments) === JSON.stringify(expectedProbe.callbackArguments)
    const result = {
      mode,
      node: process.versions.node,
      express: expressVersion,
      router: routerVersion,
      vj: {
        ...actualProbe,
        closed: undefined,
        status: actualResponse.status,
        rawHeaders: actualHeaders,
        bodyHex: actualResponse.body.toString('hex'),
      },
      expressReference: {
        ...expectedProbe,
        closed: undefined,
        status: expectedResponse.status,
        rawHeaders: expectedHeaders,
        bodyHex: expectedResponse.body.toString('hex'),
      },
    }
    result.matches = actualResponse.status === expectedResponse.status &&
      JSON.stringify(actualHeaders) === JSON.stringify(expectedHeaders) &&
      actualResponse.body.equals(expectedResponse.body) &&
      JSON.stringify(actualProbe.events) === JSON.stringify(expectedProbe.events) &&
      actualProbe.endBytes === expectedProbe.endBytes &&
      actualProbe.callbackCount === 1 && expectedProbe.callbackCount === 1 && callbacksMatch
    assert.equal(result.matches, true, JSON.stringify(result))
    process.stdout.write(`${JSON.stringify(result)}\n`)
  } finally {
    await Promise.all([close(actualServer), close(expectedServer)])
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
