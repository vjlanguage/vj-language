'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')
const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')

const [mode, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && inputPath && executablePath,
  'expected source|vjp, Node addon, VJ input, and compiler')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)

function deferred() {
  let resolve
  let reject
  const promise = new Promise((accept, fail) => { resolve = accept; reject = fail })
  return { promise, resolve, reject }
}

function withTimeout(promise, description, timeoutMs = 5000) {
  let timer
  return Promise.race([
    promise,
    new Promise((_, reject) => {
      timer = setTimeout(() => reject(new Error(`${description} timed out`)), timeoutMs)
    }),
  ]).finally(() => clearTimeout(timer))
}

function collectResponse(response) {
  return new Promise((resolve, reject) => {
    const chunks = []
    response.on('data', chunk => chunks.push(chunk))
    response.once('error', reject)
    response.once('end', () => resolve({
      status: response.statusCode,
      rawHeaders: response.rawHeaders.slice(),
      body: Buffer.concat(chunks),
    }))
  })
}

function collectGet(port, requestPath) {
  return new Promise((resolve, reject) => {
    const request = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      collectResponse(response).then(resolve, reject)
    })
    request.once('error', reject)
    request.setTimeout(3000, () => request.destroy(new Error('request context GET timed out')))
  })
}

function beginPost(port, requestPath, firstChunk, totalBytes) {
  let resolveResponse
  let rejectResponse
  const response = new Promise((resolve, reject) => {
    resolveResponse = resolve
    rejectResponse = reject
  })
  response.catch(() => {})
  const request = http.request({
    host: '127.0.0.1',
    port,
    path: requestPath,
    method: 'POST',
    agent: false,
    headers: { 'content-length': String(totalBytes) },
  }, value => collectResponse(value).then(resolveResponse, rejectResponse))
  request.on('error', rejectResponse)
  request.write(firstChunk)
  return { request, response }
}

function createLane(label) {
  const entries = new Map([
    ['/mounted/context', deferred()],
    ['/mounted/stream', deferred()],
    ['/mounted/aborted', deferred()],
  ])
  const timeoutEvent = deferred()
  function onTimeout() {
    timeoutEvent.resolve({ request: this, complete: this.complete, aborted: this.aborted })
    this.setTimeout(0)
  }
  const abortedEvent = deferred()
  const afterAborted = deferred()
  const requests = new WeakMap()
  const observation = request => {
    let value = requests.get(request)
    if (!value) {
      value = { label, dataBytes: 0, dataCallbacks: 0, endCount: 0, completeAtEnd: null, events: [] }
      requests.set(request, value)
    }
    return value
  }
  const routeEntered = request => {
    observation(request)
    const originalUrl = request.originalUrl || request.url
    entries.get(originalUrl)?.resolve(request)
  }
  const onData = function onData(chunk) {
    const value = observation(this)
    value.events.push('data')
    value.dataBytes += chunk.length
    value.dataCallbacks++
  }
  const onEnd = function onEnd() {
    const value = observation(this)
    value.events.push('end')
    value.endCount++
    value.completeAtEnd = this.complete
  }
  const onAborted = function onAborted() {
    const value = observation(this)
    value.events.push('aborted')
    abortedEvent.resolve({ request: this, complete: this.complete, aborted: this.aborted, value })
  }
  const waitForEnd = request => {
    if (request.readableEnded) return Promise.resolve()
    return new Promise((resolve, reject) => {
      request.once('end', resolve)
      request.once('aborted', () => reject(new Error(`${label} request aborted before end`)))
    })
  }
  const waitForAborted = request => {
    if (request.aborted) {
      return Promise.resolve()
    }
    return new Promise(resolve => request.once('aborted', () => {
      resolve()
    }))
  }
  const afterAbort = request => {
    const value = observation(request)
    value.events.push('route-after-aborted')
    afterAborted.resolve({ request, complete: request.complete, aborted: request.aborted, value })
  }
  return {
    entries,
    abortedEvent, timeoutEvent, onTimeout,
    afterAborted,
    observation,
    routeEntered,
    onData,
    onEnd,
    onAborted,
    waitForEnd,
    waitForAborted,
    afterAbort,
    enteredArguments: [null],
    waitForEndArguments: [null],
    waitForAbortedArguments: [null],
    afterAbortedArguments: [null],
  }
}

function responseFor(response, body) {
  response.statusCode = 200
  response.setHeader('content-type', 'text/plain; charset=utf-8')
  response.setHeader('x-node-request-contract', 'incoming-message')
  response.setHeader('content-length', String(Buffer.byteLength(body)))
  response.end(body)
}

function expressHandler(lane, mode) {
  return async (request, response) => {
    if (mode === 'stream' || mode === 'aborted') request.setTimeout(3456, lane.onTimeout)
    else request.setTimeout(3456)
    const completeBefore = request.complete
    const abortedBefore = request.aborted
    request.once('aborted', lane.onAborted)
    if (mode === 'stream') {
      request.on('data', lane.onData)
      request.once('end', lane.onEnd)
      request.resume()
    }
    lane.routeEntered(request)
    if (mode === 'stream') await lane.waitForEnd(request)
    if (mode === 'aborted') {
      await lane.waitForAborted(request)
      lane.afterAbort(request)
    }
    const body = `${completeBefore}|${request.complete}|${abortedBefore}|${request.aborted}|${request.socket.timeout}`
    responseFor(response, body)
  }
}

function makeExpressApp(express, lane) {
  const app = express()
  app.disable('x-powered-by')
  const child = express.Router()
  child.get('/context', expressHandler(lane, 'context'))
  child.post('/stream', expressHandler(lane, 'stream'))
  child.post('/aborted', expressHandler(lane, 'aborted'))
  app.use('/mounted', child)
  return app
}

async function listen(app) {
  const server = app.listen(0, '127.0.0.1')
  if (!server.listening) await once(server, 'listening')
  return server
}

async function closeServer(server) {
  if (!server?.listening) return
  server.closeAllConnections()
  await new Promise(resolve => server.close(resolve))
}

function normalizedRawHeaders(rawHeaders) {
  return rawHeaders.map((value, index) => index % 2 === 1 &&
    String(rawHeaders[index - 1]).toLowerCase() === 'date' ? '<date>' : value)
}

function responseFacts(result) {
  return {
    status: result.status,
    rawHeaders: normalizedRawHeaders(result.rawHeaders),
    bodyHex: result.body.toString('hex'),
  }
}

function responseLog(result) {
  return {
    ...responseFacts(result),
    rawHeadersOriginal: result.rawHeaders,
    bodyUtf8: result.body.toString('utf8'),
  }
}

function streamEventOrder(facts) {
  return facts.events.filter((event, index) => event !== 'data' || index === facts.events.indexOf('data'))
}

function compareNodeValues(host, request) {
  const sentinelRequest = {}
  const sentinelSocket = {}
  const sentinelTimeoutRequest = {}
  const sentinelTimeout = -1
  return Promise.all([
    host.invoke('capturedNodeRequest', sentinelRequest),
    host.invoke('capturedNodeSocket', sentinelSocket),
    host.invoke('capturedSetTimeoutRequest', sentinelTimeoutRequest),
    host.invoke('capturedSocketTimeoutValue', sentinelTimeout),
  ]).then(([capturedRequest, capturedSocket, timeoutResult, timeout]) => {
    assert.strictEqual(capturedRequest, request,
      'Request.nodeRequest must retain the original IncomingMessage through child routePath rewriting')
    assert.strictEqual(capturedSocket, request.socket,
      'request.socket must be the same socket object exposed by the original IncomingMessage')
    assert.strictEqual(timeoutResult, request,
      'IncomingMessage.setTimeout must preserve its Node return identity')
    assert.equal(timeout, 3456, 'IncomingMessage.setTimeout must update the original socket timeout')
  })
}

async function main() {
  assert.equal(process.versions.node, '26.13.0')
  const addon = path.resolve(addonPath)
  const input = path.resolve(inputPath)
  const executable = path.resolve(executablePath)
  const expressPath = path.resolve('zig-out/backendBootExpressReference/node_modules/express')
  const express = rootRequire(expressPath)
  const expressVersion = rootRequire(path.resolve(expressPath, 'package.json')).version
  const routerVersion = rootRequire(path.resolve(expressPath, '../router/package.json')).version
  assert.equal(expressVersion, '5.3.0')
  assert.equal(routerVersion, '2.3.0')

  const host = mode === 'source'
    ? loadSource(addon, input, executable)
    : load(addon, input, executable)
  const vjLane = createLane('VJ')
  const expressLane = createLane('Express')
  let vjServer
  let expressServer

  try {
    await host.invoke('configureNodeRequestProbe',
      'socket', 'timeout', 'once', 'on', 'resume',
      vjLane.onTimeout, [], ['data', vjLane.onData], ['end', vjLane.onEnd],
      ['aborted', vjLane.onAborted], vjLane.routeEntered, vjLane.enteredArguments,
      vjLane.waitForEnd, vjLane.waitForEndArguments,
      vjLane.waitForAborted, vjLane.waitForAbortedArguments,
      vjLane.afterAbort, vjLane.afterAbortedArguments)
    const app = host.createApplication('nodeRequestContextFactory')
    const originalHandle = app.handle
    app.handle = function rememberIncomingMessage(request, response, next) {
      vjLane.observation(request)
      vjLane.enteredArguments[0] = request
      vjLane.waitForEndArguments[0] = request
      vjLane.waitForAbortedArguments[0] = request
      vjLane.afterAbortedArguments[0] = request
      return originalHandle.call(this, request, response, next)
    }
    vjServer = await listen(app)
    expressServer = await listen(makeExpressApp(express, expressLane))

    const getResponses = await Promise.all([
      collectGet(vjServer.address().port, '/mounted/context'),
      collectGet(expressServer.address().port, '/mounted/context'),
    ])
    const [vjContextRequest, expressContextRequest] = await withTimeout(Promise.all([
      vjLane.entries.get('/mounted/context').promise,
      expressLane.entries.get('/mounted/context').promise,
    ]), 'context route entry')
    assert.deepEqual(responseFacts(getResponses[0]), responseFacts(getResponses[1]),
      'source/VJP request properties and raw response headers/body bytes must match pinned Express')
    assert.equal(getResponses[0].body.toString('utf8'), 'false|false|false|false|3456')
    await compareNodeValues(host, vjContextRequest)

    const firstChunk = Buffer.from('vj-node-context-first-')
    const tail = Buffer.alloc(64 * 1024, 0x61)
    const totalBytes = firstChunk.length + tail.length
    const vjPost = beginPost(vjServer.address().port, '/mounted/stream', firstChunk, totalBytes)
    const expressPost = beginPost(expressServer.address().port, '/mounted/stream', firstChunk, totalBytes)
    const [vjStreamRequest, expressStreamRequest] = await withTimeout(Promise.all([
      vjLane.entries.get('/mounted/stream').promise,
      expressLane.entries.get('/mounted/stream').promise,
    ]), 'stream route entry')
    assert.equal(vjStreamRequest.complete, false)
    assert.equal(expressStreamRequest.complete, false)
    assert.equal(vjStreamRequest.aborted, false)
    assert.equal(expressStreamRequest.aborted, false)
    vjPost.request.end(tail)
    expressPost.request.end(tail)
    const streamResponses = await withTimeout(Promise.all([vjPost.response, expressPost.response]),
      'stream response')
    assert.deepEqual(responseFacts(streamResponses[0]), responseFacts(streamResponses[1]),
      'stream completion and timeout response raw headers/body bytes must match pinned Express')
    assert.equal(streamResponses[0].body.toString('utf8'), 'false|true|false|false|3456')
    const vjStreamFacts = vjLane.observation(vjStreamRequest)
    const expressStreamFacts = expressLane.observation(expressStreamRequest)
    for (const facts of [vjStreamFacts, expressStreamFacts]) {
      assert.equal(facts.dataBytes, totalBytes)
      assert.ok(facts.dataCallbacks > 0)
      assert.equal(facts.endCount, 1)
      assert.equal(facts.completeAtEnd, true)
      const endIndex = facts.events.indexOf('end')
      assert.ok(endIndex >= 0)
      assert.ok(facts.events.slice(0, endIndex).every(event => event === 'data'))
      assert.equal(facts.events.slice(endIndex + 1).length, 0)
    }
    assert.deepEqual({ dataBytes: vjStreamFacts.dataBytes, endCount: vjStreamFacts.endCount,
      completeAtEnd: vjStreamFacts.completeAtEnd,
      eventOrder: streamEventOrder(vjStreamFacts) }, {
      dataBytes: expressStreamFacts.dataBytes, endCount: expressStreamFacts.endCount,
      completeAtEnd: expressStreamFacts.completeAtEnd,
      eventOrder: streamEventOrder(expressStreamFacts),
    })
    await compareNodeValues(host, vjStreamRequest)

    const abortedBody = Buffer.from('partial')
    const vjAbort = beginPost(vjServer.address().port, '/mounted/aborted', abortedBody, 64)
    const expressAbort = beginPost(expressServer.address().port, '/mounted/aborted', abortedBody, 64)
    const [vjAbortedRequest, expressAbortedRequest] = await withTimeout(Promise.all([
      vjLane.entries.get('/mounted/aborted').promise,
      expressLane.entries.get('/mounted/aborted').promise,
    ]), 'aborted route entry')
    assert.equal(vjAbortedRequest.complete, false)
    assert.equal(expressAbortedRequest.complete, false)
    const timeouts = await withTimeout(Promise.all([
      vjLane.timeoutEvent.promise, expressLane.timeoutEvent.promise,
    ]), 'idle upload timeout')
    for (const [index, event] of timeouts.entries()) {
      assert.strictEqual(event.request, [vjAbortedRequest, expressAbortedRequest][index])
      assert.equal(event.complete, false)
      assert.equal(event.aborted, false)
      assert.equal(event.request.socket.timeout, 0)
    }
    vjAbort.request.destroy()
    expressAbort.request.destroy()
    const [vjAbortedEvent, expressAbortedEvent] = await withTimeout(Promise.all([
      vjLane.abortedEvent.promise,
      expressLane.abortedEvent.promise,
    ]), 'aborted EventEmitter callback')
    const [vjAfterAbort, expressAfterAbort] = await withTimeout(Promise.all([
      vjLane.afterAborted.promise,
      expressLane.afterAborted.promise,
    ]), 'route continuation after aborted event')
    for (const [event, request, after] of [
      [vjAbortedEvent, vjAbortedRequest, vjAfterAbort],
      [expressAbortedEvent, expressAbortedRequest, expressAfterAbort],
    ]) {
      assert.strictEqual(event.request, request)
      assert.equal(event.complete, false)
      assert.equal(event.aborted, true)
      assert.strictEqual(after.request, request)
      assert.equal(after.complete, false)
      assert.equal(after.aborted, true)
      assert.deepEqual(after.value.events, ['aborted', 'route-after-aborted'])
    }
    assert.deepEqual(vjAfterAbort.value.events, expressAfterAbort.value.events)
    await compareNodeValues(host, vjAbortedRequest)

    process.stdout.write(`${JSON.stringify({
      mode,
      status: 'passed',
      timeouts: timeouts.map(({complete, aborted}) => ({complete, aborted, sameReceiver: true})),
      reference: { express: expressVersion, router: routerVersion, node: process.versions.node },
      context: {
        vj: responseLog(getResponses[0]),
        express: responseLog(getResponses[1]),
      },
      stream: {
        response: { vj: responseLog(streamResponses[0]), express: responseLog(streamResponses[1]) },
        requestBodyBytes: totalBytes,
        dataCallbacks: { vj: vjStreamFacts.dataCallbacks, express: expressStreamFacts.dataCallbacks },
        endCount: { vj: vjStreamFacts.endCount, express: expressStreamFacts.endCount },
        completeAtEnd: { vj: vjStreamFacts.completeAtEnd, express: expressStreamFacts.completeAtEnd },
        eventOrder: { vj: vjStreamFacts.events, express: expressStreamFacts.events },
      },
      aborted: {
        vj: { complete: vjAbortedEvent.complete, aborted: vjAbortedEvent.aborted,
          sameRequestReceiver: vjAbortedEvent.request === vjAbortedRequest,
          eventOrder: vjAfterAbort.value.events },
        express: { complete: expressAbortedEvent.complete, aborted: expressAbortedEvent.aborted,
          sameRequestReceiver: expressAbortedEvent.request === expressAbortedRequest,
          eventOrder: expressAfterAbort.value.events },
      },
    })}\n`)
  } finally {
    await Promise.all([closeServer(vjServer), closeServer(expressServer)])
    host.close()
  }
}

main().catch(error => {
  console.error(error)
  process.exitCode = 1
})
