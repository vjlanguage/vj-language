'use strict'

const assert = require('node:assert/strict')
const { spawnSync } = require('node:child_process')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const stagedAgent = new http.Agent({ keepAlive: true })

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

function collect(port, requestPath, timeoutMs = 10000) {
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
      const error = new Error(`HTTP request timed out after ${timeoutMs}ms: ${requestPath}`)
      request.destroy(error)
      finish(reject, error)
    }, timeoutMs)
    request = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.on('end', () => finish(resolve, {
        status: response.statusCode,
        rawHeaders: response.rawHeaders,
        body: Buffer.concat(chunks),
      }))
    })
    request.on('error', error => {
      error.message = `${requestPath}: ${error.message}`
      finish(reject, error)
    })
  })
}

function observeWritableEvents(response, observation) {
  response.once('drain', () => {
    observation.events.push('drain')
    observation.writableEndedAtDrain = response.writableEnded
  })
  response.once('finish', () => observation.events.push('finish'))
  response.once('close', () => {
    observation.events.push('close')
    observation.closed.resolve()
  })
}

function collectPaused(port, requestPath, observation, timeoutMs = 10000) {
  return new Promise((resolve, reject) => {
    let settled = false
    let request
    let resumeTimer
    let drainBeforeResume = false
    let finishBeforeResume = false
    const finish = (callback, value) => {
      if (settled) return
      settled = true
      clearTimeout(timer)
      clearTimeout(resumeTimer)
      callback(value)
    }
    const timer = setTimeout(() => {
      const error = new Error(`HTTP request timed out after ${timeoutMs}ms: ${requestPath}`)
      request.destroy(error)
      finish(reject, error)
    }, timeoutMs)
    request = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      const chunks = []
      response.pause()
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', error => finish(reject, error))
      response.once('end', () => finish(resolve, {
        status: response.statusCode,
        rawHeaders: response.rawHeaders,
        body: Buffer.concat(chunks),
        drainBeforeResume,
        finishBeforeResume,
      }))
      resumeTimer = setTimeout(() => {
        drainBeforeResume = observation.events.includes('drain')
        finishBeforeResume = observation.events.includes('finish')
        response.resume()
      }, 150)
    })
    request.once('error', error => finish(reject, error))
  })
}

function abortIncomingResponse(port, requestPath, timeoutMs = 5000) {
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
      const error = new Error(`aborted response timed out: ${requestPath}`)
      request.destroy(error)
      finish(reject, error)
    }, timeoutMs)
    request = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      response.pause()
      response.on('error', () => {})
      response.once('close', () => finish(resolve, {
        status: response.statusCode,
        aborted: response.aborted,
      }))
      response.destroy()
    })
    request.once('error', () => {})
  })
}

function collectPost(port, requestPath, chunks, trailers, timeoutMs = 10000) {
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
      const error = new Error(`HTTP request timed out after ${timeoutMs}ms: ${requestPath}`)
      finish(reject, error)
      request.destroy(error)
    }, timeoutMs)
    request = http.request({ host: '127.0.0.1', port, path: requestPath,
      method: 'POST', agent: false }, response => {
      const received = []
      response.on('data', chunk => received.push(chunk))
      response.once('error', error => finish(reject, error))
      response.once('aborted', () => finish(reject,
        new Error(`HTTP response aborted: ${requestPath}`)))
      response.once('end', () => finish(resolve, { status: response.statusCode,
        rawHeaders: response.rawHeaders, body: Buffer.concat(received) }))
    })
    request.once('error', error => {
      error.message = `${requestPath}: ${error.message}`
      finish(reject, error)
    })
    for (const chunk of chunks) request.write(chunk)
    if (trailers) request.addTrailers(trailers)
    request.end()
  })
}

function deferred() {
  let resolve
  const promise = new Promise(accept => { resolve = accept })
  return { promise, resolve }
}

function collectStagedPost(port, requestPath, firstChunk, remainingChunks, trailers,
  parentEntered, requestEnded, waitForResponseBeforeTail = false, timeoutMs = 10000) {
  return new Promise((resolve, reject) => {
    let request
    let responseResult
    let settled = false
    const finish = (callback, value) => {
      if (settled) return
      settled = true
      clearTimeout(timer)
      callback(value)
    }
    const responsePromise = new Promise((responseResolve, responseReject) => {
      request = http.request({ host: '127.0.0.1', port, path: requestPath,
        method: 'POST', agent: stagedAgent }, response => {
        const received = []
        response.on('data', chunk => received.push(chunk))
        response.once('error', responseReject)
        response.once('aborted', () => responseReject(
          new Error(`HTTP response aborted: ${requestPath}`)))
        response.once('end', () => {
          responseResult = { status: response.statusCode, rawHeaders: response.rawHeaders,
            body: Buffer.concat(received) }
          responseResolve(responseResult)
        })
      })
    })
    responsePromise.catch(() => {})
    const timer = setTimeout(() => {
      const error = new Error(`staged HTTP request timed out: ${requestPath}`)
      request.destroy(error)
      finish(reject, error)
    }, timeoutMs)
    request.once('error', error => finish(reject, error))
    request.write(firstChunk)
    parentEntered.promise.then(async () => {
      try {
        if (waitForResponseBeforeTail) await responsePromise
        for (const chunk of remainingChunks) request.write(chunk)
        if (trailers) request.addTrailers(trailers)
        request.end()
        await requestEnded.promise
        const result = await responsePromise
        finish(resolve, result)
      } catch (error) {
        finish(reject, error)
      }
    }, error => finish(reject, error))
  })
}

function abortPost(port, requestPath, firstChunk, firstData, requestClosed, timeoutMs = 5000) {
  return new Promise((resolve, reject) => {
    const request = http.request({ host: '127.0.0.1', port, path: requestPath,
      method: 'POST', agent: false })
    const timer = setTimeout(() => {
      request.destroy()
      reject(new Error(`aborted HTTP request timed out: ${requestPath}`))
    }, timeoutMs)
    request.on('error', () => {})
    request.write(firstChunk)
    firstData.promise.then(() => request.destroy(), reject)
    requestClosed.promise.then(() => {
      clearTimeout(timer)
      setTimeout(resolve, 20)
    }, reject)
  })
}

function collectEarlyResponsePost(port, chunks, trailers, timeoutMs = 10000) {
  const agent = new http.Agent({ keepAlive: true })
  const requestFinished = deferred()
  const response = new Promise((resolve, reject) => {
    let bodyWritten = false
    const request = http.request({ host: '127.0.0.1', port,
      path: '/early-response', method: 'POST', agent })
    const timer = setTimeout(() => {
      const error = new Error('early response request timed out')
      request.destroy(error)
      reject(error)
    }, timeoutMs)
    request.once('finish', requestFinished.resolve)
    request.once('error', error => {
      clearTimeout(timer)
      reject(error)
    })
    request.once('response', incoming => {
      const responseBeforeTail = !bodyWritten
      bodyWritten = true
      for (const chunk of chunks) request.write(chunk)
      if (trailers) request.addTrailers(trailers)
      request.end()
      const responseChunks = []
      incoming.on('data', chunk => responseChunks.push(chunk))
      incoming.once('error', error => {
        clearTimeout(timer)
        reject(error)
      })
      incoming.once('end', async () => {
        try {
          await requestFinished.promise
          clearTimeout(timer)
          resolve({ status: incoming.statusCode, rawHeaders: incoming.rawHeaders,
            body: Buffer.concat(responseChunks), responseBeforeTail,
            socketLocalPort: request.socket.localPort })
        } catch (error) {
          clearTimeout(timer)
          reject(error)
        }
      })
    })
    request.flushHeaders()
  })
  return { agent, response }
}

function collectPartialReadResponsePost(port, firstChunk, remainingBody, timeoutMs = 10000) {
  const agent = new http.Agent({ keepAlive: true })
  const response = new Promise((resolve, reject) => {
    const request = http.request({ host: '127.0.0.1', port,
      path: '/partial-response', method: 'POST', agent })
    let settled = false
    const finish = (callback, value) => {
      if (settled) return
      settled = true
      clearTimeout(timer)
      callback(value)
    }
    const timer = setTimeout(() => {
      const error = new Error('partial-read early response request timed out')
      request.destroy(error)
      finish(reject, error)
    }, timeoutMs)
    request.once('error', error => finish(reject, error))
    request.once('response', incoming => {
      const chunks = []
      incoming.on('data', chunk => chunks.push(chunk))
      incoming.once('error', error => finish(reject, error))
      incoming.once('end', async () => {
        const socketLocalPort = request.socket.localPort
        const requestFinished = deferred()
        request.once('finish', requestFinished.resolve)
        request.end(remainingBody)
        await Promise.race([requestFinished.promise, new Promise(resolve => setTimeout(resolve, 750))])
        let healthResponseReceived = false
        let healthSocketLocalPort = null
        await new Promise(resolve => {
          const health = http.get({ host: '127.0.0.1', port, path: '/health', agent })
          const healthTimer = setTimeout(() => {
            health.destroy()
            resolve()
          }, 750)
          health.once('socket', socket => { healthSocketLocalPort = socket.localPort })
          health.once('response', response => {
            healthResponseReceived = true
            response.resume()
            response.once('end', () => {
              clearTimeout(healthTimer)
              resolve()
            })
          })
          health.once('error', () => {
            clearTimeout(healthTimer)
            resolve()
          })
        })
        finish(resolve, { status: incoming.statusCode, rawHeaders: incoming.rawHeaders,
          body: Buffer.concat(chunks), responseBeforeTail: true,
          uploadFinished: request.writableFinished, healthResponseReceived,
          sameAgentSocketReused: healthSocketLocalPort === socketLocalPort,
          socketLocalPort })
      })
    })
    request.write(firstChunk)
  })
  return { agent, response }
}

function collectWithAgent(port, agent, requestPath) {
  return new Promise((resolve, reject) => {
    http.get({ host: '127.0.0.1', port, path: requestPath, agent }, incoming => {
      const chunks = []
      const socketLocalPort = incoming.socket.localPort
      incoming.on('data', chunk => chunks.push(chunk))
      incoming.once('error', reject)
      incoming.once('end', () => resolve({ status: incoming.statusCode,
        body: Buffer.concat(chunks), socketLocalPort }))
    }).once('error', reject)
  })
}

function normalizedRawHeaders(headers) {
  const result = []
  for (let index = 0; index < headers.length; index += 2) {
    result.push(headers[index], headers[index].toLowerCase() === 'date' ? '<date>' : headers[index + 1])
  }
  return result
}

async function main() {
  let server
  let referenceServer
  let routerServer
  let referenceRouterServer
  let parentRouterServer
  let referenceParentRouterServer
  let handleServer
  let referenceHandleServer
  try {
    const routerResult = host.invokeResult('callableAppProbe')
    const direct = await host.invokeWithResult('callableAppDispatchProbe', routerResult)
    assert.equal(direct, 'node-app-root-ok')
    const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', routerResult)
    const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', routerResult)
    const app = host.liveApp(handler, routerHandler)
    assert.equal(typeof app, 'function')
    assert.equal(app.length, 3)
    assert.equal(typeof app.handle, 'function')
    assert.notEqual(app.handle, app, 'Express app.handle is a distinct dispatch method')
    assert.equal(typeof Object.getOwnPropertyDescriptor(app, 'router').get, 'function',
      'app.router must be exposed by its lazy accessor')
    assert.equal(typeof app.router, 'function')
    assert.equal(app.router, app.router, 'router getter must return its first lazily created router')
    assert.notEqual(app.router, app, 'Express exposes a router function distinct from the application function')
    assert.equal(typeof app.router.handle, 'function')
    assert.notEqual(app.router.handle, app.router, 'Express router.handle is a distinct dispatch method')
    const router = app.router

    const lifecycle = []
    const seen = {}
    const backpressureObservations = {
      vj: { events: [], writableEndedAtDrain: null, closed: deferred() },
      express: { events: [], writableEndedAtDrain: null, closed: deferred() },
    }
    const backpressureCloseObservation = {
      events: [], writeAccepted: null, writableFinishedAtClose: null,
      drainListenersAtWait: null, drainListenersAfterClose: null, closed: deferred(),
    }
    const referenceBackpressureCloseObservation = {
      events: [], writeAccepted: null, writableEndedAtDrain: null, closed: deferred(),
    }
    const abortedRequests = {
      vj: { events: [], firstData: deferred(), closed: deferred() },
      express: { events: [], firstData: deferred(), closed: deferred() },
    }
    let heldChunkResolve
    let heldResponseCloseResolve
    const heldChunk = new Promise(resolve => { heldChunkResolve = resolve })
    const heldResponseClosed = new Promise(resolve => { heldResponseCloseResolve = resolve })
    server = app.listen(0, '127.0.0.1')
    const originalAppHandle = app.handle
    app.handle = function (...args) {
      const [request, response] = args
      let drainListenersBefore = 0
      if (request.url === '/backpressure') observeWritableEvents(response, backpressureObservations.vj)
      if (request.url === '/backpressure-close') {
        drainListenersBefore = response.listenerCount('drain')
        const recordNewDrainListener = eventName => {
          if (eventName === 'drain' && backpressureCloseObservation.drainListenersAtWait === null) {
            backpressureCloseObservation.drainListenersAtWait =
              response.listenerCount('drain') + 1 - drainListenersBefore
          }
        }
        response.on('newListener', recordNewDrainListener)
        const write = response.write
        response.write = function (...writeArgs) {
          backpressureCloseObservation.writeAccepted = Reflect.apply(write, this, writeArgs)
          return backpressureCloseObservation.writeAccepted
        }
        response.once('close', () => {
          response.off('newListener', recordNewDrainListener)
          backpressureCloseObservation.events.push('close')
          backpressureCloseObservation.writableFinishedAtClose = response.writableFinished
          setImmediate(() => {
            backpressureCloseObservation.drainListenersAfterClose =
              response.listenerCount('drain') - drainListenersBefore
            backpressureCloseObservation.closed.resolve()
          })
        })
      }
      seen.request = request
      seen.response = response
      const writeHead = response.writeHead
      const end = response.end
      response.writeHead = function (...args) {
        seen.writeHeadReceiver = this
        return Reflect.apply(writeHead, this, args)
      }
      response.end = function (...args) {
        seen.endReceiver = this
        return Reflect.apply(end, this, args)
      }
      request.once('end', () => { seen.requestEnd = true })
      if (request.url === '/body') {
        const chunks = []
        request.on('data', chunk => { chunks.push(Buffer.from(chunk)) })
        request.once('end', () => {
          seen.bodyDataChunks = chunks.map(chunk => chunk.toString('hex'))
          seen.bodyChunks = chunks.length
          seen.bodyReadableEnded = request.readableEnded
          seen.bodyComplete = request.complete
        })
      }
      if (request.url === '/hold') {
        request.once('data', heldChunkResolve)
        response.once('close', () => {
          seen.heldResponseClose = true
          heldResponseCloseResolve({ destroyed: response.destroyed,
            writableFinished: response.writableFinished })
        })
      }
      if (request.url === '/body-abort') {
        request.on('data', abortedRequests.vj.firstData.resolve)
        request.on('aborted', () => abortedRequests.vj.events.push('aborted'))
        request.on('error', () => abortedRequests.vj.events.push('error'))
        request.on('close', () => {
          abortedRequests.vj.events.push('close')
          abortedRequests.vj.closed.resolve()
        })
      }
      if (request.url === '/early-response') {
        seen.earlyRequestBodyBytes = 0
        request.on('data', chunk => { seen.earlyRequestBodyBytes += chunk.length })
        request.once('end', () => { seen.earlyRequestCompleteAtEnd = request.complete })
        response.once('finish', () => { seen.earlyRequestCompleteAtFinish = request.complete })
      }
      if (request.url === '/partial-response') {
        seen.partialRequest = request
        seen.partialRequestAtAdmission = { complete: request.complete,
          readableLength: request.readableLength, readableFlowing: request.readableFlowing }
        response.once('finish', () => {
          queueMicrotask(() => {
            seen.partialRequestAtFinish = { complete: request.complete,
              readableLength: request.readableLength, readableFlowing: request.readableFlowing,
              consuming: request._consuming }
          })
        })
      }
      response.on('finish', () => lifecycle.push('finish'))
      response.on('close', () => lifecycle.push('close'))
      seen.appHandleReceiver = this
      const result = Reflect.apply(originalAppHandle, this, args)
      return result
    }
    const originalRouterHandle = router.handle
    router.handle = function (...args) {
      seen.routerHandleReceiver = this
      return Reflect.apply(originalRouterHandle, this, args)
    }
    await new Promise((resolve, reject) => {
      server.once('listening', resolve)
      server.once('error', reject)
    })

    const result = await collect(server.address().port, '/health')
    const express = rootRequire(path.resolve('zig-out/backendBootExpressReference/node_modules/express'))
    const referenceApp = express()
    assert.equal(typeof Object.getOwnPropertyDescriptor(referenceApp, 'router').get, 'function',
      'Express app.router is exposed by its lazy accessor')
    const referenceRouter = referenceApp.router
    assert.equal(referenceApp.router, referenceRouter, 'Express app.router has stable identity')
    assert.notEqual(referenceRouter, referenceApp)
    assert.equal(typeof referenceRouter, 'function')
    assert.notEqual(referenceRouter.handle, referenceRouter)
    const originalReferenceHandle = referenceApp.handle
    referenceApp.handle = function (...args) {
      seen.referenceAppHandleReceiver = this
      const [request, response] = args
      if (request.url === '/early-response') {
        seen.referenceEarlyRequestBodyBytes = 0
        request.on('data', chunk => { seen.referenceEarlyRequestBodyBytes += chunk.length })
        request.once('end', () => { seen.referenceEarlyRequestCompleteAtEnd = request.complete })
      }
      if (request.url === '/partial-response') {
        seen.referencePartialRequestAtAdmission = { complete: request.complete,
          readableLength: request.readableLength, readableFlowing: request.readableFlowing }
      }
      if (request.url === '/backpressure') observeWritableEvents(response, backpressureObservations.express)
      return Reflect.apply(originalReferenceHandle, this, args)
    }
    referenceApp.get('/health', (_request, response) => {
      response.setHeader('content-type', 'text/plain')
      response.end('node-app-root-ok')
    })
    referenceApp.get('/precommit', (_request, response, next) => {
      response.writeHead(200, ['content-type', 'text/plain', 'x-router-precommit', 'yes'])
      next()
    })
    referenceApp.post('/body', (request, response) => {
      const chunks = []
      request.on('data', chunk => chunks.push(chunk))
      request.on('end', () => {
        seen.referenceBodyDataChunks = chunks.map(chunk => chunk.toString('hex'))
        seen.referenceBodyReadableEnded = request.readableEnded
        seen.referenceBodyComplete = request.complete
        const rawTrailers = request.rawTrailers
        const trailer = rawTrailers.length >= 4
          ? `${rawTrailers[0]}=${rawTrailers[1]}|${rawTrailers[2]}=${rawTrailers[3]}` : ''
        const body = Buffer.concat(chunks)
        response.setHeader('content-type', 'application/octet-stream')
        response.setHeader('x-request-trailers', trailer)
        response.setHeader('x-request-body-bytes', String(body.length))
        response.end(body)
      })
    })
    referenceApp.post('/delayed-body', (request, response) => {
      setTimeout(() => {
        const chunks = []
        let count = 0
        request.on('data', chunk => {
          chunks.push(chunk)
          count += 1
        })
        request.on('end', () => {
          seen.referenceDelayedBodyChunks = count
          const trailers = request.rawTrailers
          const trailer = trailers.length >= 4
            ? `${trailers[0]}=${trailers[1]}|${trailers[2]}=${trailers[3]}` : ''
          const body = Buffer.concat(chunks)
          response.setHeader('content-type', 'application/octet-stream')
          response.setHeader('x-request-trailers', trailer)
          response.setHeader('x-request-body-bytes', String(body.length))
          response.end(body)
        })
      }, 35)
    })
    referenceApp.post('/body-abort', (request, response) => {
      request.on('data', abortedRequests.express.firstData.resolve)
      request.on('aborted', () => abortedRequests.express.events.push('aborted'))
      request.on('error', () => abortedRequests.express.events.push('error'))
      request.on('close', () => {
        abortedRequests.express.events.push('close')
        abortedRequests.express.closed.resolve()
      })
      request.on('end', () => response.end())
    })
    referenceApp.post('/early-response', (request, response) => {
      response.once('finish', () => {
        seen.referenceEarlyRequestCompleteAtFinish = request.complete
      })
      response.statusCode = 202
      response.setHeader('content-type', 'text/plain')
      response.setHeader('x-early-response', 'yes')
      response.end('early-response')
    })
    referenceApp.post('/partial-response', (request, response) => {
      seen.referencePartialRequest = request
      response.once('finish', () => {
        queueMicrotask(() => {
          seen.referencePartialRequestAtFinish = { complete: request.complete,
            readableLength: request.readableLength, readableFlowing: request.readableFlowing,
            consuming: request._consuming }
        })
      })
      request.once('readable', () => {
        const firstChunk = request.read()
        response.statusCode = 202
        response.setHeader('content-type', 'text/plain')
        response.setHeader('x-partial-bytes', String(firstChunk.length))
        response.end('partial-response')
      })
    })
    const referenceBackpressureBody = Buffer.from('0123456789abcdef'.repeat(262144))
    referenceApp.get('/backpressure', (_request, response) => {
      response.writeHead(200, ['content-type', 'application/octet-stream'])
      const accepted = response.write(referenceBackpressureBody)
      seen.referenceBackpressureWriteAccepted = accepted
      if (accepted) response.end('write-accepted')
      else response.once('drain', () => response.end('drained'))
    })
    referenceApp.get('/backpressure-close', (_request, response) => {
      response.once('drain', () => {
        referenceBackpressureCloseObservation.events.push('drain')
        referenceBackpressureCloseObservation.writableEndedAtDrain = response.writableEnded
        response.end('drained')
      })
      response.once('finish', () => referenceBackpressureCloseObservation.events.push('finish'))
      response.once('close', () => {
        referenceBackpressureCloseObservation.events.push('close')
        referenceBackpressureCloseObservation.closed.resolve()
      })
      response.writeHead(200, ['content-type', 'application/octet-stream'])
      referenceBackpressureCloseObservation.writeAccepted = response.write(referenceBackpressureBody)
    })
    referenceServer = http.createServer(referenceApp).listen(0, '127.0.0.1')
    await new Promise((resolve, reject) => {
      referenceServer.once('listening', resolve)
      referenceServer.once('error', reject)
    })
    const reference = await collect(referenceServer.address().port, '/health')
    assert.equal(result.status, 200)
    assert.equal(result.body.toString('utf8'), 'node-app-root-ok')
    assert.equal(result.status, reference.status)
    assert.deepEqual(normalizedRawHeaders(result.rawHeaders), normalizedRawHeaders(reference.rawHeaders))
    assert.deepEqual(result.body, reference.body)
    assert.equal(seen.request.method, 'GET')
    assert.equal(seen.request.url, '/health')
    assert.equal(seen.requestEnd, true)

    const expressBackpressure = await collectPaused(referenceServer.address().port,
      '/backpressure', backpressureObservations.express)
    const vjBackpressure = await collectPaused(server.address().port,
      '/backpressure', backpressureObservations.vj)
    await Promise.all([backpressureObservations.vj.closed.promise,
      backpressureObservations.express.closed.promise])
    assert.equal(seen.referenceBackpressureWriteAccepted, false)
    for (const [name, response, observation] of [
      ['Express', expressBackpressure, backpressureObservations.express],
      ['VJ', vjBackpressure, backpressureObservations.vj],
    ]) {
      assert.equal(response.drainBeforeResume, false,
        `${name} must remain backpressured while the client is paused`)
      assert.equal(response.finishBeforeResume, false,
        `${name} must not finish while the client is paused`)
      assert.equal(observation.writableEndedAtDrain, false,
        `${name} must not end before drain`)
      assert.deepEqual(observation.events, ['drain', 'finish', 'close'])
      assert.deepEqual(normalizedRawHeaders(response.rawHeaders),
        normalizedRawHeaders(expressBackpressure.rawHeaders))
      assert.deepEqual(response.body, expressBackpressure.body)
    }
    assert.equal(expressBackpressure.body.length, referenceBackpressureBody.length + 7)
    assert.deepEqual(vjBackpressure.body.subarray(-7), Buffer.from('drained'))

    const [expressAborted, vjAborted] = await Promise.all([
      abortIncomingResponse(referenceServer.address().port, '/backpressure-close'),
      abortIncomingResponse(server.address().port, '/backpressure-close'),
    ])
    await Promise.all([referenceBackpressureCloseObservation.closed.promise,
      backpressureCloseObservation.closed.promise])
    assert.equal(referenceBackpressureCloseObservation.writeAccepted, false)
    assert.equal(backpressureCloseObservation.writeAccepted, false,
      'VJ must preserve Node write() false when the response is backpressured')
    assert.deepEqual(referenceBackpressureCloseObservation.events, ['close'])
    assert.equal(backpressureCloseObservation.drainListenersAtWait, 1,
      'VJ must attach one Node drain waiter after write returns false')
    assert.deepEqual(backpressureCloseObservation.events, ['close'])
    assert.equal(backpressureCloseObservation.writableFinishedAtClose, false)
    assert.equal(backpressureCloseObservation.drainListenersAfterClose, 0,
      'VJ must remove the drain waiter after response close')
    assert.equal(expressAborted.status, 200)
    assert.equal(vjAborted.status, 200)
    let closeTaskState = ''
    const closeStateDeadline = Date.now() + 5000
    while (closeTaskState !== 'waiting' && Date.now() < closeStateDeadline) {
      const closeState = await collect(server.address().port, '/backpressure-close-state')
      closeTaskState = closeState.body.toString('utf8')
      if (closeTaskState !== 'waiting') await new Promise(resolve => setTimeout(resolve, 5))
    }
    assert.equal(closeTaskState, 'waiting',
      'request-scope cancellation must stop the handler continuation after its pending drain Task')
    const healthAfterDrainAbort = await collect(server.address().port, '/health')
    assert.equal(healthAfterDrainAbort.body.toString('utf8'), 'node-app-root-ok')
    assert.equal(seen.writeHeadReceiver, seen.response)
    assert.equal(seen.endReceiver, seen.response)
    assert.equal(seen.appHandleReceiver, app)
    assert.equal(seen.referenceAppHandleReceiver, referenceApp)
    assert.deepEqual(lifecycle, ['finish', 'close', 'finish', 'close', 'close',
      'finish', 'close', 'finish', 'close'])
    routerServer = http.createServer(router).listen(0, '127.0.0.1')
    referenceRouterServer = http.createServer((request, response) =>
      referenceApp.router(request, response, error => {
        if (error) response.destroy(error)
      })).listen(0, '127.0.0.1')
    await Promise.all([routerServer, referenceRouterServer].map(activeServer =>
      new Promise((resolve, reject) => {
        activeServer.once('listening', resolve)
        activeServer.once('error', reject)
      })))
    const routerHttpResult = await collect(routerServer.address().port, '/health')
    const referenceRouterResult = await collect(referenceRouterServer.address().port, '/health')
    assert.equal(routerHttpResult.status, referenceRouterResult.status)
    assert.deepEqual(routerHttpResult.body, referenceRouterResult.body)
    const routerHeaderPairs = []
    for (let index = 0; index < routerHttpResult.rawHeaders.length; index += 2) {
      routerHeaderPairs.push([routerHttpResult.rawHeaders[index], routerHttpResult.rawHeaders[index + 1]])
    }
    const poweredByHeaders = routerHeaderPairs.filter(([name]) => name.toLowerCase() === 'x-powered-by')
    assert.deepEqual(normalizedRawHeaders(routerHttpResult.rawHeaders),
      normalizedRawHeaders(referenceRouterResult.rawHeaders))
    assert.deepEqual(poweredByHeaders, [], 'router-only dispatch omits the app-level default header')
    assert.equal(seen.routerHandleReceiver, router)
    const parentNextCalls = new Map()
    const referenceParentNextCalls = new Map()
    const makeParentObservation = () => ({ bufferedBeforeDispatch: 0,
      requestEnded: false, requestCompleteAtResponse: null, rawTrailers: [],
      destroyAfterComplete: 0, flowAfterPause: null, bytesBeforeResume: null,
      body: Buffer.alloc(0), pauseObserved: deferred(), ended: deferred() })
    const parentObservations = new Map([
      ['/unmatched-body', makeParentObservation()],
      ['/unmatched-drain', makeParentObservation()],
      ['/unmatched-pause', makeParentObservation()],
    ])
    const referenceParentObservations = new Map([
      ['/unmatched-body', makeParentObservation()],
      ['/unmatched-drain', makeParentObservation()],
      ['/unmatched-pause', makeParentObservation()],
    ])
    const parentEntered = new Map([
      ['/unmatched-body', deferred()],
      ['/unmatched-drain', deferred()],
      ['/unmatched-pause', deferred()],
    ])
    const referenceParentEntered = new Map([
      ['/unmatched-body', deferred()],
      ['/unmatched-drain', deferred()],
      ['/unmatched-pause', deferred()],
    ])
    const parentFallback = (request, response, calls, entered, observations) => {
      calls.set(request.url, (calls.get(request.url) || 0) + 1)
      if (request.url === '/unmatched-drain') {
        entered.get(request.url).resolve()
        request.resume()
        if (!response.headersSent) response.writeHead(200, ['content-type', 'text/plain'])
        response.end('early-parent-response')
        return
      }
      if (request.url === '/unmatched-pause') {
        const observation = observations.get(request.url)
        const received = []
        request.pause()
        request.on('data', chunk => received.push(chunk))
        entered.get(request.url).resolve()
        setTimeout(() => {
          observation.flowAfterPause = request.readableFlowing
          observation.bytesBeforeResume = Buffer.concat(received).length
          observation.pauseObserved.resolve()
          request.resume()
        }, 30)
        request.once('end', () => {
          observation.body = Buffer.concat(received)
          if (!response.headersSent) response.writeHead(200, ['content-type', 'application/octet-stream'])
          response.end(observation.body)
        })
        return
      }
      if (request.method === 'POST') {
        const received = []
        request.on('data', chunk => received.push(chunk))
        entered.get(request.url)?.resolve()
        request.once('end', () => {
          const rawTrailers = request.rawTrailers
          const trailer = rawTrailers.length >= 4
            ? `${rawTrailers[0]}=${rawTrailers[1]}|${rawTrailers[2]}=${rawTrailers[3]}` : ''
          const body = Buffer.concat(received)
          if (!response.headersSent) {
            response.writeHead(200, ['content-type', 'application/octet-stream',
              'x-request-trailers', trailer, 'x-request-body-bytes', String(body.length)])
          }
          response.end(body)
        })
        return
      }
      if (!response.headersSent) response.writeHead(200, ['content-type', 'text/plain'])
      response.end('parent-fallback')
    }
    const mountParentRouter = (request, response, selectedRouter, calls, entered, observations) => {
      const next = error => {
        if (error) {
          response.destroy(error)
          return
        }
        parentFallback(request, response, calls, entered, observations)
      }
      const observation = observations.get(request.url)
      if (!observation) {
        selectedRouter(request, response, next)
        return
      }
      response.once('finish', () => { observation.requestCompleteAtResponse = request.complete })
      request.once('end', () => {
        observation.requestEnded = true
        observation.rawTrailers = request.rawTrailers.slice()
        observation.ended.resolve()
      })
      if (request.url === '/unmatched-drain') {
        const destroy = request.destroy
        request.destroy = function (...args) {
          if (request.complete) observation.destroyAfterComplete += 1
          return Reflect.apply(destroy, this, args)
        }
      }
      if (request.url === '/unmatched-pause') {
        selectedRouter(request, response, next)
        return
      }
      const dispatchWhenBuffered = () => {
        if (request.readableLength === 0) return
        observation.bufferedBeforeDispatch = request.readableLength
        request.off('readable', dispatchWhenBuffered)
        selectedRouter(request, response, next)
      }
      request.on('readable', dispatchWhenBuffered)
      dispatchWhenBuffered()
    }
    parentRouterServer = http.createServer((request, response) =>
      mountParentRouter(request, response, router, parentNextCalls, parentEntered, parentObservations))
      .listen(0, '127.0.0.1')
    referenceParentRouterServer = http.createServer((request, response) =>
      mountParentRouter(request, response, referenceRouter, referenceParentNextCalls,
        referenceParentEntered, referenceParentObservations)).listen(0, '127.0.0.1')
    await Promise.all([parentRouterServer, referenceParentRouterServer].map(activeServer =>
      new Promise((resolve, reject) => {
        activeServer.once('listening', resolve)
        activeServer.once('error', reject)
      })))
    const parentMiss = await collect(parentRouterServer.address().port, '/unmatched')
    const referenceParentMiss = await collect(referenceParentRouterServer.address().port, '/unmatched')
    assert.equal(parentNextCalls.get('/unmatched'), 1, 'unmatched VJ app.router request must call parent next once')
    assert.equal(referenceParentNextCalls.get('/unmatched'), 1, 'unmatched Express app.router request must call parent next once')
    assert.equal(parentMiss.status, referenceParentMiss.status)
    assert.deepEqual(normalizedRawHeaders(parentMiss.rawHeaders),
      normalizedRawHeaders(referenceParentMiss.rawHeaders))
    assert.deepEqual(parentMiss.body, referenceParentMiss.body)
    const precommit = await collect(parentRouterServer.address().port, '/precommit')
    const referencePrecommit = await collect(referenceParentRouterServer.address().port, '/precommit')
    assert.equal(parentNextCalls.get('/precommit'), 1)
    assert.equal(referenceParentNextCalls.get('/precommit'), 1)
    assert.equal(precommit.status, referencePrecommit.status)
    assert.deepEqual(normalizedRawHeaders(precommit.rawHeaders),
      normalizedRawHeaders(referencePrecommit.rawHeaders))
    assert.deepEqual(precommit.body, referencePrecommit.body)

    const fallthroughBody = Buffer.alloc(256 * 1024, 0x62)
    const fallthroughChunks = []
    for (let offset = 0; offset < fallthroughBody.length; offset += 64 * 1024) {
      fallthroughChunks.push(fallthroughBody.subarray(offset, Math.min(offset + 64 * 1024, fallthroughBody.length)))
    }
    const uploadTrailers = { 'X-Upload-End': 'yes', 'X-Upload-Count': '3' }
    const parentBodyObservation = parentObservations.get('/unmatched-body')
    const referenceBodyObservation = referenceParentObservations.get('/unmatched-body')
    const parentPost = await collectStagedPost(parentRouterServer.address().port,
      '/unmatched-body', fallthroughChunks[0], fallthroughChunks.slice(1), uploadTrailers,
      parentEntered.get('/unmatched-body'), parentBodyObservation.ended)
    const referenceParentPost = await collectStagedPost(referenceParentRouterServer.address().port,
      '/unmatched-body', fallthroughChunks[0], fallthroughChunks.slice(1), uploadTrailers,
      referenceParentEntered.get('/unmatched-body'), referenceBodyObservation.ended)
    assert.equal(parentNextCalls.get('/unmatched-body'), 1)
    assert.equal(referenceParentNextCalls.get('/unmatched-body'), 1)
    assert.ok(parentBodyObservation.bufferedBeforeDispatch > 0,
      'the initial POST bytes must already be buffered before VJ router dispatch')
    assert.ok(referenceBodyObservation.bufferedBeforeDispatch > 0,
      'the initial POST bytes must already be buffered before Express router dispatch')
    assert.equal(parentBodyObservation.requestEnded, true)
    assert.equal(referenceBodyObservation.requestEnded, true)
    assert.deepEqual(parentBodyObservation.rawTrailers, referenceBodyObservation.rawTrailers)
    assert.equal(parentPost.status, referenceParentPost.status)
    assert.deepEqual(normalizedRawHeaders(parentPost.rawHeaders),
      normalizedRawHeaders(referenceParentPost.rawHeaders))
    assert.deepEqual(parentPost.body, referenceParentPost.body)
    assert.equal(parentPost.body.length, fallthroughBody.length)
    assert.match(parentPost.rawHeaders.join('\n'), /X-Upload-End=yes\|X-Upload-Count=3/)

    const pausedBody = Buffer.alloc(96 * 1024, 0x70)
    const pausedChunks = []
    for (let offset = 0; offset < pausedBody.length; offset += 16 * 1024) {
      pausedChunks.push(pausedBody.subarray(offset, Math.min(offset + 16 * 1024, pausedBody.length)))
    }
    const pausedObservation = parentObservations.get('/unmatched-pause')
    const referencePausedObservation = referenceParentObservations.get('/unmatched-pause')
    const pausedResponse = await collectStagedPost(parentRouterServer.address().port,
      '/unmatched-pause', pausedChunks[0], pausedChunks.slice(1), null,
      parentEntered.get('/unmatched-pause'), pausedObservation.ended)
    const referencePausedResponse = await collectStagedPost(referenceParentRouterServer.address().port,
      '/unmatched-pause', pausedChunks[0], pausedChunks.slice(1), null,
      referenceParentEntered.get('/unmatched-pause'), referencePausedObservation.ended)
    await Promise.all([pausedObservation.pauseObserved.promise,
      referencePausedObservation.pauseObserved.promise])
    assert.equal(parentNextCalls.get('/unmatched-pause'), 1)
    assert.equal(referenceParentNextCalls.get('/unmatched-pause'), 1)
    assert.equal(pausedObservation.flowAfterPause, false,
      'VJ handoff must preserve a parent pause until the parent resumes the request')
    assert.equal(referencePausedObservation.flowAfterPause, false)
    assert.equal(pausedObservation.bytesBeforeResume, 0)
    assert.equal(referencePausedObservation.bytesBeforeResume, 0)
    assert.deepEqual(pausedObservation.body, referencePausedObservation.body)
    assert.deepEqual(pausedResponse.body, referencePausedResponse.body)

    const drainBody = Buffer.alloc(64 * 1024, 0x64)
    const drainChunks = []
    for (let offset = 0; offset < drainBody.length; offset += 16 * 1024) {
      drainChunks.push(drainBody.subarray(offset, Math.min(offset + 16 * 1024, drainBody.length)))
    }
    const parentDrainObservation = parentObservations.get('/unmatched-drain')
    const referenceDrainObservation = referenceParentObservations.get('/unmatched-drain')
    const referenceEarlyParentResponse = await collectStagedPost(referenceParentRouterServer.address().port,
      '/unmatched-drain', drainChunks[0], drainChunks.slice(1), null,
      referenceParentEntered.get('/unmatched-drain'), referenceDrainObservation.ended, true)
    const earlyParentResponse = await collectStagedPost(parentRouterServer.address().port,
      '/unmatched-drain', drainChunks[0], drainChunks.slice(1), null,
      parentEntered.get('/unmatched-drain'), parentDrainObservation.ended, true)
    assert.equal(parentNextCalls.get('/unmatched-drain'), 1)
    assert.equal(referenceParentNextCalls.get('/unmatched-drain'), 1)
    assert.equal(parentDrainObservation.bufferedBeforeDispatch > 0, true)
    assert.equal(referenceDrainObservation.bufferedBeforeDispatch > 0, true)
    assert.equal(parentDrainObservation.requestCompleteAtResponse, false,
      'parent response must finish while the incoming request body is still open')
    assert.equal(referenceDrainObservation.requestCompleteAtResponse, false)
    assert.equal(parentDrainObservation.requestEnded, true)
    assert.equal(referenceDrainObservation.requestEnded, true)
    assert.equal(earlyParentResponse.status, referenceEarlyParentResponse.status)
    assert.deepEqual(normalizedRawHeaders(earlyParentResponse.rawHeaders),
      normalizedRawHeaders(referenceEarlyParentResponse.rawHeaders))
    assert.deepEqual(earlyParentResponse.body, referenceEarlyParentResponse.body)

    handleServer = http.createServer((request, response) => app.handle(request, response))
      .listen(0, '127.0.0.1')
    referenceHandleServer = http.createServer((request, response) =>
      referenceApp.handle(request, response)).listen(0, '127.0.0.1')
    await Promise.all([handleServer, referenceHandleServer].map(activeServer =>
      new Promise((resolve, reject) => {
        activeServer.once('listening', resolve)
        activeServer.once('error', reject)
      })))
    const handleResult = await collect(handleServer.address().port, '/health')
    const referenceHandleResult = await collect(referenceHandleServer.address().port, '/health')
    assert.equal(handleResult.status, referenceHandleResult.status)
    assert.deepEqual(normalizedRawHeaders(handleResult.rawHeaders),
      normalizedRawHeaders(referenceHandleResult.rawHeaders))
    assert.deepEqual(handleResult.body, referenceHandleResult.body)
    assert.equal(seen.appHandleReceiver, app)
    assert.equal(seen.referenceAppHandleReceiver, referenceApp)

    const bodyLength = Number(process.env.VJ_NODE_LIVE_BODY_BYTES || 256 * 1024)
    assert.ok(Number.isSafeInteger(bodyLength) && bodyLength > 0 && bodyLength <= 1024 * 1024,
      'VJ_NODE_LIVE_BODY_BYTES must be between 1 and 1048576')
    const body = Buffer.alloc(bodyLength, 0x61)
    const chunks = []
    for (let offset = 0; offset < body.length; offset += 64 * 1024) {
      chunks.push(body.subarray(offset, Math.min(offset + 64 * 1024, body.length)))
    }
    const posted = await collectPost(server.address().port, '/body', chunks,
      { 'X-Upload-End': 'yes', 'X-Upload-Count': '3' })
    const referencePost = await collectPost(referenceServer.address().port, '/body', chunks,
      { 'X-Upload-End': 'yes', 'X-Upload-Count': '3' })
    assert.ok(seen.bodyChunks >= (body.length > 64 * 1024 ? 2 : 1),
      'request size must exercise the intended Node Readable chunk count')
    assert.equal(seen.bodyReadableEnded, true)
    assert.equal(seen.bodyComplete, true)
    assert.deepEqual(seen.bodyDataChunks, seen.referenceBodyDataChunks,
      'IncomingMessage data chunks must preserve event order and bytes')
    assert.equal(seen.bodyReadableEnded, seen.referenceBodyReadableEnded)
    assert.equal(seen.bodyComplete, seen.referenceBodyComplete)
    assert.equal(posted.status, referencePost.status)
    assert.deepEqual(normalizedRawHeaders(posted.rawHeaders), normalizedRawHeaders(referencePost.rawHeaders))
    assert.deepEqual(posted.body, referencePost.body)

    const delayedPost = await collectPost(server.address().port, '/delayed-body', chunks,
      { 'X-Upload-End': 'yes', 'X-Upload-Count': '3' })
    const referenceDelayedPost = await collectPost(referenceServer.address().port, '/delayed-body', chunks,
      { 'X-Upload-End': 'yes', 'X-Upload-Count': '3' })
    assert.equal(delayedPost.status, referenceDelayedPost.status)
    assert.deepEqual(normalizedRawHeaders(delayedPost.rawHeaders),
      normalizedRawHeaders(referenceDelayedPost.rawHeaders))
    assert.deepEqual(delayedPost.body, referenceDelayedPost.body)

    const abortChunk = Buffer.alloc(32 * 1024, 0x61)
    await abortPost(server.address().port, '/body-abort', abortChunk,
      abortedRequests.vj.firstData, abortedRequests.vj.closed)
    await abortPost(referenceServer.address().port, '/body-abort', abortChunk,
      abortedRequests.express.firstData, abortedRequests.express.closed)
    assert.deepEqual(abortedRequests.vj.events, abortedRequests.express.events)
    assert.ok(abortedRequests.vj.events.includes('aborted'))
    assert.ok(abortedRequests.vj.events.includes('close'))

    const earlyBody = Buffer.alloc(96 * 1024, 0x65)
    const earlyChunks = []
    for (let offset = 0; offset < earlyBody.length; offset += 16 * 1024) {
      earlyChunks.push(earlyBody.subarray(offset, Math.min(offset + 16 * 1024, earlyBody.length)))
    }
    const vjEarly = collectEarlyResponsePost(server.address().port,
      earlyChunks, { 'X-Early-End': 'yes' })
    const expressEarly = collectEarlyResponsePost(referenceServer.address().port,
      earlyChunks, { 'X-Early-End': 'yes' })
    const [earlyResponse, referenceEarlyResponse] = await Promise.all([
      vjEarly.response, expressEarly.response,
    ])
    assert.equal(earlyResponse.responseBeforeTail, true)
    assert.equal(referenceEarlyResponse.responseBeforeTail, true)
    assert.equal(seen.earlyRequestCompleteAtFinish, false)
    assert.equal(seen.referenceEarlyRequestCompleteAtFinish, false)
    assert.equal(earlyResponse.status, referenceEarlyResponse.status)
    assert.deepEqual(normalizedRawHeaders(earlyResponse.rawHeaders),
      normalizedRawHeaders(referenceEarlyResponse.rawHeaders))
    assert.deepEqual(earlyResponse.body, referenceEarlyResponse.body)
    const [vjReuse, expressReuse] = await Promise.all([
      collectWithAgent(server.address().port, vjEarly.agent, '/health'),
      collectWithAgent(referenceServer.address().port, expressEarly.agent, '/health'),
    ])
    assert.equal(vjReuse.socketLocalPort, earlyResponse.socketLocalPort)
    assert.equal(expressReuse.socketLocalPort, referenceEarlyResponse.socketLocalPort)
    assert.equal(seen.earlyRequestBodyBytes, earlyBody.length)
    assert.equal(seen.referenceEarlyRequestBodyBytes, earlyBody.length)
    assert.equal(seen.earlyRequestCompleteAtEnd, true)
    assert.equal(seen.referenceEarlyRequestCompleteAtEnd, true)
    vjEarly.agent.destroy()
    expressEarly.agent.destroy()

    const partialFirstChunk = Buffer.alloc(16 * 1024, 0x41)
    const partialTail = Buffer.alloc(4 * 1024 * 1024, 0x42)
    const vjPartial = collectPartialReadResponsePost(server.address().port,
      partialFirstChunk, partialTail)
    const expressPartial = collectPartialReadResponsePost(referenceServer.address().port,
      partialFirstChunk, partialTail)
    const [partialResponse, referencePartialResponse] = await Promise.all([
      vjPartial.response, expressPartial.response,
    ])
    assert.equal(partialResponse.responseBeforeTail, true)
    assert.equal(referencePartialResponse.responseBeforeTail, true)
    assert.deepEqual(seen.partialRequestAtAdmission, seen.referencePartialRequestAtAdmission)
    assert.deepEqual(seen.partialRequestAtAdmission, {
      complete: false, readableLength: 0, readableFlowing: null,
    })
    assert.equal(partialResponse.status, referencePartialResponse.status)
    assert.deepEqual(normalizedRawHeaders(partialResponse.rawHeaders),
      normalizedRawHeaders(referencePartialResponse.rawHeaders))
    assert.deepEqual(partialResponse.body, referencePartialResponse.body)
    assert.deepEqual(seen.partialRequestAtFinish, seen.referencePartialRequestAtFinish)
    assert.deepEqual(seen.partialRequestAtFinish, {
      complete: false, readableLength: 0, readableFlowing: null, consuming: true,
    })
    const requestState = request => ({ complete: request.complete,
      readableLength: request.readableLength, readableFlowing: request.readableFlowing,
      consuming: request._consuming })
    seen.partialRequestAfterTail = requestState(seen.partialRequest)
    seen.referencePartialRequestAfterTail = requestState(seen.referencePartialRequest)
    assert.equal(seen.partialRequestAfterTail.complete, false)
    assert.equal(seen.referencePartialRequestAfterTail.complete, false)
    assert.equal(seen.partialRequestAfterTail.readableFlowing,
      seen.referencePartialRequestAfterTail.readableFlowing)
    assert.equal(seen.partialRequestAfterTail.consuming,
      seen.referencePartialRequestAfterTail.consuming)
    assert.ok(seen.partialRequestAfterTail.readableLength > 0 &&
      seen.partialRequestAfterTail.readableLength <= partialTail.length,
    'VJ must retain some but not more than the unread request tail')
    assert.ok(seen.referencePartialRequestAfterTail.readableLength > 0 &&
      seen.referencePartialRequestAfterTail.readableLength <= partialTail.length,
    'Express must retain some but not more than the unread request tail')
    assert.equal(partialResponse.uploadFinished, referencePartialResponse.uploadFinished)
    assert.equal(partialResponse.healthResponseReceived, referencePartialResponse.healthResponseReceived)
    assert.equal(partialResponse.sameAgentSocketReused, referencePartialResponse.sameAgentSocketReused)
    vjPartial.agent.destroy()
    expressPartial.agent.destroy()

    const pendingUpload = http.request({ host: '127.0.0.1', port: server.address().port,
      path: '/hold', method: 'POST', agent: false })
    pendingUpload.on('error', () => {})
    pendingUpload.write('pending-body')
    let heldTimer
    try {
      await Promise.race([heldChunk, new Promise((_, reject) => {
        heldTimer = setTimeout(() => reject(
          new Error('server did not observe the held request chunk')), 10000)
      })])
    } finally {
      clearTimeout(heldTimer)
    }
    const destroyCountBeforeHostClose = parentDrainObservation.destroyAfterComplete
    host.close()
    assert.equal(parentDrainObservation.destroyAfterComplete, destroyCountBeforeHostClose,
      'completed request state must be removed before host shutdown')
    let closeTimer
    let closeResult
    try {
      closeResult = await Promise.race([heldResponseClosed, new Promise((_, reject) => {
        closeTimer = setTimeout(() => reject(
          new Error('host.close did not close the pending Node ServerResponse')), 2000)
      })])
    } finally {
      clearTimeout(closeTimer)
    }
    assert.deepEqual(closeResult, { destroyed: true, writableFinished: false })
    pendingUpload.destroy()

    const closeLifecycle = []
    for (const scenario of ['parent-next', 'finish-listener']) {
      const child = spawnSync(process.execPath, [
        'vj_packages/backendBoot/tests/check_node_live_close_lifecycle.cjs',
        mode, scenario, addon, input, executable,
      ], { cwd: process.cwd(), encoding: 'utf8', timeout: 10000 })
      assert.equal(child.status, 0,
        `${scenario} must close outside the native scheduler turn: ${child.stderr || child.signal}`)
      closeLifecycle.push(JSON.parse(child.stdout.trim()))
    }

    process.stdout.write(`${JSON.stringify({ mode, callable: true, routerIdentityStable: true,
      status: result.status, rawHeaders: result.rawHeaders, bodyHex: result.body.toString('hex'),
      requestMethod: seen.request.method, requestUrl: seen.request.url,
      responseReceiverIdentity: true, lifecycle,
      appRouterHeaderParity: true, appRouterHeaderDifference: poweredByHeaders,
      directRouterBody: direct, expressStatus: reference.status, expressRawHeaders: reference.rawHeaders,
      expressBodyHex: reference.body.toString('hex'), expressParity: true,
      streamedRequestBytes: body.length, requestDataEvents: seen.bodyChunks,
      expressDelayedReadDataEvents: seen.referenceDelayedBodyChunks,
      delayedReadParity: true,
      requestAbortEventOrder: abortedRequests.vj.events,
      earlyResponseBeforeRequestEnd: true, earlyResponseSocketReused: true,
      earlyUploadAfterResponse: { vjBytes: seen.earlyRequestBodyBytes,
        expressBytes: seen.referenceEarlyRequestBodyBytes,
        vjCompleteAtEnd: seen.earlyRequestCompleteAtEnd,
        expressCompleteAtEnd: seen.referenceEarlyRequestCompleteAtEnd },
      partialReadEarlyResponse: { vjAtFinish: seen.partialRequestAtFinish,
        expressAtFinish: seen.referencePartialRequestAtFinish,
        vjAtAdmission: seen.partialRequestAtAdmission,
        expressAtAdmission: seen.referencePartialRequestAtAdmission,
        vjAfterTail: seen.partialRequestAfterTail,
        expressAfterTail: seen.referencePartialRequestAfterTail,
        uploadFinished: partialResponse.uploadFinished,
        healthResponseReceived: partialResponse.healthResponseReceived,
        sameAgentSocketReused: partialResponse.sameAgentSocketReused },
      parentPausePreserved: true, parentPauseBytesBeforeResume: 0,
      hostCloseReentrancy: closeLifecycle,
      requestReadableEnded: seen.bodyReadableEnded, requestComplete: seen.bodyComplete,
      backpressure: { expressWriteAccepted: seen.referenceBackpressureWriteAccepted,
        closeExpressWriteAccepted: referenceBackpressureCloseObservation.writeAccepted,
        closeVjWriteAccepted: backpressureCloseObservation.writeAccepted,
        expressEvents: backpressureObservations.express.events,
        vjEvents: backpressureObservations.vj.events,
        closeEvents: backpressureCloseObservation.events,
        closeTaskState,
        closeDrainListenersAtWait: backpressureCloseObservation.drainListenersAtWait,
        closeDrainListenersAfterClose: backpressureCloseObservation.drainListenersAfterClose,
        expressWritableEndedAtDrain: backpressureObservations.express.writableEndedAtDrain,
        vjWritableEndedAtDrain: backpressureObservations.vj.writableEndedAtDrain,
        bodyBytes: vjBackpressure.body.length,
        drainBeforeResume: [expressBackpressure.drainBeforeResume, vjBackpressure.drainBeforeResume],
        finishBeforeResume: [expressBackpressure.finishBeforeResume, vjBackpressure.finishBeforeResume] },
      trailerParity: true, inFlightHostClose: true })}\n`)
  } finally {
    stagedAgent.destroy()
    for (const activeServer of [referenceParentRouterServer, parentRouterServer,
      referenceHandleServer, handleServer,
      referenceRouterServer, routerServer, referenceServer, server]) {
      if (!activeServer || !activeServer.listening) continue
      activeServer.closeAllConnections()
      await new Promise(resolve => activeServer.close(() => resolve()))
    }
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
