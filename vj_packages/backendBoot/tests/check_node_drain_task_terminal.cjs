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

function waitFor(predicate, description, timeoutMs = 5000) {
  const deadline = Date.now() + timeoutMs
  return new Promise((resolve, reject) => {
    const poll = () => {
      if (predicate()) return resolve()
      if (Date.now() >= deadline) return reject(new Error(`timed out waiting for ${description}`))
      setTimeout(poll, 5)
    }
    poll()
  })
}

function getText(port, requestPath, timeoutMs = 3000) {
  return new Promise((resolve, reject) => {
    let settled = false
    let request
    const finish = (callback, value) => {
      if (settled) return
      settled = true
      clearTimeout(timer)
      callback(value)
    }
    const timer = setTimeout(() => {
      const error = new Error(`request timed out: ${requestPath}`)
      request.destroy(error)
      finish(reject, error)
    }, timeoutMs)
    request = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', error => finish(reject, error))
      response.once('end', () => finish(resolve, {
        status: response.statusCode,
        body: Buffer.concat(chunks).toString('utf8'),
      }))
    })
    request.once('error', error => finish(reject, error))
  })
}

async function closeServer(server, timeoutMs = 3000) {
  if (!server?.listening) return
  server.closeAllConnections()
  let timer
  try {
    await Promise.race([
      new Promise(resolve => server.close(resolve)),
      new Promise((_, reject) => {
        timer = setTimeout(() => reject(new Error('timed out closing Node server')), timeoutMs)
      }),
    ])
  } finally {
    clearTimeout(timer)
  }
}

function abortWhenDrainWaiter(port, observation) {
  return new Promise((resolve, reject) => {
    let settled = false
    let request
    let stateBeforeClose = null
    const finish = (callback, value) => {
      if (settled) return
      settled = true
      clearTimeout(timer)
      callback(value)
    }
    const timer = setTimeout(() => {
      request?.destroy(new Error('timed out waiting for the VJ drain Task'))
      finish(reject, new Error('timed out waiting for the VJ drain Task'))
    }, 5000)
    request = http.get({ host: '127.0.0.1', port, path: '/probe', agent: false }, response => {
      response.pause()
      response.on('error', () => {})
      response.once('close', () => finish(resolve, {
        status: response.statusCode,
        aborted: response.aborted,
        stateBeforeClose,
      }))
      waitFor(() => observation.writeAccepted === false && observation.drainListenersAtWait === 1,
        'write backpressure and one drain waiter', 4000).then(async () => {
        const state = await getText(port, '/state')
        assert.equal(state.status, 200)
        assert.equal(state.body, 'pending', 'the drain Task must still be pending before client close')
        stateBeforeClose = state.body
        response.destroy()
      }).catch(error => {
        response.destroy()
        finish(reject, error)
      })
    })
    request.once('error', () => {})
  })
}

async function main() {
  assert.equal(process.versions.node, '26.13.0')
  const observation = {
    writeAccepted: null,
    drainEventCount: 0,
    drainListenersAtWait: null,
    drainListenersAtClose: null,
    drainListenersAfterClose: null,
  }
  let server
  try {
    const app = host.createApplication('nodeDrainTaskTerminalFactoryProbe')
    const originalHandle = app.handle
    app.handle = function observeDrainWait(request, response, next) {
      if (request.url === '/probe') {
        response.on('drain', () => { observation.drainEventCount += 1 })
        const listenersBefore = response.listenerCount('drain')
        const captureDrain = eventName => {
          if (eventName === 'drain' && observation.drainListenersAtWait === null) {
            observation.drainListenersAtWait = response.listenerCount('drain') + 1 - listenersBefore
          }
        }
        response.on('newListener', captureDrain)
        const write = response.write
        response.write = function (...args) {
          observation.writeAccepted = Reflect.apply(write, this, args)
          return observation.writeAccepted
        }
        response.once('close', () => {
          response.off('newListener', captureDrain)
          observation.drainListenersAtClose = response.listenerCount('drain') - listenersBefore
          setImmediate(() => {
            observation.drainListenersAfterClose = response.listenerCount('drain') - listenersBefore
          })
        })
      }
      return Reflect.apply(originalHandle, this, [request, response, next])
    }
    server = app.listen(0, '127.0.0.1')
    await new Promise((resolve, reject) => {
      server.once('error', reject)
      server.once('listening', resolve)
    })
    const aborted = await abortWhenDrainWaiter(server.address().port, observation)
    await waitFor(() => observation.drainListenersAfterClose !== null,
      'drain listener removal after close')
    const deadline = Date.now() + 4000
    let finalState = 'pending'
    while (finalState !== 'terminal' && Date.now() < deadline) {
      const state = await getText(server.address().port, '/state')
      assert.equal(state.status, 200)
      finalState = state.body
      if (finalState !== 'terminal') await new Promise(resolve => setTimeout(resolve, 10))
    }
    assert.equal(aborted.status, 200)
    assert.equal(aborted.aborted, true)
    assert.equal(aborted.stateBeforeClose, 'pending')
    assert.equal(observation.writeAccepted, false)
    assert.equal(observation.drainEventCount, 0, 'the response must close before Node emits drain')
    assert.equal(observation.drainListenersAtWait, 1)
    assert.equal(observation.drainListenersAtClose, 1,
      'the drain waiter must still be attached when close begins')
    assert.equal(observation.drainListenersAfterClose, 0)
    assert.equal(finalState, 'terminal', 'the retained VJ drain Task must be terminal after response close')
    process.stdout.write(`${JSON.stringify({ mode, node: process.versions.node, aborted,
      ...observation, finalState, taskTerminalAfterClose: true })}\n`)
  } finally {
    try {
      await closeServer(server)
    } finally {
      host.close()
    }
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
