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
const [mode, addonPath, fixturePath, vjpPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && fixturePath && vjpPath && executablePath,
  'expected source|vjp, Node addon, VJ fixture, VJP artifact, and runtime')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)

const addon = path.resolve(addonPath)
const fixture = path.resolve(fixturePath)
const vjp = path.resolve(vjpPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, fixture, executable)
  : load(addon, vjp, executable)

const REQUEST_TIMEOUT_MS = 400
const HEADERS_TIMEOUT_MS = 160
const CHECKING_INTERVAL_MS = 20
const MAX_TIMEOUT_ELAPSED_MS = 900
const REPS_PER_SCENARIO = 2
const TIMEOUT_RESPONSE = Buffer.from(
  'HTTP/1.1 408 Request Timeout\r\nConnection: close\r\n\r\n', 'ascii')
const SCENARIOS = [
  {
    name: 'content-length-partial-body',
    observeClientError: false,
    request: Buffer.from(
      'POST /request-timeout HTTP/1.1\r\nHost: localhost\r\nContent-Length: 8\r\n\r\nab',
      'ascii'),
  },
  {
    name: 'chunked-body-without-terminal-chunk',
    observeClientError: false,
    request: Buffer.from(
      'POST /request-timeout HTTP/1.1\r\nHost: localhost\r\nTransfer-Encoding: chunked\r\n\r\n2\r\nab\r\n',
      'ascii'),
  },
]
const OBSERVED_CLIENT_ERROR_SCENARIO = {
  name: 'content-length-partial-body-observed-client-error',
  observeClientError: true,
  request: SCENARIOS[0].request,
}

function waitFor(promise, label, timeoutMs = 2500) {
  let timer
  return Promise.race([
    promise,
    new Promise((_, reject) => {
      timer = setTimeout(() => reject(new Error(`${label} timed out after ${timeoutMs}ms`)), timeoutMs)
    }),
  ]).finally(() => clearTimeout(timer))
}

function listenWithTimeouts(app) {
  const originalCreateServer = http.createServer
  let serverDefaults
  let createdServer
  http.createServer = function (...args) {
    const server = Reflect.apply(originalCreateServer, this, args)
    createdServer = server
    serverDefaults = {
      requestTimeout: server.requestTimeout,
      headersTimeout: server.headersTimeout,
      connectionsCheckingInterval: server.connectionsCheckingInterval,
    }
    server.requestTimeout = REQUEST_TIMEOUT_MS
    server.headersTimeout = HEADERS_TIMEOUT_MS
    server.connectionsCheckingInterval = CHECKING_INTERVAL_MS
    return server
  }
  try {
    const server = app.listen(0, '127.0.0.1')
    assert.equal(server, createdServer, 'app.listen returns the server configured before listening')
    return { server, defaults: serverDefaults }
  } finally {
    http.createServer = originalCreateServer
  }
}

async function waitUntil(predicate, label, timeoutMs = 500) {
  const deadline = performance.now() + timeoutMs
  while (!(await predicate())) {
    if (performance.now() >= deadline) throw new Error(`${label} timed out after ${timeoutMs}ms`)
    await new Promise(resolve => setTimeout(resolve, 2))
  }
}

async function readVjTaskState() {
  const [phase, ...reason] = String(await host.invoke('requestTimeoutTaskState')).split('|')
  return { phase, reason: reason.join('|') }
}

function makeExpressApp(express) {
  let state = { phase: 'idle', reason: '' }
  const app = express()
  app.post('/request-timeout', async (request, response, next) => {
    state = { phase: 'reading', reason: '' }
    try {
      for await (const _chunk of request) {}
      state = { phase: 'fulfilled', reason: '' }
      response.status(200).end()
    } catch (error) {
      state = {
        phase: 'rejected',
        reason: `${error.name}:${error.code || ''}:${error.message}`,
        error,
      }
      next(error)
    }
  })
  return { app, state: () => state }
}

function makeVjApp() {
  return {
    app: host.createApplication('requestTimeoutApplication'),
    state: readVjTaskState,
    rejectionValue: fallback => host.invoke('requestTimeoutTaskErrorValue', fallback),
  }
}

async function runProbe(makeApplication, scenario) {
  const { app, state, rejectionValue } = makeApplication()
  const { server, defaults } = listenWithTimeouts(app)
  let client
  let acceptedSocket
  let firstByteElapsedMs = null
  const chunks = []
  const events = []
  const requestEvents = []
  const responseEvents = []
  const responseErrors = []
  const socketEvents = []
  const requestErrors = []
  const clientErrors = []
  let initialRequestState = null
  let socketCloseHadError = null
  let requestCount = 0
  let requestErrorValue = null

  try {
    assert.ok(server instanceof http.Server, 'app.listen returns Node http.Server')
    if (!server.listening) await waitFor(once(server, 'listening'), 'http.Server listening')
    assert.deepEqual(defaults, {
      requestTimeout: 300000,
      headersTimeout: 60000,
      connectionsCheckingInterval: 30000,
    }, 'Node 26.13.0 http.Server timeout defaults')

    const configured = {
      requestTimeout: server.requestTimeout,
      headersTimeout: server.headersTimeout,
      connectionsCheckingInterval: server.connectionsCheckingInterval,
    }

    const socketClosed = new Promise(resolve => {
      server.once('connection', socket => {
        acceptedSocket = socket
        socket.once('close', hadError => {
          socketCloseHadError = hadError
          socketEvents.push(`close:${hadError}`)
          events.push(`socket:close:${hadError}`)
          resolve()
        })
      })
    })
    server.on('request', (request, response) => {
      requestCount += 1
      initialRequestState = {
        complete: request.complete,
        aborted: request.aborted,
        destroyed: request.destroyed,
        readableEnded: request.readableEnded,
        readableLength: request.readableLength,
      }
      requestEvents.push('dispatch')
      events.push('request:dispatch')
      request.once('aborted', () => {
        requestEvents.push('aborted')
        events.push('request:aborted')
      })
      request.once('end', () => {
        requestEvents.push('end')
        events.push('request:end')
      })
      request.once('error', error => {
        requestErrorValue = error
        requestErrors.push({ name: error.name, code: error.code || null, message: error.message })
        requestEvents.push(`error:${error.code || error.name}`)
        events.push(`request:error:${error.code || error.name}`)
      })
      request.once('close', () => {
        requestEvents.push(`close:${request.complete}`)
        events.push(`request:close:${request.complete}`)
      })
      response.once('finish', () => {
        responseEvents.push('finish')
        events.push('response:finish')
      })
      response.once('close', () => {
        responseEvents.push(`close:${response.writableFinished}`)
        events.push(`response:close:${response.writableFinished}`)
      })
      response.on('error', error => {
        responseErrors.push({ name: error.name, code: error.code || null, message: error.message })
      })
    })
    if (scenario.observeClientError) {
      server.on('clientError', (error, socket) => {
        clientErrors.push({
          name: error.name,
          code: error.code || null,
          bytesParsed: error.bytesParsed,
          rawPacketHex: Buffer.isBuffer(error.rawPacket) ? error.rawPacket.toString('hex') : null,
          usesAcceptedSocket: socket === acceptedSocket,
        })
        events.push(`clientError:${error.code || error.name}`)
        socket.write(TIMEOUT_RESPONSE)
        socket.destroy(error)
      })
    }

    client = net.connect({ host: '127.0.0.1', port: server.address().port })
    client.on('error', error => {
      events.push(`client:error:${error.code || error.name}`)
    })
    client.on('data', chunk => {
      if (firstByteElapsedMs === null) {
        firstByteElapsedMs = performance.now() - requestStartedAt
      }
      chunks.push(Buffer.from(chunk))
    })
    const clientEnded = new Promise(resolve => {
      client.once('end', () => resolve('end'))
      client.once('close', () => resolve('close'))
    })
    await waitFor(once(client, 'connect'), 'TCP client connect')
    const requestStartedAt = performance.now()
    client.write(scenario.request)
    await waitFor(clientEnded, 'timeout response close')
    await waitFor(socketClosed, 'accepted socket close')

    await waitUntil(async () => {
      const current = await state()
      return current.phase === 'fulfilled' || current.phase.startsWith('rejected') || current.phase === 'idle'
    }, 'body Task settlement', 400).catch(error => {
      error.message = `body Task did not settle after request timeout: ${error.message}`
      throw error
    })
    await new Promise(resolve => setImmediate(resolve))

    const response = Buffer.concat(chunks)
    assert.ok(firstByteElapsedMs !== null, 'request timeout wrote a response byte')
    assert.ok(firstByteElapsedMs < MAX_TIMEOUT_ELAPSED_MS,
      `requestTimeout should expire within ${MAX_TIMEOUT_ELAPSED_MS}ms, got ${firstByteElapsedMs.toFixed(1)}ms`)
    assert.deepEqual(response, TIMEOUT_RESPONSE, 'exact Node 408 response bytes')
    if (scenario.observeClientError) {
      assert.equal(clientErrors.length, 1, 'one clientError is emitted for the incomplete request')
      assert.equal(clientErrors[0].code, 'ERR_HTTP_REQUEST_TIMEOUT')
      assert.equal(clientErrors[0].usesAcceptedSocket, true)
    } else {
      assert.deepEqual(clientErrors, [], 'Node default handling runs without an added clientError listener')
    }
    assert.equal(socketCloseHadError, true, 'timeout closes the accepted socket with an error')

    const serverClosed = once(server, 'close')
    server.close()
    await waitFor(serverClosed, 'http.Server close')
    events.push('server:close')

    const taskState = await state()
    let bodyTaskErrorValue = null
    if (typeof rejectionValue === 'function') {
      assert.equal(taskState.phase, 'rejected:node-value',
        'the body Task catch receives the original Node error as std.nodeTypes.Value')
      assert.ok(requestErrorValue instanceof Error, 'IncomingMessage emits its timeout Error')
      bodyTaskErrorValue = await rejectionValue(requestErrorValue)
    } else if (taskState.phase === 'rejected') {
      bodyTaskErrorValue = taskState.error
    }
    assert.ok(bodyTaskErrorValue instanceof Error, 'body Task rejects with the Node async-iterator Error')
    assert.strictEqual(bodyTaskErrorValue, requestErrorValue,
      'body Task rejection retains the exact IncomingMessage error object')
    assert.equal(bodyTaskErrorValue.name, 'Error')
    assert.equal(bodyTaskErrorValue.code, 'ECONNRESET')
    assert.equal(bodyTaskErrorValue.message, 'aborted')
    const bodyTaskOutcome = taskState.phase.startsWith('rejected')
      ? 'rejected'
      : taskState.phase
    const routeState = bodyTaskOutcome === 'rejected' ? 'rejected' : taskState.phase
    return {
      scenario: scenario.name,
      clientErrorMode: scenario.observeClientError ? 'observed-and-handled' : 'node-default',
      defaults,
      configured,
      requestCount,
      initialRequestState,
      routeState,
      bodyTaskOutcome,
      bodyTaskReason: taskState.reason,
      bodyTaskErrorIdentity: bodyTaskErrorValue === requestErrorValue,
      bodyTaskErrorProperties: {
        name: bodyTaskErrorValue.name,
        code: bodyTaskErrorValue.code,
        message: bodyTaskErrorValue.message,
      },
      requestErrors,
      clientErrors,
      responseEvents,
      responseErrors,
      socketEvents,
      requestEvents,
      events,
      responseHex: response.toString('hex'),
      responseAscii: response.toString('ascii'),
      firstByteElapsedMs: Number(firstByteElapsedMs.toFixed(1)),
      serverClosed: !server.listening,
    }
  } catch (error) {
    process.stderr.write(`PROBE_FAILURE|${JSON.stringify({
      scenario: scenario.name,
      requestCount,
      initialRequestState,
      taskState: await state(),
      requestErrors,
      clientErrors,
      responseEvents,
      responseErrors,
      socketEvents,
      requestEvents,
      events,
      responseHex: Buffer.concat(chunks).toString('hex'),
    })}\n`)
    throw error
  } finally {
    client?.destroy()
    if (server.listening) {
      const closed = new Promise(resolve => server.close(() => resolve()))
      server.closeAllConnections()
      await waitFor(closed, 'http.Server cleanup close', 1500)
    }
  }
}

function comparableServerBehavior(result) {
  const { bodyTaskReason, firstByteElapsedMs, ...stable } = result
  return stable
}

async function main() {
  assert.equal(process.versions.node, '26.13.0')
  const expressRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
  const express = rootRequire(path.join(expressRoot, 'express'))
  const expressVersion = rootRequire(path.join(expressRoot, 'express/package.json')).version
  const routerVersion = rootRequire(path.join(expressRoot, 'router/package.json')).version
  const pathToRegexpVersion = rootRequire(path.join(expressRoot, 'path-to-regexp/package.json')).version
  assert.equal(expressVersion, '5.3.0')
  assert.equal(routerVersion, '2.3.0')
  assert.equal(pathToRegexpVersion, '8.4.2')

  const probes = []
  try {
    const scenarios = [
      ...SCENARIOS,
      OBSERVED_CLIENT_ERROR_SCENARIO,
    ]
    const repetitions = REPS_PER_SCENARIO
    for (const scenario of scenarios) {
      const scenarioRepetitions = scenario.observeClientError ? 1 : repetitions
      for (let repetition = 1; repetition <= scenarioRepetitions; repetition += 1) {
        const [vj, reference] = await Promise.all([
          runProbe(makeVjApp, scenario),
          runProbe(() => makeExpressApp(express), scenario),
        ])
        assert.deepEqual(comparableServerBehavior(vj), comparableServerBehavior(reference),
          `${scenario.name} repetition ${repetition}`)
        assert.equal(vj.bodyTaskOutcome, 'rejected', 'the VJ request body Task rejects on timeout')
        assert.equal(reference.bodyTaskOutcome, 'rejected', 'Express request body iteration rejects on timeout')
        assert.equal(vj.requestCount, 1, 'VJ app receives the request after complete headers')
        assert.equal(reference.requestCount, 1, 'Express app receives the request after complete headers')
        assert.equal(vj.initialRequestState.complete, false)
        assert.equal(reference.initialRequestState.complete, false)
        probes.push({
          repetition,
          vj,
          express: reference,
          serverBehaviorMismatches: 0,
          bodyTaskErrorIdentityEqual: vj.bodyTaskErrorIdentity && reference.bodyTaskErrorIdentity,
        })
      }
    }

    process.stdout.write(`${JSON.stringify({
      mode,
      node: process.versions.node,
      express: expressVersion,
      router: routerVersion,
      pathToRegexp: pathToRegexpVersion,
      requestTimeoutMs: REQUEST_TIMEOUT_MS,
      headersTimeoutMs: HEADERS_TIMEOUT_MS,
      connectionsCheckingIntervalMs: CHECKING_INTERVAL_MS,
      maxTimeoutElapsedMs: MAX_TIMEOUT_ELAPSED_MS,
      pairedComparisons: probes.length,
      listenerProbes: probes.length * 2,
      probes,
      serverBehaviorMismatches: 0,
      bodyTaskErrorIdentityComparisons: probes.length,
      bodyTaskErrorIdentityDifferences: probes.filter(probe => !probe.bodyTaskErrorIdentityEqual).length,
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
