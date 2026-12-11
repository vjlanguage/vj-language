'use strict'

const assert = require('node:assert/strict')
const { spawn } = require('node:child_process')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const [mode, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && inputPath && executablePath,
  'expected source|vjp mode, VJ input, and compiler')
assert.ok(mode === 'source' || mode === 'vjp', `unsupported mode: ${mode}`)

function deferred() {
  let resolve
  const promise = new Promise(accept => { resolve = accept })
  return { promise, resolve }
}

function normalizedRawHeaders(headers) {
  const normalized = []
  for (let index = 0; index < headers.length; index += 2) {
    normalized.push(headers[index], headers[index].toLowerCase() === 'date'
      ? '<date>' : headers[index + 1])
  }
  return normalized
}

function collectPaused(port, beforeResume, timeoutMs = 15000) {
  return new Promise((resolve, reject) => {
    let settled = false
    let request
    let resumeTimer
    let stateBeforeResume
    const finish = (callback, value) => {
      if (settled) return
      settled = true
      clearTimeout(timer)
      clearTimeout(resumeTimer)
      callback(value)
    }
    const timer = setTimeout(() => {
      const error = new Error(`native backpressure request timed out after ${timeoutMs}ms`)
      request.destroy(error)
      finish(reject, error)
    }, timeoutMs)
    request = http.get({ host: '127.0.0.1', port, path: '/backpressure', agent: false }, response => {
      const chunks = []
      response.pause()
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', error => finish(reject, error))
      response.once('end', () => finish(resolve, {
        status: response.statusCode,
        rawHeaders: response.rawHeaders,
        body: Buffer.concat(chunks),
        beforeResume: stateBeforeResume,
      }))
      resumeTimer = setTimeout(() => {
        stateBeforeResume = beforeResume()
        response.resume()
      }, 150)
    })
    request.once('error', error => finish(reject, error))
  })
}

function collect(port, requestPath, timeoutMs = 5000) {
  return new Promise((resolve, reject) => {
    let request
    const timer = setTimeout(() => {
      const error = new Error(`native health request timed out: ${requestPath}`)
      request.destroy(error)
      reject(error)
    }, timeoutMs)
    request = http.get({ host: '127.0.0.1', port, path: requestPath, agent: false }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', error => { clearTimeout(timer); reject(error) })
      response.once('end', () => {
        clearTimeout(timer)
        resolve({ status: response.statusCode, body: Buffer.concat(chunks) })
      })
    })
    request.once('error', error => { clearTimeout(timer); reject(error) })
  })
}

function abortIncomingResponse(port, requestPath, beforeDestroy = () => {}, timeoutMs = 5000) {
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
      Promise.resolve().then(beforeDestroy).then(() => response.destroy(), error => {
        response.destroy()
        finish(reject, error)
      })
    })
    request.once('error', () => {})
  })
}

async function waitForNativeMarker(predicate, description, diagnostics, timeoutMs = 5000) {
  const deadline = Date.now() + timeoutMs
  while (!predicate()) {
    if (Date.now() >= deadline) {
      throw new Error(`native server did not report ${description}\n${diagnostics()}`)
    }
    await new Promise(resolve => setTimeout(resolve, 5))
  }
}

function waitForEvent(promise, description, timeoutMs = 5000) {
  let timer
  return Promise.race([promise, new Promise((_, reject) => {
    timer = setTimeout(() => reject(new Error(`timed out waiting for ${description}`)), timeoutMs)
  })]).finally(() => clearTimeout(timer))
}

async function main() {
  let expressServer
  let nativeProcess
  let readyTimer
  let exitBeforeReady
  let nativeOutput = ''
  let nativeError = ''
  const nativeReady = deferred()
  const nativeExited = deferred()
  const nativeMarkers = {
    waitingForDrain: false,
    drainTaskResolved: false,
    writeAccepted: false,
    closeWaitingForDrain: false,
    closeUnexpectedDrain: false,
    closeWriteAccepted: false,
  }
  const observeNativeOutput = chunk => {
    nativeOutput += chunk.toString()
    nativeMarkers.waitingForDrain ||= nativeOutput.includes('NATIVE_WAITING_FOR_DRAIN')
    nativeMarkers.drainTaskResolved ||= nativeOutput.includes('NATIVE_DRAIN_TASK_RESOLVED')
    nativeMarkers.writeAccepted ||= nativeOutput.includes('NATIVE_WRITE_ACCEPTED')
    nativeMarkers.closeWaitingForDrain ||= nativeOutput.includes('NATIVE_CLOSE_WAITING_FOR_DRAIN')
    nativeMarkers.closeUnexpectedDrain ||= nativeOutput.includes('NATIVE_CLOSE_UNEXPECTED_DRAIN')
    nativeMarkers.closeWriteAccepted ||= nativeOutput.includes('NATIVE_CLOSE_WRITE_ACCEPTED')
    const matched = nativeOutput.match(/READY ([0-9]+)/)
    if (matched) nativeReady.resolve(Number(matched[1]))
  }

  try {
    nativeProcess = spawn(path.resolve(executablePath), ['run', path.resolve(inputPath)], {
      cwd: process.cwd(),
      stdio: ['ignore', 'pipe', 'pipe'],
    })
    nativeProcess.stdout.on('data', observeNativeOutput)
    nativeProcess.stderr.on('data', chunk => { nativeError += chunk.toString() })
    nativeProcess.once('error', error => nativeReady.resolve(error))
    nativeProcess.once('exit', (code, signal) => {
      nativeExited.resolve({ code, signal })
      if (!nativeMarkers.waitingForDrain) {
        nativeReady.resolve(new Error(`native VJ process exited before listener readiness: ${code}/${signal}\n${nativeError}`))
      }
    })
    readyTimer = setTimeout(() => nativeReady.resolve(
      new Error(`native listener did not become ready\nstdout: ${nativeOutput}\nstderr: ${nativeError}`)), 30000)
    const nativePort = await nativeReady.promise
    clearTimeout(readyTimer)
    if (nativePort instanceof Error) throw nativePort

    const express = rootRequire(path.resolve('zig-out/backendBootExpressReference/node_modules/express'))
    const expressApp = express()
    const expressObservation = { events: [], writableEndedAtDrain: null, writeAccepted: null }
    const expectedBody = Buffer.from('0123456789abcdef'.repeat(262144))
    const expressCloseObservation = { events: [], writeAccepted: null, closed: deferred() }
    expressApp.get('/backpressure', (_request, response) => {
      response.once('drain', () => {
        expressObservation.events.push('drain')
        expressObservation.writableEndedAtDrain = response.writableEnded
        response.end('drained')
      })
      response.once('finish', () => expressObservation.events.push('finish'))
      response.once('close', () => expressObservation.events.push('close'))
      response.writeHead(200, ['content-type', 'application/octet-stream'])
      expressObservation.writeAccepted = response.write(expectedBody)
      if (expressObservation.writeAccepted) response.end('write-accepted')
    })
    expressApp.get('/backpressure-close', (_request, response) => {
      response.once('drain', () => expressCloseObservation.events.push('drain'))
      response.once('finish', () => expressCloseObservation.events.push('finish'))
      response.once('close', () => {
        expressCloseObservation.events.push('close')
        expressCloseObservation.closed.resolve()
      })
      response.writeHead(200, ['content-type', 'application/octet-stream'])
      expressCloseObservation.writeAccepted = response.write(expectedBody)
    })
    expressServer = http.createServer(expressApp)
    await new Promise((resolve, reject) => {
      expressServer.once('error', reject)
      expressServer.listen(0, '127.0.0.1', resolve)
    })

    const expressResponse = await collectPaused(expressServer.address().port, () => ({
      events: [...expressObservation.events],
      waitingForDrain: false,
      drainTaskResolved: expressObservation.events.includes('drain'),
    }))
    const nativeResponse = await collectPaused(nativePort, () => ({
      events: [],
      waitingForDrain: nativeMarkers.waitingForDrain,
      drainTaskResolved: nativeMarkers.drainTaskResolved,
    }))

    assert.equal(expressObservation.writeAccepted, false)
    assert.deepEqual(expressResponse.beforeResume.events, [])
    assert.equal(nativeResponse.beforeResume.waitingForDrain, true,
      `native write must report backpressure before awaiting drain: ${nativeOutput}`)
    assert.equal(nativeResponse.beforeResume.drainTaskResolved, false,
      `native drain Task must remain pending while client reads are paused: ${nativeOutput}`)
    assert.equal(nativeMarkers.drainTaskResolved, true,
      `native drain Task must settle after client resumes: ${nativeOutput}\n${nativeError}`)
    assert.equal(nativeMarkers.writeAccepted, false)
    assert.deepEqual(expressObservation.events, ['drain', 'finish', 'close'])
    assert.equal(expressObservation.writableEndedAtDrain, false)
    assert.equal(expressResponse.status, nativeResponse.status)
    assert.deepEqual(normalizedRawHeaders(nativeResponse.rawHeaders),
      normalizedRawHeaders(expressResponse.rawHeaders))
    assert.equal(expressResponse.body.length, expectedBody.length + 7)
    assert.deepEqual(nativeResponse.body, expressResponse.body)
    assert.deepEqual(nativeResponse.body.subarray(-7), Buffer.from('drained'))

    const [expressAborted, nativeAborted] = await Promise.all([
      abortIncomingResponse(expressServer.address().port, '/backpressure-close'),
      abortIncomingResponse(nativePort, '/backpressure-close', () => waitForNativeMarker(
        () => nativeMarkers.closeWaitingForDrain, 'pending native drain Task',
        () => `stdout: ${nativeOutput}\nstderr: ${nativeError}`)),
    ])
    await waitForEvent(expressCloseObservation.closed.promise, 'Express ServerResponse close')
    assert.equal(expressCloseObservation.writeAccepted, false)
    assert.deepEqual(expressCloseObservation.events, ['close'])
    assert.equal(nativeMarkers.closeWaitingForDrain, true,
      `native response must enter the pending drain state before close: ${nativeOutput}`)
    assert.equal(nativeMarkers.closeUnexpectedDrain, false)
    assert.equal(nativeMarkers.closeWriteAccepted, false)
    assert.equal(expressAborted.status, 200)
    assert.equal(nativeAborted.status, 200)
    let nativeCloseTaskState = ''
    const closeStateDeadline = Date.now() + 5000
    while (nativeCloseTaskState !== 'waiting' && Date.now() < closeStateDeadline) {
      const closeState = await collect(nativePort, '/backpressure-close-state')
      nativeCloseTaskState = closeState.body.toString('utf8')
      if (nativeCloseTaskState !== 'waiting') await new Promise(resolve => setTimeout(resolve, 5))
    }
    assert.equal(nativeCloseTaskState, 'waiting',
      `native request cancellation must stop the handler continuation after its pending drain Task: ${nativeOutput}\n${nativeError}`)
    const nativeHealth = await collect(nativePort, '/health')
    assert.equal(nativeHealth.status, 200)
    assert.deepEqual(nativeHealth.body, Buffer.from('native-healthy'))

    process.stdout.write(`${JSON.stringify({ mode, node: process.version,
      expressWriteAccepted: expressObservation.writeAccepted,
      nativeWriteAccepted: nativeMarkers.writeAccepted,
      expressEvents: expressObservation.events,
      expressWritableEndedAtDrain: expressObservation.writableEndedAtDrain,
      drainTaskPendingBeforeResume: !nativeResponse.beforeResume.drainTaskResolved,
      drainTaskResolvedAfterResume: nativeMarkers.drainTaskResolved,
      expressCloseEvents: expressCloseObservation.events,
      nativeDrainContinuationAfterClose: nativeCloseTaskState,
      nativeHealthAfterClose: nativeHealth.body.toString('utf8'),
      bodyBytes: nativeResponse.body.length,
      rawHeaders: normalizedRawHeaders(nativeResponse.rawHeaders),
      exactBodyParity: true })}\n`)
  } finally {
    clearTimeout(readyTimer)
    if (expressServer) {
      expressServer.closeAllConnections()
      await new Promise(resolve => expressServer.close(() => resolve()))
    }
    if (nativeProcess && nativeProcess.exitCode === null && nativeProcess.signalCode === null) {
      nativeProcess.kill('SIGTERM')
      await Promise.race([nativeExited.promise, new Promise(resolve => setTimeout(resolve, 2000))])
      if (nativeProcess.exitCode === null && nativeProcess.signalCode === null)
        nativeProcess.kill('SIGKILL')
    }
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
