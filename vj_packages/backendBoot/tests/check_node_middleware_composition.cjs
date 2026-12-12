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
  return new Promise((resolve, reject) => {
    server.close(error => error ? reject(error) : resolve())
  })
}

function request(address, pathname, body) {
  return new Promise((resolve, reject) => {
    const payload = body === undefined ? null : Buffer.from(body)
    const client = http.request({
      host: address.address,
      port: address.port,
      path: pathname,
      method: payload ? 'POST' : 'GET',
      agent: false,
      headers: payload ? {
        'content-type': 'application/json',
        'content-length': payload.length,
      } : {},
    }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.on('end', () => resolve({
        statusCode: response.statusCode,
        rawHeaders: response.rawHeaders,
        body: Buffer.concat(chunks),
      }))
    })
    client.once('error', reject)
    if (payload) client.write(payload)
    client.end()
  })
}

function normalizedHeaders(rawHeaders) {
  const headers = []
  for (let index = 0; index < rawHeaders.length; index += 2) {
    const name = rawHeaders[index]
    headers.push([name.toLowerCase(), name.toLowerCase() === 'date' ? '<date>' : rawHeaders[index + 1]])
  }
  return headers
}

function sendJson(response, value, statusCode = 200) {
  response.statusCode = statusCode
  response.setHeader('content-type', 'application/json; charset=utf-8')
  response.end(JSON.stringify(value))
}

function installMiddleware(app, { Router, bodyParser, middlewareError }) {
  const syncRouter = Router()
  syncRouter.use((request, _response, next) => {
    request.middlewareTrace = ['sync-router']
    next()
  })
  const variadicTrace = (request, _response, next) => {
    request.middlewareTrace.push('variadic-use')
    next()
  }
  assert.strictEqual(app.use('/interop', [syncRouter], variadicTrace), app,
    'app.use returns the callable app')
  const appRouter = app.router
  assert.equal(typeof appRouter, 'function', 'app.router is a callable Node Router')
  assert.strictEqual(app.router, appRouter, 'app.router identity is stable')
  assert.strictEqual(appRouter.use('/interop', (request, _response, next) => {
    request.middlewareTrace.push('router-use')
    next()
  }), appRouter, 'app.router.use returns the router')

  const jsonParser = bodyParser.json()
  app.use('/interop', (request, response, next) => {
    request.middlewareTrace.push('body-parser-enter')
    let returned = false
    jsonParser(request, response, error => {
      assert.equal(returned, true, 'body-parser callback must run after the npm middleware returns')
      request.middlewareTrace.push('body-parser-callback')
      next(error)
    })
    returned = true
  })

  app.use('/interop/body', (request, response, next) => {
    request.middlewareTrace.push('before-vj')
    request.middlewareTrace.push('after-vj')
    sendJson(response, { trace: request.middlewareTrace, body: request.body })
  })

  app.use('/interop/error', (_request, _response, next) => next(middlewareError))
  app.use((error, request, response, next) => {
    if (!error) return next()
    const forwardedByMiddleware = error === middlewareError
    sendJson(response, {
      name: error.name,
      message: error.message,
      type: error.type || null,
      status: error.status || 500,
      forwardedByMiddleware,
    }, error.status || 500)
  })
}

async function main() {
  const [mode, addonPath, sourcePath, vjpPath, producerPath, modulesPath] = process.argv.slice(2)
  assert.ok(addonPath && sourcePath && vjpPath && producerPath && modulesPath,
    'pass mode, addon, source, VJP, compiler, and pinned node_modules')
  const modules = path.resolve(modulesPath)
  const expressVersion = require(path.join(modules, 'express', 'package.json')).version
  const routerVersion = require(path.join(modules, 'router', 'package.json')).version
  const bodyParserVersion = require(path.join(modules, 'body-parser', 'package.json')).version
  const finalhandlerVersion = require(path.join(modules, 'finalhandler', 'package.json')).version
  assert.equal(expressVersion, '5.3.0')
  assert.equal(routerVersion, '2.3.0')
  assert.equal(bodyParserVersion, '2.4.0')
  assert.equal(finalhandlerVersion, '2.1.1')
  const express = require(path.join(modules, 'express'))
  const Router = require(path.join(modules, 'router'))
  const bodyParser = require(path.join(modules, 'body-parser'))

  const host = mode === 'source'
    ? loadSource(path.resolve(addonPath), path.resolve(sourcePath), path.resolve(producerPath))
    : mode === 'vjp'
      ? load(path.resolve(addonPath), path.resolve(vjpPath), path.resolve(producerPath))
      : null
  assert.ok(host, `unsupported mode: ${mode}`)

  const app = host.createApplication('callableAppNodeFactoryProbe')
  assert.equal(typeof app, 'function', 'VJ application remains a callable Node handler')
  if (typeof app.use !== 'function') host.close()
  assert.equal(typeof app.use, 'function', 'VJ application must accept consumer Node middleware')
  assert.equal(typeof app.router.use, 'function', 'app.router must expose the consumer Router use API')
  const middlewareError = Object.assign(new Error('Node middleware error'), { status: 422, type: 'middleware.forwarded' })
  installMiddleware(app, { Router, bodyParser, middlewareError })
  const childApp = host.createApplication('callableAppNodeFactoryProbe')
  let childMountEventParent
  childApp.once('mount', parent => { childMountEventParent = parent })
  app.use('/mounted', childApp)
  const mountedFallback = (request, response) => sendJson(response, {
    baseUrl: request.baseUrl,
    originalUrl: request.originalUrl,
    url: request.url,
  })
  app.use('/mounted', mountedFallback)
  assert.equal(childApp.mountpath, '/mounted')
  assert.strictEqual(childApp.parent, app)
  assert.strictEqual(childMountEventParent, app)

  const vjServer = http.createServer(app)
  let referenceServer
  try {
    const address = await listen(vjServer)
    const validBody = JSON.stringify({ answer: 42, source: 'body-parser' })
    const vjBody = await request(address, '/interop/body', validBody)
    const vjMalformed = await request(address, '/interop/body', '{ invalid json')
    const vjErrorResponse = await request(address, '/interop/error', JSON.stringify({ failure: true }))
    const vjMountedRoute = await request(address, '/mounted/health')
    const vjMountedFallthrough = await request(address, '/mounted/unmatched-child?source=child')

    const referenceApp = express()
    const referenceError = middlewareError
    const referenceSyncRouter = Router()
    referenceSyncRouter.use((request, _response, next) => {
      request.middlewareTrace = ['sync-router']
      next()
    })
    referenceApp.use('/interop', [referenceSyncRouter, (request, _response, next) => {
      request.middlewareTrace.push('variadic-use')
      next()
    }])
    referenceApp.router.use('/interop', (request, _response, next) => {
      request.middlewareTrace.push('router-use')
      next()
    })
    const referenceJsonParser = bodyParser.json()
    referenceApp.use('/interop', (request, response, next) => {
      request.middlewareTrace.push('body-parser-enter')
      let returned = false
      referenceJsonParser(request, response, error => {
        assert.equal(returned, true, 'reference body-parser callback must run asynchronously')
        request.middlewareTrace.push('body-parser-callback')
        next(error)
      })
      returned = true
    })
    referenceApp.use('/interop/body', (request, response) => {
      request.middlewareTrace.push('before-vj')
      request.middlewareTrace.push('after-vj')
      sendJson(response, { trace: request.middlewareTrace, body: request.body })
    })
    referenceApp.use('/interop/error', (_request, _response, next) => next(referenceError))
    referenceApp.use((error, request, response, next) => {
      if (!error) return next()
      sendJson(response, {
        name: error.name,
        message: error.message,
        type: error.type || null,
        status: error.status || 500,
        forwardedByMiddleware: error === referenceError,
      }, error.status || 500)
    })
    const referenceChild = express()
    referenceChild.get('/health', (_request, response) => {
      response.setHeader('content-type', 'text/plain')
      response.end('node-app-root-ok')
    })
    let referenceMountEventParent
    referenceChild.once('mount', parent => { referenceMountEventParent = parent })
    referenceApp.use('/mounted', referenceChild)
    const referenceMountedFallback = (request, response) => sendJson(response, {
      baseUrl: request.baseUrl,
      originalUrl: request.originalUrl,
      url: request.url,
    })
    referenceApp.use('/mounted', referenceMountedFallback)
    assert.equal(referenceChild.mountpath, '/mounted')
    assert.strictEqual(referenceChild.parent, referenceApp)
    assert.strictEqual(referenceMountEventParent, referenceApp)
    referenceServer = http.createServer(referenceApp)
    const referenceAddress = await listen(referenceServer)
    const referenceBody = await request(referenceAddress, '/interop/body', validBody)
    const referenceMalformed = await request(referenceAddress, '/interop/body', '{ invalid json')
    const referenceErrorResponse = await request(referenceAddress, '/interop/error', JSON.stringify({ failure: true }))
    const referenceMountedRoute = await request(referenceAddress, '/mounted/health')
    const referenceMountedFallthrough = await request(referenceAddress, '/mounted/unmatched-child?source=child')

    assert.equal(vjBody.statusCode, referenceBody.statusCode,
      `${mode}: body response mismatch ${JSON.stringify({ actual: { ...vjBody, body: vjBody.body.toString() }, reference: { ...referenceBody, body: referenceBody.body.toString() } })}`)
    assert.deepEqual(normalizedHeaders(vjBody.rawHeaders), normalizedHeaders(referenceBody.rawHeaders))
    assert.deepEqual(vjBody.body, referenceBody.body)
    assert.equal(vjMalformed.statusCode, referenceMalformed.statusCode)
    assert.deepEqual(normalizedHeaders(vjMalformed.rawHeaders), normalizedHeaders(referenceMalformed.rawHeaders))
    assert.deepEqual(vjMalformed.body, referenceMalformed.body)
    assert.equal(vjErrorResponse.statusCode, referenceErrorResponse.statusCode)
    assert.deepEqual(normalizedHeaders(vjErrorResponse.rawHeaders), normalizedHeaders(referenceErrorResponse.rawHeaders))
    assert.deepEqual(vjErrorResponse.body, referenceErrorResponse.body)
    assert.equal(vjMountedRoute.statusCode, referenceMountedRoute.statusCode)
    assert.deepEqual(normalizedHeaders(vjMountedRoute.rawHeaders), normalizedHeaders(referenceMountedRoute.rawHeaders))
    assert.deepEqual(vjMountedRoute.body, referenceMountedRoute.body)
    assert.equal(vjMountedFallthrough.statusCode, referenceMountedFallthrough.statusCode)
    assert.deepEqual(normalizedHeaders(vjMountedFallthrough.rawHeaders), normalizedHeaders(referenceMountedFallthrough.rawHeaders))
    assert.deepEqual(vjMountedFallthrough.body, referenceMountedFallthrough.body)
    assert.deepEqual(JSON.parse(vjBody.body), {
      trace: ['sync-router', 'variadic-use', 'router-use', 'body-parser-enter', 'body-parser-callback', 'before-vj', 'after-vj'],
      body: JSON.parse(validBody),
    })
    assert.deepEqual(JSON.parse(vjErrorResponse.body), {
      name: 'Error',
      message: 'Node middleware error',
      type: 'middleware.forwarded',
      status: 422,
      forwardedByMiddleware: true,
    })
    process.stdout.write(`${JSON.stringify({
      mode,
      versions: { express: expressVersion, router: routerVersion, bodyParser: bodyParserVersion, finalhandler: finalhandlerVersion },
      comparisons: 5,
      syncMiddleware: 'router 2.3.0 callback; order retained',
      asyncMiddleware: 'body-parser 2.4.0 callback after return',
      errorMiddleware: 'original Node middleware Error identity and status 422 preserved',
      mountedSubApps: 'VJ child app preserves mount metadata and route fallthrough paths',
      mismatches: 0,
    })}\n`)
  } finally {
    if (referenceServer?.listening) await close(referenceServer)
    if (vjServer.listening) await close(vjServer)
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
