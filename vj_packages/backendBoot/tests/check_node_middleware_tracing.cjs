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

const { AsyncLocalStorage } = require('node:async_hooks')
const channel = dc.tracingChannel('express.router.request')

async function probe(app, scenario, referenceApp = false) {
  const events = []
  const store = new AsyncLocalStorage()
  let original = Object.assign(new Error('direct failure'), { status: 418 })
  const replacement = new Error('replacement')
  const contexts = new Map()
  const identify = err => err === original ? 'original' : err === replacement ? 'replacement' : err ? 'unknown' : null
  const subscriber = Object.fromEntries(['start', 'end', 'asyncStart', 'asyncEnd', 'error'].map(event => [event, ctx => {
    if (scenario === 'vj-origin' && event === 'error' && ctx.handler.name === 'routeStackFailure') original = ctx.error
    if (event === 'start') contexts.set(ctx, contexts.size)
    events.push([event, ctx.handler.name, contexts.get(ctx), ctx.handler === ctx.layer.handle,
      ctx.req.res === ctx.res, store.getStore(), identify(ctx.error), identify(ctx.incomingError),
      Object.hasOwn(ctx, 'result'), ctx.result])
  }]))
  if (scenario === 'vj-origin' && referenceApp) {
    app.get('/route-error', function routeStackFailure(req, res, next) {
      res.status(202).set('X-VJ-Staged', 'before-next-error')
      next(original)
    })
  }
  app.use('/trace', async function first(req, res, next) {
    events.push(['enter', store.getStore()])
    await new Promise(resolve => setImmediate(resolve))
    events.push(['resume', store.getStore()])
    if (scenario === 'reject') throw original
    if (scenario === 'forward') next(original)
    else res.end('ok')
    return 'finished'
  })
  app.use(function relay(err, req, res, next) {
    if (scenario === 'vj-origin') events.push(['relay', identify(err)])
    next(err)
  })
  app.use(function replace(err, req, res, next) { next(replacement) })
  app.use(function finish(err, req, res, next) { res.statusCode = 409; res.end(err.message) })
  const server = http.createServer(app)
  channel.start.bindStore(store, ctx => 'start/' + ctx.handler.name)
  channel.asyncStart.bindStore(store, ctx => 'async/' + ctx.handler.name)
  channel.subscribe(subscriber)
  try {
    server.listen(0, '127.0.0.1')
    await once(server, 'listening')
    const [res] = await once(http.get({host:'127.0.0.1', port:server.address().port, path:scenario === 'vj-origin' ? '/route-error' : '/trace', agent:false}), 'response')
    const chunks = []
    for await (const chunk of res) chunks.push(chunk)
    await new Promise(resolve => setImmediate(resolve))
    const headers = res.rawHeaders.slice()
    for (let i=0; i<headers.length; i+=2) if (headers[i].toLowerCase() === 'date') headers[i+1] = '<date>'
    return { events, status:res.statusCode, headers, body:Buffer.concat(chunks).toString('base64') }
  } finally {
    channel.unsubscribe(subscriber)
    channel.start.unbindStore(store)
    channel.asyncStart.unbindStore(store)
    store.disable()
    await new Promise(resolve => server.close(resolve))
  }
}
async function main() {
  try {
    for (const scenario of process.argv[7] === 'vj-origin' ? ['vj-origin'] : ['resolve','reject','forward']) {
      const reference = await probe(express(), scenario, true)
      const actual = await probe(host.createApplication('api4NodeParamsFactory'), scenario)
      console.log(JSON.stringify({ mode, versions, scenario, reference, actual }))
      assert.deepEqual(reference.events.filter(e => e[0] === 'error').map(e => e[6]),
        scenario === 'resolve' ? [] : ['original','replacement'])
      assert.deepEqual(reference.events.filter(e => e[0].startsWith('async')).map(e => e[5]),
        scenario === 'vj-origin' ? [] : ['async/first','async/first'])
      assert.deepEqual(actual, reference)
    }
  } finally { host.close() }
}
main().catch(error => { console.error(error); process.exitCode = 1 })
