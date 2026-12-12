'use strict'

const assert = require('node:assert/strict')
const fs = require('node:fs')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, sourcePath, vjpPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && sourcePath && vjpPath && executablePath,
  'expected mode, Node addon, VJ source, VJP artifact, and compiler')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)
assert.equal(typeof global.gc, 'function', 'run Node with --expose-gc to release aggregate roots deterministically')

const host = mode === 'source'
  ? loadSource(path.resolve(addonPath), path.resolve(sourcePath), path.resolve(executablePath))
  : load(path.resolve(addonPath), path.resolve(vjpPath), path.resolve(executablePath))

function normalizedRawHeaders(headers) {
  const result = []
  for (let index = 0; index < headers.length; index += 2) {
    result.push(headers[index], headers[index].toLowerCase() === 'date' ? '<date>' : headers[index + 1])
  }
  return result
}

function listen(handler) {
  const server = http.createServer(handler)
  return new Promise((resolve, reject) => {
    server.once('error', reject)
    server.listen(0, '127.0.0.1', () => resolve(server))
  })
}

function close(server) {
  if (!server?.listening) return Promise.resolve()
  return new Promise(resolve => {
    server.close(resolve)
    server.closeAllConnections()
  })
}

function request(port) {
  return new Promise((resolve, reject) => {
    const outgoing = http.get({ host: '127.0.0.1', port, path: '/health', agent: false }, incoming => {
      const chunks = []
      incoming.on('data', chunk => chunks.push(chunk))
      incoming.once('error', reject)
      incoming.once('end', () => resolve({
        status: incoming.statusCode,
        headers: normalizedRawHeaders(incoming.rawHeaders),
        body: Buffer.concat(chunks),
      }))
    })
    outgoing.setTimeout(3000, () => outgoing.destroy(new Error('retained route handler request timed out')))
    outgoing.once('error', reject)
  })
}

function completedVjCollections() {
  const tracePath = process.env.VJ_STARTUP_TRACE_FILE
  assert.ok(tracePath, 'VJ startup trace path is required')
  const trace = fs.readFileSync(tracePath, 'utf8')
  return trace.split(/\r?\n/).filter(line => line.includes('cpp.component-gc.collect.complete')).length
}

async function collectGarbageUntilReleased(reference) {
  for (let attempt = 0; attempt < 20; attempt += 1) {
    global.gc()
    await new Promise(resolve => setImmediate(resolve))
    if (reference.deref() === undefined) return
    await new Promise(resolve => setImmediate(resolve))
  }
  global.gc()
  await new Promise(resolve => setImmediate(resolve))
  assert.equal(reference.deref(), undefined, 'source aggregate result should be released after its route handler is extracted')
}

async function extractRouteHandler() {
  const aggregate = host.invokeResult('callableAppNodeFactoryProbe')
  const aggregateReference = new WeakRef(aggregate)
  const routeHandler = await host.invokeWithResult('callableAppFirstRouteHandlerFromNodeHandlers', aggregate)
  return { aggregateReference, routeHandler }
}

async function main() {
  let actualServer
  let expectedServer
  try {
    assert.equal(process.versions.node, '26.13.0')
    assert.equal(process.env.VJ_COMPONENT_GC_STRESS, '1')
    const express = rootRequire(path.resolve('zig-out/backendBootExpressReference/node_modules/express'))
    assert.equal(rootRequire(path.resolve('zig-out/backendBootExpressReference/node_modules/express/package.json')).version,
      '5.3.0')

    const { aggregateReference, routeHandler } = await extractRouteHandler()
    assert.ok(routeHandler && typeof routeHandler === 'object',
      'the Node host exposes a retained product-result handle for a VJ LiveHandler')
    await collectGarbageUntilReleased(aggregateReference)
    const collectionsBeforeRequest = completedVjCollections()

    const actualApp = host.liveApp(routeHandler)
    const expectedApp = express()
    expectedApp.get('/health', (_request, response) => {
      response.setHeader('content-type', 'text/plain')
      response.end('node-app-root-ok')
    })
    actualServer = await listen(actualApp)
    expectedServer = await listen(expectedApp)
    const [actual, expected] = await Promise.all([
      request(actualServer.address().port),
      request(expectedServer.address().port),
    ])
    assert.equal(actual.status, expected.status)
    assert.deepEqual(actual.headers, expected.headers)
    assert.deepEqual(actual.body, expected.body)
    const collectionsAfterRequest = completedVjCollections()
    const collectionsAfterAggregateRelease = collectionsAfterRequest - collectionsBeforeRequest
    assert.ok(collectionsAfterAggregateRelease > 0,
      'the request must execute after at least one observed VJ heap collection')
    console.log(JSON.stringify({
      mode,
      status: 'passed',
      sourceAggregateReleased: true,
      routeHandlerRetained: true,
      expressWireParity: true,
      gcStressEnabled: process.env.VJ_COMPONENT_GC_STRESS === '1',
      vjHeapCollectionEventsAfterAggregateRelease: collectionsAfterAggregateRelease,
      response: {
        status: actual.status,
        rawHeaders: actual.headers,
        bodyHex: actual.body.toString('hex'),
      },
    }))
  } finally {
    await Promise.all([close(actualServer), close(expectedServer)])
    host.close()
  }
}

main().catch(error => {
  console.error(error)
  process.exitCode = 1
})
