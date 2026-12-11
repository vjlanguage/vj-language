'use strict'

const assert = require('node:assert/strict')
const fs = require('node:fs')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')
const { load, loadSource } = createRequire(path.join(process.cwd(), 'package.json'))(
  './vj_packages/backendBoot/node/index.cjs')

const [mode, addonPath, sourcePath, vjpPath, executablePath, referencePath] = process.argv.slice(2)
assert.ok(mode && addonPath && sourcePath && vjpPath && executablePath && referencePath,
  'expected source|vjp, Node addon, VJ source, VJP artifact, compiler, and Express package root')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)
assert.equal(process.versions.node, '26.13.0')

const body = Buffer.from('{"a":1}')
const firstChunk = body.subarray(0, 4)
const finalChunk = body.subarray(4)
const rounds = 3
const timeoutMs = 5000
const referenceRequire = createRequire(path.resolve(referencePath, 'package.json'))
const express = referenceRequire('express')
function packageVersion(name) {
  const packageJson = path.resolve(referencePath, 'node_modules', name, 'package.json')
  return JSON.parse(fs.readFileSync(packageJson, 'utf8')).version
}
assert.equal(packageVersion('express'), '5.3.0')
assert.equal(packageVersion('router'), '2.3.0')
assert.equal(packageVersion('path-to-regexp'), '8.4.2')
assert.equal(packageVersion('body-parser'), '2.4.0')

function record(lane, round, event) {
  fs.writeSync(1, `EVENT|${lane}|round=${round}|${event}\n`)
}

function comparableRawHeaders(rawHeaders) {
  const result = []
  for (let index = 0; index < rawHeaders.length; index += 2) {
    const name = rawHeaders[index]
    const value = name.toLowerCase() === 'date' ? '<normalized-date>' : rawHeaders[index + 1]
    result.push([name, value])
  }
  return result
}

function deferred() {
  let resolve
  let reject
  const promise = new Promise((accept, fail) => { resolve = accept; reject = fail })
  return { promise, resolve, reject }
}

function observe(app, lane, states) {
  const originalHandle = app.handle
  app.handle = function observedHandle(request, response, next) {
    const round = new URL(request.url, 'http://localhost').searchParams.get('round')
    const state = states.get(Number(round))
    assert.ok(state, `${lane} received an unregistered round: ${request.url}`)
    request.on('data', chunk => {
      state.receivedBytes += chunk.length
      if (state.receivedBytes === firstChunk.length) {
        record(lane, round, 'request:first-chunk')
        state.firstChunk.resolve()
      }
      if (state.receivedBytes === body.length) record(lane, round, 'request:final-bytes')
      assert.ok(state.receivedBytes <= body.length, `${lane} received excess body bytes`)
    })
    request.once('end', () => {
      state.requestEnded = true
      record(lane, round, 'request:end')
    })
    response.once('finish', () => {
      state.responseFinished = true
      record(lane, round, 'response:finish')
      state.responseFinishedEvent.resolve()
    })
    return Reflect.apply(originalHandle, this, [request, response, next])
  }
}

async function listen(app) {
  const server = http.createServer(app)
  server.listen(0, '127.0.0.1')
  await once(server, 'listening')
  return server
}

function post(port, round, state) {
  let request
  const responseResult = new Promise((resolve, reject) => {
    request = http.request({
      host: '127.0.0.1',
      port,
      path: `/upload?round=${round}`,
      method: 'POST',
      agent: false,
      headers: {
        connection: 'close',
        'content-length': String(body.length),
        'content-type': 'application/json',
      },
    }, incoming => {
      const chunks = []
      incoming.on('data', chunk => chunks.push(chunk))
      incoming.once('error', reject)
      incoming.once('end', () => resolve({
        status: incoming.statusCode,
        rawHeaders: incoming.rawHeaders,
        body: Buffer.concat(chunks),
      }))
    })
    request.setTimeout(timeoutMs, () => request.destroy(new Error(`upload timed out: ${round}`)))
    request.once('error', error => {
      state.firstChunk.reject(error)
      reject(error)
    })
  })
  responseResult.catch(() => {})

  request.write(firstChunk)
  return state.firstChunk.promise.then(async () => {
    await new Promise(resolve => setTimeout(resolve, 100))
    assert.equal(state.receivedBytes, firstChunk.length)
    assert.equal(state.requestEnded, false, 'request ended before the final chunk was sent')
    assert.equal(state.responseFinished, false, 'response finished before the final chunk was sent')
    request.end(finalChunk)
    return responseResult
  })
}

async function close(server) {
  if (!server?.listening) return
  server.closeAllConnections()
  await new Promise(resolve => server.close(resolve))
}

async function main() {
  const states = { express: new Map(), vj: new Map() }
  const expressResponses = new Map()
  const responseComparisons = []
  let expressServer
  let vjServer
  let host
  try {
    const expressApp = express()
    expressApp.use(express.json({
      verify(request) {
        const round = new URL(request.url, 'http://localhost').searchParams.get('round')
        record('express', round, 'parser:verify')
      },
    }))
    expressApp.post('/upload', (request, response) => {
      const round = new URL(request.url, 'http://localhost').searchParams.get('round')
      record('express', round, 'route:handler')
      response.status(200).json(request.body)
    })
    observe(expressApp, 'express', states.express)

    host = mode === 'source'
      ? loadSource(path.resolve(addonPath), path.resolve(sourcePath), path.resolve(executablePath))
      : load(path.resolve(addonPath), path.resolve(vjpPath), path.resolve(executablePath))
    const vjApp = host.createApplication('incomingMessageBodyParserNodeFactory')
    observe(vjApp, 'vj', states.vj)
    expressServer = await listen(expressApp)
    vjServer = await listen(vjApp)

    for (let round = 1; round <= rounds; round += 1) {
      for (const lane of ['express', 'vj']) {
        const state = {
          receivedBytes: 0,
          requestEnded: false,
          responseFinished: false,
          firstChunk: deferred(),
          responseFinishedEvent: deferred(),
        }
        states[lane].set(round, state)
        const server = lane === 'express' ? expressServer : vjServer
        const response = await post(server.address().port, round, state)
        await state.responseFinishedEvent.promise
        assert.equal(response.status, 200, `${lane} status for round ${round}`)
        assert.equal(state.receivedBytes, body.length)
        assert.equal(state.requestEnded, true)
        if (lane === 'express') {
          assert.deepEqual(response.body, body)
          expressResponses.set(round, response)
        } else {
          const referenceResponse = expressResponses.get(round)
          assert.equal(response.status, referenceResponse.status, `VJ status for round ${round}`)
          assert.deepEqual(comparableRawHeaders(response.rawHeaders),
            comparableRawHeaders(referenceResponse.rawHeaders), `VJ raw headers for round ${round}`)
          assert.deepEqual(response.body, referenceResponse.body, `VJ body bytes for round ${round}`)
          responseComparisons.push({
            round,
            status: response.status,
            rawHeaders: comparableRawHeaders(response.rawHeaders),
            bodyHex: response.body.toString('hex'),
          })
        }
      }
    }

    process.stdout.write(`${JSON.stringify({
      mode, status: 'passed', rounds, bodyBytes: body.length, responseComparisons,
    })}\n`)
  } finally {
    await Promise.all([close(expressServer), close(vjServer)])
    host?.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
