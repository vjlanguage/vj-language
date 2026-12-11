'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && inputPath && executablePath,
  'expected source|vjp, Node addon, VJ input, and compiler')

const host = mode === 'source'
  ? loadSource(path.resolve(addonPath), path.resolve(inputPath), path.resolve(executablePath))
  : mode === 'vjp'
    ? load(path.resolve(addonPath), path.resolve(inputPath), path.resolve(executablePath))
    : null
assert.ok(host, `unsupported mode: ${mode}`)

function deferred() {
  let resolve
  const promise = new Promise(accept => { resolve = accept })
  return { promise, resolve }
}

function waitFor(promise, description, timeoutMs = 3000) {
  let timer
  return Promise.race([
    promise,
    new Promise((_, reject) => {
      timer = setTimeout(() => reject(new Error(`timed out waiting for ${description}`)), timeoutMs)
    }),
  ]).finally(() => clearTimeout(timer))
}

function instrument(app, server, lane) {
  const events = []
  const sockets = new WeakMap()
  const socketClosed = []
  let socketIndex = 0
  const closed = deferred()
  const originalHandle = app.handle
  app.handle = function observeHandle(request, response, next) {
    events.push(`handle:${request.url}`)
    response.once('finish', () => events.push(`response.finish:${request.url}`))
    response.once('close', () => events.push(`response.close:${request.url}`))
    return originalHandle.call(this, request, response, next)
  }
  server.on('listening', () => events.push('server.listening'))
  server.on('connection', socket => {
    const id = ++socketIndex
    sockets.set(socket, id)
    events.push(`server.connection:${id}`)
    const closedSocket = deferred()
    socketClosed.push(closedSocket.promise)
    socket.once('close', () => {
      events.push(`socket.close:${id}`)
      closedSocket.resolve()
    })
  })
  server.on('request', request => events.push(`server.request:${request.url}`))
  server.on('close', () => {
    events.push('server.close')
    closed.resolve()
  })
  const initialClose = server.close
  server.close = function observeServerClose(callback) {
    const wrapped = typeof callback === 'function'
      ? function observeCloseCallback(...args) {
        events.push('server.close.callback')
        return callback.apply(this, args)
      }
      : callback
    return initialClose.call(this, wrapped)
  }
  return { events, sockets, closed, socketClosed, lane }
}

function collect(port, agent) {
  return new Promise((resolve, reject) => {
    const request = http.get({ host: '127.0.0.1', port, path: '/write-then-end', agent }, response => {
      const socket = response.socket
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        body: Buffer.concat(chunks).toString('hex'),
        socket,
      }))
    })
    request.setTimeout(3000, () => request.destroy(new Error('server reuse request timed out')))
    request.once('error', reject)
  })
}

async function close(server, agent, observation) {
  agent.destroy()
  if (server?.listening) {
    await waitFor(new Promise(resolve => server.close(resolve)), 'server close callback')
  }
  await waitFor(observation.closed.promise, 'server close event')
}

async function exercise(app, createServer, lane) {
  const server = createServer(app)
  const observation = instrument(app, server, lane)
  const agent = new http.Agent({ keepAlive: true, maxSockets: 1, maxFreeSockets: 1 })
  try {
    await new Promise((resolve, reject) => {
      server.once('error', reject)
      if (server.listening) resolve()
      else server.once('listening', resolve)
    })
    const first = await collect(server.address().port, agent)
    const second = await collect(server.address().port, agent)
    const sameSocket = first.socket === second.socket
    await close(server, agent, observation)
    await waitFor(Promise.all(observation.socketClosed), 'accepted socket close')
    return {
      lane,
      listening: server.listening,
      sameSocket,
      responses: [first, second].map(({ status, body }) => ({ status, body })),
      events: observation.events,
    }
  } finally {
    agent.destroy()
    if (server.listening) {
      server.closeAllConnections()
      await waitFor(new Promise(resolve => server.close(resolve)), 'cleanup server close callback')
    }
  }
}

async function main() {
  assert.equal(process.versions.node, '26.13.0')
  const modules = path.resolve('zig-out/backendBootExpressReference/node_modules')
  const express = rootRequire(path.join(modules, 'express'))
  const expressVersion = rootRequire(path.join(modules, 'express/package.json')).version
  const routerVersion = rootRequire(path.join(modules, 'router/package.json')).version
  assert.equal(expressVersion, '5.3.0')
  assert.equal(routerVersion, '2.3.0')

  const expressApp = express()
  expressApp.get('/write-then-end', (_request, response) => {
    response.setHeader('Content-Type', 'text/plain; charset=utf-8')
    response.write('a')
    response.end('bc')
  })
  const expected = await exercise(expressApp,
    app => http.createServer(app).listen(0, '127.0.0.1'), 'express')

  const router = host.invokeResult('callableAppListenProbe')
  const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', router)
  const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', router)
  const vjApp = host.liveApp(handler, routerHandler)
  const actual = await exercise(vjApp, app => app.listen(0, '127.0.0.1'), mode)
  assert.equal(expected.sameSocket, true, 'Express requests must reuse the same keep-alive socket')
  assert.equal(actual.sameSocket, true, 'VJ requests must reuse the same keep-alive socket')

  const comparable = value => ({
    sameSocket: value.sameSocket,
    responses: value.responses,
    events: value.events,
  })
  const result = {
    mode,
    node: process.versions.node,
    express: expressVersion,
    router: routerVersion,
    vj: actual,
    expressReference: expected,
    matches: JSON.stringify(comparable(actual)) === JSON.stringify(comparable(expected)),
  }
  assert.equal(result.matches, true, JSON.stringify(result))
  process.stdout.write(`${JSON.stringify(result)}\n`)
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
}).finally(() => host.close())
