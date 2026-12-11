'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, sourcePath, vjpPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && sourcePath && vjpPath && executablePath,
  'expected source|vjp, Node addon, VJ source, VJP artifact, and compiler')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)

function withTimeout(promise, message, milliseconds = 3000) {
  let timer
  return Promise.race([
    promise,
    new Promise((_, reject) => {
      timer = setTimeout(() => reject(new Error(message)), milliseconds)
    }),
  ]).finally(() => clearTimeout(timer))
}

const addon = path.resolve(addonPath)
const source = path.resolve(sourcePath)
const vjp = path.resolve(vjpPath)
const executable = path.resolve(executablePath)
const openHost = () => mode === 'source'
  ? loadSource(addon, source, executable)
  : load(addon, vjp, executable)

function makeProbe() {
  const calls = []
  const promiseMethodError = Object.assign(new Error('original Promise method rejection'), { code: 'PROMISE_METHOD' })
  const promiseFunctionError = Object.assign(new Error('original Promise function rejection'), { code: 'PROMISE_FUNCTION' })
  let rejectedMethodPromise
  let rejectedFunctionPromise
  let waitReceiverMatched = false
  let parkedToStringCalls = 0
  let markWaitStarted
  let releaseWait
  let markNeverSettleStarted
  const waitStarted = new Promise(resolve => { markWaitStarted = resolve })
  const neverSettleStarted = new Promise(resolve => { markNeverSettleStarted = resolve })
  const parkedMarker = {
    toString() {
      parkedToStringCalls++
      calls.push('parkedToString')
      return 'wait-nodevalue-ok'
    },
  }
  const waitReceiver = {
    wait() {
      waitReceiverMatched = this === waitReceiver
      calls.push('waitMethod')
      markWaitStarted()
      return new Promise(resolve => { releaseWait = resolve })
    },
  }
  const neverSettleReceiver = {
    waitForever() {
      calls.push('neverSettleMethod')
      markNeverSettleStarted()
      return new Promise(() => {})
    },
  }
  const marker = {
    probe(value) {
      calls.push(this === marker ? 'method' : 'wrong-receiver')
      assert.strictEqual(value, marker, 'callMethod must retain argument identity')
      return this
    },
    toString() {
      calls.push('toString')
      return 'nodevalue-ok'
    },
  }
  const callbackMarker = {
    toString() {
      calls.push('callbackToString')
      return 'function-result-ok'
    },
  }
  const subject = {}
  Object.defineProperty(subject, 'selected', {
    get() {
      calls.push('getProperty')
      return marker
    },
  })
  function callback(value) {
    calls.push('callFunction')
    assert.equal(this, undefined, 'callFunction must not synthesize a receiver')
    assert.strictEqual(value, marker, 'callFunction must retain argument identity')
    return callbackMarker
  }
  function promiseCallback() {
    calls.push('promiseFunction')
    rejectedFunctionPromise = Promise.reject(promiseFunctionError)
    return rejectedFunctionPromise
  }
  const promiseReceiver = {
    promise() {
      calls.push('promiseMethod')
      rejectedMethodPromise = Promise.reject(promiseMethodError)
      return rejectedMethodPromise
    },
  }
  const thenable = {}
  Object.defineProperty(thenable, 'then', {
    get() {
      calls.push('then-get')
      return function (resolve) {
        calls.push(this === thenable ? 'then-call' : 'wrong-then-receiver')
        resolve('async-nodevalue-ok')
      }
    },
  })
  const thenableReceiver = {
    thenable() {
      calls.push('thenableMethod')
      return thenable
    },
  }
  const error = Object.assign(new Error('original getter error'), { code: 'FACTORY_GETTER' })
  const errorReceiver = {}
  Object.defineProperty(errorReceiver, 'explode', {
    get() {
      calls.push('getProperty')
      throw error
    },
  })
  const asyncReceiver = {
    read() {
      calls.push('asyncMethod')
      return thenable
    },
  }
  return {
    calls,
    marker,
    callbackMarker,
    error,
    values: [
      subject, 'selected', 'probe', [marker], callback, [marker], promiseCallback, [],
      promiseReceiver, 'promise', [], thenableReceiver, 'thenable', [],
      errorReceiver, 'explode',
      asyncReceiver, 'read', [],
      waitReceiver, 'wait', [],
      neverSettleReceiver, 'waitForever', [],
    ],
    promiseMethodError,
    promiseFunctionError,
    get rejectedMethodPromise() { return rejectedMethodPromise },
    get rejectedFunctionPromise() { return rejectedFunctionPromise },
    waitStarted,
    neverSettleStarted,
    get waitReceiverMatched() { return waitReceiverMatched },
    parkedMarker,
    get parkedToStringCalls() { return parkedToStringCalls },
    releaseWait(value) { releaseWait?.(value) },
  }
}

async function configure(host, values) {
  await host.invoke('configureNodeFactoryProbe', ...values)
}

function request(server, requestPath = '/factory') {
  return new Promise((resolve, reject) => {
    const req = http.get({ host: '127.0.0.1', port: server.address().port, path: requestPath }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        body: Buffer.concat(chunks).toString('utf8'),
      }))
    })
    req.once('error', reject)
    req.setTimeout(3000, () => req.destroy(new Error('NodeValue factory request timed out')))
  })
}

function listen(app) {
  return new Promise((resolve, reject) => {
    const server = app.listen(0, '127.0.0.1')
    server.once('listening', () => resolve(server))
    server.once('error', reject)
  })
}

function close(server) {
  if (!server?.listening) return Promise.resolve()
  return new Promise(resolve => server.close(resolve))
}

async function verifySyncFactory(host, probe) {
  await configure(host, probe.values)
  const unhandledRejections = []
  const onUnhandledRejection = reason => unhandledRejections.push(reason)
  process.on('unhandledRejection', onUnhandledRejection)

  try {
    let getterFailure
    try {
      host.createApplication('throwingNodeFactory')
    } catch (error) {
      getterFailure = error
    }
    assert.strictEqual(getterFailure, probe.error,
      'a synchronous JavaScript getter error must be rethrown by identity')
    assert.equal(getterFailure.code, 'FACTORY_GETTER')
    assert.equal(getterFailure.toString(), 'Error: original getter error')

    let promiseFailure
    try {
      host.createApplication('promiseNodeFactory')
    } catch (error) {
      promiseFailure = error
    }
    assert.ok(promiseFailure instanceof Error)
    assert.equal(promiseFailure.message, 'Promise or thenable Node calls require createApplicationAsync()')
    assert.strictEqual(promiseFailure.cause, probe.rejectedMethodPromise,
      'the sync factory error must retain the original rejected Promise as cause')
    await new Promise(resolve => setImmediate(resolve))
    assert.deepEqual(unhandledRejections, [],
      'the sync callMethod path must suppress unhandledRejection before the consumer observes cause')
    await assert.rejects(promiseFailure.cause, reason => reason === probe.promiseMethodError,
      'the original Promise rejection value must remain observable')
    assert.equal(probe.calls.at(-1), 'promiseMethod')

    probe.calls.length = 0
    let promiseFunctionFailure
    try {
      host.createApplication('promiseFunctionNodeFactory')
    } catch (error) {
      promiseFunctionFailure = error
    }
    assert.ok(promiseFunctionFailure instanceof Error)
    assert.equal(promiseFunctionFailure.message, 'Promise or thenable Node calls require createApplicationAsync()')
    assert.strictEqual(promiseFunctionFailure.cause, probe.rejectedFunctionPromise,
      'callFunction must retain the original rejected Promise as cause')
    const unhandledBeforeFunction = unhandledRejections.length
    await new Promise(resolve => setImmediate(resolve))
    assert.equal(unhandledRejections.length, unhandledBeforeFunction,
      'the sync callFunction path must suppress unhandledRejection before the consumer observes cause')
    await assert.rejects(promiseFunctionFailure.cause, reason => reason === probe.promiseFunctionError,
      'the callFunction rejection value must remain observable')
    assert.deepEqual(probe.calls, ['promiseFunction'],
      'sync callFunction must reject a Promise without waiting')

    probe.calls.length = 0
    let thenableFailure
    try {
      host.createApplication('thenableNodeFactory')
    } catch (error) {
      thenableFailure = error
    }
    assert.ok(thenableFailure instanceof Error)
    assert.equal(thenableFailure.message, 'Promise or thenable Node calls require createApplicationAsync()')
    assert.deepEqual(probe.calls, ['thenableMethod', 'then-get'],
      'sync mode reads a thenable once and rejects without invoking it')

    probe.calls.length = 0
    const firstApp = host.createApplication('syncNodeFactory')
    assert.deepEqual(probe.calls, ['getProperty', 'method', 'callFunction', 'toString', 'callbackToString'],
      'the first synchronous factory must dispatch Node effects inline in source order')
    const firstServer = await listen(firstApp)
    let secondServer
    let caughtServer
    let recoveredServer
    try {
      assert.deepEqual(await request(firstServer), {
        status: 200,
        body: 'sync:nodevalue-ok:function-result-ok',
      })

      probe.calls.length = 0
      const caughtApp = host.createApplication('caughtNodeFactory')
      assert.deepEqual(probe.calls, ['getProperty'],
        'a VJ try/catch must receive a synchronous NodeValue getter failure')
      caughtServer = await listen(caughtApp)
      assert.deepEqual(await request(caughtServer), {
        status: 200,
        body: 'caught-nodevalue-error',
      }, 'a caught NodeValue getter failure must still return a usable app')

      probe.calls.length = 0
      let preparedGetterFailure
      try {
        host.createApplication('throwingNodeFactory')
      } catch (error) {
        preparedGetterFailure = error
      }
      assert.strictEqual(preparedGetterFailure, probe.error,
        'an uncaught prepared factory failure must preserve the original JavaScript Error identity')
      assert.equal(preparedGetterFailure.code, 'FACTORY_GETTER')
      assert.equal(preparedGetterFailure.toString(), 'Error: original getter error')
      assert.deepEqual(probe.calls, ['getProperty'])

      probe.calls.length = 0
      const recoveredApp = host.createApplication('syncNodeFactory')
      assert.deepEqual(probe.calls, ['getProperty', 'method', 'callFunction', 'toString', 'callbackToString'],
        'the prepared product session must accept another factory after an uncaught NodeValue error')
      recoveredServer = await listen(recoveredApp)
      assert.deepEqual(await request(recoveredServer), {
        status: 200,
        body: 'sync:nodevalue-ok:function-result-ok',
      })

      let parkedCompleted = false
      const parkedResponse = request(firstServer, '/parked').then(response => {
        parkedCompleted = true
        return response
      })
      await withTimeout(Promise.race([
        probe.waitStarted,
        parkedResponse.then(() => { throw new Error('parked request completed before its Node Promise resolved') }),
    ]), 'parked Node effect did not start before the timeout')
      await new Promise(resolve => setImmediate(resolve))
      assert.equal(probe.parkedToStringCalls, 0,
        'the live route must still be parked after its pending-effect pump turn')

      probe.calls.length = 0
      const secondAppReady = new Promise((resolve, reject) => {
        setImmediate(() => {
          try {
            const secondApp = host.createApplication('syncNodeFactory')
            assert.deepEqual(probe.calls, ['getProperty', 'method', 'callFunction', 'toString', 'callbackToString'],
              'a second factory after prepareLiveHandler must retain inline Node effect order')
            assert.equal(probe.parkedToStringCalls, 0,
              'the synchronous factory must not execute a requeued live route NodeValue effect')
            assert.equal(parkedCompleted, false,
              'the synchronous factory must leave the requeued live response pending')
            resolve(secondApp)
          } catch (error) {
            reject(error)
          }
        })
      })
      const secondApp = await secondAppReady
      probe.releaseWait(probe.parkedMarker)
      assert.deepEqual(await parkedResponse, { status: 200, body: 'parked:wait-nodevalue-ok' },
        'the parked request must resume through the asynchronous Node effect bridge')
      assert.equal(probe.waitReceiverMatched, true,
        'the asynchronous Node effect bridge must preserve the original method receiver')
      assert.equal(probe.parkedToStringCalls, 1,
        'the resumed live route must execute its NodeValue side effect through the normal pump')

      secondServer = await listen(secondApp)
      assert.deepEqual(await request(secondServer), {
        status: 200,
        body: 'sync:nodevalue-ok:function-result-ok',
      })
    } finally {
      probe.releaseWait('cleanup')
      await close(secondServer)
      await close(recoveredServer)
      await close(caughtServer)
      await close(firstServer)
    }

    await new Promise(resolve => setImmediate(resolve))
    assert.deepEqual(unhandledRejections, [],
      'sync factory rejection handling must not emit unhandledRejection')
    return { syncFactoryCalls: 2, recoveredAfterGetterAndPromiseFailure: true }
  } finally {
    process.off('unhandledRejection', onUnhandledRejection)
  }
}

async function verifyAsyncFactory(host, probe) {
  await configure(host, probe.values)
  const app = await host.createApplicationAsync('asyncNodeFactory')
  assert.deepEqual(probe.calls, ['asyncMethod', 'then-get', 'then-call'],
    'createApplicationAsync must assimilate a thenable once with its original receiver')
  const server = await listen(app)
  try {
    assert.deepEqual(await request(server), { status: 200, body: 'async:async-nodevalue-ok' })
  } finally {
    await close(server)
  }
  return { asyncFactory: true, awaitedPromiseMethod: true }
}

async function verifyClosePendingDriver(host, probe) {
  await configure(host, probe.values)
  const unhandledRejections = []
  const onUnhandledRejection = reason => unhandledRejections.push(reason)
  let startTimeout
  process.on('unhandledRejection', onUnhandledRejection)
  try {
    const pendingFactory = host.createApplicationAsync('neverSettleNodeFactory')
    const observedFactory = pendingFactory.then(
      value => ({ value }),
      error => ({ error }),
    )
    await Promise.race([
      probe.neverSettleStarted,
      new Promise((_, reject) => {
        startTimeout = setTimeout(() => reject(
          new Error('never-settling Node effect did not start before the close probe')), 3000)
      }),
    ])

    host.close()
    const resultBeforeImmediate = await Promise.race([
      observedFactory,
      new Promise(resolve => setImmediate(() => resolve(null))),
    ])
    assert.ok(resultBeforeImmediate?.error,
      'close must reject the pending async factory before the next setImmediate')
    assert.equal(resultBeforeImmediate.error.message,
      'VJ Node host closed while an external effect was pending')
    await new Promise(resolve => setImmediate(resolve))
    assert.deepEqual(unhandledRejections, [],
      'closing a pending Node effect must not leave an unhandled rejection')
    return { closeRejectedPendingFactory: true, noUnhandledCloseRejection: true }
  } finally {
    clearTimeout(startTimeout)
    process.off('unhandledRejection', onUnhandledRejection)
    host.close()
  }
}

async function main() {
  assert.equal(process.versions.node, '26.13.0')
  const syncHost = openHost()
  let sync
  try {
    sync = await verifySyncFactory(syncHost, makeProbe())
  } finally {
    syncHost.close()
  }
  const asyncHost = openHost()
  let async
  try {
    async = await verifyAsyncFactory(asyncHost, makeProbe())
  } finally {
    asyncHost.close()
  }
  const closingHost = openHost()
  let close
  try {
    close = await verifyClosePendingDriver(closingHost, makeProbe())
  } finally {
    closingHost.close()
  }
  console.log(JSON.stringify({ mode, status: 'passed', ...sync, ...async, ...close }))
}

main().catch(error => {
  console.error(error)
  process.exitCode = 1
})
