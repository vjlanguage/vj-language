'use strict'
const assert = require('node:assert/strict')
const http = require('node:http')
const { once } = require('node:events')
const boot = require('..')
const express = require('express')
const [mode, addon, input, compiler] = process.argv.slice(2)
assert.equal(process.version, 'v26.13.0')
assert.equal(require('express/package.json').version, '5.3.0')
async function exercise(app) {
  const server = app.listen(0, '127.0.0.1')
  const rows = []
  try {
    await once(server, 'listening')
    for (const path of ['/default', '/alternative', '/global', '/explicit', '/dynamic', '/dynamic-rest']) {
      const [res] = await once(http.get({ host: '127.0.0.1', port: server.address().port, path, agent: false }), 'response')
      const chunks = []
      for await (const chunk of res) chunks.push(chunk)
      rows.push([res.statusCode, res.rawHeaders, Buffer.concat(chunks).toString('base64')])
    }
  } finally {
    await new Promise(resolve => server.close(resolve))
  }
  return rows
}
async function main() {
  const register = (app, path = '/default') => app.get(path, (req, res) => res.end('registered'))
  const alternative = (app, path = '/alternative') => app.get(path, (req, res) => res.end('registered'))
  const globalInstall = (app, path = '/global') => app.get(path, (req, res) => res.end('registered'))
  const app = alternative(globalInstall(alternative(register(express()))), '/explicit')
  const dynamicPath = callback => callback('/', 'dynamic')
  alternative(app, dynamicPath((prefix, suffix) => prefix + suffix))
  alternative(app, dynamicPath((prefix, ...values) => prefix + values[0] + '-rest'))
  const reference = await exercise(app)
  assert.deepEqual(reference.map(row => row[0]), [200, 200, 200, 200, 200, 200])
  const host = (mode === 'source' ? boot.loadSource : boot.load)(addon, input, compiler)
  try {
    const actual = await exercise(host.createApplication())
    console.log(JSON.stringify({ mode, reference, actual }))
    for (const rows of [reference, actual]) {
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
