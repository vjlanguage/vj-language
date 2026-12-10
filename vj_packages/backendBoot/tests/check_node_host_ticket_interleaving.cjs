'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')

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

async function finish(invocation) {
  for (let turn = 0; turn < 100; turn += 1) {
    const event = invocation.step()
    if (event.kind === 'fulfilled') return event.value
    if (event.kind === 'rejected') throw event.value
    if (event.kind === 'effect') {
      const [receiver, key, args] = event.arguments
      const value = await Reflect.apply(Reflect.get(receiver, key), receiver, args)
      invocation.resume(event.ticket, value)
    } else {
      await new Promise(resolve => setImmediate(resolve))
    }
  }
  throw new Error('VJ invocation did not settle within 100 scheduler turns')
}

async function main() {
  const [addonPath, artifactPath, producerPath] = process.argv.slice(2)
  assert.ok(addonPath && artifactPath && producerPath, 'pass addon, VJP, and producer paths')
  const addon = require(path.resolve(addonPath))
  const host = addon.load(path.resolve(artifactPath), path.resolve(producerPath))
  const gateA = deferred()
  const gateB = deferred()
  let startedA = false
  let startedB = false
  const resultA = { origin: 'A' }
  const resultB = { origin: 'B' }
  const receiverA = {
    async combine(value) {
      assert.equal(this, receiverA)
      assert.equal(value, 'A')
      startedA = true
      await gateA.promise
      return resultA
    },
  }
  const receiverB = {
    async combine(value) {
      assert.equal(this, receiverB)
      assert.equal(value, 'B')
      startedB = true
      await gateB.promise
      return resultB
    },
  }

  const invA = host.invoke('invokeMethod', receiverA, 'combine', ['A'])
  const invB = host.invoke('invokeMethod', receiverB, 'combine', ['B'])
  const entries = new Map()
  const completions = new Map()
  let ticketCrossedInvocation = false
  let failure
  try {
    for (let turn = 0; turn < 100 && entries.size < 2; turn += 1) {
      for (const [label, invocation] of [['B', invB], ['A', invA]]) {
        if (entries.has(label)) continue
        const event = invocation.step()
        if (event.kind === 'effect') {
          const receiver = event.arguments[0]
          const origin = receiver === receiverA ? 'A' : receiver === receiverB ? 'B' : null
          assert.ok(origin, 'parked event must retain its original Node receiver')
          ticketCrossedInvocation ||= label !== origin
          entries.set(label, { invocation, event, origin })
        } else if (event.kind === 'fulfilled' || event.kind === 'rejected') {
          throw new Error(`invocation ${label} settled before its method effect was captured`)
        } else {
          await new Promise(resolve => setImmediate(resolve))
        }
      }
    }
    assert.equal(entries.size, 2, 'capture both parked Node method effects')
    assert.equal(ticketCrossedInvocation, true,
      'one invocation step must receive the other VJ Task\'s parked effect')

    for (const [label, { invocation, event, origin }] of entries) {
      const receiver = event.arguments[0]
      const [target, key, args] = event.arguments
      assert.equal(receiver, origin === 'A' ? receiverA : receiverB)
      const gate = origin === 'A' ? gateA : gateB
      const completion = { gate, label }
      completion.promise = Promise.resolve()
        .then(async () => {
          const value = await Reflect.apply(Reflect.get(target, key), target, args)
          invocation.resume(event.ticket, value)
          return { state: 'fulfilled', value }
        })
        .catch(reason => ({ state: 'rejected', reason }))
        .then(outcome => {
          completion.outcome = outcome
          return outcome
        })
      completions.set(origin, completion)
    }
    await until(() => {
      for (const completion of completions.values()) {
        if (completion.outcome?.state === 'rejected') throw completion.outcome.reason
      }
      return startedA && startedB
    }, 'both original Node methods must start')

    const waitForCompletion = async label => {
      const outcome = await completions.get(label).promise
      assert.equal(outcome.state, 'fulfilled', `Node method ${label} must settle successfully`)
      return outcome.value
    }
    gateB.resolve()
    assert.equal(await waitForCompletion('B'), resultB)
    assert.equal(startedA, true, 'A must remain independently pending during B completion')

    gateA.resolve()
    assert.equal(await waitForCompletion('A'), resultA)
    const [valueA, valueB] = await Promise.all([finish(invA), finish(invB)])
    assert.equal(valueA, resultA, 'VJ Task A must retain its own result identity')
    assert.equal(valueB, resultB, 'VJ Task B must retain its own result identity')
    process.stdout.write('Cross-invocation parked Node effects resumed and both VJ Tasks retained their own results\n')
  } catch (error) {
    failure = error
  } finally {
    gateA.resolve()
    gateB.resolve()
    try {
      host.close()
    } catch (error) {
      failure ||= error
    }
    try {
      await Promise.race([
        Promise.all(Array.from(completions.values(), completion => completion.promise)),
        new Promise(resolve => setTimeout(resolve, 1000)),
      ])
    } catch (error) {
      failure ||= error
    }
  }
  if (failure) throw failure
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
