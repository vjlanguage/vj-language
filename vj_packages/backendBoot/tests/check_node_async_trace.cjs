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

async function probe(app) {
  const store = new AsyncLocalStorage()
  const rows = new Map()
  const initial = new WeakMap()
  const subscriber = Object.fromEntries(['start','end','asyncStart','asyncEnd','error'].map(name => [name, ctx => {
    const events = rows.get(ctx.req.headers['x-id'])
    if (name === 'start') initial.set(ctx.req, ctx)
    events.push([name, store.getStore(), ctx === initial.get(ctx.req), ctx.handler.name, ctx.route,
      ctx.layer.handle === ctx.handler, Object.hasOwn(ctx,'result'), Object.hasOwn(ctx,'error')])
  }]))
  const server = http.createServer((req, res) => {
    const events = []
    rows.set(req.headers['x-id'], events)
    req.observe = phase => events.push([phase, store.getStore()])
    req.socket.observe = req.observe
    Object.defineProperties(res, {
      traceRead: { get() { req.observe('get'); return true } },
      traceWrite: { set(value) { if (value) req.observe('set') } }
    })
    app(req, res, error => { console.error(error); res.end("unexpected handoff") })
  })
  channel.start.bindStore(store, ctx => 'start/' + ctx.handler.name + '/' + ctx.req.headers['x-id'])
  channel.asyncStart.bindStore(store, ctx => 'async/' + ctx.handler.name + '/' + ctx.req.headers['x-id'])
  channel.subscribe(subscriber)
  try {
    server.listen(0,'127.0.0.1')
    await once(server,'listening')
    return await Promise.all(['one','two'].map(async id => {
      const [res] = await once(http.get({host:'127.0.0.1',port:server.address().port,path:'/trace',headers:{'x-id':id},agent:false}),'response')
      const chunks = []
      for await (const chunk of res) chunks.push(chunk)
      await new Promise(resolve => setImmediate(resolve))
      const headers = res.rawHeaders.slice()
      for (let i=0;i<headers.length;i+=2) if (headers[i].toLowerCase()==='date') headers[i+1]='<date>'
      return { events:rows.get(id), headers, status:res.statusCode, body:Buffer.concat(chunks).toString('base64') }
    }))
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
    const app = express()
    app.get('/trace', async function delayed(req,res) {
      req.observe('enter')
      void res.traceRead
      const observe = req.observe
      observe('detached-before')
      await new Promise(resolve => setTimeout(resolve,25))
      observe('detached-after')
      req.socket.observe('socket')
      res.traceWrite = true
      req.observe('resume')
      res.end('ok')
    })
    const reference = await probe(app)
    const actual = await probe(host.createApplication())
    console.log(JSON.stringify({mode, versions, reference, actual}))
    for (const row of reference) assert.deepEqual(row.events.map(e=>e[0]),
      ['start','enter','get','detached-before','end','detached-after','socket','set','resume','asyncStart','asyncEnd'])
    assert.deepEqual(actual,reference)
  } finally { host.close() }
}
main().catch(error => { console.error(error); process.exitCode=1 })
