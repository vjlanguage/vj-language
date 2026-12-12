'use strict'
const assert = require('node:assert/strict')
const { once } = require('node:events')
const http = require('node:http')
const express = require('express')
const boot = require('..')
const [mode, addon, program, compiler] = process.argv.slice(2)
assert.equal(process.version, 'v26.13.0')
assert.equal(require('express/package.json').version, '5.3.0')

async function exercise(make, child) {
  const parent = make()
  const calls = []
  parent.request.describeRequest = function () {
    calls.push(['request', this.app === child, this.res.req === this])
    return this.method
  }
  Object.defineProperty(child.request, 'label', {
    get() {
      calls.push(['getter', this.app === child])
      return this.url
    }
  })
  child.response.describeResponse = function () {
    calls.push(['response', this.app === child, this.req.res === this])
    return this.statusCode
  }
  parent.use('/child', child)
  parent.get('/child/next', (req, res) => {
    calls.push(['parent', req.app === parent, res.app === parent, 'label' in req, 'describeResponse' in res])
    res.end('restored')
  })
  const rows = []
  for (const [app, path] of [[child, '/probe'], [parent, '/child/probe'], [parent, '/child/next']]) {
    const server = app.listen(0, '127.0.0.1')
    try {
      await once(server, 'listening')
      const [res] = await once(http.get({host:'127.0.0.1', port:server.address().port, path, agent:false}), 'response')
      const chunks = []
      for await (const chunk of res) chunks.push(chunk)
      rows.push([res.statusCode, res.rawHeaders, Buffer.concat(chunks).toString('base64')])
    } finally {
      await new Promise(resolve => server.close(resolve))
    }
  }
  return {rows, calls}
}

async function main() {
  const child = express()
  child.get('/probe', (req, res) => {
    res.setHeader('content-type', 'text/plain')
    res.end([req.label, req.describeRequest(), req.res.describeResponse()].join('|'))
  })
  const reference = await exercise(express, child)
  const host = (mode === 'source' ? boot.loadSource : boot.load)(addon, program, compiler)
  try {
    const actual = await exercise(boot, host.createApplication())
    console.log(JSON.stringify({mode, reference, actual}))
    for (const {rows} of [reference, actual]) {
      for (const [, headers] of rows) {
        for (let i = 0; i < headers.length; i += 2) {
          if (headers[i].toLowerCase() === 'date') headers[i+1] = '<date>'
        }
      }
    }
    assert.deepEqual(actual, reference)
  } finally {
    host.close()
  }
}
main().catch(error => { console.error(error); process.exitCode = 1 })
