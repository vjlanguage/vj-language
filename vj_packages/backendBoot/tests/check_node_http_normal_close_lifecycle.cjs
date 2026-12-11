'use strict'

const assert = require('node:assert/strict')
const fs = require('node:fs')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, sourcePath, vjpPath, executablePath, referenceRoot] = process.argv.slice(2)
assert.ok(mode && addonPath && sourcePath && vjpPath && executablePath && referenceRoot,
  'expected source|vjp, Node addon, VJ source, VJP, runtime, and pinned reference root')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)

const body = Buffer.from('node-contract-close')
const rounds = 3

function observe(app) {
  const state = { connections: [], requests: [] }
  const originalHandle = app.handle
  app.handle = function observeRequest(request, response, next) {
    const connection = state.connections.find(candidate => candidate.socket === request.socket)
    assert.ok(connection, 'IncomingMessage.socket must be the accepted server connection')
    const observed = {
      requestEvents: [],
      responseEvents: [],
      crossObjectEvents: [],
      dataBytes: 0,
      sawData: false,
      connection,
    }
    const record = event => observed.crossObjectEvents.push(event)
    observed.requestClosed = new Promise(resolve => {
      request.once('close', () => {
        const event = `request:close:${request.complete}`
        observed.requestEvents.push(event)
        record(event)
        observed.requestClosedState = { complete: request.complete, aborted: request.aborted }
        resolve()
      })
    })
    observed.responseClosed = new Promise(resolve => {
      response.once('close', () => {
        const event = `response:close:${response.writableFinished}`
        observed.responseEvents.push(event)
        record(event)
        observed.responseClosedState = {
          writableEnded: response.writableEnded,
          writableFinished: response.writableFinished,
        }
        resolve()
      })
    })
    request.on('data', chunk => {
      observed.dataBytes += chunk.length
      if (!observed.sawData) {
        observed.requestEvents.push('request:data')
        record('request:data')
        observed.sawData = true
      }
    })
    request.once('end', () => {
      const event = `request:end:${request.complete}:${request.readableEnded}`
      observed.requestEvents.push(event)
      record(event)
      observed.requestEndState = { complete: request.complete, readableEnded: request.readableEnded }
    })
    response.once('finish', () => {
      const event = `response:finish:${response.writableFinished}`
      observed.responseEvents.push(event)
      record(event)
      observed.responseFinishState = {
        writableEnded: response.writableEnded,
        writableFinished: response.writableFinished,
      }
    })
    connection.request = request
    connection.response = response
    connection.observation = observed
    observed.request = request
    state.requests.push(observed)
    return originalHandle.call(this, request, response, next)
  }
  return state
}

async function listen(app, state) {
  const server = app.listen(0, '127.0.0.1')
  server.on('connection', socket => {
    const connection = { socket, events: [] }
    connection.closed = new Promise(resolve => {
      socket.once('close', hadError => {
        const event = `socket:close:${hadError}`
        connection.events.push(event)
        connection.observation?.crossObjectEvents.push(event)
        connection.closeState = {
          hadError,
          requestComplete: connection.request?.complete ?? null,
          responseWritableFinished: connection.response?.writableFinished ?? null,
        }
        resolve()
      })
    })
    state.connections.push(connection)
  })
  if (!server.listening) await once(server, 'listening')
  return server
}

function collect(port) {
  return new Promise((resolve, reject) => {
    const request = http.request({
      host: '127.0.0.1',
      port,
      path: '/body',
      method: 'POST',
      agent: false,
      headers: {
        connection: 'close',
        'content-length': String(body.length),
      },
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
    request.setTimeout(5000, () => request.destroy(new Error('normal-close lifecycle request timed out')))
    request.once('error', reject)
    request.end(body)
  })
}

function normalizedHeaders(rawHeaders) {
  const normalized = [...rawHeaders]
  for (let index = 0; index < normalized.length; index += 2) {
    if (normalized[index].toLowerCase() === 'date') normalized[index + 1] = '<date>'
  }
  return normalized
}

function observationEvidence(observed, response) {
  return {
    response: {
      status: response.status,
      rawHeaders: [...response.rawHeaders],
      comparisonHeaders: normalizedHeaders(response.rawHeaders),
      bodyBytes: [...response.body],
      bodyHex: response.body.toString('hex'),
    },
    request: {
      bodyBytes: observed.dataBytes,
      events: observed.requestEvents,
      endState: observed.requestEndState,
      closeState: observed.requestClosedState,
      socketIsAcceptedConnection: observed.connection.socket === observed.request.socket,
    },
    responseStream: {
      events: observed.responseEvents,
      finishState: observed.responseFinishState,
      closeState: observed.responseClosedState,
    },
    acceptedSocket: {
      events: observed.connection.events,
      closeState: observed.connection.closeState,
    },
    crossObjectEventInterleaving: observed.crossObjectEvents,
  }
}

async function close(server) {
  if (!server?.listening) return
  server.closeAllConnections()
  await new Promise(resolve => server.close(resolve))
}

async function awaitClosure(observed, lane, round) {
  let timer
  try {
    await Promise.race([
      Promise.all([
        observed.requestClosed,
        observed.responseClosed,
        observed.connection.closed,
      ]),
      new Promise((_, reject) => {
        timer = setTimeout(() => reject(new Error(JSON.stringify({
          message: 'normal request/response/socket close timed out',
          lane,
          round,
          requestEvents: observed.requestEvents,
          responseEvents: observed.responseEvents,
          socketEvents: observed.connection.events,
        }))), 5000)
      }),
    ])
  } finally {
    clearTimeout(timer)
  }
}

function validateLifecycle(observed, lane, round) {
  assert.equal(observed.sawData, true, `${lane} round ${round}: expected request data`)
  assert.equal(observed.dataBytes, body.length, `${lane} round ${round}: request body byte count differs`)
  assert.deepEqual(observed.requestEvents, [
    'request:data',
    'request:end:true:true',
    'request:close:true',
  ])
  assert.deepEqual(observed.responseEvents, [
    'response:finish:true',
    'response:close:true',
  ])
  assert.deepEqual(observed.connection.events, ['socket:close:false'])
  assert.deepEqual(observed.requestEndState, { complete: true, readableEnded: true })
  assert.deepEqual(observed.requestClosedState, { complete: true, aborted: false })
  assert.deepEqual(observed.responseFinishState, { writableEnded: true, writableFinished: true })
  assert.deepEqual(observed.responseClosedState, { writableEnded: true, writableFinished: true })
  assert.deepEqual(observed.connection.closeState, {
    hadError: false,
    requestComplete: true,
    responseWritableFinished: true,
  })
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
    const reference = path.resolve(referenceRoot)
    host = mode === 'source'
      ? loadSource(addon, source, executable)
      : load(addon, vjp, executable)

    const expressPath = path.join(reference, 'node_modules', 'express')
    const expressVersion = JSON.parse(fs.readFileSync(path.join(expressPath, 'package.json'), 'utf8')).version
    const routerVersion = JSON.parse(fs.readFileSync(path.join(reference, 'node_modules/router/package.json'), 'utf8')).version
    assert.equal(expressVersion, '5.3.0')
    assert.equal(routerVersion, '2.3.0')
    const express = rootRequire(expressPath)

    const actual = host.createApplication('callableAppNodeFactoryProbe')
    const expected = express()
    expected.post('/body', (request, response) => {
      const chunks = []
      request.on('data', chunk => chunks.push(chunk))
      request.once('end', () => {
        const received = Buffer.concat(chunks)
        response.setHeader('content-type', 'application/octet-stream')
        response.setHeader('x-request-trailers', '')
        response.setHeader('x-request-body-bytes', String(received.length))
        response.end(received)
      })
    })

    const actualState = observe(actual)
    const expectedState = observe(expected)
    actualServer = await listen(actual, actualState)
    expectedServer = await listen(expected, expectedState)
    const comparisons = []
    for (let round = 1; round <= rounds; round += 1) {
      const [actualResponse, expectedResponse] = await Promise.all([
        collect(actualServer.address().port),
        collect(expectedServer.address().port),
      ])
      const actualObservation = actualState.requests[round - 1]
      const expectedObservation = expectedState.requests[round - 1]
      assert.ok(actualObservation && expectedObservation, `round ${round}: missing request observation`)
      await Promise.all([
        awaitClosure(actualObservation, 'vj', round),
        awaitClosure(expectedObservation, 'express', round),
      ])
      validateLifecycle(actualObservation, 'vj', round)
      validateLifecycle(expectedObservation, 'express', round)
      assert.equal(actualResponse.status, expectedResponse.status, `round ${round}: status differs`)
      assert.deepEqual(normalizedHeaders(actualResponse.rawHeaders), normalizedHeaders(expectedResponse.rawHeaders),
        `round ${round}: ordered raw response headers differ`)
      assert.deepEqual(actualResponse.body, expectedResponse.body, `round ${round}: response body differs`)
      assert.deepEqual(actualObservation.requestEvents, expectedObservation.requestEvents,
        `round ${round}: IncomingMessage lifecycle differs`)
      assert.deepEqual(actualObservation.responseEvents, expectedObservation.responseEvents,
        `round ${round}: ServerResponse lifecycle differs`)
      assert.deepEqual(actualObservation.connection.events, expectedObservation.connection.events,
        `round ${round}: accepted socket lifecycle differs`)
      comparisons.push({
        round,
        express: observationEvidence(expectedObservation, expectedResponse),
        vj: observationEvidence(actualObservation, actualResponse),
        responseMatchesExpress: true,
        perObjectLifecycleMatches: true,
      })
    }

    process.stdout.write(`${JSON.stringify({
      mode,
      status: 'passed',
      reference: { node: process.versions.node, express: expressVersion, router: routerVersion },
      bodyBytes: body.length,
      rounds: comparisons,
      crossObjectEventInterleavingCompared: false,
    })}\n`)
  } finally {
    await Promise.all([close(actualServer), close(expectedServer)])
    host?.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
