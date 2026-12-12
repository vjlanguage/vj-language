'use strict'
const assert = require('node:assert/strict')
const http = require('node:http')
const { once, EventEmitter } = require('node:events')
const { Readable, PassThrough } = require('node:stream')
const express = require('express')
const boot = require('..')
const mode = process.argv[2]
const [addon, program, compiler] = process.argv.slice(3).map(file => require('node:path').resolve(file))
assert.equal(process.version, 'v26.13.0')
assert.equal(require('express/package.json').version, '5.3.0')
const methods = Object.getOwnPropertyNames(Readable.prototype).filter(key =>
  !key.startsWith('_') && key !== 'constructor' && typeof Object.getOwnPropertyDescriptor(Readable.prototype,key).value === 'function')
const fields = Object.getOwnPropertyNames(Readable.prototype).filter(key =>
  Object.getOwnPropertyDescriptor(Readable.prototype,key).get)
const scenarios = ['flow','pull','pipe','wrap','iterator',Symbol.asyncIterator,'compose',
  'drop','filter','flatMap','map','take','every','forEach','reduce','toArray','some','find',
  'destroy', Symbol.asyncDispose]

async function run(host, name) {
  const steps = [], results = [], events = []
  const done = Promise.withResolvers()
  let incoming, client
  function op(key, args, observe = value => value === incoming ? 'self' : value) {
    steps.push({key,args,report(value) {
      const result = observe(value)
      if (result instanceof Promise) return result.then(v => results.push([String(key),v]))
      results.push([String(key),result])
    }})
  }
  function snapshot() {
    for (const key of fields) op(key, null, value => key === 'readableBuffer' ? value.length : value)
  }
  const record = event => function (data) {
    events.push([event,this === incoming,event === 'data' ? data.toString() : data?.code])
    if (event === 'end' || event === 'close') done.resolve()
  }
  const consume = async stream => {
    const chunks = []
    for await (const chunk of stream) chunks.push(chunk.toString())
    return chunks
  }
  const release = () => { client.end('abc') }
  op('on',['end',record('end')])
  op('on',['close',record('close')])
  op('on',['error',record('error')])
  op('on',['aborted',record('aborted')])
  snapshot()
  op('setEncoding',['utf8'])
  if (name === 'flow') {
    const unused = record('unused')
    op('setMaxListeners',[25])
    op('getMaxListeners',[])
    op('prependListener',['probe',unused])
    op('prependOnceListener',['probe',record('once')])
    op('eventNames',[], names => names.includes('probe'))
    op('listeners',['probe'], list => list.map(fn => fn === unused))
    op('rawListeners',['probe'], list => list.map(fn => typeof fn.listener))
    op('emit',['probe'])
    op('listenerCount',['probe'])
    op('removeAllListeners',['probe'])
    op('addListener',['unused',unused])
    op('off',['unused',unused])
    op('emit',['unused'])
    op('on',['unused',unused])
    op('removeListener',['unused',unused])
    op('emit',['unused'])
    op('on',['unused',unused])
    op('removeAllListeners',['unused'])
    op('emit',['unused'])
    for (const key of ['pause','resume','data']) op('on',[key,record(key)])
    op('pause',[])
    op('isPaused',[])
    op('resume',[], async value => { release(); await done.promise; return value === incoming })
  } else if (name === 'pull') {
    const ready = Promise.withResolvers()
    op('once',['readable',function () { events.push(['readable',this === incoming]); ready.resolve() }],
      async () => { release(); await ready.promise })
    op('read',[1])
    op('unshift',['a'])
    op('read',[])
    op('read',[0])
    op('resume',[], () => done.promise)
  } else if (name === 'pipe') {
    const detached = new PassThrough()
    detached.on('unpipe', source => events.push(['unpipe',source === incoming]))
    op('pipe',[detached], value => value === detached)
    op('unpipe',[detached])
    const sink = new PassThrough()
    op('pipe',[sink],async value => {
      assert.equal(value,sink)
      release()
      const chunks = await consume(value)
      assert.equal(detached.readableLength,0)
      detached.destroy()
      return chunks
    })
  } else if (name === 'wrap') {
    const old = new EventEmitter()
    op('wrap',[old], value => { old.emit('data',Buffer.from('w')); return value === incoming })
    op('read',[1])
    op('push',['x'])
    op('read',[1])
    op('resume',[], () => { release(); return done.promise })
  } else if (name === 'destroy' || name === Symbol.asyncDispose) {
    op(name,[],async value => { await done.promise; return value === incoming })
  } else {
    const args = {
      compose:[async function* (source) { for await (const chunk of source) yield chunk.toUpperCase() }],
      drop:[1], take:[1], filter:[value => value === 'abc'], flatMap:[value => [value,'!']],
      map:[value => value.toUpperCase()], every:[value => value.length === 3],
      forEach:[value => { events.push(['each',value]) }], reduce:[(a,b) => a+b,'>'],
      some:[value => value === 'abc'], find:[value => value === 'abc'],
    }
    op('isPaused',[], value => { release(); return value })
    op(name,args[name] || [], value => value?.[Symbol.asyncIterator] ? consume(value) : value)
  }
  snapshot()
  const app = host ? host.createApplication() : express()
  if (host) await host.invoke('configure', steps)
  else app.post('/read', async (req,res) => {
    for (const {key,args,report} of steps) {
      let value = args ? req[key](...args) : req[key]
      if (value instanceof Promise) value = await value
      const pending = report(value)
      if (pending) await pending
    }
    res.send('done')
  })
  const server = app.listen(0,'127.0.0.1')
  server.prependListener('request', req => { incoming = req })
  try {
    await once(server,'listening')
    client = http.request({host:'127.0.0.1',port:server.address().port,path:'/read',method:'POST',
      agent:false,headers:{'content-length':3}})
    client.flushHeaders()
    let wire
    try {
      const [res] = await once(client,'response')
      const chunks = []
      for await (const chunk of res) chunks.push(chunk)
      wire = [res.statusCode,res.rawHeaders,Buffer.concat(chunks).toString('hex')]
    } catch (error) {
      if ((name !== 'destroy' && name !== Symbol.asyncDispose) || error.code !== 'ECONNRESET') throw error
      wire = error.code
    }
    await done.promise
    return {results,events,wire}
  } finally {
    client?.destroy()
    await new Promise(resolve => server.close(resolve))
  }
}

async function main() {
  const host = (mode === 'source' ? boot.loadSource : boot.load)(addon,program,compiler)
  const covered = new Set()
  try {
    for (const name of scenarios) {
      console.error(String(name))
      const reference = await run(null,name)
      console.error('reference complete')
      const actual = await run(host,name)
      console.log(JSON.stringify({mode,name:String(name),reference,actual}))
      for (const {wire} of [actual,reference]) if (Array.isArray(wire)) {
        assert.equal(wire[0],200)
        for (let i=0;i<wire[1].length;i+=2) if (wire[1][i].toLowerCase()==='date') wire[1][i+1]='<date>'
      }
      assert.deepEqual(actual,reference)
      for (const [key] of actual.results) covered.add(key)
    }
    const emitter = Object.getOwnPropertyNames(EventEmitter.prototype)
      .filter(key => key !== 'constructor' && typeof EventEmitter.prototype[key] === 'function')
    assert.deepEqual([...methods,...fields,...emitter,'Symbol(Symbol.asyncIterator)','Symbol(Symbol.asyncDispose)']
      .filter(key => !covered.has(key)),[])
  } finally { host.close() }
}
const timer = setTimeout(() => process.exit(2),15000)
main().catch(error => { console.error(error); process.exitCode=1 }).finally(() => clearTimeout(timer))
