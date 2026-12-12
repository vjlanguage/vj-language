'use strict'
const assert = require('node:assert/strict')
const http = require('node:http')
const { once } = require('node:events')
const express = require('express')
const boot = require('..')
const mode = process.argv[2]
const [addon, program, compiler] = process.argv.slice(3).map(file => require('node:path').resolve(file))
assert.equal(process.version, 'v26.13.0')
assert.equal(require('express/package.json').version, '5.3.0')

async function exercise(host, abort) {
  const events = []
  const results = []
  let response
  let request
  let socket
  const closed = Promise.withResolvers()
  function listener(name) {
    return function (value) {
      events.push([name, this === response, value === token])
      if (name === 'close') closed.resolve()
    }
  }
  const token = {}
  const first = listener('first')
  const second = listener('second')
  const steps = []
  function step(method, ...args) {
    steps.push({method, args, report(value) {
      if (value === response) value = 'response'
      if (method === 'eventNames') value = value.includes('custom')
      if (method === 'listeners' || method === 'rawListeners') {
        value = value.map(fn => fn === first ? 'first' : fn === second ? 'second' :
          fn.listener === first ? 'once-first' : 'unknown')
      }
      results.push([method, value])
    }})
  }
  step('setMaxListeners', 30)
  step('getMaxListeners')
  step('on', 'finish', listener('finish'))
  step('once', 'close', listener('close'))
  step('on', 'prefinish', listener('prefinish'))
  step('once', 'error', listener('error'))
  step('emit', 'error', token)
  step('addListener', 'custom', second)
  step('prependOnceListener', 'custom', first)
  step('eventNames')
  step('rawListeners', 'custom')
  step('listeners', 'custom')
  step('emit', 'custom', token)
  step('listenerCount', 'custom')
  function snapshot() {
    step('socket')
    steps.at(-1).report = value => {
      assert.equal(value, socket)
      results.push(['socket', value === response.req.socket, value.timeout])
    }
    for (const field of [
      'req', 'connection', 'statusCode', 'statusMessage', 'headersSent', 'sendDate',
      'strictContentLength', 'finished', 'destroyed', 'closed', 'writable', 'errored',
      'writableEnded', 'writableFinished', 'writableCorked', 'writableHighWaterMark',
      'writableLength', 'writableNeedDrain', 'writableObjectMode', 'chunkedEncoding',
      'shouldKeepAlive', 'useChunkedEncodingByDefault',
    ]) {
      step('field', field)
      steps.at(-1).report = value => {
        assert.strictEqual(value, response[field], field)
        if (field === 'req') value = value.res === response
        if (field === 'connection') value = value === socket
        results.push([field, typeof value, value])
      }
    }
  }
  if (abort === 'timeout') {
    snapshot()
    const expired = Promise.withResolvers()
    step('timeout', function () {
      events.push(['timeout', this === response, this.socket === socket, socket.timeout])
      expired.resolve()
    })
    steps.at(-1).report = async value => {
      assert.equal(value, response)
      assert.equal(socket.timeout, 120)
      await expired.promise
    }
    step('cancelTimeout')
    steps.at(-1).report = value => {
      assert.equal(value, response)
      assert.equal(socket.timeout, 0)
      response.statusCode = 202
      response.statusMessage = 'Queued'
      response.sendDate = false
      response.strictContentLength = true
    }
    snapshot()
  }
  step('prependListener', 'custom', first)
  step('emit', 'custom', token)
  step('off', 'custom', first)
  step('removeListener', 'custom', second)
  step('emit', 'custom')
  step('on', 'custom', first)
  step('removeAllListeners', 'custom')
  step('listenerCount', 'custom')
  if (abort === 'flow') {
    snapshot()
    const source = new (require('node:stream').PassThrough)()
    const drained = Promise.withResolvers()
    step('on', 'pipe', function (stream) { events.push(['pipe', this === response, stream === source]) })
    step('on', 'unpipe', function (stream) { events.push(['unpipe', this === response, stream === source]) })
    step('once', 'drain', function () {
      events.push(['drain', this === response])
      drained.resolve()
    })
    step('listenerCount', 'pipe')
    steps.at(-1).report = value => {
      results.push(['listenerCount', value])
      source.pipe(response, { end: false })
      source.unpipe(response)
    }
    step('write', Buffer.alloc(131072, 65))
    steps.at(-1).report = async value => {
      assert.equal(value, false)
      results.push(['write', value])
      await drained.promise
    }
    snapshot()
  }
  if (abort === 'cork') {
    const drained = Promise.withResolvers()
    step('once', 'drain', function () {
      events.push(['drain', this === response, this.writableNeedDrain])
      drained.resolve()
    })
    const callback = name => error => events.push([name, error?.code ?? null])
    step('cork')
    step('cork')
    step('write', 'café', 'latin1', callback('small'))
    snapshot()
    step('write', new Uint8Array(131072).fill(254), callback('large'))
    snapshot()
    step('uncork')
    snapshot()
    step('uncork')
    steps.at(-1).report = async value => {
      assert.equal(value, undefined)
      await drained.promise
    }
    snapshot()
    step('end', Buffer.from([0, 255]), callback('end'))
  }
  if (abort === 'server') step('destroy')
  if (abort === 'peer') {
    steps.at(-1).report = async value => {
      results.push(['listenerCount', value])
      request.destroy()
      await closed.promise
    }
  }
  let app
  if (host) {
    await host.invoke('configure', steps)
    app = host.createApplication()
  } else {
    app = express()
    app.get('/events', async (req, res) => {
      for (const {method, args, report} of steps) {
        switch (method) {
          case 'socket': report(res.socket); break
          case 'field': report(res[args[0]]); break
          case 'timeout': await report(res.setTimeout(120, args[0])); break
          case 'cancelTimeout': await report(res.setTimeout(0)); break
          default: {
            const pending = report(res[method](...args))
            if (pending) await pending
          }
        }
      }
      if (abort === 'timeout') {
        res.setHeader('Content-Length', '4')
        res.end('done')
      } else if (abort === 'flow') res.end('done')
      else if (abort !== 'peer' && abort !== 'cork') res.send('done')
    })
  }
  let endCalls = 0
  let fallthrough = 0
  if (abort === 'cork') app.use((req, res, next) => { fallthrough++; next() })
  const server = app.listen(0, '127.0.0.1')
  server.once('connection', accepted => { socket = accepted })
  server.prependListener('request', (req, res) => {
    response = res
    if (abort === 'cork') {
      const end = res.end
      res.end = function (...args) {
        endCalls++
        return Reflect.apply(end, this, args)
      }
    }
  })
  try {
    await once(server, 'listening')
    const path = ['flow', 'timeout', 'cork'].includes(abort) ? '/events?' + abort : '/events'
    request = http.get({host:'127.0.0.1',port:server.address().port,path,agent:false})
    let wire
    try {
      const [res] = await once(request, 'response')
      const chunks = []
      for await (const chunk of res) chunks.push(chunk)
      wire = [res.statusCode, res.rawHeaders, Buffer.concat(chunks).toString('hex')]
    } catch (error) {
      if (!['peer', 'server'].includes(abort) || error.code !== 'ECONNRESET') throw error
      wire = error.code
    }
    await closed.promise
    if (abort === 'cork') {
      assert.equal(endCalls, 1)
      assert.equal(fallthrough, 0)
    }
    return {events, results, wire, endCalls, fallthrough}
  } finally {
    await new Promise(resolve => server.close(resolve))
  }
}

async function main() {
  const host = (mode === 'source' ? boot.loadSource : boot.load)(addon, program, compiler)
  try {
    for (const abort of [false, 'server', 'peer', 'timeout', 'flow', 'cork']) {
      const reference = await exercise(null, abort)
      const actual = await exercise(host, abort)
      const methods = Object.getOwnPropertyNames(require('node:events').prototype)
        .filter(key => key !== 'constructor' && typeof require('node:events').prototype[key] === 'function')
      for (const method of methods) assert.ok(actual.results.some(([name]) => name === method), method)
      console.log(JSON.stringify({mode,abort,reference,actual}))
      for (const {wire} of [reference,actual]) {
        if (Array.isArray(wire)) {
          const headers = wire[1]
          for (let i=0;i<headers.length;i+=2) if (headers[i].toLowerCase()==='date') headers[i+1]='<date>'
        }
      }
      assert.deepEqual(actual, reference)
    }
  } finally { host.close() }
}
const timer = setTimeout(() => process.exit(2), 10000)
main().catch(error => { console.error(error); process.exitCode = 1 }).finally(() => clearTimeout(timer))
