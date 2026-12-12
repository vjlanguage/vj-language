'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, sourcePath, vjpPath, executablePath, referenceRoot] = process.argv.slice(2)
assert.ok(mode && addonPath && sourcePath && vjpPath && executablePath && referenceRoot,
  'expected source|vjp, Node addon, VJ source, VJP, compiler, and Express dependency root')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)
assert.equal(process.versions.node, '26.13.0')

const modules = path.resolve(referenceRoot, 'node_modules')
const express = rootRequire(path.join(modules, 'express'))
const expressVersion = rootRequire(path.join(modules, 'express/package.json')).version
const routerVersion = rootRequire(path.join(modules, 'router/package.json')).version
assert.equal(expressVersion, '5.3.0')
assert.equal(routerVersion, '2.3.0')

const host = mode === 'source'
  ? loadSource(path.resolve(addonPath), path.resolve(sourcePath), path.resolve(executablePath))
  : load(path.resolve(addonPath), path.resolve(vjpPath), path.resolve(executablePath))
assert.ok(host)

function listen(handler) {
  const server = http.createServer(handler)
  return new Promise(resolve => server.listen(0, '127.0.0.1', () => resolve(server)))
}

async function close(server) {
  if (!server?.listening) return
  const closed = new Promise(resolve => server.once('close', resolve))
  server.close(() => {})
  server.closeAllConnections()
  await closed
}

function collect(port, pathname, resetPeer = false, agent) {
  return new Promise((resolve, reject) => {
    const request = http.get({ host: '127.0.0.1', port, path: pathname, agent }, response => {
      const chunks = []
      let settled = false
      const finish = body => {
        if (settled) return
        settled = true
        resolve({ status: response.statusCode, rawHeaders: response.rawHeaders,
          body: Buffer.concat(chunks), receivedBytes: body })
      }
      response.on('data', chunk => {
        chunks.push(chunk)
        if (resetPeer) {
          const received = chunk.length
          response.destroy()
          finish(received)
        }
      })
      response.once('end', () => finish(Buffer.concat(chunks).length))
      response.once('aborted', () => finish(Buffer.concat(chunks).length))
      response.once('error', () => finish(Buffer.concat(chunks).length))
      request.setTimeout(5000, () => request.destroy(new Error('end callback request timed out')))
    })
    request.once('error', error => {
      if (resetPeer && error.code === 'ECONNRESET') return
      if (!resetPeer) reject(error)
    })
  })
}

function describeValue(value) {
  if (value === null) return { type: 'null' }
  if (value === undefined) return { type: 'undefined' }
  if (value instanceof Error) return { type: 'Error', name: value.name,
    code: value.code ?? null, message: value.message }
  return { type: typeof value, value: String(value) }
}

function describeErrorShape(error) {
  const descriptor = key => {
    const value = Object.getOwnPropertyDescriptor(error, key)
    if (!value) return null
    return {
      configurable: value.configurable,
      enumerable: value.enumerable,
      writable: value.writable,
      hasGetter: typeof value.get === 'function',
      hasSetter: typeof value.set === 'function',
    }
  }
  return {
    isError: error instanceof Error,
    isTypeError: error instanceof TypeError,
    prototypeIsTypeError: Object.getPrototypeOf(error) === TypeError.prototype,
    ownKeys: Object.getOwnPropertyNames(error).sort(),
    name: error.name,
    nameIsOwn: Object.hasOwn(error, 'name'),
    nameDescriptor: descriptor('name'),
    message: error.message,
    messageIsOwn: Object.hasOwn(error, 'message'),
    messageDescriptor: descriptor('message'),
    stackIsOwn: Object.hasOwn(error, 'stack'),
    stackType: typeof error.stack,
    stackFirstLine: typeof error.stack === 'string' ? error.stack.split('\n', 1)[0] : null,
    stackDescriptor: descriptor('stack'),
    toString: Error.prototype.toString.call(error),
  }
}

function sameErrorShape(actual, expected) {
  return Object.getPrototypeOf(actual) === Object.getPrototypeOf(expected) &&
    JSON.stringify(describeErrorShape(actual)) === JSON.stringify(describeErrorShape(expected))
}

function normalizeHeaders(rawHeaders) {
  const normalized = []
  for (let i = 0; i < rawHeaders.length; i += 2) {
    normalized.push(rawHeaders[i], rawHeaders[i].toLowerCase() === 'date'
      ? '<date>' : rawHeaders[i + 1])
  }
  return normalized
}

function observe(app) {
  const records = new Map()
  const originalHandle = app.handle
  app.handle = function observeEndCallback(request, response, next) {
    const pathname = request.url
    const responseState = () => ({ writableFinished: response.writableFinished,
      finished: response.finished, writableEnded: response.writableEnded,
      destroyed: response.destroyed, closed: response.closed,
      writableLength: response.writableLength })
    const record = { pathname, events: [], endBytes: null, callbackCount: 0,
      callbackArgumentCount: -1, callbackArguments: [], finishSeen: false, closeSeen: false,
      callbackStateOnEntry: null, callbackStateOnReturn: null, finishStateAtEvent: null,
      closeStateAtEvent: null,
      finishEmitCalls: 0, finishEmitError: null, callbackThrow: null }
    let resolveCallback
    record.callbackDone = new Promise(resolve => { resolveCallback = resolve })
    let resolveFinish
    record.finishDone = new Promise(resolve => { resolveFinish = resolve })
    let resolveClose
    record.closeDone = new Promise(resolve => { resolveClose = resolve })
    records.set(pathname, record)
    response.once('finish', () => {
      record.finishSeen = true
      record.finishStateAtEvent = responseState()
      record.events.push('finish')
      resolveFinish()
    })
    response.once('close', () => {
      record.closeSeen = true
      record.closeStateAtEvent = responseState()
      record.events.push('close')
      resolveClose()
    })
    const originalWrite = response.write
    response.write = function observeWrite(chunk, ...args) {
      record.events.push(`write:${Buffer.from(chunk).toString('hex')}`)
      return originalWrite.call(this, chunk, ...args)
    }
    const originalEmit = response.emit
    response.emit = function observeEmit(eventName, ...args) {
      if (eventName === 'finish') record.finishEmitCalls += 1
      try {
        return originalEmit.call(this, eventName, ...args)
      } catch (error) {
        if (eventName === 'finish') record.finishEmitError = `${error.name}:${error.message}`
        throw error
      }
    }
    const originalEnd = response.end
    response.end = function observeEnd(chunk, ...args) {
      if (chunk !== undefined && chunk !== null && typeof chunk !== 'function') {
        record.endBytes = Buffer.from(chunk).length
      }
      record.events.push(`end:${record.endBytes ?? 0}`)
      const endArguments = [chunk, ...args]
      const callbackIndex = endArguments.findIndex(argument => typeof argument === 'function')
      const callback = callbackIndex === -1 ? null : endArguments[callbackIndex]
      const monitor = function observeEndCallback(...callbackArgs) {
        record.callbackCount += 1
        record.callbackArgumentCount = callbackArgs.length
        record.callbackArguments = callbackArgs.map(describeValue)
        record.callbackStateOnEntry = responseState()
        record.events.push('end-callback')
        try {
          if (callback) return callback.apply(this, callbackArgs)
          return undefined
        } catch (error) {
          record.callbackThrow = describeValue(error)
          throw error
        } finally {
          record.callbackStateOnReturn = responseState()
          resolveCallback()
        }
      }
      if (callbackIndex === -1) endArguments.push(monitor)
      else endArguments[callbackIndex] = monitor
      return originalEnd.apply(this, endArguments)
    }
    return originalHandle.call(this, request, response, next)
  }
  return records
}

function sameCallbackArgs(left, right) {
  return left.callbackCount === 1 && right.callbackCount === 1 &&
    left.callbackArgumentCount === right.callbackArgumentCount &&
    JSON.stringify(left.callbackArguments) === JSON.stringify(right.callbackArguments)
}

async function waitForCallback(record) {
  await Promise.race([record.callbackDone,
    new Promise((_, reject) => setTimeout(() => reject(new Error(
      `ServerResponse.end callback timed out for ${record.pathname}`)), 5000))])
}

async function waitForEvent(event, timeoutMs = 1000) {
  return Promise.race([event.then(() => true), new Promise(resolve => setTimeout(() => resolve(false), timeoutMs))])
}

async function waitForValue(predicate, timeoutMs = 2000) {
  const deadline = Date.now() + timeoutMs
  while (Date.now() < deadline) {
    if (predicate()) return true
    await new Promise(resolve => setTimeout(resolve, 5))
  }
  return predicate()
}

function waitForUncaughtCount(events, count, pathname, expectedVjError) {
  if (events.length >= count) return Promise.resolve()
  return new Promise((resolve, reject) => {
    const timer = setTimeout(() => reject(new Error(
      `uncaughtException count timed out for ${pathname}: expected ${count}, got ${events.length}; ` +
      JSON.stringify(events.map(event => ({ origin: event.origin, value: describeValue(event.value),
        expectedVjErrorIdentity: event.value === expectedVjError,
        siblingRan: event.siblingRan }))))), 5000)
    const check = () => {
      if (events.length < count) return
      clearTimeout(timer)
      resolve()
    }
    process.nextTick(check)
    events.onChange = check
  })
}

async function main() {
  let expressCallbackState = 'not-called'
  let expressUncaughtState = 'none'
  let expressUncaughtStack = null
  let expressCallbackCount = 0
  const uncaughtEvents = []
  const siblingProbe = { siblingRan: false }
  const listenerProbe = {
    listenerEffectDone: false,
    listenerVjCompleted: false,
    useAsync: true,
    waitForUncaughtListener() {
      if (!this.useAsync) {
        this.listenerEffectDone = true
        return 'listener-complete-sync'
      }
      return new Promise(resolve => setTimeout(() => {
        this.listenerEffectDone = true
        resolve('listener-complete')
      }, 20))
    },
  }
  await host.invoke('setEndCallbackSiblingProbe', siblingProbe)
  await host.invoke('setEndCallbackListenerProbe', listenerProbe)
  process.on('uncaughtException', (error, origin) => {
    expressUncaughtState = `${origin}:${JSON.stringify(describeValue(error))}`
    expressUncaughtStack = error instanceof Error ? error.stack || null : null
    uncaughtEvents.push({ value: error, origin, siblingRan: siblingProbe.siblingRan,
      listenerEffectDone: listenerProbe.listenerEffectDone,
      listenerVjCompleted: listenerProbe.listenerVjCompleted })
    uncaughtEvents.onChange?.()
  })

  const callbackError = Object.assign(new TypeError('end callback failed'), { code: 'END_CALLBACK' })
  const vjCallbackError = new TypeError('VJ callback failed')
  const vjCustomCallbackError = new TypeError('VJ custom callback failed')
  vjCustomCallbackError.name = 'BackendBootError'
  await host.invoke('setEndCallbackThrownValue', callbackError)
  const expected = express()
  expected.get('/success', (_request, response) => {
    response.set('Content-Type', 'text/plain')
    response.write('a')
    response.end('bc', error => {
      expressCallbackCount += 1
      expressCallbackState = error == null ? 'success:null' : `error:${error.code}:${error.message}`
    })
  })
  expected.get('/throw', (_request, response) => {
    response.set('Content-Type', 'text/plain')
    response.end('throw', () => {
      expressCallbackCount += 1
      throw callbackError
    })
  })
  expected.get('/throw-after-write', (_request, response) => {
    response.set('Content-Type', 'text/plain')
    response.write('a')
    response.end('throw', () => {
      expressCallbackCount += 1
      throw callbackError
    })
  })
  expected.get('/throw-string', (_request, response) => {
    response.set('Content-Type', 'text/plain')
    response.end('throw', () => {
      expressCallbackCount += 1
      throw 'end callback failed'
    })
  })
  expected.get('/throw-vj-typeerror', (_request, response) => {
    response.set('Content-Type', 'text/plain')
    response.end('throw', () => {
      expressCallbackCount += 1
      throw vjCallbackError
    })
  })
  expected.get('/throw-vj-typeerror-sync', (_request, response) => {
    response.set('Content-Type', 'text/plain')
    response.end('throw', () => {
      expressCallbackCount += 1
      throw vjCallbackError
    })
  })
  expected.get('/throw-vj-custom-typeerror', (_request, response) => {
    response.set('Content-Type', 'text/plain')
    response.end('throw', () => {
      expressCallbackCount += 1
      throw vjCustomCallbackError
    })
  })
  expected.get('/implicit-length', (_request, response) => {
    response.set('Content-Type', 'text/plain')
    response.end('tail', error => {
      expressCallbackCount += 1
      expressCallbackState = error == null ? 'success:null' : `error:${error.code}:${error.message}`
    })
  })
  expected.get('/flush-failure', (_request, response) => {
    response.end(Buffer.alloc(32 * 1024 * 1024, 0x61), error => {
      expressCallbackCount += 1
      expressCallbackState = error == null ? 'success:null' : `error:${error.code}:${error.message}`
    })
  })

  let actualState = 'not-called'
  let actualUncaughtState = 'none'
  const router = host.invokeResult('endCallbackProbe')
  const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', router)
  const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', router)
  const actual = host.liveApp(handler, routerHandler)
  const expectedRecords = observe(expected)
  const actualRecords = observe(actual)

  let expectedServer
  let actualServer
  const failures = []
  try {
    expectedServer = await listen(expected)
    actualServer = await listen(actual)
    const cases = []
    for (const pathname of ['/success', '/throw', '/throw-after-write', '/throw-string',
      '/throw-vj-typeerror', '/throw-vj-typeerror-sync', '/throw-vj-custom-typeerror',
      '/implicit-length', '/flush-failure']) {
      const reset = pathname === '/flush-failure'
      const callbackThrows = ['/throw', '/throw-after-write', '/throw-string',
        '/throw-vj-typeerror', '/throw-vj-typeerror-sync', '/throw-vj-custom-typeerror'].includes(pathname)
      const vjTypeErrorPath = pathname.startsWith('/throw-vj-')
      const expectedVjError = pathname === '/throw-vj-custom-typeerror'
        ? vjCustomCallbackError : vjCallbackError
      const synchronousListenerPath = pathname === '/throw-vj-typeerror-sync'
      if (vjTypeErrorPath) siblingProbe.siblingRan = false
      if (callbackThrows) {
        listenerProbe.listenerEffectDone = false
        listenerProbe.listenerVjCompleted = false
        listenerProbe.useAsync = !synchronousListenerPath
      }
      const uncaughtStart = uncaughtEvents.length
      const expectedAgent = new http.Agent({ keepAlive: true })
      const actualAgent = new http.Agent({ keepAlive: true })
      const [expectedResponse, actualResponse] = await Promise.all([
        collect(expectedServer.address().port, pathname, reset, expectedAgent),
        collect(actualServer.address().port, pathname, reset, actualAgent),
      ])
      const expectedRecord = expectedRecords.get(pathname)
      const actualRecord = actualRecords.get(pathname)
      assert.ok(expectedRecord && actualRecord, `missing response observation for ${pathname}`)
      await Promise.all([waitForCallback(expectedRecord), waitForCallback(actualRecord)])
      if (callbackThrows) {
        await waitForUncaughtCount(uncaughtEvents, uncaughtStart + 2, pathname, expectedVjError)
      }
      const listenerCompletionMatches = !callbackThrows ||
        await waitForValue(() => listenerProbe.listenerVjCompleted)
      const siblingCompletionMatches = !vjTypeErrorPath ||
        await waitForValue(() => siblingProbe.siblingRan)
      const finishState = await Promise.all([expectedRecord.finishDone, actualRecord.finishDone]
        .map(event => waitForEvent(event)))
      expectedAgent.destroy()
      actualAgent.destroy()
      const closeState = await Promise.all([expectedRecord.closeDone, actualRecord.closeDone].map(waitForEvent))
      const expectedCallbackState = callbackThrows ? 'uncaughtException' : expressCallbackState
      const actualCallbackState = callbackThrows
        ? await host.invoke('endCallbackUncaughtState') : await host.invoke('endCallbackState')
      actualUncaughtState = await host.invoke('endCallbackUncaughtState')
      actualState = await host.invoke('endCallbackState')
      const actualCallbackCount = await host.invoke('endCallbackCallCount')
      const expectedHeaders = normalizeHeaders(expectedResponse.rawHeaders)
      const actualHeaders = normalizeHeaders(actualResponse.rawHeaders)
      const stateMatches = actualCallbackState === expectedCallbackState
      const eventMatches = JSON.stringify(expectedRecord.events) === JSON.stringify(actualRecord.events)
      const callbackThrowMatches = !callbackThrows ||
        JSON.stringify(actualRecord.callbackThrow) === JSON.stringify(expectedRecord.callbackThrow)
      const expectedThrownValue = pathname === '/throw-string' ? 'end callback failed'
        : vjTypeErrorPath ? expectedVjError : callbackError
      const propagatedEvents = uncaughtEvents.slice(uncaughtStart)
      const vjCallbackThrowEvent = propagatedEvents.find(event => event.value !== expectedVjError)
      const typeErrorShapeMatches = !vjTypeErrorPath || Boolean(vjCallbackThrowEvent &&
        sameErrorShape(vjCallbackThrowEvent.value, expectedVjError))
      const propagatedThrowMatches = !callbackThrows || (vjTypeErrorPath
        ? propagatedEvents.length === 2 &&
          propagatedEvents.every(event => event.origin === 'uncaughtException' &&
            event.value instanceof TypeError && event.value.name === expectedVjError.name &&
            event.value.message === expectedVjError.message) &&
          typeErrorShapeMatches &&
          propagatedEvents.some(event => event.value === expectedVjError) &&
          Boolean(vjCallbackThrowEvent && !vjCallbackThrowEvent.siblingRan)
        : propagatedEvents.length === 2 && propagatedEvents.every(event =>
          event.origin === 'uncaughtException' && event.value === expectedThrownValue))
      const listenerBoundaryMatches = !vjTypeErrorPath || Boolean(vjCallbackThrowEvent &&
        (synchronousListenerPath
          ? vjCallbackThrowEvent.listenerEffectDone && vjCallbackThrowEvent.listenerVjCompleted
          : !vjCallbackThrowEvent.listenerEffectDone && !vjCallbackThrowEvent.listenerVjCompleted))
      const peerResetBodyMatches = !reset || (expectedResponse.body.length > 0 &&
        actualResponse.body.length === expectedResponse.body.length &&
        expectedResponse.body.every(byte => byte === 0x61) &&
        actualResponse.body.every(byte => byte === 0x61))
      const contractMatches = expectedResponse.status === actualResponse.status &&
        JSON.stringify(expectedHeaders) === JSON.stringify(actualHeaders) &&
        sameCallbackArgs(expectedRecord, actualRecord) && stateMatches && eventMatches &&
        callbackThrowMatches && propagatedThrowMatches && typeErrorShapeMatches && listenerBoundaryMatches && listenerCompletionMatches &&
        siblingCompletionMatches &&
        actualCallbackCount === expressCallbackCount &&
        expectedRecord.endBytes === actualRecord.endBytes &&
        (reset ? peerResetBodyMatches : expectedResponse.body.equals(actualResponse.body))
      cases.push({ pathname, matches: contractMatches, express: { status: expectedResponse.status,
        rawHeaders: expectedHeaders, bodyBytes: expectedResponse.body.length,
        callbackArguments: expectedRecord.callbackArguments, callbackState: expectedCallbackState,
        callbackCount: expressCallbackCount, finishSeen: expectedRecord.finishSeen,
        closeSeen: expectedRecord.closeSeen, events: expectedRecord.events,
        callbackStateOnEntry: expectedRecord.callbackStateOnEntry,
        callbackStateOnReturn: expectedRecord.callbackStateOnReturn,
        finishStateAtEvent: expectedRecord.finishStateAtEvent,
        closeStateAtEvent: expectedRecord.closeStateAtEvent,
        finishEmitCalls: expectedRecord.finishEmitCalls,
        finishEmitError: expectedRecord.finishEmitError,
        callbackThrow: expectedRecord.callbackThrow,
        callbackErrorShape: vjTypeErrorPath ? describeErrorShape(expectedVjError) : null },
        vj: { status: actualResponse.status,
        rawHeaders: actualHeaders, bodyBytes: actualResponse.body.length,
        callbackArguments: actualRecord.callbackArguments, callbackState: actualCallbackState,
        callbackCount: actualCallbackCount, finishSeen: actualRecord.finishSeen,
        closeSeen: actualRecord.closeSeen, events: actualRecord.events,
        callbackStateOnEntry: actualRecord.callbackStateOnEntry,
        callbackStateOnReturn: actualRecord.callbackStateOnReturn,
        finishStateAtEvent: actualRecord.finishStateAtEvent,
        closeStateAtEvent: actualRecord.closeStateAtEvent,
        finishEmitCalls: actualRecord.finishEmitCalls,
        finishEmitError: actualRecord.finishEmitError,
        callbackThrow: actualRecord.callbackThrow,
        callbackErrorShape: vjTypeErrorPath && vjCallbackThrowEvent
          ? describeErrorShape(vjCallbackThrowEvent.value) : null },
        compared: { stateMatches, eventMatches, callbackThrowMatches, propagatedThrowMatches,
          typeErrorShapeMatches,
          siblingCallbackDeferred: !vjTypeErrorPath ||
            propagatedEvents.every(event => event.value === expectedVjError || !event.siblingRan),
          uncaughtListenerEffectDoesNotDelayNode: !vjTypeErrorPath || synchronousListenerPath ||
            Boolean(vjCallbackThrowEvent && !vjCallbackThrowEvent.listenerEffectDone &&
              !vjCallbackThrowEvent.listenerVjCompleted),
          uncaughtListenerSyncEffectsCompleteBeforeNode: !synchronousListenerPath ||
            Boolean(vjCallbackThrowEvent && vjCallbackThrowEvent.listenerEffectDone &&
              vjCallbackThrowEvent.listenerVjCompleted),
          uncaughtListenerEventuallyCompletes: listenerCompletionMatches,
          siblingCallbackEventuallyCompletes: siblingCompletionMatches,
          peerResetBodyMatches,
          finishState, closeState } })
      if (!contractMatches) {
        failures.push({ ...cases.at(-1),
          propagatedEvents: propagatedEvents.map(event => ({
            error: describeValue(event.value), origin: event.origin, siblingRan: event.siblingRan,
            listenerEffectDone: event.listenerEffectDone,
            listenerVjCompleted: event.listenerVjCompleted,
          })),
          expressUncaughtState, expressUncaughtStack,
          actualUncaughtState: await host.invoke('endCallbackUncaughtState') })
      }
    }
    const output = { status: failures.length === 0 ? 'passed' : 'failed', mode,
      node: process.versions.node, express: expressVersion, router: routerVersion,
      failureCount: failures.length, failures, cases,
      expressUncaughtState, actualUncaughtState }
    process.stdout.write(`${JSON.stringify(output)}\n`)
    if (failures.length > 0) process.exitCode = 1
  } finally {
    await Promise.all([close(actualServer), close(expectedServer)])
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
