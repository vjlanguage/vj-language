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

function observeLifecycle(app) {
  const observation = {
    events: [],
    requestEvents: [],
    responseEvents: [],
    dataBytes: 0,
    sawData: false,
  }
  const recordRequest = event => {
    observation.events.push(event)
    observation.requestEvents.push(event)
  }
  const recordResponse = event => {
    observation.events.push(event)
    observation.responseEvents.push(event)
  }
  let requestClosed = false
  let responseClosed = false
  let resolveClosed
  observation.closed = new Promise(resolve => { resolveClosed = resolve })
  const originalHandle = app.handle
  app.handle = function observeOriginalRequest(request, response, next) {
    request.on('data', chunk => {
      if (!observation.sawData) {
        recordRequest('request:data')
        observation.sawData = true
      }
      observation.dataBytes += chunk.length
    })
    request.once('end', () => recordRequest(`request:end:${observation.dataBytes}`))
    request.once('close', () => {
      recordRequest(`request:close:${request.complete}`)
      requestClosed = true
      if (responseClosed) resolveClosed()
    })
    response.once('finish', () => recordResponse(`response:finish:${response.writableFinished}`))
    response.once('close', () => {
      recordResponse(`response:close:${response.writableFinished}`)
      responseClosed = true
      if (requestClosed) resolveClosed()
    })
    request.resume()
    return originalHandle.call(this, request, response, next)
  }
  return observation
}

async function listen(app) {
  const server = app.listen(0, '127.0.0.1')
  if (!server.listening) await once(server, 'listening')
  return server
}

function request(port, body) {
  return new Promise((resolve, reject) => {
    const client = http.request({
      host: '127.0.0.1',
      port,
      path: '/health',
      method: 'GET',
      agent: false,
      headers: { 'content-length': String(body.length) },
    }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        body: Buffer.concat(chunks),
      }))
    })
    client.setTimeout(3000, () => client.destroy(new Error('request lifecycle test timed out')))
    client.once('error', reject)
    client.end(body)
  })
}

async function close(server) {
  if (!server?.listening) return
  server.closeAllConnections()
  await new Promise(resolve => server.close(resolve))
}

async function waitForLifecycle(actual, expected) {
  let timer
  try {
    await Promise.race([
      Promise.all([actual.closed, expected.closed]),
      new Promise((_, reject) => {
        timer = setTimeout(() => reject(new Error(JSON.stringify({
          message: 'request/response close lifecycle timed out',
          expressEvents: expected.events,
          vjEvents: actual.events,
        }))), 3000)
      }),
    ])
  } finally {
    clearTimeout(timer)
  }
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
    const actualLifecycle = observeLifecycle(actual)
    const expectedLifecycle = observeLifecycle(expected)
    actualServer = await listen(actual)
    expectedServer = await listen(expected)
    const body = Buffer.from('request-body')
    const [actualResponse, expectedResponse] = await Promise.all([
      request(actualServer.address().port, body),
      request(expectedServer.address().port, body),
    ])
    await waitForLifecycle(actualLifecycle, expectedLifecycle)

    assert.equal(actualResponse.status, expectedResponse.status)
    assert.deepEqual(actualResponse.body, expectedResponse.body)
    assert.equal(actualLifecycle.dataBytes, body.length)
    assert.equal(expectedLifecycle.dataBytes, body.length)
    assert.deepEqual(actualLifecycle.requestEvents, expectedLifecycle.requestEvents)
    assert.deepEqual(actualLifecycle.responseEvents, expectedLifecycle.responseEvents)
    assert.deepEqual(actualLifecycle.requestEvents, [
      'request:data', `request:end:${body.length}`, 'request:close:true',
    ])
    assert.deepEqual(actualLifecycle.responseEvents, ['response:finish:true', 'response:close:true'])

    process.stdout.write(`${JSON.stringify({
      mode,
      status: 'passed',
      reference: { express: expressVersion, router: routerVersion },
      response: { status: actualResponse.status, bodyBytes: [...actualResponse.body] },
      requestBodyBytes: body.length,
      express: {
        requestEvents: expectedLifecycle.requestEvents,
        responseEvents: expectedLifecycle.responseEvents,
        crossStreamInterleaving: expectedLifecycle.events,
      },
      vj: {
        requestEvents: actualLifecycle.requestEvents,
        responseEvents: actualLifecycle.responseEvents,
        crossStreamInterleaving: actualLifecycle.events,
      },
      perStreamOrderMatches: true,
      crossStreamInterleavingMatches: JSON.stringify(actualLifecycle.events) === JSON.stringify(expectedLifecycle.events),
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
