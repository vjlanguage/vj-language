'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { load, loadSource } = require('../node/index.cjs')

assert.equal(process.version, 'v26.13.0', 'run against the pinned Node version')

function deferred() {
  let resolve
  const promise = new Promise(complete => { resolve = complete })
  return { promise, resolve }
}

function immediate() {
  return new Promise(resolve => setImmediate(resolve))
}

async function exercise(label, host, expectedResult) {
  const gate = deferred()
  let entered = false
  let settled = false
  const receiver = {
    async waitForCompletion(value) {
      assert.equal(this, receiver, `${label}: callback receiver must be preserved`)
      assert.equal(value, 'pending-value', `${label}: callback argument must be preserved`)
      entered = true
      await gate.promise
      return expectedResult
    },
  }

  const pending = host.invoke('invokeMethod', receiver, 'waitForCompletion', ['pending-value'])
  pending.then(() => { settled = true }, () => { settled = true })
  try {
    for (let turn = 0; turn < 30 && !entered; turn += 1) await immediate()
    assert.equal(entered, true, `${label}: Node callback must start`)
    assert.equal(settled, false, `${label}: VJ invocation must wait for callback Promise`)

    for (let turn = 1; turn <= 3; turn += 1) {
      let immediateRan = false
      setImmediate(() => { immediateRan = true })
      await immediate()
      assert.equal(immediateRan, true, `${label}: setImmediate turn ${turn} must run while CALL_HOST is parked`)
      assert.equal(settled, false, `${label}: VJ invocation must remain pending before callback completion`)
    }

    gate.resolve()
    assert.equal(await pending, expectedResult, `${label}: the parked invocation must resume with the original result object`)
    assert.equal(settled, true, `${label}: VJ invocation must settle after callback completion`)
  } finally {
    gate.resolve()
  }
}

async function main() {
  const [addonPath, mode, inputPath, executablePath] = process.argv.slice(2)
  assert.ok(addonPath && mode && inputPath, 'pass addon, source|vjp, source-or-artifact, and optional compiler path')
  const absoluteAddon = path.resolve(addonPath)
  let host
  if (mode === 'source') {
    assert.ok(executablePath, 'source mode requires the VJ compiler path')
    host = loadSource(absoluteAddon, path.resolve(inputPath), path.resolve(executablePath))
  } else if (mode === 'vjp') {
    assert.ok(executablePath, 'VJP mode requires the producer path')
    host = load(absoluteAddon, path.resolve(inputPath), path.resolve(executablePath))
  } else {
    throw new Error(`unknown mode: ${mode}`)
  }

  const result = { mode, value: 'identity-preserved' }
  try {
    await exercise(mode, host, result)
    process.stdout.write(`${mode}: callback Promise yielded to three Node event-loop turns; parked VJ invocation resumed with exact result identity\n`)
  } finally {
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
