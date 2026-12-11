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

const fields = [
  'writable', 'writableEnded', 'writableFinished', 'writableLength',
  'writableHighWaterMark', 'writableCorked', 'destroyed', 'closed',
  'errored', 'headersSent',
]

function snapshot(response) {
  const state = {}
  for (const field of fields) {
    const value = response[field]
    state[field] = value instanceof Error
      ? { name: value.name, code: value.code ?? null, message: value.message }
      : value
  }
  return state
}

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
    request.setTimeout(3000, () => request.destroy(new Error('writable state probe timed out')))
    request.once('error', reject)
    request.end()
  })
}

function installProbe(app) {
  const observation = { states: {}, events: [] }
  let resolveClosed
  observation.closed = new Promise(resolve => { resolveClosed = resolve })
  const originalHandle = app.handle
  app.handle = function observeWritableState(request, response, next) {
    observation.states.entry = snapshot(response)
    response.once('finish', () => {
      observation.events.push('finish')
      observation.states.finish = snapshot(response)
    })
    response.once('close', () => {
      observation.events.push('close')
      observation.states.close = snapshot(response)
      resolveClosed()
    })
    const originalWrite = response.write
    response.write = function observeWrite(chunk, ...args) {
      const result = originalWrite.call(this, chunk, ...args)
      observation.events.push('write')
      observation.states.afterWrite = snapshot(response)
      observation.writeResult = result
      return result
    }
    const originalEnd = response.end
    response.end = function observeEnd(...args) {
      const result = originalEnd.apply(this, args)
      observation.events.push('end')
      observation.states.afterEnd = snapshot(response)
      return result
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
    response.end('bc')
  })

  let actualServer
  let expectedServer
  try {
    const router = host.invokeResult('callableAppListenProbe')
    const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', router)
    const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', router)
    const actual = host.liveApp(handler, routerHandler)
    const actualProbe = installProbe(actual)
    const expectedProbe = installProbe(expected)
    actualServer = await listen(actual)
    expectedServer = await listen(expected)
    const [actualResponse, expectedResponse] = await Promise.all([
      collect(actualServer.address().port),
      collect(expectedServer.address().port),
    ])
    await Promise.all([actualProbe.closed, expectedProbe.closed])

    const actualHeaders = normalizeRawHeaders(actualResponse.rawHeaders)
    const expectedHeaders = normalizeRawHeaders(expectedResponse.rawHeaders)
    const stateMatch = JSON.stringify(actualProbe.states) === JSON.stringify(expectedProbe.states)
    const result = {
      mode,
      node: process.versions.node,
      express: expressVersion,
      router: routerVersion,
      vj: {
        ...actualProbe,
        closed: undefined,
        states: actualProbe.states,
        rawHeaders: actualHeaders,
        bodyHex: actualResponse.body.toString('hex'),
      },
      expressReference: {
        ...expectedProbe,
        closed: undefined,
        states: expectedProbe.states,
        rawHeaders: expectedHeaders,
        bodyHex: expectedResponse.body.toString('hex'),
      },
      stateMatch,
      matches: stateMatch &&
        JSON.stringify(actualProbe.events) === JSON.stringify(expectedProbe.events) &&
        actualProbe.writeResult === expectedProbe.writeResult &&
        actualResponse.status === expectedResponse.status &&
        JSON.stringify(actualHeaders) === JSON.stringify(expectedHeaders) &&
        actualResponse.body.equals(expectedResponse.body),
    }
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
