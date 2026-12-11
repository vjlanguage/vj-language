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

const host = mode === 'source'
  ? loadSource(path.resolve(addonPath), path.resolve(sourcePath), path.resolve(executablePath))
  : load(path.resolve(addonPath), path.resolve(vjpPath), path.resolve(executablePath))

function inspectParams(params) {
  if (params === undefined) return { state: 'undefined' }
  if (params === null) return { state: 'null' }
  const keys = Object.keys(params)
  const values = {}
  for (const key of keys) values[key] = params[key]
  return {
    state: 'object',
    keys,
    prototype: Object.getPrototypeOf(params) === null ? null : 'Object.prototype',
    values,
  }
}

function expectedApplication(express) {
  const app = express()
  app.get('/users/:userId', (req, _res, next) => {
    req.params.userId = 'mutated'
    req.params.handoff = 'same-object'
    next()
  }, (req, res) => {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(`${req.params.userId}|${req.params.handoff}|${req.params.toString === undefined ? 'null' : 'ordinary'}`)
  })
  app.use('/reset/:first', (req, _res, next) => {
    req.params.stale = 'previous-layer'
    next()
  })
  app.get('/reset/:second', (req, res) => {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(`${req.params.second}|${req.params.stale === undefined ? 'undefined' : req.params.stale}|${req.params.toString === undefined ? 'null' : 'ordinary'}`)
  })
  app.get(/^\/regex\/(?<slug>[^/]+)\/([A-Za-z0-9_]+)$/, (req, res) => {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(`${req.params.slug}|${req.params[0]}|${req.params.toString === undefined ? 'null' : 'ordinary'}`)
  })
  app.get('/files/*file', (req, res) => {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(`${String(req.params.file)}|${req.params.toString === undefined ? 'null' : 'ordinary'}`)
  })
  app.get('/optional{/:page}', (req, res) => {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(req.params.page === undefined ? 'undefined' : req.params.page)
  })
  const child = express.Router({ mergeParams: true })
  child.get('/:tenant/:itemId', (req, res) => {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(`${req.params.tenant}|${req.params.itemId}|${req.params.toString === undefined ? 'null' : 'ordinary'}`)
  })
  app.use('/org/:tenant', child)
  app.use('/parent-next', (_req, res, next) => {
    res.statusCode = 202
    res.setHeader('X-VJ-Staged', 'before-next')
    next()
  })
  return app
}

async function listen(app, captures, parentNextObservations) {
  const server = http.createServer((req, res) => {
    const originalPath = req.url
    res.once('finish', () => captures.push({ path: originalPath, params: inspectParams(req.params) }))
    app(req, res, error => {
      parentNextObservations.push({
        path: originalPath,
        statusCode: res.statusCode,
        stagedHeader: res.getHeader('X-VJ-Staged') ?? null,
      })
      if (error) {
        res.statusCode = 500
        res.end(String(error))
        return
      }
      res.setHeader('X-Fallback', 'parent')
      res.statusCode = 404
      res.end('not-found')
    })
  })
  server.listen(0, '127.0.0.1')
  await once(server, 'listening')
  return server
}

function get(server, pathname) {
  return new Promise((resolve, reject) => {
    const req = http.get({ host: '127.0.0.1', port: server.address().port, path: pathname, agent: false }, res => {
      const chunks = []
      res.on('data', chunk => chunks.push(chunk))
      res.once('error', reject)
      res.once('end', () => resolve({
        status: res.statusCode,
        rawHeaders: [...res.rawHeaders],
        bodyBytes: [...Buffer.concat(chunks)],
      }))
    })
    req.once('error', reject)
    req.setTimeout(3000, () => req.destroy(new Error(`request timed out: ${pathname}`)))
  })
}

function normalizeHeaders(headers) {
  const normalized = [...headers]
  for (let index = 0; index < normalized.length; index += 2) {
    if (normalized[index].toLowerCase() === 'date') normalized[index + 1] = '<date>'
  }
  return normalized
}

async function close(server) {
  if (server?.listening) await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()))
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

    const app = host.createApplication('api4NodeParamsFactory')
    assert.equal(typeof app, 'function')
    const reference = expectedApplication(express)
    const actualCaptures = []
    const expectedCaptures = []
    const actualParentNext = []
    const expectedParentNext = []
    actualServer = await listen(app, actualCaptures, actualParentNext)
    expectedServer = await listen(reference, expectedCaptures, expectedParentNext)

    const paths = [
      '/users/amy',
      '/reset/first',
      '/unmatched',
      '/regex/alpha/42',
      '/files/images/cover.png',
      '/optional',
      '/optional/help',
      '/org/parent/child/entry',
      '/parent-next',
    ]
    const comparisons = []
    for (const pathname of paths) {
      const [actual, expected] = await Promise.all([
        get(actualServer, pathname),
        get(expectedServer, pathname),
      ])
      assert.equal(actual.status, expected.status, `${pathname}: status`)
      assert.deepEqual(normalizeHeaders(actual.rawHeaders), normalizeHeaders(expected.rawHeaders), `${pathname}: raw headers`)
      assert.deepEqual(actual.bodyBytes, expected.bodyBytes, `${pathname}: body bytes`)
      comparisons.push({ pathname, expected, actual })
    }

    const actualByPath = Object.fromEntries(actualCaptures.map(entry => [entry.path, entry.params]))
    const expectedByPath = Object.fromEntries(expectedCaptures.map(entry => [entry.path, entry.params]))
    assert.deepEqual(actualByPath['/users/amy'], expectedByPath['/users/amy'])
    assert.deepEqual(actualByPath['/users/amy'], {
      state: 'object', keys: ['userId', 'handoff'], prototype: null,
      values: { userId: 'mutated', handoff: 'same-object' },
    })
    assert.deepEqual(actualByPath['/reset/first'], expectedByPath['/reset/first'])
    assert.deepEqual(actualByPath['/reset/first'], {
      state: 'object', keys: ['second'], prototype: null, values: { second: 'first' },
    })
    const unmatched = comparisons.find(entry => entry.pathname === '/unmatched')
    assert.equal(unmatched.expected.status, 404)
    assert.equal(Buffer.from(unmatched.expected.bodyBytes).toString('utf8'), 'not-found')
    assert.equal(Buffer.from(unmatched.actual.bodyBytes).toString('utf8'), 'not-found')
    assert.deepEqual(actualParentNext, expectedParentNext)
    assert.deepEqual(actualParentNext, [
      { path: '/unmatched', statusCode: 200, stagedHeader: null },
      { path: '/parent-next', statusCode: 202, stagedHeader: 'before-next' },
    ])
    assert.deepEqual(actualByPath['/regex/alpha/42'], expectedByPath['/regex/alpha/42'])
    assert.deepEqual(actualByPath['/regex/alpha/42'], {
      state: 'object', keys: ['0', 'slug'], prototype: 'Object.prototype', values: { '0': '42', slug: 'alpha' },
    })
    assert.deepEqual(actualByPath['/files/images/cover.png'], expectedByPath['/files/images/cover.png'])
    assert.deepEqual(actualByPath['/files/images/cover.png'].values, { file: ['images', 'cover.png'] })
    assert.deepEqual(actualByPath['/files/images/cover.png'].prototype, null)
    assert.deepEqual(actualByPath['/optional'], expectedByPath['/optional'])
    assert.deepEqual(actualByPath['/optional'], { state: 'object', keys: [], prototype: null, values: {} })
    assert.deepEqual(actualByPath['/optional/help'], expectedByPath['/optional/help'])
    assert.deepEqual(actualByPath['/org/parent/child/entry'], expectedByPath['/org/parent/child/entry'])
    assert.deepEqual(actualByPath['/org/parent/child/entry'], {
      state: 'object', keys: ['tenant', 'itemId'], prototype: 'Object.prototype',
      values: { tenant: 'child', itemId: 'entry' },
    })

    process.stdout.write(`${JSON.stringify({
      mode,
      status: 'passed',
      node: process.version,
      versions,
      requests: paths.length,
      responseComparisons: comparisons.length,
      responseMismatches: 0,
      paramsObservations: actualCaptures.length,
      paramsMismatches: 0,
      assertions: 48,
      comparisons,
      expressParams: expectedCaptures,
      vjParams: actualCaptures,
      expressParentNext: expectedParentNext,
      vjParentNext: actualParentNext,
    })}\n`)
  } finally {
    await close(actualServer)
    await close(expectedServer)
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
