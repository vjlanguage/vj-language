'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { load } = require('../node/index.cjs')

async function main() {
  const [addonPath, artifactPath, producerPath] = process.argv.slice(2)
  assert.ok(addonPath && artifactPath && producerPath, 'pass addon, VJP, and producer paths')
  const host = load(path.resolve(addonPath), path.resolve(artifactPath), path.resolve(producerPath))
  try {
    const receiver = {
      base: 17,
      async combine(left, right) {
        assert.equal(this, receiver, 'method receiver must remain the original object')
        assert.deepEqual([left, right], [23, 'arg'], 'method arguments must preserve order and values')
        return result
      },
      fail() {
        throw syncError
      },
      async failAsync() {
        throw asyncError
      },
    }
    const result = { marker: 'async method result' }
    const syncError = new TypeError('original method throw')
    const asyncError = new RangeError('original method rejection')

    assert.equal(await host.invoke('invokeMethod', receiver, 'combine', [23, 'arg']), result)
    await assert.rejects(host.invoke('invokeMethod', receiver, 'fail', []), value => value === syncError)
    await assert.rejects(host.invoke('invokeMethod', receiver, 'failAsync', []), value => value === asyncError)
    process.stdout.write('Node host method receiver, ordered arguments, async result, and Error identity passed\n')
  } finally {
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
