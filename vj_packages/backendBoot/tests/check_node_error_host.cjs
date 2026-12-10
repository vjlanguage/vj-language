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
    const error = new TypeError('native TypeError message')
    error.status = 422
    error.statusCode = 409
    error.headers = { 'X-Error-Source': 'node', 'Retry-After': '7' }
    const prototype = Object.getPrototypeOf(error)

    assert.equal(await host.invoke('readProperty', error, 'name'), error.name)
    assert.equal(await host.invoke('readProperty', error, 'message'), error.message)
    assert.equal(await host.invoke('readProperty', error, 'stack'), error.stack)
    assert.equal(await host.invoke('readProperty', error, 'status'), 422)
    assert.equal(await host.invoke('readProperty', error, 'statusCode'), 409)
    assert.equal(await host.invoke('readProperty', error, 'headers'), error.headers)
    assert.equal(await host.invoke('readProperty', error, 'constructor'), TypeError)
    assert.equal(await host.invoke('invokeMethod', error, 'toString', []), error.toString())
    assert.equal(await host.invoke('readProperty', error, '__proto__'), prototype)

    const stringCases = [
      new Error('default Error name'),
      Object.assign(new Error('empty name leaves the message'), { name: '' }),
      Object.assign(new Error(''), { name: 'CustomError' }),
      Object.assign(new Error(''), { name: '' }),
    ]
    for (const errorValue of stringCases) {
      assert.equal(await host.invoke('invokeMethod', errorValue, 'toString', []), errorValue.toString())
    }

    const custom = new Error('custom method')
    const customToString = function () {
      assert.equal(this, custom, 'custom Error.toString must retain its original receiver')
      return 'custom error projection'
    }
    custom.toString = customToString
    assert.equal(await host.invoke('invokeMethod', custom, 'toString', []), custom.toString())

    const thrown = new RangeError('original Error identity')
    const throwingReceiver = {
      fail() {
        throw thrown
      },
    }
    await assert.rejects(
      host.invoke('invokeMethod', throwingReceiver, 'fail', []),
      value => value === thrown,
    )

    process.stdout.write(`${JSON.stringify({
      mode,
      nodeVersion: process.version,
      errorProperties: 'strict-equal',
      inheritedPrototype: 'strict-equal',
      builtinToStringCases: stringCases.length,
      customToStringReceiver: 'original-error',
      thrownErrorIdentity: 'strict-equal',
    })}\n`)
    process.stdout.write(`${mode}: Node Error properties, inherited fields, stack, built-in/custom toString, and original Error identity passed\n`)
  } finally {
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
