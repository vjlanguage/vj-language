'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { loadSource } = require('../node/index.cjs')

async function main() {
  const [addonPath, sourcePath, executablePath] = process.argv.slice(2)
  assert.equal(typeof loadSource, 'function', 'backendBoot Node package must expose a source-backed host loader')
  assert.ok(addonPath && sourcePath && executablePath, 'pass addon, VJ source, and VJ executable paths')
  const host = loadSource(path.resolve(addonPath), path.resolve(sourcePath), path.resolve(executablePath))
  try {
    const first = { marker: 'first argument' }
    const second = { marker: 'second argument' }
    const result = { marker: 'function result' }
    let calls = 0
    function callback(left, right) {
      assert.equal(this, undefined, 'unbound function receiver must be undefined in strict mode')
      assert.equal(left, first, 'first argument identity must be retained')
      assert.equal(right, second, 'second argument identity and order must be retained')
      calls += 1
      return result
    }
    assert.equal(await host.invoke('invokeFunction', callback, [first, second]), result)
    assert.equal(calls, 1, 'callback must run exactly once')
    const asyncResult = { marker: 'promise result' }
    assert.equal(await host.invoke('invokeFunction', async () => asyncResult, []), asyncResult)
    const syncError = new TypeError('source callback synchronous error')
    await assert.rejects(host.invoke('invokeFunction', () => { throw syncError }, []), value => value === syncError)
    const asyncError = new RangeError('source callback asynchronous error')
    await assert.rejects(host.invoke('invokeFunction', async () => { throw asyncError }, []), value => value === asyncError)
    process.stdout.write('Node source host function receiver, argument identity/order, result, Promise, and Error identity passed\n')
  } finally {
    host.close()
  }
}

main().catch(error => {
  console.error(error)
  process.exitCode = 1
})
