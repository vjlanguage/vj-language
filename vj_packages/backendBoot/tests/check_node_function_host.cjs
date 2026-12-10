'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { load } = require('../node/index.cjs')

async function main() {
  const [addonPath, artifactPath, producerPath] = process.argv.slice(2)
  assert.ok(addonPath && artifactPath && producerPath, 'pass addon, VJP, and producer paths')
  const host = load(path.resolve(addonPath), path.resolve(artifactPath), path.resolve(producerPath))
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

    const syncError = new TypeError('original function throw')
    const asyncError = new RangeError('original function rejection')
    await assert.rejects(host.invoke('invokeFunction', () => { throw syncError }, []), value => value === syncError)
    await assert.rejects(host.invoke('invokeFunction', async () => { throw asyncError }, []), value => value === asyncError)
    process.stdout.write('Node host function receiver, argument identity/order, result, Promise, and Error identity passed\n')
  } finally {
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
