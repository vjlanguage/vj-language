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

const addon = path.resolve(addonPath)
const source = path.resolve(sourcePath)
const vjp = path.resolve(vjpPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, source, executable)
  : load(addon, vjp, executable)

function normalizedRawHeaders(headers) {
  const normalized = []
  for (let index = 0; index < headers.length; index += 2) {
    normalized.push(headers[index], headers[index].toLowerCase() === 'date'
      ? '<date>'
      : headers[index + 1])
  }
  return normalized
}

function wireEvidence(response) {
  return {
    status: response.status,
    rawHeaders: response.rawHeaders,
    bodyBytes: [...response.body],
  }
}

function collect(port, requestPath = '/health') {
  return new Promise((resolve, reject) => {
    const request = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        rawHeaders: [...response.rawHeaders],
        comparableHeaders: normalizedRawHeaders(response.rawHeaders),
        body: Buffer.concat(chunks),
      }))
    })
    request.setTimeout(3000, () => request.destroy(new Error('package factory request timed out')))
    request.once('error', reject)
  })
}

async function listen(app) {
  const server = app.listen(0, '127.0.0.1')
  await once(server, 'listening')
  return server
}

async function listenRouter(router, observation) {
  const server = http.createServer((request, response) => {
    router(request, response, error => {
      observation.nextCalls += 1
      if (error) {
        response.destroy(error)
        return
      }
      response.statusCode = 404
      response.setHeader('content-type', 'text/plain')
      response.end('router-fallthrough')
    })
  })
  server.listen(0, '127.0.0.1')
  await once(server, 'listening')
  return server
}

async function close(server) {
  if (!server?.listening) return
  await new Promise(resolve => server.close(resolve))
}

async function main() {
  let actualServer
  let expectedServer
  let actualRouterServer
  let expectedRouterServer
  const routerFallthrough = {
    actual: { nextCalls: 0 },
    expected: { nextCalls: 0 },
  }
  try {
    assert.equal(process.versions.node, '26.13.0')
    const express = rootRequire(path.resolve('zig-out/backendBootExpressReference/node_modules/express'))
    const expressVersion = rootRequire(path.resolve(
      'zig-out/backendBootExpressReference/node_modules/express/package.json')).version
    const routerVersion = rootRequire(path.resolve(
      'zig-out/backendBootExpressReference/node_modules/router/package.json')).version
    assert.equal(expressVersion, '5.3.0')
    assert.equal(routerVersion, '2.3.0')

    const createApplication = host.createApplication
    assert.equal(typeof createApplication, 'function',
      'the loaded Node host must expose the VJ application factory')
    const app = createApplication('callableAppNodeFactoryProbe')
    const secondApp = createApplication('callableAppNodeFactoryProbe')
    assert.equal(typeof app, 'function')
    assert.equal(app.length, 3)
    assert.equal(typeof app.handle, 'function')
    assert.notEqual(app.handle, app)
    assert.equal(app.router, app.router, 'app.router must be a stable lazy function')
    assert.notEqual(app.router, app)
    const router = app.router
    assert.equal(typeof router, 'function')
    assert.equal(router, app.router, 'app.router identity must remain stable')
    assert.equal(typeof router.handle, 'function')
    assert.notEqual(secondApp, app, 'each factory call must return a fresh app identity')

    const reference = express()
    reference.get('/health', (_request, response) => {
      response.setHeader('content-type', 'text/plain')
      response.end('node-app-root-ok')
    })

    actualServer = await listen(app)
    expectedServer = await listen(reference)
    actualRouterServer = await listenRouter(router, routerFallthrough.actual)
    expectedRouterServer = await listenRouter(reference.router, routerFallthrough.expected)
    assert.strictEqual(actualServer.listeners('request')[0], app,
      'listen must retain the exact callable app returned by the factory')
    const [actual, expected, actualRouter, expectedRouter, actualFallthrough, expectedFallthrough] = await Promise.all([
      collect(actualServer.address().port),
      collect(expectedServer.address().port),
      collect(actualRouterServer.address().port),
      collect(expectedRouterServer.address().port),
      collect(actualRouterServer.address().port, '/unmatched'),
      collect(expectedRouterServer.address().port, '/unmatched'),
    ])
    assert.equal(actual.status, expected.status)
    assert.deepEqual(actual.comparableHeaders, expected.comparableHeaders,
      JSON.stringify({ actualHeaders: actual.comparableHeaders, expectedHeaders: expected.comparableHeaders }))
    assert.deepEqual(actual.body, expected.body)
    assert.equal(actualRouter.status, expectedRouter.status)
    assert.deepEqual(actualRouter.comparableHeaders, expectedRouter.comparableHeaders,
      JSON.stringify({ actualHeaders: actualRouter.comparableHeaders, expectedHeaders: expectedRouter.comparableHeaders }))
    assert.deepEqual(actualRouter.body, expectedRouter.body)
    assert.equal(routerFallthrough.actual.nextCalls, 1)
    assert.equal(routerFallthrough.expected.nextCalls, 1)
    assert.equal(actualFallthrough.status, expectedFallthrough.status)
    assert.deepEqual(actualFallthrough.comparableHeaders, expectedFallthrough.comparableHeaders,
      JSON.stringify({
        actualHeaders: actualFallthrough.comparableHeaders,
        expectedHeaders: expectedFallthrough.comparableHeaders,
      }))
    assert.deepEqual(actualFallthrough.body, expectedFallthrough.body)
    console.log(JSON.stringify({
      mode,
      status: 'passed',
      reference: { express: expressVersion, router: routerVersion },
      factoryCalls: 2,
      callableAppIdentity: true,
      appResponseMatches: true,
      routerResponseMatches: true,
      routerFallthroughMatches: true,
      routerNextCalls: routerFallthrough.actual.nextCalls,
      comparisons: [
        { scenario: 'app', express: wireEvidence(expected), vj: wireEvidence(actual) },
        { scenario: 'app.router', express: wireEvidence(expectedRouter), vj: wireEvidence(actualRouter) },
        {
          scenario: 'app.router-fallthrough',
          express: { ...wireEvidence(expectedFallthrough), nextCalls: routerFallthrough.expected.nextCalls },
          vj: { ...wireEvidence(actualFallthrough), nextCalls: routerFallthrough.actual.nextCalls },
        },
      ],
    }))
  } finally {
    await Promise.all([
      close(actualServer),
      close(expectedServer),
      close(actualRouterServer),
      close(expectedRouterServer),
    ])
    host.close()
  }
}

main().catch(error => {
  console.error(error)
  process.exitCode = 1
})
