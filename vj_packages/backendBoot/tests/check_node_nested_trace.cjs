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
const channel = dc.tracingChannel('express.router.request')
async function probe(app, url, subscribed) {
  const events = []
  const contexts = new Map()
  const subscriber = Object.fromEntries(['start','end','asyncStart','asyncEnd','error'].map(name => [name, ctx => {
    if (name === 'start') contexts.set(ctx, contexts.size)
    events.push([name,contexts.get(ctx),ctx.handler.name,ctx.route,ctx.param,ctx.layer.constructor.name,
      ctx.layer.handle === ctx.handler,ctx.req.res === ctx.res,Object.hasOwn(ctx,'result'),Object.hasOwn(ctx,'error')])
  }]))
  const server = http.createServer(app)
  const restore = []
  if (subscribed) channel.subscribe(subscriber)
  else {
    assert.equal(channel.hasSubscribers, false)
    for (const key of Object.keys(subscriber)) {
      const target = channel[key]
      for (const method of ['publish','runStores']) {
        const original = target[method]
        const descriptor = Object.getOwnPropertyDescriptor(target, method)
        target[method] = function (...args) {
          events.push([key, method])
          return Reflect.apply(original, this, args)
        }
        restore.push(() => {
          if (descriptor) Object.defineProperty(target, method, descriptor)
          else delete target[method]
        })
      }
    }
  }
  try {
    server.listen(0,'127.0.0.1')
    await once(server,'listening')
    const [res] = await once(http.get({host:'127.0.0.1',port:server.address().port,path:url,agent:false}),'response')
    const chunks = []
    for await (const chunk of res) chunks.push(chunk)
    await new Promise(resolve => setImmediate(resolve))
    const headers = res.rawHeaders.slice()
    for (let i=0;i<headers.length;i+=2) if (headers[i].toLowerCase()==='date') headers[i+1]='<date>'
    return { events, headers, status:res.statusCode, body:Buffer.concat(chunks).toString('base64') }
  } finally {
    if (subscribed) channel.unsubscribe(subscriber)
    for (const reset of restore) reset()
    await new Promise(resolve => server.close(resolve))
  }
}
async function main() {
  try {
    const app = express()
    const child = express.Router()
    function finish(req,res) { res.end('ok') }
    child.param('id', function prepare(req,res,next,value,name) { next() })
    child.use(function before(req,res,next) { next() })
    child.get('/skip/:id', function skip(req,res,next) { next('route') })
    child.get('/skip/:id', finish)
    child.get('/leave/:id', function leave(req,res,next) { next('router') })
    child.get('/normal/:id', finish)
    app.use('/child', child)
    app.get('/child/miss', finish)
    app.get('/child/leave/:id', finish)
    const loaded = host.createApplication()
    const pairs = []
    for (const url of ['/child/normal/1','/child/skip/2','/child/leave/3','/child/miss']) {
      for (const subscribed of [true,false]) {
        const reference = await probe(app,url,subscribed)
        const actual = await probe(loaded,url,subscribed)
        console.log(JSON.stringify({mode,versions,url,subscribed,reference,actual}))
        assert.equal(reference.status,200)
        if (!subscribed) assert.deepEqual(reference.events, [])
        assert.equal(reference.events.filter(e => e[0]==='start' && e[4]==='id').length, subscribed && url !== '/child/miss' ? 1 : 0)
        pairs.push([actual,reference])
      }
    }
    for (const [actual,reference] of pairs) assert.deepEqual(actual,reference)
  } finally { host.close() }
}
main().catch(error => { console.error(error); process.exitCode=1 })
