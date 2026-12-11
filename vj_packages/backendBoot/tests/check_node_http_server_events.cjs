'use strict'

const assert = require('node:assert/strict')
const fs = require('node:fs')
const http = require('node:http')
const net = require('node:net')
const path = require('node:path')
const { createRequire } = require('node:module')
const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')

const [mode, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && inputPath && executablePath,
  'expected source|vjp, addon, VJ input, and compiler')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)

const addon = path.resolve(addonPath)
const input = path.resolve(inputPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, input, executable)
  : load(addon, input, executable)
const expressRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
const express = rootRequire(path.join(expressRoot, 'express'))
const expressVersion = rootRequire(path.join(expressRoot, 'express/package.json')).version
const routerVersion = rootRequire(path.join(expressRoot, 'router/package.json')).version
assert.equal(process.version, 'v26.13.0')
assert.equal(expressVersion, '5.3.0')
assert.equal(routerVersion, '2.3.0')

const activeServers = new Set()
const trace = message => {
  if (process.env.VJ_HTTP_SERVER_EVENT_TRACE === '1') process.stderr.write(`[trace] ${message}\n`)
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

function deferred() {
  let resolve
  let reject
  const promise = new Promise((resolvePromise, rejectPromise) => {
    resolve = resolvePromise
    reject = rejectPromise
  })
  return { promise, resolve, reject }
}

async function nodeApp() {
  return host.createApplication('callableAppNodeFactoryProbe')
}

function responseBytes(buffer) {
  return buffer.toString('latin1').replace(/(^|\r\n)Date: [^\r\n]*/gi, '$1Date: <date>')
}

function chunkedEndOffset(response, start) {
  let offset = start
  while (true) {
    const lineEnd = response.indexOf('\r\n', offset)
    if (lineEnd < 0) return -1
    const size = Number.parseInt(response.slice(offset, lineEnd).split(';', 1)[0], 16)
    if (!Number.isFinite(size)) return -1
    offset = lineEnd + 2
    if (size === 0) {
      if (response.slice(offset, offset + 2) === '\r\n') return offset + 2
      const trailersEnd = response.indexOf('\r\n\r\n', offset)
      return trailersEnd < 0 ? -1 : trailersEnd + 4
    }
    if (response.length < offset + size + 2 || response.slice(offset + size, offset + size + 2) !== '\r\n') return -1
    offset += size + 2
  }
}

function hasCompleteHttpResponses(buffer, expectedFinalResponses) {
  const response = buffer.toString('latin1')
  let offset = 0
  let completed = 0
  while (offset < response.length) {
    const headersEnd = response.indexOf('\r\n\r\n', offset)
    if (headersEnd < 0) return false
    const lines = response.slice(offset, headersEnd).split('\r\n')
    const status = Number(lines[0].split(' ')[1])
    if (!Number.isInteger(status)) return false
    const headers = new Map()
    for (const line of lines.slice(1)) {
      const colon = line.indexOf(':')
      if (colon >= 0) headers.set(line.slice(0, colon).trim().toLowerCase(), line.slice(colon + 1).trim())
    }
    offset = headersEnd + 4
    if (status >= 100 && status < 200 && status !== 101) continue
    if (status === 101) return ++completed >= expectedFinalResponses
    if (status === 204 || status === 304) {
      completed += 1
    } else if (headers.has('content-length')) {
      const length = Number(headers.get('content-length'))
      if (!Number.isSafeInteger(length) || length < 0 || response.length < offset + length) return false
      offset += length
      completed += 1
    } else if ((headers.get('transfer-encoding') || '').toLowerCase().split(/\s*,\s*/).includes('chunked')) {
      const end = chunkedEndOffset(response, offset)
      if (end < 0) return false
      offset = end
      completed += 1
    } else {
      return false
    }
    if (completed >= expectedFinalResponses) return true
  }
  return false
}

function ownDescriptors(prototype) {
  return Reflect.ownKeys(prototype).map(key => {
    const descriptor = Object.getOwnPropertyDescriptor(prototype, key)
    const value = descriptor.value
    return {
      key: typeof key === 'symbol' ? key.toString() : key,
      enumerable: descriptor.enumerable,
      configurable: descriptor.configurable,
      writable: descriptor.writable,
      valueType: typeof value,
      valueName: typeof value === 'function' ? value.name : null,
      valueArity: typeof value === 'function' ? value.length : null,
    }
  })
}

function serverSurface(server) {
  const nativeServer = http.createServer()
  const actualHttpPrototype = Object.getPrototypeOf(server)
  const actualNetPrototype = Object.getPrototypeOf(actualHttpPrototype)
  const nativeHttpPrototype = Object.getPrototypeOf(nativeServer)
  return {
    constructorIsHttpServer: server.constructor === http.Server,
    isHttpServer: server instanceof http.Server,
    isNetServer: server instanceof net.Server,
    httpPrototypeIsNative: actualHttpPrototype === nativeHttpPrototype,
    netPrototypeIsNative: actualNetPrototype === net.Server.prototype,
    httpPrototypeDescriptors: ownDescriptors(actualHttpPrototype),
    netPrototypeDescriptors: ownDescriptors(actualNetPrototype),
    fields: {
      listening: typeof server.listening,
      timeout: server.timeout,
      requestTimeout: server.requestTimeout,
      headersTimeout: server.headersTimeout,
      keepAliveTimeout: server.keepAliveTimeout,
      keepAliveTimeoutBuffer: server.keepAliveTimeoutBuffer,
      maxHeadersCount: server.maxHeadersCount,
      maxRequestsPerSocket: server.maxRequestsPerSocket,
      maxConnections: server.maxConnections,
    },
  }
}

function eventRecorder(server, events, observations) {
  server.on('listening', () => events.push('listening'))
  server.on('connection', socket => {
    events.push('connection')
    observations.connectionSocket = {
      isNetSocket: socket instanceof net.Socket,
      constructor: socket.constructor.name,
    }
  })
  server.on('request', (request, response) => {
    events.push('request')
    observations.requests.push({
      method: request.method,
      url: request.url,
      socketIsNetSocket: request.socket instanceof net.Socket,
      responseIsServerResponse: response instanceof http.ServerResponse,
      responseSocketIsRequestSocket: response.socket === request.socket,
    })
    response.once('finish', () => events.push('response-finish'))
    response.once('close', () => events.push('response-close'))
  })
  server.on('checkContinue', (request, response) => {
    events.push('checkContinue')
    observations.checkContinue = {
      method: request.method,
      url: request.url,
      httpVersion: request.httpVersion,
      socketIsNetSocket: request.socket instanceof net.Socket,
      responseIsServerResponse: response instanceof http.ServerResponse,
      responseSocketIsRequestSocket: response.socket === request.socket,
    }
    response.writeContinue()
    response.end('continue')
  })
  server.on('checkExpectation', (request, response) => {
    events.push('checkExpectation')
    observations.checkExpectation = {
      method: request.method,
      url: request.url,
      expect: request.headers.expect,
      socketIsNetSocket: request.socket instanceof net.Socket,
      responseIsServerResponse: response instanceof http.ServerResponse,
      responseSocketIsRequestSocket: response.socket === request.socket,
    }
    response.writeHead(417, { 'content-type': 'text/plain' })
    response.end('expectation')
  })
  server.on('connect', (request, socket, head) => {
    events.push('connect')
    observations.connect = {
      method: request.method,
      url: request.url,
      socketIsRequestSocket: socket === request.socket,
      socketIsNetSocket: socket instanceof net.Socket,
      headHex: head.toString('hex'),
    }
    socket.end('HTTP/1.1 200 Connection Established\r\n\r\nconnect')
  })
  server.on('upgrade', (request, socket, head) => {
    events.push('upgrade')
    observations.upgrade = {
      method: request.method,
      url: request.url,
      upgrade: request.headers.upgrade,
      socketIsRequestSocket: socket === request.socket,
      socketIsNetSocket: socket instanceof net.Socket,
      headHex: head.toString('hex'),
    }
    socket.end('HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\nUpgrade: websocket\r\n\r\nupgraded')
  })
  server.on('clientError', (error, socket) => {
    events.push('clientError')
    observations.clientError = {
      name: error.name,
      code: error.code,
      message: error.message,
      rawPacketHex: Buffer.isBuffer(error.rawPacket) ? error.rawPacket.toString('hex') : null,
      socketIsNetSocket: socket instanceof net.Socket,
    }
    socket.end('HTTP/1.1 400 Bad Request\r\nConnection: close\r\nContent-Length: 0\r\n\r\n')
  })
  server.on('dropRequest', (request, socket) => {
    events.push('dropRequest')
    observations.dropRequest = {
      method: request.method,
      url: request.url,
      socketIsRequestSocket: socket === request.socket,
      socketIsNetSocket: socket instanceof net.Socket,
    }
  })
  server.on('drop', data => {
    events.push('drop')
    observations.drop = data === undefined ? null : {
      prototypeIsNull: Object.getPrototypeOf(data) === null,
      keys: Object.keys(data).sort(),
      localAddress: data.localAddress,
      localPortIsValid: Number.isInteger(data.localPort) && data.localPort > 0,
      localFamily: data.localFamily,
      remoteAddress: data.remoteAddress,
      remotePortIsValid: Number.isInteger(data.remotePort) && data.remotePort > 0,
      remoteFamily: data.remoteFamily,
    }
  })
  server.on('close', () => events.push('close'))
}

function listen(app) {
  const server = app.listen(0, '127.0.0.1')
  activeServers.add(server)
  const ready = withTimeout(new Promise((resolve, reject) => {
    server.once('listening', resolve)
    server.once('error', reject)
  }), 'server listening')
  return { server, ready }
}

async function exchange(port, request, description, scenario) {
  return withTimeout(new Promise((resolve, reject) => {
    const chunks = []
    const socket = net.createConnection({ host: '127.0.0.1', port })
    socket.setTimeout(4000, () => {
      const timeout = new Error(`${description}: raw TCP client timed out`)
      timeout.receivedHex = Buffer.concat(chunks).toString('hex')
      socket.destroy(timeout)
    })
    socket.once('connect', () => socket.write(request))
    socket.on('data', chunk => {
      chunks.push(chunk)
      if (!scenario.waitForEof && hasCompleteHttpResponses(Buffer.concat(chunks), scenario.expectedFinalResponses)) {
        const completeWire = Buffer.concat(chunks)
        socket.end()
        resolve(completeWire)
      }
    })
    socket.once('end', () => resolve(Buffer.concat(chunks)))
    socket.once('error', reject)
  }), 'raw TCP exchange')
}

async function closeServer(server, events) {
  if (!server.listening) {
    activeServers.delete(server)
    return
  }
  await withTimeout(new Promise((resolve, reject) => {
    server.close(error => {
      events.push('close-callback')
      if (error) reject(error)
      else resolve()
    })
  }), 'server close')
  activeServers.delete(server)
}

const activeClients = new Set()

function connectClient(port) {
  const socket = net.createConnection({ host: '127.0.0.1', port })
  activeClients.add(socket)
  socket.once('close', () => activeClients.delete(socket))
  const connected = withTimeout(new Promise((resolve, reject) => {
    socket.once('connect', resolve)
    socket.once('error', reject)
  }), 'raw TCP connect')
  return { socket, connected }
}

async function runNetDropSide(appFactory, side) {
  trace(`${side}: create app`)
  const { server, ready } = listen(await appFactory())
  trace(`${side}: listening requested`)
  const events = []
  const observations = { requests: [] }
  eventRecorder(server, events, observations)
  let firstClient
  let secondClient
  try {
    server.maxConnections = 1
    const accepted = deferred()
    const dropped = deferred()
    server.once('connection', accepted.resolve)
    server.once('drop', dropped.resolve)
    await ready
    trace(`${side}: listening ready`)
    const listenerAddress = server.address()
    assert.ok(listenerAddress && typeof listenerAddress === 'object', `${side}: listener has TCP address`)
    const surface = serverSurface(server)
    assert.equal(surface.fields.maxConnections, 1, `${side}: maxConnections is configurable`)
    firstClient = connectClient(server.address().port)
    trace(`${side}: first client connecting`)
    await firstClient.connected
    trace(`${side}: first client connected`)
    const acceptedSocket = await withTimeout(accepted.promise, `${side}: first net.Server connection`)
    trace(`${side}: first connection accepted`)
    observations.acceptedSocketIsNetSocket = acceptedSocket instanceof net.Socket
    const acceptedSocketClosed = new Promise(resolve => acceptedSocket.once('close', resolve))
    acceptedSocket.once('close', () => events.push('accepted-socket-close'))
    secondClient = connectClient(server.address().port)
    trace(`${side}: second client connecting`)
    const droppedClientClosed = new Promise(resolve => secondClient.socket.once('close', resolve))
    await secondClient.connected
    trace(`${side}: second client connected`)
    const dropData = await withTimeout(dropped.promise, `${side}: net.Server drop event`)
    trace(`${side}: drop event received`)
    assert.ok(dropData && typeof dropData === 'object', `${side}: drop event supplies address data`)
    observations.dropEndpointMatches = {
      localAddress: dropData.localAddress === listenerAddress.address,
      localPort: dropData.localPort === listenerAddress.port,
      localFamily: dropData.localFamily === (net.isIP(listenerAddress.address) === 4 ? 'IPv4' : 'IPv6'),
      remoteAddress: dropData.remoteAddress === secondClient.socket.localAddress,
      remotePort: dropData.remotePort === secondClient.socket.localPort,
      remoteFamily: dropData.remoteFamily === (net.isIP(secondClient.socket.localAddress) === 4 ? 'IPv4' : 'IPv6'),
    }
    assert.deepEqual(observations.drop?.keys, [
      'localAddress', 'localFamily', 'localPort', 'remoteAddress', 'remoteFamily', 'remotePort',
    ], `${side}: drop payload exposes the six documented endpoint fields`)
    assert.deepEqual(observations.dropEndpointMatches, {
      localAddress: true,
      localPort: true,
      localFamily: true,
      remoteAddress: true,
      remotePort: true,
      remoteFamily: true,
    }, `${side}: drop payload identifies listener and rejected client endpoints`)
    await withTimeout(droppedClientClosed, `${side}: rejected socket close`)
    trace(`${side}: rejected client closed`)
    events.push('rejected-client-close')
    firstClient.socket.destroy()
    await withTimeout(acceptedSocketClosed, `${side}: accepted socket close`)
    trace(`${side}: accepted socket closed`)
    await closeServer(server, events)
    trace(`${side}: server closed`)
    return { surface, events, observations }
  } finally {
    trace(`${side}: cleanup entered`)
    if (firstClient && !firstClient.socket.destroyed) firstClient.socket.destroy()
    if (secondClient && !secondClient.socket.destroyed) secondClient.socket.destroy()
    if (server.listening) await closeServer(server, events)
  }
}

async function runSide(appFactory, scenario, side) {
  const { server, ready } = listen(await appFactory())
  const events = []
  const observations = { requests: [] }
  eventRecorder(server, events, observations)
  try {
    await ready
    if (scenario.name === 'dropRequest') server.maxRequestsPerSocket = 1
    const surface = serverSurface(server)
    assert.equal(surface.constructorIsHttpServer, true, 'app.listen returns an http.Server')
    assert.equal(surface.isHttpServer, true, 'app.listen result inherits http.Server')
    assert.equal(surface.isNetServer, true, 'app.listen result inherits net.Server')
    assert.equal(surface.httpPrototypeIsNative, true, 'app.listen uses native http.Server.prototype')
    assert.equal(surface.netPrototypeIsNative, true, 'app.listen uses native net.Server.prototype')
    let wire
    try {
      wire = await exchange(server.address().port, scenario.request, `${side}/${scenario.name}`, scenario)
    } catch (error) {
      error.message += `; events=${JSON.stringify(events)}; observations=${JSON.stringify(observations)}`
      error.serverTrace = { events, observations }
      throw error
    }
    await closeServer(server, events)
    return { surface, events, observations, wire: responseBytes(wire) }
  } finally {
    if (server.listening) await closeServer(server, events)
  }
}

const scenarios = [
  {
    name: 'checkContinue',
    request: 'POST /continue HTTP/1.1\r\nHost: localhost\r\nExpect: 100-continue\r\nContent-Length: 0\r\nConnection: close\r\n\r\n',
  },
  {
    name: 'checkExpectation',
    request: 'GET /expect HTTP/1.1\r\nHost: localhost\r\nExpect: example\r\nConnection: close\r\n\r\n',
  },
  {
    name: 'connect',
    request: 'CONNECT example.test:443 HTTP/1.1\r\nHost: example.test:443\r\n\r\nconnect-head',
  },
  {
    name: 'upgrade',
    request: 'GET /upgrade HTTP/1.1\r\nHost: localhost\r\nConnection: Upgrade\r\nUpgrade: websocket\r\n\r\nupgrade-head',
  },
  {
    name: 'clientError',
    request: 'GET / HTTP/1.1\r\nBad Header: invalid\r\n\r\n',
  },
  {
    name: 'dropRequest',
    expectedFinalResponses: 2,
    waitForEof: false,
    request: 'GET /health HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\nGET /health HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n',
  },
  { name: 'netDrop' },
]

const selectedCases = process.env.VJ_HTTP_SERVER_EVENT_CASE
  ? new Set(process.env.VJ_HTTP_SERVER_EVENT_CASE.split(','))
  : null
const selectedScenarios = selectedCases ? scenarios.filter(scenario => selectedCases.has(scenario.name)) : scenarios
assert.ok(selectedScenarios.length > 0, `unknown or empty Node server event case: ${process.env.VJ_HTTP_SERVER_EVENT_CASE}`)

async function expressApp() {
  return express().get('/health', (_request, response) => {
    response.setHeader('content-type', 'text/plain')
    response.end('node-app-root-ok')
  })
}

async function main() {
  const cases = []
  for (const scenario of selectedScenarios) {
    const makeVjApp = mode === 'source' || mode === 'vjp' ? nodeApp : null
    if (scenario.name === 'netDrop') {
      const [actual, expected] = await Promise.all([
        runNetDropSide(makeVjApp, `VJ/${mode}`),
        runNetDropSide(expressApp, 'Express'),
      ])
      assert.equal(actual.surface.constructorIsHttpServer, true, 'VJ net drop server is an http.Server')
      assert.deepEqual(actual.surface, expected.surface, 'net drop: native http.Server surface')
      assert.deepEqual(actual.events, expected.events, 'net drop: event order')
      assert.deepEqual(actual.observations, expected.observations, 'net drop: event payload and socket behavior')
      assert.equal(actual.observations.drop?.prototypeIsNull, true, 'VJ drop payload has null prototype')
      assert.equal(expected.observations.drop?.prototypeIsNull, true, 'Express drop payload has null prototype')
      assert.deepEqual(actual.observations.dropEndpointMatches, {
        localAddress: true,
        localPort: true,
        localFamily: true,
        remoteAddress: true,
        remotePort: true,
        remoteFamily: true,
      }, 'VJ drop payload points to the listener and dropped client endpoints')
      cases.push({ name: scenario.name, equal: true, actual, express: expected })
      process.stdout.write(`${JSON.stringify({ mode, node: process.version, case: cases[cases.length - 1] })}\n`)
      continue
    }
    const [actual, expected] = await Promise.all([
      runSide(makeVjApp, scenario, `VJ/${mode}`),
      runSide(expressApp, scenario, 'Express'),
    ])
    assert.deepEqual(actual.surface, expected.surface, `${scenario.name}: native http.Server surface`)
    assert.deepEqual(actual.events, expected.events, `${scenario.name}: event order`)
    assert.deepEqual(actual.observations, expected.observations, `${scenario.name}: event arguments and identity`)
    assert.equal(actual.wire, expected.wire, `${scenario.name}: TCP response bytes (Date normalized only)`)
    if (scenario.name === 'connect' || scenario.name === 'upgrade') {
      const expectedHead = Buffer.from(scenario.name === 'connect' ? 'connect-head' : 'upgrade-head').toString('hex')
      assert.equal(actual.observations[scenario.name]?.headHex, expectedHead, `VJ ${scenario.name} receives buffered bytes after headers`)
      assert.equal(expected.observations[scenario.name]?.headHex, expectedHead, `Express ${scenario.name} receives buffered bytes after headers`)
    }
    if (scenario.name === 'dropRequest') {
      assert.equal(actual.surface.fields.maxRequestsPerSocket, 1, 'VJ server applies maxRequestsPerSocket')
      assert.equal(expected.surface.fields.maxRequestsPerSocket, 1, 'Express server applies maxRequestsPerSocket')
      assert.equal(actual.observations.dropRequest?.url, '/health', 'VJ emits dropRequest for the pipelined request')
      assert.equal(expected.observations.dropRequest?.url, '/health', 'Express emits dropRequest for the pipelined request')
      assert.equal(actual.observations.requests.length, 1, 'VJ dispatches only the accepted request')
      assert.equal(expected.observations.requests.length, 1, 'Express dispatches only the accepted request')
    }
    cases.push({ name: scenario.name, equal: true, actual, express: expected })
    process.stdout.write(`${JSON.stringify({ mode, node: process.version, case: cases[cases.length - 1] })}\n`)
  }
  process.stdout.write(`${JSON.stringify({ mode, node: process.version, platform: process.platform,
    architecture: process.arch, express: expressVersion, router: routerVersion,
    cases, mismatches: 0 })}\n`)
}

main().catch(error => {
  process.stderr.write(`${JSON.stringify({ name: error.name, message: error.message,
    receivedHex: error.receivedHex || null, serverTrace: error.serverTrace || null }, null, 2)}\n`)
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
}).finally(async () => {
  for (const socket of activeClients) socket.destroy()
  const results = await Promise.allSettled([...activeServers].map(server => closeServer(server, [])))
  const errors = results.filter(result => result.status === 'rejected')
  if (errors.length > 0) {
    process.stderr.write(`${new AggregateError(errors.map(result => result.reason), 'server cleanup failed').stack}\n`)
    process.exitCode = 1
  }
  host.close()
})
