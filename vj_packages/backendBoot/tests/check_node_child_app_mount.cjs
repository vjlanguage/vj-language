'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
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

function collect(port, requestPath) {
  return new Promise((resolve, reject) => {
    const request = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        rawHeaders: response.rawHeaders,
        body: Buffer.concat(chunks),
      }))
    })
    request.once('error', reject)
    request.setTimeout(5000, () => request.destroy(new Error(`request timed out: ${requestPath}`)))
  })
}

function close(server) {
  if (!server) return Promise.resolve()
  return new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()))
}

async function main() {
  let vjServer
  let expressServer
  try {
    const routerResult = host.invokeResult('callableAppMountedProbe')
    const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', routerResult)
    const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', routerResult)
    const app = host.liveApp(handler, routerHandler)

    const referenceRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
    const express = rootRequire(path.join(referenceRoot, 'express'))
    const expressVersion = rootRequire(path.join(referenceRoot, 'express/package.json')).version
    const routerVersion = rootRequire(path.join(referenceRoot, 'router/package.json')).version
    assert.equal(process.versions.node, '26.13.0')
    assert.equal(expressVersion, '5.3.0')
    assert.equal(routerVersion, '2.3.0')
    const observe = owner => (request, response) => {
      response.statusCode = 200
      response.setHeader('content-type', 'text/plain; charset=utf-8')
      response.write([owner, request.baseUrl, request.originalUrl, request.url, request.path].join('|'))
      response.end()
    }
    const childRouter = express.Router().get('/child', observe('router'))
    const childApp = express().get('/child', observe('app'))
    const reference = express()
      .use('/mounted-router', childRouter)
      .use('/mounted-app', childApp)
      .get('/mounted-router/fallback', observe('parent'))
      .get('/mounted-app/fallback', observe('parent'))

    vjServer = await listen(app)
    expressServer = await listen(reference)
    const cases = [
      ['router-hit', '/mounted-router/child?probe=router'],
      ['router-fallthrough', '/mounted-router/fallback?probe=router'],
      ['app-hit', '/mounted-app/child?probe=app'],
      ['app-fallthrough', '/mounted-app/fallback?probe=app'],
    ]
    const observations = []
    for (const [name, requestPath] of cases) {
      const [actual, expected] = await Promise.all([
        collect(vjServer.address().port, requestPath),
        collect(expressServer.address().port, requestPath),
      ])
      assert.equal(actual.status, expected.status, `${name}: status`)
      assert.deepEqual(normalizedRawHeaders(actual.rawHeaders), normalizedRawHeaders(expected.rawHeaders),
        `${name}: ordered raw headers`)
      assert.deepEqual(actual.body, expected.body, `${name}: exact response bytes`)
      const record = response => ({ status: response.status,
        bodyBytes: response.body.length,
        body: response.body.toString('utf8'),
        rawHeaders: normalizedRawHeaders(response.rawHeaders) })
      observations.push({ name, equal: true, vj: record(actual), express: record(expected) })
    }
    process.stdout.write(`${JSON.stringify({ mode, node: process.version,
      express: expressVersion, router: routerVersion,
      cases: observations })}\n`)
  } finally {
    await Promise.all([close(vjServer), close(expressServer)])
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
