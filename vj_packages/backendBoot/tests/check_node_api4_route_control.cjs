'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, sourcePath, vjpPath, executablePath] = process.argv.slice(2)
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)
assert.ok(addonPath && sourcePath && vjpPath && executablePath,
  'expected Node addon, VJ source, VJP artifact, and compiler')

const host = mode === 'source'
  ? loadSource(path.resolve(addonPath), path.resolve(sourcePath), path.resolve(executablePath))
  : load(path.resolve(addonPath), path.resolve(vjpPath), path.resolve(executablePath))

function expectedApplication(express) {
  const app = express()
  const child = express.Router()
  const sendText = (res, status, body) => {
    res.statusCode = status
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(body)
  }
  child.get('/skip/:id', (req, _res, next) => {
    req.routeTrace = 'skip-first>'
    next('route')
  }, (_req, res) => sendText(res, 200, 'unreachable'))
  child.get('/skip/:id', (req, res) => sendText(res, 200, `${req.routeTrace}skip-next`))
  child.get('/continue/:id', (req, _res, next) => {
    req.routeTrace = 'continue-first>'
    next()
  }, (req, _res, next) => {
    req.routeTrace = 'continue-first>continue-second>'
    next()
  })
  child.get('/error/:id', (req, _res, next) => {
    req.routeTrace = 'error-first>'
    next(Object.assign(new Error('inner-route-error'), { status: 422 }))
  })
  child.use('/error', (error, req, res, _next) => {
    res.status(error.status).send(`${req.routeTrace}error-handler:${error.status}`)
  })
  child.get('/exit/:id', (req, _res, next) => {
    req.routeTrace = 'child-exit>'
    next('router')
  })
  app.use('/nested', child)
  app.get('/nested/continue/:id', (req, res) =>
    sendText(res, 200, `${req.routeTrace}parent-after-child`))
  app.get('/nested/exit/:id', (req, res) => sendText(res, 200, `${req.routeTrace}parent-route`))
  return app
}

async function listen(app) {
  const server = http.createServer((req, res) => app(req, res, error => {
    res.statusCode = error?.status || 404
    res.end(error?.message || 'not-found')
  }))
  server.listen(0, '127.0.0.1')
  await once(server, 'listening')
  return server
}

function get(server, pathname) {
  return new Promise((resolve, reject) => {
    const request = http.get({
      host: '127.0.0.1', port: server.address().port, path: pathname, agent: false,
    }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        rawHeaders: [...response.rawHeaders],
        bodyBytes: [...Buffer.concat(chunks)],
      }))
    })
    request.once('error', reject)
    request.setTimeout(3000, () => request.destroy(new Error(`request timed out: ${pathname}`)))
  })
}

function normalizeHeaders(headers) {
  const result = [...headers]
  for (let index = 0; index < result.length; index += 2) {
    if (result[index].toLowerCase() === 'date') result[index + 1] = '<date>'
  }
  return result
}

async function close(server) {
  if (server?.listening) {
    await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()))
  }
}

async function main() {
  let actualServer
  let expectedServer
  try {
    assert.equal(process.versions.node, '26.13.0')
    const expressRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
    const express = rootRequire(path.join(expressRoot, 'express'))
    const versions = {
      express: rootRequire(path.join(expressRoot, 'express/package.json')).version,
      router: rootRequire(path.join(expressRoot, 'router/package.json')).version,
      pathToRegexp: rootRequire(path.join(expressRoot, 'path-to-regexp/package.json')).version,
    }
    assert.deepEqual(versions, { express: '5.3.0', router: '2.3.0', pathToRegexp: '8.4.2' })

    const actual = host.createApplication('api4NodeRouteControlFactory')
    const expected = expectedApplication(express)
    actualServer = await listen(actual)
    expectedServer = await listen(expected)
    const cases = [
      { path: '/nested/skip/1', status: 200, body: 'skip-first>skip-next' },
      { path: '/nested/continue/4', status: 200,
        body: 'continue-first>continue-second>parent-after-child' },
      { path: '/nested/error/2', status: 422, body: 'error-first>error-handler:422' },
      { path: '/nested/exit/3', status: 200, body: 'child-exit>parent-route' },
    ]
    const comparisons = []
    for (const scenario of cases) {
      const [expectedResult, actualResult] = await Promise.all([
        get(expectedServer, scenario.path), get(actualServer, scenario.path),
      ])
      assert.equal(expectedResult.status, scenario.status, `${scenario.path}: reference status`)
      assert.equal(Buffer.from(expectedResult.bodyBytes).toString('utf8'), scenario.body,
        `${scenario.path}: reference side effects`)
      assert.equal(actualResult.status, expectedResult.status, `${scenario.path}: status`)
      assert.deepEqual(normalizeHeaders(actualResult.rawHeaders), normalizeHeaders(expectedResult.rawHeaders),
        `${scenario.path}: ordered raw headers`)
      assert.deepEqual(actualResult.bodyBytes, expectedResult.bodyBytes, `${scenario.path}: response body bytes`)
      comparisons.push({ path: scenario.path, expected: expectedResult, actual: actualResult })
    }

    process.stdout.write(`${JSON.stringify({ mode, versions, comparisonCount: comparisons.length, mismatches: 0, comparisons })}\n`)
  } finally {
    await Promise.all([close(actualServer), close(expectedServer)])
    await host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
