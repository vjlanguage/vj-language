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

async function probe(app, path, subscribed) {
  const original = new Error('before dispatch')
  const replacement = new Error('before dispatch')
  const identity = value => value === original ? 'original' : value === replacement ? 'replacement' : value ? 'other' : null
  const events = []
  const subscriber = Object.fromEntries(['start','end','asyncStart','asyncEnd','error'].map(name => [name, ctx => {
    events.push([name,ctx.handler.name,ctx.route,ctx.layer.handle === ctx.handler,ctx.errorHandler === true,
      identity(ctx.error),identity(ctx.incomingError),Object.hasOwn(ctx,'result')])
  }]))
  const server = http.createServer((req,res) => {
    req.original = original
    req.replacement = replacement
    req.observe = err => events.push(['recover', identity(err)])
    app(req,res)
  })
  if (subscribed) channel.subscribe(subscriber)
  try {
    server.listen(0,'127.0.0.1')
    await once(server,'listening')
    const [res] = await once(http.get({host:'127.0.0.1',port:server.address().port,path,agent:false}),'response')
    const chunks = []
    for await (const chunk of res) chunks.push(chunk)
    const headers = res.rawHeaders.slice()
    for (let i=0;i<headers.length;i+=2) if (headers[i].toLowerCase()==='date') headers[i+1]='<date>'
    return { events, headers, status:res.statusCode, body:Buffer.concat(chunks).toString('base64') }
  } finally {
    if (subscribed) channel.unsubscribe(subscriber)
    await new Promise(resolve => server.close(resolve))
  }
}
async function main() {
  try {
    const app = express()
    function origin(req,res,next) { throw req.original }
    function relay(err,req,res,next) { next(err) }
    function recover(err,req,res,next) { req.observe(err); res.end('ok') }
    function replace(err,req,res,next) { throw req.replacement }
    function clear(err,req,res,next) { next() }
    function outside(err,req,res,next) { req.observe(err); res.end('ok') }
    app.get('/trace', origin, relay, recover)
    app.get('/replace', origin, replace, recover)
    app.get('/repeat', origin, clear, origin, recover)
    app.get('/escape', origin)
    app.get('/forward', origin, relay)
    app.get('/replace-out', origin, replace)
    app.use(outside)
    const loaded = host.createApplication()
    loaded.use(outside)
    for (const path of ['/trace','/replace','/repeat','/escape','/forward','/replace-out']) {
      const reference = await probe(app, path, true)
      const actual = await probe(loaded, path, true)
      console.log(JSON.stringify({mode,versions,path,reference,actual}))
      const errors = reference.events.filter(e => e[0] === 'error').map(e => e[5])
      assert.deepEqual(errors, path === '/repeat' ? ['original','original'] :
        path.startsWith('/replace') ? ['original','replacement'] : ['original'])
      assert.deepEqual(actual,reference)
      const untraced = await probe(loaded, path, false)
      const baseline = await probe(app, path, false)
      console.log(JSON.stringify({mode,path,untraced,baseline}))
      assert.deepEqual(untraced,baseline)
      assert.deepEqual(untraced.events,reference.events.filter(e => e[0] === 'recover'))
    }
  } finally { host.close() }
}
main().catch(error => { console.error(error); process.exitCode=1 })
