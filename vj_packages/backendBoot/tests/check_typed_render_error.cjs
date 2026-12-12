'use strict'
const assert = require('node:assert/strict')
const http = require('node:http')
const { once } = require('node:events')
const path = require('node:path')
const express = require('express')
const boot = require('..')
const [mode, addon, input, compiler, , views] = process.argv.slice(2)
assert.equal(process.version, 'v26.13.0')
assert.equal(require('express/package.json').version, '5.3.0')
process.env.VJ_NODE_TEMPLATE_VIEW_ROOT = path.resolve(views)
async function exercise(app) {
  const rows = []
  for (const options of [{ fail: true }, {}, { invalid: true }, { custom: true }, { fail: true }]) {
    rows.push(await new Promise(resolve => {
      app.render('first', options, (err, html) => {
        resolve(err ? {
          native: err instanceof Error, typed: err instanceof TypeError, prototype: Object.getPrototypeOf(err) === Error.prototype,
          name: err.name, message: err.message, status: err.status, string: String(err),
          own: Object.keys(err), messageDescriptor: Object.getOwnPropertyDescriptor(err, 'message'),
          stack: err.stack?.startsWith(String(err) + '\n'), htmlAbsent: html === undefined
        } : { html })
      })
    }))
  }
  return rows
}
async function tcp(app) {
  app.use((req, res) => res.render('first', { fail: true }))
  app.use((err, req, res, next) => {
    res.status(err.status || 500).json({ native: err instanceof Error, text: String(err) })
  })
  const server = app.listen(0, '127.0.0.1')
  try {
    await once(server, 'listening')
    const [res] = await once(http.get({ host: '127.0.0.1', port: server.address().port, agent: false }), 'response')
    const chunks = []
    for await (const chunk of res) chunks.push(chunk)
    return { status: res.statusCode, headers: res.rawHeaders, body: Buffer.concat(chunks).toString() }
  } finally {
    await new Promise(resolve => server.close(resolve))
  }
}
async function main() {
  const app = express().set('views', process.env.VJ_NODE_TEMPLATE_VIEW_ROOT).set('view engine', 'vj-template-fixture')
  app.engine('vj-template-fixture', (_file, options, done) => {
    if (options.invalid) return done(new TypeError('invalid locals'))
    if (options.custom) return done(Object.assign(new TypeError('custom locals'), { name: 'ViewError' }))
    if (options.fail) return done(Object.assign(new Error('typed engine failure'), { status: 422 }))
    done(null, 'typed success')
  })
  const host = (mode === 'source' ? boot.loadSource : boot.load)(addon, input, compiler)
  try {
    const reference = await exercise(app)
    const loaded = host.createApplication('typedEngineFactory')
    const actual = await exercise(loaded)
    const wire = [await tcp(app), await tcp(loaded)]
    console.log(JSON.stringify({ mode, reference, actual, wire }))
    assert.equal(wire[0].status, 422)
    for (const { headers } of wire) {
      for (let i = 0; i < headers.length; i += 2) {
        if (headers[i].toLowerCase() === 'date') headers[i+1] = '<date>'
      }
    }
    assert.deepEqual(wire[1], wire[0])
    assert.deepEqual(actual, reference)
  } finally {
    host.close()
  }
}
main().catch(error => { console.error(error); process.exitCode = 1 })
