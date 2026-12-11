'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, phase, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && phase && addonPath && inputPath && executablePath,
  'expected source|vjp, baseline|final, addon, VJ input, and compiler')

const addon = path.resolve(addonPath)
const input = path.resolve(inputPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, input, executable)
  : mode === 'vjp'
    ? load(addon, input, executable)
    : null
assert.ok(host, `unsupported mode: ${mode}`)

function listen(handler) {
  const server = http.createServer((request, response) => {
    response.setHeader('X-Before-VJ', 'retained')
    handler(request, response)
  })
  return new Promise(resolve => server.listen(0, '127.0.0.1', () => resolve(server)))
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

function collect(port, requestPath, method = 'GET') {
  return new Promise((resolve, reject) => {
    const request = http.request({
      host: '127.0.0.1', port, path: requestPath, method, agent: false,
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
    request.setTimeout(3000, () => request.destroy(new Error(`request timed out: ${method} ${requestPath}`)))
    request.once('error', reject)
    request.end()
  })
}

function expressReference() {
  const modules = path.resolve('zig-out/backendBootExpressReference/node_modules')
  const express = rootRequire(path.join(modules, 'express'))
  const version = rootRequire(path.join(modules, 'express/package.json')).version
  const routerVersion = rootRequire(path.join(modules, 'router/package.json')).version
  assert.equal(version, '5.3.0')
  assert.equal(routerVersion, '2.3.0')

  const app = express()
  let acceptedWrite
  app.get('/address', (request, response) => {
    response.setHeader('content-type', 'text/plain')
    response.end(`${request.socket.remoteAddress}|${request.secure}`)
  })
  app.get('/empty', (_request, response) => {
    response.setHeader('content-type', 'text/plain')
    response.end(Buffer.alloc(0))
  })
  app.get('/explicit-length', (_request, response) => {
    response.setHeader('content-type', 'text/plain')
    response.setHeader('Content-Length', '3')
    response.end('abc')
  })
  app.get('/explicit-transfer-encoding', (_request, response) => {
    response.setHeader('content-type', 'text/plain')
    response.setHeader('Transfer-Encoding', 'chunked')
    response.end('abc')
  })
  app.get('/duplicate-cookie', (_request, response) => {
    response.setHeader('content-type', 'text/plain')
    response.setHeader('Set-Cookie', ['first=1; Path=/', 'second=2; Path=/'])
    response.end('cookies')
  })
  app.get('/no-content', (_request, response) => {
    response.statusCode = 204
    response.setHeader('content-type', 'text/plain')
    response.end('ignored')
  })
  app.get('/not-modified', (_request, response) => {
    response.statusCode = 304
    response.setHeader('content-type', 'text/plain')
    response.end('ignored')
  })
  app.get('/write-then-end', (_request, response) => {
    response.setHeader('Content-Type', 'text/plain; charset=utf-8')
    response.write('a')
    response.end('bc')
  })
  app.get('/accepted-write', (_request, response) => {
    response.setHeader('Content-Type', 'application/octet-stream')
    acceptedWrite = response.write('a')
    response.end(String(acceptedWrite))
  })
  app.get('/headers-sent', (_request, response) => {
    response.setHeader('Content-Type', 'application/octet-stream')
    const sentBeforeWrite = response.headersSent
    const writeAccepted = response.write('a')
    const sentAfterWrite = response.headersSent
    response.end(`${sentBeforeWrite}|${writeAccepted}|${sentAfterWrite}`)
  })
  return { app, version, routerVersion, getAcceptedWrite: () => acceptedWrite }
}

async function main() {
  let server
  let referenceServer
  try {
    assert.equal(process.versions.node, '26.13.0')
    const { app: referenceApp, version, routerVersion, getAcceptedWrite } = expressReference()
    const router = host.invokeResult('callableAppListenProbe')
    const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', router)
    const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', router)
    const app = host.liveApp(handler, routerHandler)
    server = await listen(app)
    referenceServer = await listen(referenceApp)

    const scenarios = [
      ['default-end', '/address', 'GET'],
      ['empty-end', '/empty', 'GET'],
      ['explicit-content-length', '/explicit-length', 'GET'],
      ['explicit-transfer-encoding', '/explicit-transfer-encoding', 'GET'],
      ['duplicate-set-cookie', '/duplicate-cookie', 'GET'],
      ['status-204', '/no-content', 'GET'],
      ['status-304', '/not-modified', 'GET'],
      ['head-end', '/address', 'HEAD'],
      ['write-then-end', '/write-then-end', 'GET'],
      ['accepted-write-return', '/accepted-write', 'GET'],
      ['headers-sent-before-after-write', '/headers-sent', 'GET'],
    ]
    const observations = []
    for (const [name, requestPath, method] of scenarios) {
      const [actual, expected] = await Promise.all([
        collect(server.address().port, requestPath, method),
        collect(referenceServer.address().port, requestPath, method),
      ])
      const actualHeaders = normalizedRawHeaders(actual.rawHeaders)
      const expectedHeaders = normalizedRawHeaders(expected.rawHeaders)
      const equal = actual.status === expected.status &&
        JSON.stringify(actualHeaders) === JSON.stringify(expectedHeaders) &&
        actual.body.equals(expected.body)
      observations.push({
        name,
        equal,
        actual: { status: actual.status, rawHeaders: actualHeaders, bodyHex: actual.body.toString('hex') },
        express: { status: expected.status, rawHeaders: expectedHeaders, bodyHex: expected.body.toString('hex') },
      })
    }

    assert.equal(observations.length, 11)
    assert.equal(getAcceptedWrite(), true,
      'Node ServerResponse.write must return true while the response remains below highWaterMark')
    if (phase === 'final') {
      for (const observation of observations) {
        assert.equal(observation.equal, true,
          `${observation.name} differs from Express: ${JSON.stringify({ actual: observation.actual, express: observation.express })}`)
      }
    } else {
      assert.equal(phase, 'baseline')
    }
    process.stdout.write(`${JSON.stringify({ mode, node: process.versions.node,
      express: version, router: routerVersion, scenarios: observations.length,
      matches: observations.filter(item => item.equal).length,
      mismatches: observations.filter(item => !item.equal).length,
      observations })}\n`)
  } finally {
    await Promise.all([close(server), close(referenceServer)])
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
