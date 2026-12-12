'use strict'
const assert = require('node:assert/strict')
const http = require('node:http')
const { once } = require('node:events')
const [entry, mode, addon, program, compiler] = process.argv.slice(2)
const factory = require(entry)
const express = require('express')
assert.equal(process.version, 'v26.13.0')
assert.equal(require('express/package.json').version, '5.3.0')

async function exercise(make, child, parent) {
  const app = parent || make()
  assert.equal(typeof app, 'function')
  assert.equal(app.router, app.router)
  assert.notEqual(app.router, make().router)
  const sub = make.Router()
  sub.get('/:id', (req, res) => res.end(req.params.id))
  app.use('/sub', sub)
  app.use('/vj', child)
  assert.equal(child.parent, app)
  if (parent) app.use('/vj/next', (req, res) => res.end('parent'))
  else assert.equal(app.get('/vj/next', (req, res) => res.end('parent')), app)
  const listen = parent && make === factory ? app.listen : app.listen.bind(app)
  const server = listen(0, '127.0.0.1')
  try {
    await once(server, 'listening')
    const results = {}
    for (const path of ['/sub/a%20b', '/vj/health', '/vj/next', ...(parent ? [] : ['/missing'])]) {
      const [res] = await once(http.get({host:'127.0.0.1', port:server.address().port, path, agent:false}), 'response')
      const chunks = []
      for await (const chunk of res) chunks.push(chunk)
      results[path] = [res.statusCode, res.rawHeaders, Buffer.concat(chunks).toString('base64')]
    }
    return results
  } finally {
    await new Promise(resolve => server.close(resolve))
  }
}

async function main() {
  const referenceChild = express()
  referenceChild.get('/health', (req, res) => {
    res.setHeader('content-type', 'text/plain')
    res.end('node-app-root-ok')
  })
  const reference = await exercise(express, referenceChild)
  const host = (mode === 'source' ? factory.loadSource : factory.load)(addon, program, compiler)
  try {
    const actual = await exercise(factory, host.createApplication('callableAppNodeFactoryProbe'))
    const parent = host.createApplication('callableAppNodeFactoryProbe')
    const jsChild = factory()
    jsChild.disable('x-powered-by')
    jsChild.get('/health', (req, res) => res.end('reverse'))
    const refChild = express()
    refChild.disable('x-powered-by')
    refChild.get('/health', (req, res) => res.end('reverse'))
    const refParent = express()
    const reverseRef = await exercise(express, refChild, refParent)
    const reverse = await exercise(factory, jsChild, parent)
    console.log(JSON.stringify({mode, reference, actual, reverseRef, reverse}))
    for (const rows of [reference, actual, reverseRef, reverse]) {
      for (const [, headers] of Object.values(rows)) {
        for (let i = 0; i < headers.length; i += 2) {
          if (headers[i].toLowerCase() === 'date') headers[i+1] = '<date>'
        }
      }
    }
    assert.deepEqual(actual, reference)
    assert.deepEqual(reverse, reverseRef)
  } finally {
    host.close()
  }
}
main().catch(error => { console.error(error); process.exitCode = 1 })
