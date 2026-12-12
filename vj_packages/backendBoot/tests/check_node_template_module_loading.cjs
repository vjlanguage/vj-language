'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { format } = require('node:util')

const consoleErrors = []
const consoleErrorValues = []
const sideEffectOrder = []
const originalConsoleError = console.error
console.error = (...values) => {
  consoleErrors.push(format(...values))
  if (values[0] instanceof Error && values[0].message === 'fixture template failure') {
    consoleErrorValues.push(values[0])
    sideEffectOrder.push('console.error')
  }
  return Reflect.apply(originalConsoleError, console, values)
}
const unhandledRejections = []
const uncaughtExceptions = []
const onUnhandledRejection = reason => unhandledRejections.push(reason)
const onUncaughtExceptionMonitor = (error, origin) => uncaughtExceptions.push({ error, origin })
process.on('unhandledRejection', onUnhandledRejection)
process.on('uncaughtExceptionMonitor', onUncaughtExceptionMonitor)

const [mode, addonPath, inputPath, executablePath, expressPackagePath, viewRoot] = process.argv.slice(2)
assert.ok(mode && addonPath && inputPath && executablePath && expressPackagePath && viewRoot,
  'expected mode, addon, VJ input, compiler, pinned Express package, and view root')

process.env.NODE_ENV = 'production'
process.env.VJ_NODE_TEMPLATE_VIEW_ROOT = path.resolve(viewRoot)

const originalServerResponseEmit = http.ServerResponse.prototype.emit
http.ServerResponse.prototype.emit = function emit(event, ...values) {
  if (event === 'finish' && ['/failure', '/failure-fraction'].includes(this.req?.url)) {
    sideEffectOrder.push(`finish:${this.req.url}`)
  }
  return Reflect.apply(originalServerResponseEmit, this, [event, ...values])
}

const expressRequire = createRequire(path.resolve(expressPackagePath))
const express = expressRequire('express')
const fixture = require('vj-template-fixture')
const { load, loadSource } = require(path.resolve('vj_packages/backendBoot/node/index.cjs'))
const host = mode === 'source'
  ? loadSource(addonPath, inputPath, executablePath)
  : mode === 'vjp'
    ? load(addonPath, inputPath, executablePath)
    : null
assert.ok(host, `unsupported mode: ${mode}`)

function listen(server) {
  return new Promise((resolve, reject) => {
    server.once('error', reject)
    server.listen(0, '127.0.0.1', () => resolve(server.address().port))
  })
}

function close(server) {
  return new Promise((resolve, reject) => {
    server.close(error => error ? reject(error) : resolve())
    server.closeIdleConnections?.()
  })
}

function collect(port, requestPath) {
  return new Promise((resolve, reject) => {
    const request = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        rawHeaders: response.rawHeaders,
        body: Buffer.concat(chunks).toString('hex'),
      }))
    })
    request.setTimeout(5000, () => request.destroy(new Error(`${requestPath}: timed out waiting for response`)))
    request.once('error', error => reject(new Error(`${requestPath}: ${error.message}`)))
  })
}

function stableResponse(result) {
  const rawHeaders = []
  for (let index = 0; index < result.rawHeaders.length; index += 2) {
    if (result.rawHeaders[index].toLowerCase() === 'date') continue
    rawHeaders.push(result.rawHeaders[index], result.rawHeaders[index + 1])
  }
  return { status: result.status, rawHeaders, body: result.body }
}

function renderApp(app, name, options) {
  return new Promise((resolve, reject) => {
    const callback = (error, html) => error ? reject(error) : resolve(html)
    if (arguments.length === 2) app.render(name, callback)
    else app.render(name, options, callback)
  })
}

async function collectAppRenderResults(app, dynamicName) {
  const omittedLocals = await renderApp(app, 'first')
  const explicitLocals = await renderApp(app, 'first', { name: 'explicit-local' })
  const nullOptions = await renderApp(app, 'first', null)
  const undefinedOptions = await renderApp(app, 'first', undefined)
  const privateLocals = await renderApp(app, 'first', { _locals: { name: 'private-local' } })
  const dynamicValue = await renderApp(app, 'first', { name: dynamicName })
  const callbackOrder = []
  const callbackOutput = new Promise((resolve, reject) => {
    const returned = app.render('first', { name: 'callback-order' }, (error, html) => {
      callbackOrder.push('callback')
      if (error) reject(error)
      else resolve(html)
    })
    callbackOrder.push(returned === undefined ? 'returned-undefined' : 'returned-value')
  })
  await callbackOutput
  return { omittedLocals, explicitLocals, nullOptions, undefinedOptions, privateLocals, dynamicValue, callbackOrder }
}

async function run() {
  let expressServer
  let vjServer
  try {
    const expressApp = express()
      .set('views', path.resolve(viewRoot))
      .set('view engine', 'vj-template-fixture')
      .set('env', 'development')
    expressApp.locals.name = 'application-local'
    expressApp.get('/first', (_request, response) => response.render('first', { name: 'Ada' }))
    expressApp.get('/second', (_request, response) => response.render('second', { name: 'Grace' }))
    expressApp.get('/failure-callback', (_request, response) => {
      response.render('failure', { name: 'Lin' }, error => {
        const body = error
          ? [error.name, error.message, error.toString(), JSON.stringify(error.statusCode), JSON.stringify(error.headers)].join('|')
          : 'callback-missing-error'
        response.status(201).send(body)
      })
    })
    expressApp.get('/failure', (_request, response) => response.set('X-Before', 'first').set('X-Custom', 'old').render('failure', { name: 'Lin' }))
    expressApp.get('/failure-fraction', (_request, response) => response.render('failure-fraction', { name: 'Lin' }))
    expressServer = expressApp.listen(0, '127.0.0.1')
    const expressPort = await new Promise((resolve, reject) => {
      expressServer.once('error', reject)
      expressServer.once('listening', () => resolve(expressServer.address().port))
    })

    const vjApp = host.createApplication('nodeTemplateModuleFactory')
    vjServer = vjApp.listen(0, '127.0.0.1')
    const vjPort = await new Promise((resolve, reject) => {
      vjServer.once('error', reject)
      vjServer.once('listening', () => resolve(vjServer.address().port))
    })

    const paths = process.env.VJ_NODE_TEMPLATE_PATHS
      ? process.env.VJ_NODE_TEMPLATE_PATHS.split(',')
      : ['/first', '/second', '/failure-callback', '/failure', '/failure-fraction']
    const expectedCallbackError = {
      isError: true,
      name: 'Error',
      message: 'fixture template failure',
      toString: 'fixture error toString',
      statusCode: 422,
      headers: {
        'X-Template-Error': 'fixture-engine',
        'X-Template-Boolean': true,
        'X-Template-Multiple': ['alpha', true, false],
        'X-Template-Null': null,
        'X-Template-Object': { value: 1 },
        'X-Template-Mixed': [null, { value: 1 }],
      },
    }
    const expectedFractionCallbackError = {
      ...expectedCallbackError,
      toString: 42,
      statusCode: 503,
    }
    const expectedErrorCallbacks = paths.filter(requestPath => requestPath.startsWith('/failure')).length
    const reference = {}
    const vj = {}
    for (const requestPath of paths) {
      process.stderr.write(`express ${requestPath}\n`)
      reference[requestPath] = await collect(expressPort, requestPath)
    }
    await new Promise(resolve => setImmediate(resolve))
    const referenceLookupCount = fixture.state.engineLookups
    const referenceCoercions = fixture.state.coercions.slice()
    const referenceCallbackErrors = fixture.state.callbackErrors.slice()
    const referenceConsoleErrors = consoleErrors.slice()
    const referenceConsoleErrorValues = consoleErrorValues.slice()
    const referenceSideEffectOrder = sideEffectOrder.slice()
    const referenceUnhandledRejections = unhandledRejections.slice()
    const referenceUncaughtExceptions = uncaughtExceptions.slice()
    for (const requestPath of paths) {
      process.stderr.write(`vj ${requestPath}\n`)
      vj[requestPath] = await collect(vjPort, requestPath)
    }
    const dynamicName = function dynamicName() { return 'dynamic' }
    const referenceAppRender = await collectAppRenderResults(expressApp, dynamicName)
    const vjAppRender = await collectAppRenderResults(vjApp, dynamicName)
    await new Promise(resolve => setImmediate(resolve))

    const report = {
      coercions: { reference: referenceCoercions, vj: fixture.state.coercions.slice(referenceCoercions.length) },
      expressVersion: expressRequire('express/package.json').version,
      nodeVersion: process.version,
      reference,
      vj,
      appRender: { reference: referenceAppRender, vj: vjAppRender },
      fixture: {
        engineLookups: fixture.state.engineLookups,
        lookupsAfterExpress: referenceLookupCount,
        calls: fixture.state.calls,
        callbackErrorsAfterExpress: referenceCallbackErrors,
        callbackErrorsAfterVj: fixture.state.callbackErrors.slice(referenceCallbackErrors.length),
      },
      consoleErrors: {
        reference: referenceConsoleErrors,
        vj: consoleErrors.slice(referenceConsoleErrors.length),
      },
      consoleErrorOriginality: {
        reference: referenceConsoleErrorValues.map(error => fixture.state.errors.includes(error)),
        vj: consoleErrorValues.slice(referenceConsoleErrorValues.length)
          .map(error => fixture.state.errors.includes(error)),
      },
      sideEffectOrder: {
        reference: referenceSideEffectOrder,
        vj: sideEffectOrder.slice(referenceSideEffectOrder.length),
      },
      promiseAndExceptionEvents: {
        referenceUnhandledRejections: referenceUnhandledRejections.length,
        vjUnhandledRejections: unhandledRejections.length - referenceUnhandledRejections.length,
        referenceUncaughtExceptions: referenceUncaughtExceptions.length,
        vjUncaughtExceptions: uncaughtExceptions.length - referenceUncaughtExceptions.length,
      },
    }
    process.stdout.write(`${JSON.stringify(report)}\n`)

    assert.equal(report.expressVersion, '5.3.0')
    assert.equal(report.nodeVersion, 'v26.13.0')
    assert.deepEqual(vjAppRender, referenceAppRender, 'app.render differs from Express')
    if (paths.includes('/first')) {
      assert.equal(Buffer.from(reference['/first'].body, 'hex').toString(), 'first.vj-template-fixture|Ada|true')
    }
    if (paths.includes('/second')) {
      assert.equal(Buffer.from(reference['/second'].body, 'hex').toString(), 'second.vj-template-fixture|Grace|true')
    }
    if (paths.includes('/failure-callback')) {
      assert.equal(reference['/failure-callback'].status, 201)
      assert.equal(Buffer.from(reference['/failure-callback'].body, 'hex').toString(),
        'Error|fixture template failure|fixture error toString|422|{"X-Template-Error":"inherited toJSON must not run"}')
    }
    assert.equal(referenceCallbackErrors.length, expectedErrorCallbacks)
    assert.equal(fixture.state.callbackErrors.length - referenceCallbackErrors.length, expectedErrorCallbacks)
    const expectedCallbackErrors = paths
      .filter(requestPath => requestPath.startsWith('/failure'))
      .map(requestPath => requestPath === '/failure-fraction' ? expectedFractionCallbackError : expectedCallbackError)
    assert.deepEqual(referenceCallbackErrors, expectedCallbackErrors)
    assert.deepEqual(fixture.state.callbackErrors.slice(referenceCallbackErrors.length), expectedCallbackErrors)
    if (paths.includes('/failure')) {
      assert.equal(reference['/failure'].status, 422)
      assert.ok(reference['/failure'].rawHeaders.includes('X-Template-Error'))
      const headerValues = (headers, name) => headers.flatMap((header, index) =>
        index % 2 === 0 && header.toLowerCase() === name.toLowerCase() ? [headers[index + 1]] : [])
      assert.deepEqual(headerValues(reference['/failure'].rawHeaders, 'X-Template-Boolean'), ['true'])
      assert.deepEqual(headerValues(reference['/failure'].rawHeaders, 'X-Before'), ['first'])
      assert.deepEqual(headerValues(reference['/failure'].rawHeaders, 'X-Custom'), ['custom'])
      assert.deepEqual(headerValues(reference['/failure'].rawHeaders, 'X-Array'), ['custom', 'native'])
      assert.deepEqual(report.coercions.vj, referenceCoercions)
      assert.deepEqual(headerValues(reference['/failure'].rawHeaders, 'X-Template-Multiple'), ['alpha', 'true', 'false'])
      assert.deepEqual(headerValues(reference['/failure'].rawHeaders, 'X-Template-Null'), ['null'])
      assert.deepEqual(headerValues(reference['/failure'].rawHeaders, 'X-Template-Object'), ['[object Object]'])
      assert.deepEqual(headerValues(reference['/failure'].rawHeaders, 'X-Template-Mixed'), ['null', '[object Object]'])
    }
    if (paths.includes('/failure-fraction')) {
      assert.equal(reference['/failure-fraction'].status, 422,
        'Node ServerResponse converts finalhandler’s fractional status 422.5 to 422')
      assert.ok(reference['/failure-fraction'].rawHeaders.includes('X-Template-Error'))
      assert.ok(Buffer.from(reference['/failure-fraction'].body, 'hex').toString().includes('<pre>42</pre>'),
        'finalhandler string-coerces a non-string error.toString() result')
    }
    assert.equal(fixture.state.engineLookups - referenceLookupCount, 1,
      'VJ application should resolve and cache its engine once for the extension')
    for (const requestPath of paths) {
      assert.deepEqual(stableResponse(vj[requestPath]), stableResponse(reference[requestPath]),
        `${requestPath} differs from Express`)
    }
    const expectedLoggedErrors = paths.filter(requestPath =>
      requestPath === '/failure' || requestPath === '/failure-fraction').length
    assert.equal(referenceConsoleErrors.length, expectedLoggedErrors,
      'Express finalhandler should log each unhandled template error once')
    assert.deepEqual(consoleErrors.slice(referenceConsoleErrors.length), referenceConsoleErrors,
      'VJ should log the same original template errors as Express')
    assert.deepEqual(report.consoleErrorOriginality.vj, report.consoleErrorOriginality.reference,
      'the Node logger should receive the original Error instances')
    assert.deepEqual(report.sideEffectOrder.vj, report.sideEffectOrder.reference,
      'response finish and deferred error logging should occur in the same order as Express')
    assert.deepEqual(unhandledRejections, [], 'the handled template Task rejection must not become unhandled')
    assert.deepEqual(uncaughtExceptions, [], 'the handled template Task rejection must not become uncaught')
  } finally {
    process.off('unhandledRejection', onUnhandledRejection)
    process.off('uncaughtExceptionMonitor', onUncaughtExceptionMonitor)
    http.ServerResponse.prototype.emit = originalServerResponseEmit
    await Promise.all([
      expressServer ? close(expressServer) : Promise.resolve(),
      vjServer ? close(vjServer) : Promise.resolve(),
    ])
    host.close()
  }
}

run().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
