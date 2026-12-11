'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, sourcePath, vjpPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && sourcePath && vjpPath && executablePath,
  'expected source|vjp, Node addon, VJ source, VJP artifact, and compiler')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)

function observe(app) {
  const state = {
    requestEvents: [],
    responseEvents: [],
    requestBytes: 0,
    requestDataEvents: 0,
    requestCompleteAtEnd: null,
    closed: null,
  }
  let requestClosed = false
  let responseClosed = false
  let resolveClosed
  state.closed = new Promise(resolve => { resolveClosed = resolve })
  const originalHandle = app.handle
  app.handle = function observeHandle(request, response, next) {
    request.on('data', chunk => {
      state.requestDataEvents += 1
      state.requestBytes += chunk.length
      state.requestEvents.push('request:data')
    })
    request.once('end', () => {
      state.requestCompleteAtEnd = request.complete
      state.requestEvents.push(`request:end:${state.requestBytes}:${request.readableEnded}`)
    })
    request.once('close', () => {
      state.requestEvents.push(`request:close:${request.complete}`)
      requestClosed = true
      if (responseClosed) resolveClosed()
    })
    response.once('finish', () => {
      state.responseEvents.push(`response:finish:${response.writableFinished}`)
    })
    response.once('close', () => {
      state.responseEvents.push(`response:close:${response.writableFinished}`)
      responseClosed = true
      if (requestClosed) resolveClosed()
    })
    request.resume()
    return originalHandle.call(this, request, response, next)
  }
  return state
}

async function listen(app) {
  const server = app.listen(0, '127.0.0.1')
  if (!server.listening) await once(server, 'listening')
  return server
}

function collectZeroLengthRequest(port) {
  return new Promise((resolve, reject) => {
    const request = http.request({
      host: '127.0.0.1',
      port,
      path: '/health',
      method: 'GET',
      agent: false,
      headers: { 'content-length': '0' },
    }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        body: Buffer.concat(chunks),
      }))
    })
    request.setTimeout(3000, () => request.destroy(new Error('zero-length lifecycle request timed out')))
    request.once('error', reject)
    request.end()
  })
}

async function waitForLifecycle(actual, expected) {
  let timer
  try {
    await Promise.race([
      Promise.all([actual.closed, expected.closed]),
      new Promise((_, reject) => {
        timer = setTimeout(() => reject(new Error(JSON.stringify({
          message: 'zero-length request lifecycle timed out',
          expressRequestEvents: expected.requestEvents,
          vjRequestEvents: actual.requestEvents,
          expressResponseEvents: expected.responseEvents,
          vjResponseEvents: actual.responseEvents,
        }))), 3000)
      }),
    ])
  } finally {
    clearTimeout(timer)
  }
}

async function close(server) {
  if (!server?.listening) return
  server.closeAllConnections()
  await new Promise(resolve => server.close(resolve))
}

async function main() {
  let host
  let actualServer
  let expectedServer
  try {
    assert.equal(process.versions.node, '26.13.0')
    const addon = path.resolve(addonPath)
    const source = path.resolve(sourcePath)
    const vjp = path.resolve(vjpPath)
    const executable = path.resolve(executablePath)
    host = mode === 'source'
      ? loadSource(addon, source, executable)
      : load(addon, vjp, executable)

    const expressPath = path.resolve('zig-out/backendBootExpressReference/node_modules/express')
    const express = rootRequire(expressPath)
    const expressVersion = rootRequire(path.resolve(expressPath, '../express/package.json')).version
    const routerVersion = rootRequire(path.resolve(expressPath, '../router/package.json')).version
    assert.equal(expressVersion, '5.3.0')
    assert.equal(routerVersion, '2.3.0')

    const actual = host.createApplication('callableAppNodeFactoryProbe')
    const expected = express()
    expected.get('/health', (_request, response) => response.end('node-app-root-ok'))
    const actualLifecycle = observe(actual)
    const expectedLifecycle = observe(expected)
    actualServer = await listen(actual)
    expectedServer = await listen(expected)
    const [actualResponse, expectedResponse] = await Promise.all([
      collectZeroLengthRequest(actualServer.address().port),
      collectZeroLengthRequest(expectedServer.address().port),
    ])
    await waitForLifecycle(actualLifecycle, expectedLifecycle)

    assert.equal(actualResponse.status, expectedResponse.status)
    assert.deepEqual(actualResponse.body, expectedResponse.body)
    assert.equal(actualLifecycle.requestBytes, 0)
    assert.equal(actualLifecycle.requestDataEvents, 0)
    assert.equal(expectedLifecycle.requestBytes, 0)
    assert.equal(expectedLifecycle.requestDataEvents, 0)
    assert.equal(actualLifecycle.requestCompleteAtEnd, true)
    assert.equal(expectedLifecycle.requestCompleteAtEnd, true)
    assert.deepEqual(actualLifecycle.requestEvents, expectedLifecycle.requestEvents)
    assert.deepEqual(actualLifecycle.responseEvents, expectedLifecycle.responseEvents)
    assert.deepEqual(actualLifecycle.requestEvents, [
      'request:end:0:true', 'request:close:true',
    ])
    assert.deepEqual(actualLifecycle.responseEvents, [
      'response:finish:true', 'response:close:true',
    ])

    process.stdout.write(`${JSON.stringify({
      mode,
      status: 'passed',
      reference: { express: expressVersion, router: routerVersion },
      response: { status: actualResponse.status, body: actualResponse.body.toString('utf8') },
      requestBytes: actualLifecycle.requestBytes,
      requestDataEvents: actualLifecycle.requestDataEvents,
      requestCompleteAtEnd: actualLifecycle.requestCompleteAtEnd,
      express: {
        requestEvents: expectedLifecycle.requestEvents,
        responseEvents: expectedLifecycle.responseEvents,
      },
      vj: {
        requestEvents: actualLifecycle.requestEvents,
        responseEvents: actualLifecycle.responseEvents,
      },
      perStreamOrderMatches: true,
    })}\n`)
  } finally {
    await Promise.all([close(actualServer), close(expectedServer)])
    host?.close()
  }
}

main().catch(error => {
  console.error(error)
  process.exitCode = 1
})
