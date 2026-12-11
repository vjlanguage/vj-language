'use strict'

const assert = require('node:assert/strict')
const net = require('node:net')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && inputPath && executablePath,
  'expected source|vjp mode, addon, VJ input, and compiler')

const addon = path.resolve(addonPath)
const input = path.resolve(inputPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, input, executable)
  : mode === 'vjp'
    ? load(addon, input, executable)
    : null
assert.ok(host, `unsupported mode: ${mode}`)

function waitFor(promise, label) {
  let timer
  return Promise.race([
    promise,
    new Promise((_, reject) => {
      timer = setTimeout(() => reject(new Error(`${label} timed out`)), 2000)
    }),
  ]).finally(() => clearTimeout(timer))
}

async function runTimeoutCase(makeServer) {
  const server = makeServer()
  let client
  try {
    const events = []
    let acceptedSocket
    let timeoutCallbackSocket
    let timeoutEventSocket
    let socketTimeoutCount = 0
    let socketCloseHadError
    let serverTimeoutCount = 0
    let callbackCount = 0
    const timedOut = once(server, 'timeout')
    const closed = new Promise(resolve => {
      server.once('connection', socket => {
        acceptedSocket = socket
        events.push('connection')
        socket.on('timeout', () => {
          socketTimeoutCount += 1
          events.push('socket.timeout')
        })
        socket.once('close', hadError => {
          socketCloseHadError = hadError
          events.push('socket.close')
          resolve()
        })
      })
    })
    const defaultTimeout = server.timeout
    server.once('close', () => events.push('server.close'))
    server.timeout = 80
    const setTimeoutReturnsServer = server.setTimeout(80, socket => {
      callbackCount += 1
      timeoutCallbackSocket = socket
      events.push('timeout.callback')
      socket.destroy()
    }) === server
    server.on('timeout', socket => {
      serverTimeoutCount += 1
      timeoutEventSocket = socket
      events.push('server.timeout')
    })

    const listening = once(server, 'listening')
    if (!server.listening) await listening
    const port = server.address().port
    client = net.connect({ host: '127.0.0.1', port })
    await waitFor(once(client, 'connect'), 'TCP connect')
    await waitFor(timedOut, 'http.Server timeout')
    await waitFor(closed, 'server socket close')
    const serverClosed = once(server, 'close')
    server.close()
    await waitFor(serverClosed, 'http.Server close')

    assert.equal(defaultTimeout, 0)
    assert.equal(server.timeout, 80)
    assert.equal(setTimeoutReturnsServer, true)
    assert.equal(callbackCount, 1)
    assert.equal(serverTimeoutCount, 1)
    assert.equal(socketTimeoutCount, 1)
    assert.equal(timeoutCallbackSocket, acceptedSocket)
    assert.equal(timeoutEventSocket, acceptedSocket)

    return {
      defaultTimeout,
      configuredTimeout: server.timeout,
      setTimeoutReturnsServer,
      callbackCount,
      serverTimeoutCount,
      socketTimeoutCount,
      timeoutCallbackUsesConnectionSocket: timeoutCallbackSocket === acceptedSocket,
      serverEventUsesConnectionSocket: timeoutEventSocket === acceptedSocket,
      socketCloseHadError,
      events,
    }
  } finally {
    client?.destroy()
    if (server.listening) await new Promise(resolve => server.close(() => resolve()))
  }
}

async function main() {
  assert.equal(process.versions.node, '26.13.0')
  const expressRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
  const express = rootRequire(path.join(expressRoot, 'express'))
  const expressVersion = rootRequire(path.join(expressRoot, 'express/package.json')).version
  const routerVersion = rootRequire(path.join(expressRoot, 'router/package.json')).version
  assert.equal(expressVersion, '5.3.0')
  assert.equal(routerVersion, '2.3.0')

  try {
    const router = host.invokeResult('callableAppListenProbe')
    const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', router)
    const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', router)
    const app = host.liveApp(handler, routerHandler)
    const expressApp = express()
    const [vj, reference] = await Promise.all([
      runTimeoutCase(() => app.listen(0, '127.0.0.1')),
      runTimeoutCase(() => expressApp.listen(0, '127.0.0.1')),
    ])
    assert.deepEqual(vj, reference, 'Node app.listen server timeout contract')
    process.stdout.write(`${JSON.stringify({ mode, node: process.versions.node,
      express: expressVersion, router: routerVersion, vj, express: reference,
      mismatches: 0 })}\n`)
  } finally {
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
