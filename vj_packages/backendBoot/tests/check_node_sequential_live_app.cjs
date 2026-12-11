'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, phase, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && phase && addonPath && inputPath && executablePath,
  'expected source|vjp mode, baseline|final phase, addon, VJ input, and compiler')

const addon = path.resolve(addonPath)
const input = path.resolve(inputPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, input, executable)
  : mode === 'vjp'
    ? load(addon, input, executable)
    : null
assert.ok(host, `unsupported mode: ${mode}`)

function listen(app) {
  const server = app.listen(0, '127.0.0.1')
  return once(server, 'listening').then(() => server)
}

function close(server) {
  if (!server || !server.listening) return Promise.resolve()
  return new Promise(resolve => {
    server.close(() => resolve())
    server.closeAllConnections()
  })
}

function normalizedRawHeaders(headers) {
  const result = []
  for (let index = 0; index < headers.length; index += 2) {
    result.push(headers[index], headers[index].toLowerCase() === 'date' ? '<date>' : headers[index + 1])
  }
  return result
}

function collect(port, requestPath) {
  return new Promise((resolve, reject) => {
    const request = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        contentType: response.headers['content-type'],
        rawHeaders: response.rawHeaders,
        body: Buffer.concat(chunks),
      }))
    })
    request.setTimeout(3000, () => request.destroy(new Error('sequential app request timed out')))
    request.once('error', reject)
  })
}

function holdBody(port) {
  let request
  const response = new Promise((resolve, reject) => {
    request = http.request({ host: '127.0.0.1', port, path: '/sequential-hold', method: 'POST', agent: false }, incoming => {
      const chunks = []
      incoming.on('data', chunk => chunks.push(chunk))
      incoming.once('error', reject)
      incoming.once('end', () => resolve({
        status: incoming.statusCode,
        contentType: incoming.headers['content-type'],
        rawHeaders: incoming.rawHeaders,
        body: Buffer.concat(chunks),
      }))
    })
    request.once('error', reject)
  })
  response.catch(() => {})
  request.write(Buffer.from('pending-'))
  return { request, response }
}

function expressReference() {
  const modules = path.resolve('zig-out/backendBootExpressReference/node_modules')
  const express = rootRequire(path.join(modules, 'express'))
  const version = rootRequire(path.join(modules, 'express/package.json')).version
  const routerVersion = rootRequire(path.join(modules, 'router/package.json')).version
  assert.equal(version, '5.3.0')
  assert.equal(routerVersion, '2.3.0')
  const app = express()
  let holdState = 'idle'
  app.post('/sequential-hold', (request, response) => {
    holdState = 'reading'
    const chunks = []
    request.on('data', chunk => chunks.push(chunk))
    request.on('end', () => {
      holdState = 'complete'
      const body = Buffer.concat(chunks)
      response.setHeader('x-request-trailers', '')
      response.setHeader('x-request-body-bytes', `${body.length}`)
      response.setHeader('Content-Type', 'application/octet-stream')
      response.send(body)
    })
  })
  return { app, version, routerVersion, express, holdState: () => holdState }
}

async function waitForState(readState, expected, label) {
  const deadline = Date.now() + 3000
  let current = 'unknown'
  while (Date.now() < deadline) {
    current = await readState()
    if (current === expected) return current
    if (current === 'complete') break
    await new Promise(resolve => setImmediate(resolve))
  }
  throw new Error(`${label} state did not reach ${expected} (last state: ${current})`)
}

async function main() {
  let serverA
  let serverB
  let referenceServerA
  let referenceServerB
  let pendingRequest
  let pendingReferenceRequest
  try {
    assert.equal(process.versions.node, '26.13.0')
    const { app: referenceA, version, routerVersion, express,
      holdState: readReferenceHoldState } = expressReference()
    const referenceB = express()
    referenceB.get('/address', (request, response) => {
      response.setHeader('Content-Type', 'text/plain')
        .send(`${request.socket.remoteAddress}|${request.secure}`)
    })

    const routerA = host.invokeResult('callableAppProbe')
    const handlerA = await host.invokeWithResult('callableAppLiveHandlerFrom', routerA)
    const routerHandlerA = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', routerA)
    const appA = host.liveApp(handlerA, routerHandlerA)
    serverA = await listen(appA)
    referenceServerA = await listen(referenceA)
    const heldA = holdBody(serverA.address().port)
    pendingRequest = heldA.request
    const heldReferenceA = holdBody(referenceServerA.address().port)
    pendingReferenceRequest = heldReferenceA.request
    let firstResponseSettled = false
    let referenceResponseSettled = false
    heldA.response.then(() => { firstResponseSettled = true })
    heldReferenceA.response.then(() => { referenceResponseSettled = true })

    if (phase !== 'baseline') {
      const [vjHoldState, expressHoldState] = await Promise.all([
        waitForState(() => host.invoke('callableAppSequentialHoldState'), 'reading', 'VJ'),
        waitForState(readReferenceHoldState, 'reading', 'Express'),
      ])
      assert.equal(vjHoldState, 'reading')
      assert.equal(expressHoldState, 'reading')
      assert.equal(firstResponseSettled, false, 'VJ app A response must still be pending')
      assert.equal(referenceResponseSettled, false, 'Express app A response must still be pending')
    }

    let routerB
    let handlerB
    let routerHandlerB
    let appB
    let creationError
    try {
      routerB = host.invokeResult('callableAppSequentialListenProbe')
      handlerB = await host.invokeWithResult('callableAppLiveHandlerFrom', routerB)
      routerHandlerB = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', routerB)
      appB = host.liveApp(handlerB, routerHandlerB)
    } catch (error) {
      creationError = { name: error.name, message: error.message }
    }

    if (phase === 'baseline') {
      assert.equal(typeof appA, 'function')
      assert.equal(appB, undefined)
      assert.deepEqual(creationError, {
        name: 'Error',
        message: 'function inspection requires an embedded ready session',
      })
      process.stdout.write(`${JSON.stringify({ mode, node: process.versions.node,
        express: version, router: routerVersion, firstAppCallable: true,
        firstRequestHeldOpen: true, secondAppCreated: false, creationError })}\n`)
      return
    }

    assert.equal(creationError, undefined, 'app B must be created after app A prepared HTTP')
    assert.equal(typeof appB, 'function')
    serverB = await listen(appB)
    referenceServerB = await listen(referenceB)

    const [actualB, expectedB] = await Promise.all([
      collect(serverB.address().port, '/address'),
      collect(referenceServerB.address().port, '/address'),
    ])
    assert.equal(actualB.status, expectedB.status)
    assert.equal(actualB.contentType, expectedB.contentType)
    assert.deepEqual(normalizedRawHeaders(actualB.rawHeaders),
      normalizedRawHeaders(expectedB.rawHeaders))
    assert.deepEqual(actualB.body, expectedB.body)
    assert.equal(firstResponseSettled, false,
      'app A response must remain pending while app B responds')

    pendingRequest.write(Buffer.from('body'))
    pendingRequest.end()
    const expectedRequest = heldReferenceA.request
    expectedRequest.write(Buffer.from('body'))
    expectedRequest.end()
    const [actualA, expectedA] = await Promise.all([heldA.response, heldReferenceA.response])
    assert.equal(actualA.status, expectedA.status)
    assert.equal(actualA.contentType, expectedA.contentType)
    assert.deepEqual(normalizedRawHeaders(actualA.rawHeaders),
      normalizedRawHeaders(expectedA.rawHeaders))
    assert.deepEqual(actualA.body, expectedA.body)

    process.stdout.write(`${JSON.stringify({ mode, node: process.versions.node,
      express: version, router: routerVersion, appsCreatedSequentially: 2,
      firstHandlersReachedBodyReadBeforeSecondAppCreation: true,
      firstRequestRemainedPendingDuringSecondAppCreation: true,
      secondAppRespondedWhileFirstRequestPending: true,
      responseComparisons: 2,
      appA: { vj: { headers: normalizedRawHeaders(actualA.rawHeaders), bodyHex: actualA.body.toString('hex') },
        express: { headers: normalizedRawHeaders(expectedA.rawHeaders), bodyHex: expectedA.body.toString('hex') } },
      appB: { vj: { headers: normalizedRawHeaders(actualB.rawHeaders), bodyHex: actualB.body.toString('hex') },
        express: { headers: normalizedRawHeaders(expectedB.rawHeaders), bodyHex: expectedB.body.toString('hex') } } })}\n`)
  } finally {
    if (pendingRequest && !pendingRequest.destroyed) pendingRequest.destroy()
    if (pendingReferenceRequest && !pendingReferenceRequest.destroyed) pendingReferenceRequest.destroy()
    await Promise.all([close(serverA), close(serverB), close(referenceServerA), close(referenceServerB)])
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
