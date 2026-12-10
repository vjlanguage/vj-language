'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { load } = require('../node/index.cjs')

async function main() {
  const [addonPath, artifactPath, producerPath] = process.argv.slice(2)
  assert.ok(addonPath && artifactPath && producerPath, 'pass addon, VJP, and producer paths')
  const host = load(path.resolve(addonPath), path.resolve(artifactPath), path.resolve(producerPath))
  try {
    const inherited = Object.create({
      get inheritedValue() {
        assert.equal(this, receiver, 'accessor receiver must remain the original object')
        return expected
      },
    })
    const expected = { marker: 'inherited accessor result' }
    const receiver = inherited
    assert.equal(await host.invoke('readProperty', receiver, 'inheritedValue'), expected)

    const error = new TypeError('original accessor failure')
    Object.defineProperty(receiver, 'failure', {
      get() {
        throw error
      },
    })
    await assert.rejects(host.invoke('readProperty', receiver, 'failure'), value => value === error)
    process.stdout.write('Node host property access, inherited accessor receiver, and thrown Error identity passed\n')
  } finally {
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
