'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { load, loadSource } = require('../node/index.cjs')

assert.equal(process.version, 'v26.13.0', 'run against the pinned Node version')

function listen(server) {
  return new Promise((resolve, reject) => {
    server.once('error', reject)
    server.listen(0, '127.0.0.1', () => {
      server.removeListener('error', reject)
      resolve(server.address())
    })
  })
}

function close(server) {
  return new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()))
}

function capture(address) {
  return new Promise((resolve, reject) => {
    const request = http.get({ host: address.address, port: address.port, path: '/', agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.on('end', () => resolve({
        statusCode: response.statusCode,
        rawHeaders: response.rawHeaders,
        body: Buffer.concat(chunks),
      }))
    })
    request.once('error', reject)
  })
}

function normalizedHeaders(rawHeaders) {
  const result = []
  for (let index = 0; index < rawHeaders.length; index += 2) {
    const name = rawHeaders[index]
    result.push([name.toLowerCase(), name.toLowerCase() === 'date' ? '<date>' : rawHeaders[index + 1]])
  }
  return result
}

async function main() {
  const [addonPath, mode, inputPath, producerPath, modulesPath] = process.argv.slice(2)
  assert.ok(addonPath && mode && inputPath && producerPath && modulesPath,
    'pass addon, source|vjp, source-or-artifact, producer/compiler, and pinned node_modules paths')
  const addon = path.resolve(addonPath)
  const producer = path.resolve(producerPath)
  const host = mode === 'source'
    ? loadSource(addon, path.resolve(inputPath), producer)
    : mode === 'vjp'
      ? load(addon, path.resolve(inputPath), producer)
      : null
  assert.ok(host, `unsupported mode: ${mode}`)
  const expressPackage = require(path.join(path.resolve(modulesPath), 'express', 'package.json'))
  assert.equal(expressPackage.version, '5.3.0', 'reference must be pinned to Express 5.3.0')
  const express = require(path.join(path.resolve(modulesPath), 'express'))
  const failures = []
  let identityServer
  let vjServer
  let expressServer
  try {
    const requestIdentity = host.middleware('requestIdentity')
    const responseIdentity = host.middleware('responseIdentity')
    const storeRequest = host.middleware('storeRequest')
    const fallbackRequest = { marker: 'stored NodeValue was lost' }
    const readStoredRequest = host.middleware('readStoredRequest', fallbackRequest)
    let originalRequest = null
    let identityRequestCount = 0
    identityServer = http.createServer((request, response) => {
      const requestIndex = identityRequestCount++
      Promise.resolve()
        .then(() => requestIdentity(request, response, undefined))
        .then(requestValue => {
          assert.equal(requestValue, request, `${mode}: original IncomingMessage identity must reach VJ and return unchanged`)
          return responseIdentity(request, response, undefined)
        })
        .then(responseValue => {
          assert.equal(responseValue, response, `${mode}: original ServerResponse identity must reach VJ and return unchanged`)
          return requestIndex === 0
            ? storeRequest(request, response, undefined)
            : readStoredRequest(request, response, undefined)
        })
        .then(storedValue => {
          if (requestIndex === 0) {
            assert.equal(storedValue, request, `${mode}: first request must store its original IncomingMessage`)
            originalRequest = request
            response.end('stored-ok')
            return
          }
          assert.notEqual(request, originalRequest, `${mode}: second request must use a new IncomingMessage`)
          assert.equal(storedValue, originalRequest,
            `${mode}: module-global NodeValue must retain the first IncomingMessage across requests`)
          response.end('identity-ok')
        })
        .catch(error => {
          failures.push(error)
          response.statusCode = 500
          response.end('identity-failed')
        })
    })
    const identityAddress = await listen(identityServer)
    const storedResponse = await capture(identityAddress)
    const identityResponse = await capture(identityAddress)
    assert.deepEqual(failures, [], `${mode}: identity server must not fail`)
    assert.equal(storedResponse.statusCode, 200)
    assert.equal(storedResponse.body.toString(), 'stored-ok')
    assert.equal(identityResponse.statusCode, 200)
    assert.equal(identityResponse.body.toString(), 'identity-ok')
    await close(identityServer)
    identityServer = null

    const middleware = host.middleware('handleNodeRequest', 'method', 'setEncoding', ['utf8'],
      'send', ['node-hosted-vj'])
    assert.equal(typeof middleware, 'function', 'host.middleware must return a callable JavaScript function')
    assert.equal(middleware.length, 3, 'the handler must have Node/Express req, res, next call shape')
    const vjApp = express()
    vjApp.disable('x-powered-by')
    vjApp.use(middleware)
    vjServer = http.createServer(vjApp)
    const vjAddress = await listen(vjServer)
    const vjResponse = await capture(vjAddress)
    await close(vjServer)
    vjServer = null

    const referenceApp = express()
    referenceApp.disable('x-powered-by')
    referenceApp.use((request, response) => {
      request.setEncoding('utf8')
      response.send('node-hosted-vj')
    })
    expressServer = http.createServer(referenceApp)
    const referenceAddress = await listen(expressServer)
    const referenceResponse = await capture(referenceAddress)
    await close(expressServer)
    expressServer = null

    assert.equal(vjResponse.statusCode, referenceResponse.statusCode, `${mode}: status must match Express`)
    assert.deepEqual(normalizedHeaders(vjResponse.rawHeaders), normalizedHeaders(referenceResponse.rawHeaders),
      `${mode}: ordered raw headers must match Express after Date normalization`)
    assert.deepEqual(vjResponse.body, referenceResponse.body, `${mode}: response bytes must match Express`)
    assert.equal(vjResponse.body.toString(), 'node-hosted-vj')
    process.stdout.write(`${JSON.stringify({
      mode,
      expressVersion: expressPackage.version,
      vj: { statusCode: vjResponse.statusCode, rawHeaders: vjResponse.rawHeaders,
        normalizedHeaders: normalizedHeaders(vjResponse.rawHeaders), bodyBase64: vjResponse.body.toString('base64') },
      express: { statusCode: referenceResponse.statusCode, rawHeaders: referenceResponse.rawHeaders,
        normalizedHeaders: normalizedHeaders(referenceResponse.rawHeaders), bodyBase64: referenceResponse.body.toString('base64') },
      identities: { request: 'strict-equal', response: 'strict-equal' },
      moduleGlobalRequest: 'strict-equal-after-first-response-completed',
      eventLoop: 'Node server remained live through awaited VJ host effects',
    })}\n`)
    process.stdout.write(`${mode}: callable 3-argument Node middleware, original request/response identity, inherited Node methods, and Express wire output passed\n`)
  } finally {
    if (identityServer?.listening) await close(identityServer)
    if (vjServer?.listening) await close(vjServer)
    if (expressServer?.listening) await close(expressServer)
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
