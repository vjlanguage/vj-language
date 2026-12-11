'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, phase, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && phase && addonPath && inputPath && executablePath,
  'expected source|vjp mode, baseline|final phase, addon, VJ input, and compiler')

const addon = path.resolve(addonPath)
const input = path.resolve(inputPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, input, executable)
  : mode === 'vjp'
    ? load(addon, input, executable)
    : null
assert.ok(host, `unsupported mode: ${mode}`)

function request(port, requestPath) {
  return new Promise((resolve, reject) => {
    const req = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        contentType: response.headers['content-type'],
        body: Buffer.concat(chunks),
      }))
    })
    req.setTimeout(3000, () => req.destroy(new Error('request timed out')))
    req.once('error', reject)
  })
}

function listen(app) {
  const server = app.listen(0, '127.0.0.1')
  return once(server, 'listening').then(() => server)
}

function close(server) {
  if (!server || !server.listening) return Promise.resolve()
  return new Promise(resolve => server.close(() => resolve()))
}

function responseEvidence(response) {
  return {
    status: response.status,
    contentType: response.contentType,
    bodyHex: response.body.toString('hex'),
  }
}

async function main() {
  let serverOne
  let serverTwo
  let referenceServerOne
  let referenceServerTwo
  try {
    assert.equal(process.versions.node, '26.13.0')
    const expressRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
    const express = rootRequire(path.join(expressRoot, 'express'))
    const expressVersion = rootRequire(path.join(expressRoot, 'express/package.json')).version
    const routerVersion = rootRequire(path.join(expressRoot, 'router/package.json')).version
    assert.equal(expressVersion, '5.3.0')
    assert.equal(routerVersion, '2.3.0')

    const routerOne = host.invokeResult('callableAppProbe')
    const handlerOne = await host.invokeWithResult('callableAppLiveHandlerFrom', routerOne)
    const routerHandlerOne = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', routerOne)
    const routerTwo = host.invokeResult('callableAppListenProbe')
    const handlerTwo = await host.invokeWithResult('callableAppLiveHandlerFrom', routerTwo)
    const routerHandlerTwo = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', routerTwo)

    const appOne = host.liveApp(handlerOne, routerHandlerOne)
    let appTwo
    let creationError
    try {
      appTwo = host.liveApp(handlerTwo, routerHandlerTwo)
    } catch (error) {
      creationError = { name: error.name, message: error.message }
    }

    if (phase === 'baseline') {
      assert.equal(typeof appOne, 'function', 'the first app must be callable')
      assert.equal(appTwo, undefined, 'the singleton baseline must reject a distinct second app')
      assert.deepEqual(creationError, {
        name: 'Error',
        message: 'VJ HTTP host already owns a different live handler',
      })
      process.stdout.write(`${JSON.stringify({ mode, node: process.versions.node,
        express: expressVersion, router: routerVersion, firstAppCallable: typeof appOne === 'function',
        secondAppCreated: typeof appTwo === 'function', creationError })}\n`)
      return
    }

    assert.equal(creationError, undefined, 'a second same-session app must register successfully')
    assert.equal(typeof appOne, 'function')
    assert.equal(typeof appTwo, 'function')
    assert.notEqual(appOne, appTwo)
    assert.notEqual(appOne.handle, appTwo.handle)
    assert.equal(appOne.router, appOne.router)
    assert.equal(appTwo.router, appTwo.router)
    assert.notEqual(appOne.router, appTwo.router)

    const referenceOne = express()
    referenceOne.disable('x-powered-by')
    referenceOne.get('/health', (_request, response) => {
      response.setHeader('Content-Type', 'text/plain').end('node-app-root-ok')
    })
    const referenceTwo = express()
    referenceTwo.disable('x-powered-by')
    referenceTwo.get('/address', (request, response) => {
      response.setHeader('Content-Type', 'text/plain')
        .end(`${request.socket.remoteAddress}|${request.secure}`)
    })

    serverOne = await listen(appOne)
    serverTwo = await listen(appTwo)
    referenceServerOne = await listen(referenceOne)
    referenceServerTwo = await listen(referenceTwo)

    const [actualOne, expectedOne, actualTwo, expectedTwo] = await Promise.all([
      request(serverOne.address().port, '/health'),
      request(referenceServerOne.address().port, '/health'),
      request(serverTwo.address().port, '/address'),
      request(referenceServerTwo.address().port, '/address'),
    ])
    for (const [name, actual, expected] of [
      ['first app', actualOne, expectedOne],
      ['second app', actualTwo, expectedTwo],
    ]) {
      assert.equal(actual.status, expected.status, `${name}: status`)
      assert.equal(actual.contentType, expected.contentType, `${name}: content type`)
      assert.deepEqual(actual.body, expected.body, `${name}: exact response bytes`)
    }

    process.stdout.write(`${JSON.stringify({ mode, node: process.versions.node,
      express: expressVersion, router: routerVersion, appsCreated: 2, sameHost: true,
      distinctApps: true, responseComparisons: 2,
      firstApp: { vj: responseEvidence(actualOne), express: responseEvidence(expectedOne) },
      secondApp: { vj: responseEvidence(actualTwo), express: responseEvidence(expectedTwo) } })}\n`)
  } finally {
    await Promise.all([
      close(serverOne), close(serverTwo),
      close(referenceServerOne), close(referenceServerTwo),
    ])
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
