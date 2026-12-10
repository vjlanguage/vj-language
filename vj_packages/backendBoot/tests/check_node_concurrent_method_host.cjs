'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { load } = require('../node/index.cjs')

assert.equal(process.version, 'v26.13.0', 'run against the pinned Node version')

function deferred() {
  let resolve
  const promise = new Promise(complete => { resolve = complete })
  return { promise, resolve }
}

async function until(predicate, message) {
  const deadline = Date.now() + 3000
  while (!predicate()) {
    if (Date.now() >= deadline) throw new Error(message)
    await new Promise(resolve => setImmediate(resolve))
  }
}

function observe(promise, markSettled) {
  return promise.then(
    value => { markSettled(); return { state: 'fulfilled', value } },
    reason => { markSettled(); return { state: 'rejected', reason } },
  )
}

async function main() {
  const [addonPath, artifactPath, producerPath] = process.argv.slice(2)
  assert.ok(addonPath && artifactPath && producerPath, 'pass addon, VJP, and producer paths')
  const host = load(path.resolve(addonPath), path.resolve(artifactPath), path.resolve(producerPath))
  const gateA = deferred()
  const gateB = deferred()
  const resultA = { request: 'A' }
  const resultB = { request: 'B' }
  let startedA = false
  let startedB = false
  let settledA = false
  let settledB = false
  let observedA
  let observedB
  let failure
  const receiverA = {
    async combine(value) {
      assert.equal(this, receiverA, 'first receiver identity must be preserved')
      assert.equal(value, 'first argument')
      startedA = true
      await gateA.promise
      return resultA
    },
  }
  const receiverB = {
    async combine(value) {
      assert.equal(this, receiverB, 'second receiver identity must be preserved')
      assert.equal(value, 'second argument')
      startedB = true
      await gateB.promise
      return resultB
    },
  }
  let invocationA
  let invocationB
  try {
    observedA = observe(
      host.invoke('invokeMethod', receiverA, 'combine', ['first argument']),
      () => { settledA = true },
    )
    observedB = observe(
      host.invoke('invokeMethod', receiverB, 'combine', ['second argument']),
      () => { settledB = true },
    )

    await until(() => {
      if (observedA?.state === 'rejected') throw observedA.reason
      if (observedB?.state === 'rejected') throw observedB.reason
      return startedA && startedB
    }, 'both Node methods must start while their VJ calls are pending')
    gateB.resolve()
    await until(() => {
      if (observedB?.state === 'rejected') throw observedB.reason
      return settledB
    }, 'second VJ invocation must settle while first method remains pending')
    const outcomeB = await observedB
    assert.equal(outcomeB.state, 'fulfilled')
    assert.equal(outcomeB.value, resultB, 'second invocation must return its own object identity')
    assert.equal(settledA, false, 'first invocation must remain pending until its method resolves')

    gateA.resolve()
    const outcomeA = await observedA
    assert.equal(outcomeA.state, 'fulfilled')
    assert.equal(outcomeA.value, resultA, 'first invocation must return its own object identity')
    process.stdout.write('Concurrent Node host method invocations settled independently with receiver, argument, and result identity preserved\n')
  } catch (error) {
    failure = error
  } finally {
    gateA.resolve()
    gateB.resolve()
    try {
      host.close()
    } catch (error) {
      if (!failure) failure = error
    }
    const outstanding = [observedA, observedB].filter(Boolean)
    const settled = await Promise.race([
      Promise.all(outstanding).then(() => true),
      new Promise(resolve => setTimeout(() => resolve(false), 1000)),
    ])
    if (!settled && !failure) failure = new Error('Node host invocations did not settle after close')
  }
  if (failure) throw failure
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
