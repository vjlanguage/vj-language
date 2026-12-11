'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const net = require('node:net')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')
const { performance } = require('node:perf_hooks')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && inputPath && executablePath,
  'expected source|vjp mode, addon, VJ input, and compiler')

const addon = path.resolve(addonPath)
const input = path.resolve(inputPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, input, executable)
  : mode === 'vjp'
    ? load(addon, input, executable)
    : null
assert.ok(host, `unsupported mode: ${mode}`)

const TIMEOUT_RESPONSE = Buffer.from(
  'HTTP/1.1 408 Request Timeout\r\nConnection: close\r\n\r\n', 'ascii')
const HEADERS_TIMEOUT_MS = 160
const REQUEST_TIMEOUT_MS = 1200
const CHECKING_INTERVAL_MS = 20
const MAX_ELAPSED_MS = 700

function waitFor(promise, label, timeoutMs = 3000) {
  let timer
  return Promise.race([
    promise,
    new Promise((_, reject) => {
      timer = setTimeout(() => reject(new Error(`${label} timed out after ${timeoutMs}ms`)), timeoutMs)
    }),
  ]).finally(() => clearTimeout(timer))
}

async function runProbe(makeServer, observeClientError) {
  const server = makeServer()
  let client
  try {
    assert.ok(server instanceof http.Server, 'app.listen returns Node http.Server')
    const defaults = {
      headersTimeout: server.headersTimeout,
      requestTimeout: server.requestTimeout,
      connectionsCheckingInterval: server.connectionsCheckingInterval,
    }
    assert.deepEqual(defaults, {
      headersTimeout: 60000,
      requestTimeout: 300000,
      connectionsCheckingInterval: 30000,
    }, 'Node 26.13.0 http.Server timeout defaults')
    server.headersTimeout = HEADERS_TIMEOUT_MS
    server.requestTimeout = REQUEST_TIMEOUT_MS
    server.connectionsCheckingInterval = CHECKING_INTERVAL_MS

    const events = []
    let acceptedSocket
    let socketCloseHadError
    let requestEvents = 0
    const clientErrors = []
    let responseFirstByteAt = null
    const serverSocketClosed = new Promise(resolve => {
      server.once('connection', socket => {
        acceptedSocket = socket
        events.push('connection')
        socket.once('close', hadError => {
          socketCloseHadError = hadError
          events.push('socket.close')
          resolve()
        })
      })
    })
    server.on('request', () => { requestEvents += 1 })
    if (observeClientError) {
      server.on('clientError', (error, socket) => {
        events.push('clientError')
        clientErrors.push({
          code: error.code,
          name: error.name,
          bytesParsed: error.bytesParsed,
          rawPacketHex: Buffer.isBuffer(error.rawPacket) ? error.rawPacket.toString('hex') : null,
          usesAcceptedSocket: socket === acceptedSocket,
        })
        socket.write(TIMEOUT_RESPONSE)
        socket.destroy(error)
      })
    }

    const listening = once(server, 'listening')
    if (!server.listening) server.listen(0, '127.0.0.1')
    await waitFor(listening, 'HTTP server listening')

    const port = server.address().port
    client = net.connect({ host: '127.0.0.1', port })
    const chunks = []
    let requestStartedAt
    const clientEnded = new Promise((resolve, reject) => {
      client.on('data', chunk => {
        if (responseFirstByteAt === null) responseFirstByteAt = performance.now()
        chunks.push(Buffer.from(chunk))
      })
      client.once('end', resolve)
      client.once('error', reject)
    })
    await waitFor(once(client, 'connect'), 'TCP client connect')
    requestStartedAt = performance.now()
    client.write('GET /incomplete HTTP/1.1\r\nHost: localhost\r\nX-Incomplete: ')
    await waitFor(clientEnded, '408 response EOF')
    await waitFor(serverSocketClosed, 'server socket close')

    const response = Buffer.concat(chunks)
    assert.deepEqual(response, TIMEOUT_RESPONSE, 'exact Node 408 response bytes')
    assert.equal(requestEvents, 0, 'incomplete headers do not dispatch a request')
    assert.ok(responseFirstByteAt !== null, 'timeout response has a first byte timestamp')
    const elapsedMs = responseFirstByteAt - requestStartedAt
    assert.ok(elapsedMs < MAX_ELAPSED_MS,
      `headersTimeout should expire before requestTimeout: ${elapsedMs.toFixed(1)}ms`)

    const serverClosed = once(server, 'close')
    server.close()
    await waitFor(serverClosed, 'HTTP server close')
    events.push('server.close')

    if (observeClientError) {
      assert.equal(clientErrors.length, 1, 'one clientError per expired connection')
      assert.equal(clientErrors[0].code, 'ERR_HTTP_REQUEST_TIMEOUT')
      assert.equal(clientErrors[0].usesAcceptedSocket, true)
    } else {
      assert.deepEqual(clientErrors, [])
      assert.equal(socketCloseHadError, true,
        'default Node timeout path destroys the socket with ERR_HTTP_REQUEST_TIMEOUT')
    }

    return {
      defaults,
      configured: {
        headersTimeout: server.headersTimeout,
        requestTimeout: server.requestTimeout,
        connectionsCheckingInterval: server.connectionsCheckingInterval,
      },
      scenario: observeClientError ? 'observed-clientError' : 'default-clientError-handling',
      elapsedMs: Number(elapsedMs.toFixed(1)),
      responseHex: response.toString('hex'),
      responseUtf8: response.toString('ascii'),
      requestEvents,
      clientErrors,
      socketCloseHadError,
      events,
    }
  } finally {
    client?.destroy()
    if (server.listening) {
      await new Promise(resolve => server.close(() => resolve()))
    }
  }
}

function comparable(result) {
  const { elapsedMs, ...stable } = result
  return stable
}

async function main() {
  assert.equal(process.versions.node, '26.13.0')
  const expressRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
  const express = rootRequire(path.join(expressRoot, 'express'))
  const expressVersion = rootRequire(path.join(expressRoot, 'express/package.json')).version
  const routerVersion = rootRequire(path.join(expressRoot, 'router/package.json')).version
  assert.equal(expressVersion, '5.3.0')
  assert.equal(routerVersion, '2.3.0')

  const router = host.invokeResult('callableAppListenProbe')
  const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', router)
  const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', router)
  const app = host.liveApp(handler, routerHandler)
  const expressApp = express()
  const repetitions = 2
  const probes = []
  try {
    for (const observeClientError of [false, true]) {
      for (let repetition = 1; repetition <= repetitions; repetition += 1) {
        const [vj, reference] = await Promise.all([
          runProbe(() => app.listen(0, '127.0.0.1'), observeClientError),
          runProbe(() => expressApp.listen(0, '127.0.0.1'), observeClientError),
        ])
        assert.deepEqual(comparable(vj), comparable(reference),
          `${observeClientError ? 'observed' : 'default'} clientError case ${repetition}`)
        probes.push({ repetition, vj, express: reference, mismatches: 0 })
      }
    }
    process.stdout.write(`${JSON.stringify({
      mode,
      node: process.versions.node,
      express: expressVersion,
      router: routerVersion,
      headersTimeoutMs: HEADERS_TIMEOUT_MS,
      requestTimeoutMs: REQUEST_TIMEOUT_MS,
      connectionsCheckingIntervalMs: CHECKING_INTERVAL_MS,
      maxElapsedMs: MAX_ELAPSED_MS,
      probes,
      mismatches: 0,
    })}\n`)
  } finally {
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  host.close()
  process.exitCode = 1
})
