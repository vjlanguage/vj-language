'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { load, loadSource } = require('../node/index.cjs')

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

function request(address, pathname) {
  return new Promise((resolve, reject) => {
    const client = http.get({ host: address.address, port: address.port, path: pathname, agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.on('end', () => resolve({
        statusCode: response.statusCode,
        rawHeaders: response.rawHeaders,
        body: Buffer.concat(chunks),
      }))
    })
    client.setTimeout(5000, () => client.destroy(new Error('finalhandler response timed out')))
    client.once('error', reject)
  })
}

async function main() {
  const [addonPath, mode, inputPath, producerPath, modulesPath] = process.argv.slice(2)
  assert.ok(addonPath && mode && inputPath && producerPath && modulesPath,
    'pass addon, express|source|vjp, source-or-artifact, producer/compiler, and pinned node_modules')
  assert.equal(process.version, 'v26.13.0', 'run against pinned Node 26.13.0')

  const modules = path.resolve(modulesPath)
  const expressPackage = require(path.join(modules, 'express', 'package.json'))
  const finalhandlerPackage = require(path.join(modules, 'finalhandler', 'package.json'))
  assert.equal(expressPackage.version, '5.3.0')
  assert.equal(finalhandlerPackage.version, '2.1.1')
  const express = require(path.join(modules, 'express'))
  let host
  if (mode === 'source') {
    host = loadSource(path.resolve(addonPath), path.resolve(inputPath), path.resolve(producerPath))
  } else if (mode === 'vjp') {
    host = load(path.resolve(addonPath), path.resolve(inputPath), path.resolve(producerPath))
  } else {
    assert.equal(mode, 'express', 'mode must be express, source, or vjp')
  }

  const syncReturnValues = []
  if (host) {
    for (const [name, expected, type] of [
      ['syncVoid', undefined, 'undefined'],
      ['syncBoolean', true, 'boolean'],
      ['syncInteger', 42, 'number'],
      ['syncFloat', 3.5, 'number'],
      ['syncString', 'node-host-sync-string', 'string'],
    ]) {
      const value = await host.invoke(name)
      assert.equal(typeof value, type, `${name} must preserve its JavaScript type`)
      assert.equal(value, expected, `${name} must preserve its JavaScript value`)
      syncReturnValues.push({ name, type: typeof value, value: value === undefined ? null : value })
    }
  }

  const scenarios = [
    {
      name: 'status-priority',
      path: '/node-error/status-priority',
      status: 422,
      statusCode: 409,
      expectedStatus: 422,
      expectedMessage: 'Unprocessable Entity',
    },
    {
      name: 'status-code-fallback',
      path: '/node-error/status-code-fallback',
      status: 200,
      statusCode: 409,
      expectedStatus: 409,
      expectedMessage: 'Conflict',
    },
    {
      name: 'next-error',
      path: '/node-error/next-forwarded',
      status: 503,
      statusCode: 400,
      expectedStatus: 503,
      expectedMessage: 'Service Unavailable',
      forwardWithNext: true,
    },
    {
      name: 'sync-throw',
      path: '/node-error/sync-throw',
      status: 418,
      statusCode: 503,
      expectedStatus: 418,
      expectedMessage: 'I&#39;m a Teapot',
      synchronousThrow: true,
    },
  ].map(scenario => ({
    ...scenario,
    error: Object.assign(new Error(`hidden production error ${scenario.name}`), {
      status: scenario.status,
      statusCode: scenario.statusCode,
      headers: { 'X-Error-Source': 'native-node', 'Retry-After': '7' },
    }),
  }))
  const errorsByPath = new Map(scenarios.map(scenario => [scenario.path, scenario.error]))
  const seenErrors = []
  const secondMiddlewareErrors = []
  const errorMiddlewareOrder = []
  const errorMiddlewareSideEffects = []
  const vjMiddlewarePromises = []
  const observeVjMiddleware = result => {
    if (mode !== 'express' && result && typeof result.then === 'function') {
      vjMiddlewarePromises.push(Promise.resolve(result).then(() => undefined, () => undefined))
    }
    return result
  }
  let syncMiddlewareReturned = false
  let syncErrorForwardedBeforeMiddlewareReturn = null
  const app = express()
  app.set('env', 'production')
  app.use((req, res, next) => {
    req.fail = function fail() {
      if (req.url === '/node-error/recovery') {
        res.end('recovered')
        return undefined
      }
      throw errorsByPath.get(req.url)
    }
    next()
  })
  const throwMiddleware = mode === 'express'
    ? async req => req.fail()
    : host.middleware('invokeRequestMethod', 'fail', [])
  const nextMiddlewares = new Map(scenarios.filter(scenario => scenario.forwardWithNext).map(scenario => [
    scenario.path,
    mode === 'express'
      ? (req, res, next) => next(scenario.error)
      : host.middleware('forwardRequestError', [scenario.error]),
  ]))
  const synchronousThrowMiddlewares = new Map(scenarios.filter(scenario => scenario.synchronousThrow).map(scenario => [
    scenario.path,
    mode === 'express'
      ? function synchronousErrorMiddleware() { throw scenario.error }
      : host.middleware('throwRequestError', scenario.error),
  ]))
  app.use((req, res, next) => {
    const synchronousThrowMiddleware = synchronousThrowMiddlewares.get(req.url)
    if (synchronousThrowMiddleware) {
      const result = synchronousThrowMiddleware(req, res, next)
      syncMiddlewareReturned = true
      return result
    }
    const nextMiddleware = nextMiddlewares.get(req.url)
    if (nextMiddleware) {
      return observeVjMiddleware(nextMiddleware(req, res, next))
    }
    return observeVjMiddleware(throwMiddleware(req, res, next))
  })
  app.use((received, req, res, next) => {
    seenErrors.push(received)
    errorMiddlewareSideEffects.push(`first:${req.url}:${received.message}`)
    if (req.url === '/node-error/sync-throw') {
      syncErrorForwardedBeforeMiddlewareReturn = !syncMiddlewareReturned
    }
    errorMiddlewareOrder.push(`first:${req.url}`)
    next(received)
  })
  app.use((received, req, res, next) => {
    errorMiddlewareOrder.push(`second:${req.url}`)
    errorMiddlewareSideEffects.push(`second:${req.url}:${received.message}`)
    secondMiddlewareErrors.push(received)
    next(received)
  })

  const server = http.createServer(app)
  const responses = []
  let recoveryResponse
  try {
    const address = await listen(server)
    for (const scenario of scenarios) {
      responses.push({ ...scenario, response: await request(address, scenario.path) })
    }
    recoveryResponse = await request(address, '/node-error/recovery')
    await Promise.all(vjMiddlewarePromises)
  } finally {
    await close(server)
    if (host) host.close()
  }

  assert.equal(seenErrors.length, scenarios.length, 'Express must receive each forwarded middleware error once')
  assert.deepEqual(errorMiddlewareOrder, scenarios.flatMap(scenario => [
    `first:${scenario.path}`,
    `second:${scenario.path}`,
  ]), 'Express must preserve error-middleware registration order')
  assert.deepEqual(secondMiddlewareErrors, scenarios.map(scenario => scenario.error),
    'the second error middleware must receive each original Error in order')
  assert.deepEqual(errorMiddlewareSideEffects, scenarios.flatMap(scenario => [
    `first:${scenario.path}:${scenario.error.message}`,
    `second:${scenario.path}:${scenario.error.message}`,
  ]), 'both error middleware side effects must run exactly once in registration order')
  assert.equal(syncErrorForwardedBeforeMiddlewareReturn, true,
    'a synchronous middleware throw must enter Express error middleware before the middleware returns')
  assert.equal(recoveryResponse.statusCode, 200, 'the host must remain usable after a synchronous VJ throw')
  assert.equal(recoveryResponse.body.toString(), 'recovered', 'the request after a synchronous VJ throw must complete')
  for (let index = 0; index < scenarios.length; index++) {
    const scenario = scenarios[index]
    const result = responses[index].response
    assert.strictEqual(seenErrors[index], scenario.error, `${scenario.name} must preserve original Error identity`)
    assert.equal(result.statusCode, scenario.expectedStatus, `${scenario.name} must select the expected status`)
    assert.equal(result.rawHeaders.includes('X-Error-Source'), true)
    assert.equal(result.rawHeaders.includes('native-node'), true)
    assert.equal(result.rawHeaders.includes('Retry-After'), true)
    assert.equal(result.rawHeaders.includes('7'), true)
    assert.equal(result.body.includes(Buffer.from(scenario.expectedMessage)), true)
    assert.equal(result.body.includes(Buffer.from(scenario.error.message)), false,
      'production finalhandler must hide the Error stack/message')
  }

  process.stdout.write(`${JSON.stringify({
    mode,
    nodeVersion: process.version,
    expressVersion: expressPackage.version,
    finalhandlerVersion: finalhandlerPackage.version,
    errorMiddlewareCalls: seenErrors.length,
    errorIdentities: scenarios.map(scenario => seenErrors.includes(scenario.error)),
    secondErrorIdentities: scenarios.map(scenario => secondMiddlewareErrors.includes(scenario.error)),
    errorMiddlewareOrder,
    errorMiddlewareSideEffects,
    syncErrorForwardedBeforeMiddlewareReturn,
    syncReturnValues: host ? syncReturnValues : null,
    recoveryResponse: {
      statusCode: recoveryResponse.statusCode,
      rawHeaders: recoveryResponse.rawHeaders,
      bodyBase64: recoveryResponse.body.toString('base64'),
      bodyBytes: recoveryResponse.body.length,
    },
    responses: responses.map(({ name, status, statusCode, expectedStatus, response }) => ({
      caseName: name,
      errorStatus: status,
      errorStatusCode: statusCode,
      statusCode: response.statusCode,
      rawHeaders: response.rawHeaders,
      bodyBase64: response.body.toString('base64'),
      bodyBytes: response.body.length,
      expectedStatus,
    })),
    assertions: host ? 53 : 44,
  })}\n`)
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
