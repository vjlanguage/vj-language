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

async function listen(app, observation) {
  const server = app.listen(0, '127.0.0.1')
  assert.strictEqual(server.listeners('request')[0], app,
    'listen must install the exact callable app')
  server.on('connection', socket => {
    observation.connectionCount += 1
    observation.acceptedSocket = socket
  })
  server.on('request', (request, response) => {
    observation.serverRequest = request
    observation.serverResponse = response
  })
  if (!server.listening) await once(server, 'listening')
  return server
}

function captureHandleObjects(app, observation) {
  const originalHandle = app.handle
  assert.equal(typeof originalHandle, 'function')
  app.handle = function captureOriginalNodeObjects(request, response, next) {
    observation.handleRequest = request
    observation.handleResponse = response
    observation.requestSocket = request.socket
    observation.responseSocket = response.socket
    return originalHandle.call(this, request, response, next)
  }
}

function collect(port) {
  return new Promise((resolve, reject) => {
    const request = http.get({ host: '127.0.0.1', port, path: '/health', agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        body: Buffer.concat(chunks),
      }))
    })
    request.setTimeout(3000, () => request.destroy(new Error('HTTP identity request timed out')))
    request.once('error', reject)
  })
}

async function close(server) {
  if (!server?.listening) return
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
    const health = (_request, response) => response.end('node-app-root-ok')
    expected.get('/health', health)

    const actualObservation = { connectionCount: 0 }
    const expectedObservation = { connectionCount: 0 }
    captureHandleObjects(actual, actualObservation)
    captureHandleObjects(expected, expectedObservation)
    actualServer = await listen(actual, actualObservation)
    expectedServer = await listen(expected, expectedObservation)
    const [actualResponse, expectedResponse] = await Promise.all([
      collect(actualServer.address().port),
      collect(expectedServer.address().port),
    ])

    assert.equal(actualResponse.status, expectedResponse.status)
    assert.deepEqual(actualResponse.body, expectedResponse.body)
    for (const observation of [actualObservation, expectedObservation]) {
      assert.equal(observation.connectionCount, 1)
      assert.strictEqual(observation.handleRequest, observation.serverRequest)
      assert.strictEqual(observation.handleResponse, observation.serverResponse)
      assert.strictEqual(observation.requestSocket, observation.acceptedSocket)
      assert.strictEqual(observation.responseSocket, observation.acceptedSocket)
      assert.strictEqual(observation.requestSocket, observation.responseSocket)
    }

    process.stdout.write(`${JSON.stringify({
      mode,
      status: 'passed',
      reference: { express: expressVersion, router: routerVersion },
      response: { status: actualResponse.status, bodyBytes: [...actualResponse.body] },
      vj: {
        requestIdentityPreserved: true,
        responseIdentityPreserved: true,
        requestSocketIsAcceptedSocket: true,
        responseSocketIsAcceptedSocket: true,
      },
      express: {
        requestIdentityPreserved: true,
        responseIdentityPreserved: true,
        requestSocketIsAcceptedSocket: true,
        responseSocketIsAcceptedSocket: true,
      },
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
