'use strict'

const assert = require('node:assert/strict')
const fs = require('node:fs')
const http = require('node:http')
const os = require('node:os')
const path = require('node:path')
const { createRequire } = require('node:module')
const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')

const [mode, phase, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && phase && addonPath && inputPath && executablePath,
  'expected source|vjp, baseline|final|typed, addon, VJ input, and compiler')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)
assert.ok(['baseline', 'final', 'typed'].includes(phase), `unsupported phase: ${phase}`)

const addon = path.resolve(addonPath)
const input = path.resolve(inputPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, input, executable)
  : load(addon, input, executable)

function normalizedRawHeaders(headers) {
  const result = []
  for (let index = 0; index < headers.length; index += 2) {
    result.push(headers[index], headers[index].toLowerCase() === 'date' ? '<date>' : headers[index + 1])
  }
  return result
}

function deferred() {
  let resolve
  let reject
  const promise = new Promise((accept, fail) => {
    resolve = accept
    reject = fail
  })
  return { promise, resolve, reject }
}

function withTimeout(promise, description) {
  let timer
  return Promise.race([
    promise,
    new Promise((_, reject) => {
      timer = setTimeout(() => reject(new Error(`${description} timed out`)), 5000)
    }),
  ]).finally(() => clearTimeout(timer))
}

function collect(requestOptions) {
  return new Promise((resolve, reject) => {
    const request = http.get({ ...requestOptions, agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        rawHeaders: normalizedRawHeaders(response.rawHeaders),
        body: Buffer.concat(chunks),
      }))
    })
    request.once('error', reject)
    request.setTimeout(5000, () => request.destroy(new Error('listen consumer request timed out')))
  })
}

const activeServers = new Set()

function trackServer(server) {
  activeServers.add(server)
  server.once('close', () => activeServers.delete(server))
  server.once('error', () => {
    if (!server.listening) activeServers.delete(server)
  })
  return server
}

function serverSummary(server, baseDirectory) {
  const address = server.address()
  const normalizedAddress = typeof address === 'string'
    ? '<unix-socket>'
    : { address: address.address, family: address.family, hasPort: Number.isInteger(address.port) && address.port > 0 }
  const setTimeoutReturn = server.setTimeout(3456)
  server.timeout = 3210
  server.requestTimeout = 301000
  server.headersTimeout = 120000
  server.keepAliveTimeout = 4321
  server.keepAliveTimeoutBuffer = 765
  return {
    instanceOfHttpServer: server instanceof http.Server,
    constructor: server.constructor.name,
    address: normalizedAddress,
    isListening: server.listening,
    timeout: server.timeout,
    requestTimeout: server.requestTimeout,
    headersTimeout: server.headersTimeout,
    keepAliveTimeout: server.keepAliveTimeout,
    keepAliveTimeoutBuffer: server.keepAliveTimeoutBuffer,
    setTimeoutReturnsSameServer: setTimeoutReturn === server,
    methods: ['listen', 'close', 'address', 'setTimeout', 'getConnections', 'on', 'once', 'emit']
      .map(name => [name, typeof server[name]]),
    socketPathExists: typeof address === 'string' ? fs.existsSync(address) : null,
    socketPathWithinTemporaryDirectory: typeof address === 'string' && address.startsWith(baseDirectory),
  }
}

async function startTracked(listen, requestOptions, baseDirectory) {
  const events = []
  let callbackCalls = 0
  let callbackValue = null
  let server
  const listenCallback = function (...args) {
    events.push(args[0] instanceof Error ? 'listen-callback-error' : 'listen-callback-listening')
    callbackCalls += 1
    callbackValue = {
      calls: callbackCalls,
      receiverIsServer: this === server,
      argumentCount: args.length,
      errorCode: args[0] instanceof Error ? args[0].code : null,
      errorIsObserverValue: null,
    }
  }
  server = trackServer(listen(listenCallback))
  assert.ok(server instanceof http.Server, 'app.listen returns Node http.Server')
  const listening = deferred()
  server.once('listening', () => {
    events.push('listening-event')
    listening.resolve()
  })
  const connectionSockets = new Set()
  let socketMatchesConnection = false
  server.on('connection', socket => {
    connectionSockets.add(socket)
    events.push('connection-event')
  })
  server.on('request', request => {
    socketMatchesConnection = connectionSockets.has(request.socket)
    events.push('request-event')
  })
  server.once('close', () => events.push('close-event'))
  server.once('error', error => {
    events.push('error-event')
    listening.reject(error)
  })
  await withTimeout(listening.promise, 'http.Server listening event')
  const summary = serverSummary(server, baseDirectory)
  const response = await collect(requestOptions(server.address()))
  const closeCallback = deferred()
  server.close(error => {
    events.push('close-callback')
    if (error) closeCallback.reject(error)
    else closeCallback.resolve()
  })
  await withTimeout(closeCallback.promise, 'http.Server close callback')
  return { callback: callbackValue, events, socketMatchesConnection, server: summary, response }
}

function observedCallback(callbackObservation, events) {
  return function (...args) {
    events.push(args[0] instanceof Error ? 'listen-callback-error' : 'listen-callback-listening')
    callbackObservation.calls += 1
    callbackObservation.value = {
      calls: callbackObservation.calls,
      receiverIsServer: this === callbackObservation.server,
      argumentCount: args.length,
      errorCode: args[0] instanceof Error ? args[0].code : null,
      errorObject: args[0] instanceof Error ? args[0] : null,
    }
  }
}

async function startTrackedListenError(listen) {
  const events = []
  const callbackObservation = { calls: 0, value: null, error: null, server: null }
  const callback = observedCallback(callbackObservation, events)
  const server = trackServer(listen(callback))
  callbackObservation.server = server
  const errorEvent = deferred()
  server.once('listening', () => {
    events.push('unexpected-listening-event')
    errorEvent.reject(new Error('occupied port unexpectedly started listening'))
  })
  server.once('error', error => {
    callbackObservation.error = error
    events.push('error-event')
    errorEvent.resolve(error)
  })
  const error = await withTimeout(errorEvent.promise, 'EADDRINUSE error event')
  await new Promise(resolve => setImmediate(resolve))
  return {
    callbackCalls: callbackObservation.calls,
    errorCode: error.code,
    callbackErrorIsEmittedError: callbackObservation.value
      ? callbackObservation.value.errorObject === error
      : null,
    callback: callbackObservation.value
      ? {
        calls: callbackObservation.value.calls,
        receiverIsServer: callbackObservation.value.receiverIsServer,
        argumentCount: callbackObservation.value.argumentCount,
        errorCode: callbackObservation.value.errorCode,
        errorIsObserverValue: callbackObservation.value.errorObject === error,
      }
      : null,
    events,
    serverIsHttpServer: server instanceof http.Server,
    listeningAfterError: server.listening,
  }
}

async function listenOccupied(server) {
  await withTimeout(new Promise((resolve, reject) => {
    server.once('error', reject)
    server.listen(0, '127.0.0.1', resolve)
  }), 'occupied-port fixture server listening')
}

async function closeServer(server) {
  if (!server.listening) return
  await withTimeout(
    new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve())),
    'http.Server close',
  )
}

function assertEqualServerRun(actual, expected, name) {
  if (expected.callback === null) {
    assert.equal(actual.callback, null, `${name}: optional listen callback remains absent`)
  } else {
    assert.equal(expected.callback.calls, 1, `${name}: Express listen callback runs once`)
    assert.equal(expected.callback.receiverIsServer, true,
      `${name}: Express listen callback receives the Node Server`)
  }
  assert.deepEqual(actual.callback, expected.callback, `${name}: listen callback receiver and arguments`)
  assert.deepEqual(actual.events, expected.events, `${name}: listening/request/connection/close order`)
  assert.equal(actual.socketMatchesConnection, true, `${name}: request uses the server connection socket`)
  assert.equal(expected.socketMatchesConnection, true, `${name}: Express request uses the server connection socket`)
  assert.deepEqual(actual.server, expected.server, `${name}: Node Server API and timeout fields`)
  assert.equal(actual.response.status, expected.response.status, `${name}: response status`)
  assert.deepEqual(actual.response.rawHeaders, expected.response.rawHeaders, `${name}: ordered raw headers`)
  assert.deepEqual(actual.response.body, expected.response.body, `${name}: exact response bytes`)
}

async function main() {
  let app
  if (phase === 'typed') {
    assert.throws(() => host.invokeSync('callableAppAsyncBooleanProbe'), /Expected a synchronous VJ function/)
    app = host.createApplication('typedListenApplication')
    app.listen = (...args) => host.invokeSync('typedListen', args)
  } else {
    const router = host.invokeResult('callableAppListenProbe')
    const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', router)
    const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', router)
    app = host.liveApp(handler, routerHandler)
  }
  const expressRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
  const express = rootRequire(path.join(expressRoot, 'express'))
  const expressVersion = rootRequire(path.join(expressRoot, 'express/package.json')).version
  const routerVersion = rootRequire(path.join(expressRoot, 'router/package.json')).version
  assert.equal(process.versions.node, '26.13.0')
  assert.equal(expressVersion, '5.3.0')
  assert.equal(routerVersion, '2.3.0')

  const referenceApp = express().get('/address', (request, response) => {
    response.statusCode = 200
    response.setHeader('content-type', 'text/plain')
    response.end(`${request.socket.remoteAddress ?? ''}|${request.socket.encrypted === true}`)
  })
  const baseDirectory = fs.mkdtempSync(path.join(os.tmpdir(), 'vj-app-listen-'))
  const optionsPath = path.join(baseDirectory, 'options.sock')
  const unixPath = path.join(baseDirectory, 'unix.sock')
  const unixBacklogPath = path.join(baseDirectory, 'unix-backlog.sock')
  const cases = []
  try {
    const runPair = async (name, vjListen, expressListen, requestConfig) => {
      const [vj, expected] = await Promise.all([
        startTracked(callback => vjListen(app, callback), requestConfig, baseDirectory),
        startTracked(callback => expressListen(referenceApp, callback), requestConfig, baseDirectory),
      ])
      if (phase !== 'baseline') assertEqualServerRun(vj, expected, name)
      cases.push({ name, equal: JSON.stringify(vj) === JSON.stringify(expected), vj, express: expected })
    }

    await runPair('port-host',
      (selectedApp, callback) => selectedApp.listen(0, '127.0.0.1', callback),
      (selectedApp, callback) => selectedApp.listen(0, '127.0.0.1', callback),
      address => ({ host: '127.0.0.1', port: address.port, path: '/address' }))
    await runPair('port-only',
      (selectedApp, callback) => selectedApp.listen(0, callback),
      (selectedApp, callback) => selectedApp.listen(0, callback),
      address => ({ host: address.family === 'IPv6' ? '::1' : '127.0.0.1',
        port: address.port, path: '/address' }))
    await runPair('port-only-no-callback',
      selectedApp => selectedApp.listen(0),
      selectedApp => selectedApp.listen(0),
      address => ({ host: address.family === 'IPv6' ? '::1' : '127.0.0.1',
        port: address.port, path: '/address' }))
    await runPair('options',
      (selectedApp, callback) => selectedApp.listen({ port: 0, host: '127.0.0.1' }, callback),
      (selectedApp, callback) => selectedApp.listen({ port: 0, host: '127.0.0.1' }, callback),
      address => ({ host: '127.0.0.1', port: address.port, path: '/address' }))
    await runPair('unix-path',
      (selectedApp, callback) => selectedApp.listen(unixPath, callback),
      (selectedApp, callback) => selectedApp.listen(optionsPath, callback),
      address => ({ socketPath: address, path: '/address' }))
    await runPair('unix-path-backlog',
      (selectedApp, callback) => selectedApp.listen(unixBacklogPath, 16, callback),
      (selectedApp, callback) => selectedApp.listen(unixPath, 16, callback),
      address => ({ socketPath: address, path: '/address' }))

    const { BoundSocket } = require('node:net')
    const tcp = address => ({
      host: address.family === 'IPv6' ? '::1' : '127.0.0.1', port: address.port, path: '/address',
    })
    const bind = () => new BoundSocket({ host: '127.0.0.1', port: 0 })
    for (const [name, args] of [
      ['no-args', () => []],
      ['callback-only', cb => [cb]],
      ['port-backlog', cb => [0, 16, cb]],
      ['port-host-backlog', cb => [0, '127.0.0.1', 16, cb]],
      ['options-no-callback', () => [{ port: 0, host: '127.0.0.1', backlog: 16 }]],
      ['handle', cb => [bind(), cb]],
      ['handle-backlog', cb => [bind(), 16, cb]],
      ['handle-no-callback', () => [bind()]],
      ['options-handle', cb => [{ handle: bind() }, cb]],
    ]) {
      const start = (selected, cb) => selected.listen(...args(cb))
      await runPair(name, start, start, tcp)
    }
    await runPair('options-path',
      selected => selected.listen({ path: unixPath, backlog: 16 }),
      selected => selected.listen({ path: optionsPath, backlog: 16 }),
      address => ({ socketPath: address, path: '/address' }))
    if (process.argv.length > 7) {
      const [actualFd, referenceFd] = process.argv.slice(7).map(Number)
      await runPair('inherited-fd',
        (selected, cb) => selected.listen({ fd: actualFd }, cb),
        (selected, cb) => selected.listen({ fd: referenceFd }, cb), tcp)
    }

    const occupied = trackServer(http.createServer((_request, response) => response.end('occupied')))
    await listenOccupied(occupied)
    const occupiedPort = occupied.address().port
    const [vjBusy, expressBusy] = await Promise.all([
      startTrackedListenError(callback => app.listen(occupiedPort, '127.0.0.1', callback)),
      startTrackedListenError(callback => referenceApp.listen(occupiedPort, '127.0.0.1', callback)),
    ])
    if (phase !== 'baseline') {
      assert.equal(expressBusy.errorCode, 'EADDRINUSE')
      assert.equal(expressBusy.callbackCalls, 1)
      assert.equal(expressBusy.callback.errorCode, 'EADDRINUSE')
      assert.equal(expressBusy.callback.errorIsObserverValue, true)
      assert.equal(expressBusy.callback.receiverIsServer, true)
      assert.deepEqual(vjBusy, expressBusy,
        'VJ bind-error callback and server state match Express')
    }
    cases.push({ name: 'occupied-port', equal: JSON.stringify(vjBusy) === JSON.stringify(expressBusy),
      vj: vjBusy, express: expressBusy })
    await closeServer(occupied)
    process.stdout.write(`${JSON.stringify({ mode, phase, node: process.version,
      express: expressVersion, router: routerVersion, cases })}\n`)
  } finally {
    try {
      const results = await Promise.allSettled([...activeServers].map(closeServer))
      const failures = results.filter(result => result.status === 'rejected')
      if (failures.length > 0) {
        throw new AggregateError(failures.map(result => result.reason),
          'failed to close all app.listen test servers')
      }
    } finally {
      fs.rmSync(baseDirectory, { recursive: true, force: true })
      host.close()
    }
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
