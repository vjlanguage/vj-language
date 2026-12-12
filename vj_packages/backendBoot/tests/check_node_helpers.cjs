'use strict'
const assert = require('node:assert/strict')
const { once } = require('node:events')
const http = require('node:http')
const express = require('express')
const { rateLimit } = require('express-rate-limit')
const boot = require('..')
const [mode, addon, program, compiler] = process.argv.slice(2)
assert.equal(process.version, 'v26.13.0')
assert.equal(require('express/package.json').version, '5.3.0')

async function exercise(app) {
  app.set('query parser', 'extended')
  app.set('etag', 'strong')
  app.set('trust proxy', 'loopback')
  app.use('/limited', rateLimit({ windowMs: 60000, limit: 1, legacyHeaders: false,
    message: { error: 'limited' } }))
  app.use((req, res) => {
    res.status(201).set('X-Test', req.get('Accept')).append('X-Test', req.protocol)
      .vary('Accept').cookie('probe', 'ok', { httpOnly: true }).json({
        query: req.query, ip: req.ip, host: req.hostname, subdomains: req.subdomains,
        accepts: req.accepts('html', 'json'), language: req.acceptsLanguages('en', 'fr'),
        app: req.app === app && res.app === app, locals: Object.getPrototypeOf(res.locals) === null
      })
  })
  const server = app.listen(0, '127.0.0.1')
  const rows = []
  try {
    await once(server, 'listening')
    for (const path of ['/helpers?a[b]=2', '/limited', '/limited']) {
      const [res] = await once(http.get({ host: '127.0.0.1', port: server.address().port,
        agent: false, path, headers: { Host: 'api.example.org', Accept: 'application/json',
          'Accept-Language': 'fr', 'X-Forwarded-Proto': 'https', 'X-Forwarded-For': '192.0.2.1' } }), 'response')
      const chunks = []
      for await (const chunk of res) chunks.push(chunk)
      rows.push([res.statusCode, res.rawHeaders, Buffer.concat(chunks).toString('base64')])
    }
  } finally {
    await new Promise(resolve => server.close(resolve))
  }
  return rows
}

async function poweredBy(app) {
  app.request.describeRequest = () => 'probe'
  app.response.describeResponse = () => 'ok'
  app.disable('x-powered-by')
  const server = app.listen(0, '127.0.0.1')
  const rows = []
  try {
    await once(server, 'listening')
    for (let i = 0; i < 3; i++) {
      if (i === 1) void app.router
      if (i === 2) app.enable('x-powered-by')
      const [res] = await once(http.get({ host: '127.0.0.1', port: server.address().port,
        agent: false, path: '/probe' }), 'response')
      rows.push([res.statusCode, res.headers['x-powered-by'] ?? null])
      res.resume()
      await once(res, 'end')
    }
  } finally {
    await new Promise(resolve => server.close(resolve))
  }
  return rows
}

async function main() {
  const host = (mode === 'source' ? boot.loadSource : boot.load)(addon, program, compiler)
  try {
    const oracle = express()
    oracle.get('/probe', (req, res) => res.end('probe'))
    const settings = [await poweredBy(oracle), await poweredBy(host.createApplication())]
    const reference = await exercise(express())
    const root = await exercise(boot())
    const loaded = await exercise(host.createApplication())
    console.log(JSON.stringify({ mode, reference, root, loaded, settings }))
    assert.deepEqual(reference.map(row => row[0]), [201, 201, 429])
    assert.deepEqual(JSON.parse(Buffer.from(reference[2][2], 'base64')), { error: 'limited' })
    for (const rows of [reference, root, loaded]) {
      for (const [, headers] of rows) {
        for (let i = 0; i < headers.length; i += 2) {
          if (headers[i].toLowerCase() === 'date') headers[i+1] = '<date>'
        }
      }
    }
    assert.deepEqual(settings[1], settings[0])
    assert.deepEqual(root, reference)
    assert.deepEqual(loaded, reference)
  } finally {
    host.close()
  }
}
main().catch(error => { console.error(error); process.exitCode = 1 })
