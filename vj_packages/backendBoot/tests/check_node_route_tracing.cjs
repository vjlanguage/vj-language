'use strict'

const assert = require('node:assert/strict')
const dc = require('node:diagnostics_channel')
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
assert.equal(process.versions.node, '26.13.0')

const refRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
const express = rootRequire(path.join(refRoot, 'express'))
const versions = {
  express: rootRequire(path.join(refRoot, 'express/package.json')).version,
  router: rootRequire(path.join(refRoot, 'router/package.json')).version,
  pathToRegexp: rootRequire(path.join(refRoot, 'path-to-regexp/package.json')).version,
}
assert.deepEqual(versions, { express: '5.3.0', router: '2.3.0', pathToRegexp: '8.4.2' })

const host = mode === 'source'
  ? loadSource(path.resolve(addonPath), path.resolve(sourcePath), path.resolve(executablePath))
  : load(path.resolve(addonPath), path.resolve(vjpPath), path.resolve(executablePath))

function referenceApplication(strict) {
  const app = express()
  if (strict) {
    app.enable('case sensitive routing').enable('strict routing')
    app.get(['/A/:id', '/a/:id', '/a/:id/'], function alternativeParams(req, res) {
      res.setHeader('content-type', 'text/plain; charset=utf-8')
      res.end(req.params.id)
    })
    return app
  }
  app.get('/users/:userId', function userParamsFirst(req, _res, next) {
    req.params.userId = 'mutated'
    req.params.handoff = 'same-object'
    next()
  }, function userParamsLast(_req, res) {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end('mutated|same-object|null')
  })
  app.get(['/alias/:id', /^\/alt\/(?<id>[A-Za-z]+)$/i], function alternativeParams(req, res) {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(req.params.id)
  })
  return app
}

const labels = new WeakMap()
const requestRefs = Object.create(null)
const responseRefs = Object.create(null)
const events = { express: [], vj: [] }
const channel = dc.tracingChannel('express.router.request')
const subscriber = Object.fromEntries(['start', 'end', 'asyncStart', 'asyncEnd', 'error'].map(name => [name, ctx => {
  const label = labels.get(ctx.req)
  if (!label) return
  events[label].push({
    event: name,
    requestIdentity: ctx.req === requestRefs[label],
    responseIdentity: ctx.res === responseRefs[label],
    handlerName: ctx.handler?.name || '<anonymous>',
    route: ctx.route instanceof RegExp ? String(ctx.route) : ctx.route ?? null,
    layerConstructor: ctx.layer?.constructor?.name ?? null,
    handlerIdentity: ctx.handler === ctx.layer?.handle, layerIdentity: ctx.req.route.stack.includes(ctx.layer),
    layerName: ctx.layer?.name ?? null,
    resultPresent: Object.hasOwn(ctx, 'result'),
    errorPresent: Object.hasOwn(ctx, 'error'),
    incomingErrorPresent: Object.hasOwn(ctx, 'incomingError'),
    errorHandler: ctx.errorHandler === true,
  })
}]))

function listen(label, app) {
  const server = http.createServer((request, response) => {
    labels.set(request, label)
    requestRefs[label] = request
    responseRefs[label] = response
    app(request, response, error => {
      response.statusCode = error?.status || 404
      response.end(error?.message || 'not-found')
    })
  })
  server.listen(0, '127.0.0.1')
  return once(server, 'listening').then(() => server)
}

function request(server, path) {
  return new Promise((resolve, reject) => {
    const req = http.get({ host: '127.0.0.1', port: server.address().port, path, agent: false }, res => {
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
  })
}

function normalizeHeaders(headers) {
  return headers.map((value, index) => index % 2 === 1 && headers[index - 1]?.toLowerCase() === 'date' ? '<date>' : value)
}

async function close(server) {
  if (server?.listening) await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()))
}

async function exercise(strict) {
  let expressServer
  let vjServer
  channel.subscribe(subscriber)
  try {
    const vjApp = host.createApplication(strict ? 'tracingOptionsFactory' : 'api4NodeParamsFactory')
    expressServer = await listen('express', referenceApplication(strict))
    vjServer = await listen('vj', vjApp)
    for (const path of strict ? ['/a/one', '/a/two/'] : ['/users/alex', '/alias/alpha', '/alt/beta']) {
      events.express = []
      events.vj = []
      const [expressResponse, vjResponse] = await Promise.all([request(expressServer, path), request(vjServer, path)])
      process.stdout.write(JSON.stringify({ mode, path, versions, events, responses: { express: expressResponse, vj: vjResponse } }) + '\n')
      assert.equal(expressResponse.status, 200)
      assert.equal(vjResponse.status, expressResponse.status)
      assert.deepEqual(normalizeHeaders(vjResponse.rawHeaders), normalizeHeaders(expressResponse.rawHeaders))
      assert.deepEqual(vjResponse.bodyBytes, expressResponse.bodyBytes)
      const pair = path === '/users/alex'
      assert.deepEqual(events.express.map(entry => entry.event), pair ? ['start', 'start', 'end', 'end'] : ['start', 'end'])
      assert.ok(events.express.every(entry => entry.requestIdentity && entry.responseIdentity &&
        entry.layerIdentity && entry.handlerIdentity && entry.layerConstructor === 'Layer'))
      assert.deepEqual(events.vj, events.express)
    }
  } finally {
    channel.unsubscribe(subscriber)
    await Promise.all([close(vjServer), close(expressServer)])
  }
}

async function main() {
  try {
    await exercise(false)
    await exercise(true)
  } finally {
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error?.stack || error}\n`)
  process.exitCode = 1
})
