'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { load, loadSource } = require('../node/index.cjs')

async function main() {
  const [addonPath, mode, programPath, producerPath] = process.argv.slice(2)
  assert.ok(addonPath && mode && programPath && producerPath,
    'pass addon, source|vjp, source-or-artifact, and producer paths')
  assert.equal(process.version, 'v26.13.0', 'run against the pinned Node version')

  const addon = path.resolve(addonPath)
  const producer = path.resolve(producerPath)
  const host = mode === 'source'
    ? loadSource(addon, path.resolve(programPath), producer)
    : mode === 'vjp'
      ? load(addon, path.resolve(programPath), producer)
      : null
  assert.ok(host, `unsupported mode: ${mode}`)
  try {
    const values = [
      undefined,
      null,
      true,
      0,
      -12.5,
      'VJ ↔ Node',
      '\ud800',
      '\udc00',
      '\ud83d\ude00',
      '\0',
      Symbol('trace'),
      { toString: () => 'custom value' },
    ]
    for (const value of values) {
      assert.equal(await host.invoke('stringify', value), String(value))
    }

    const receiver = { value: 'from getter' }
    Object.defineProperty(receiver, 'field', {
      get() {
        assert.equal(this, receiver, 'property getter retains the original receiver')
        return this.value
      },
    })
    assert.equal(await host.invoke('stringifyProperty', receiver, 'field'), 'from getter')

    const failure = new TypeError('toString conversion failed')
    const failing = { [Symbol.toPrimitive]() { throw failure } }
    await assert.rejects(host.invoke('stringify', failing), error => error === failure)
    process.stdout.write(`Node value toString semantics passed in ${mode} mode (${values.length + 2} checks)\n`)
  } finally {
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
