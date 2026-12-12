'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { createRequire } = require('node:module')
const { load, loadSource } = require('../node/index.cjs')

function errorShape(error) {
  const ownDescriptor = key => {
    const descriptor = Object.getOwnPropertyDescriptor(error, key)
    if (!descriptor) return null
    return {
      configurable: descriptor.configurable,
      enumerable: descriptor.enumerable,
      writable: descriptor.writable,
      hasGetter: typeof descriptor.get === 'function',
      hasSetter: typeof descriptor.set === 'function',
    }
  }
  return {
    prototype: Object.getPrototypeOf(error),
    ownKeys: Object.getOwnPropertyNames(error).sort(),
    isError: error instanceof Error,
    isTypeError: error instanceof TypeError,
    name: error.name,
    nameIsOwn: Object.hasOwn(error, 'name'),
    nameDescriptor: ownDescriptor('name'),
    message: error.message,
    messageIsOwn: Object.hasOwn(error, 'message'),
    messageDescriptor: ownDescriptor('message'),
    stackIsOwn: Object.hasOwn(error, 'stack'),
    stackType: typeof error.stack,
    stackFirstLine: typeof error.stack === 'string' ? error.stack.split('\n', 1)[0] : null,
    stackDescriptor: ownDescriptor('stack'),
    toString: Error.prototype.toString.call(error),
  }
}

async function main() {
  const [mode, addonPath, sourcePath, vjpPath, producerPath] = process.argv.slice(2)
  assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)
  assert.ok(addonPath && sourcePath && vjpPath && producerPath,
    'pass mode, addon, source, VJP, and compiler paths')
  assert.equal(process.version, 'v26.13.0', 'run against the pinned Node version')

  const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
  assert.equal(rootRequire('express/package.json').version, '5.3.0', 'use the pinned Express oracle')
  const express = rootRequire('express')
  const app = express()
  let expressMessage
  let expressError
  assert.throws(() => app.use('/invalid', 42), error => {
    assert.ok(error instanceof TypeError)
    assert.equal(error.name, 'TypeError')
    expressMessage = error.message
    expressError = error
    return true
  })

  const addon = path.resolve(addonPath)
  const source = path.resolve(sourcePath)
  const vjp = path.resolve(vjpPath)
  const producer = path.resolve(producerPath)
  const host = mode === 'source'
    ? loadSource(addon, source, producer)
    : load(addon, vjp, producer)
  try {
    let backendError
    assert.throws(() => host.createApplication('callableAppInvalidRegistrationProbe'), error => {
      assert.ok(error instanceof TypeError, `received ${error?.constructor?.name}: ${error?.message}`)
      assert.equal(error.name, 'TypeError')
      assert.equal(error.message, expressMessage)
      backendError = error
      return true
    })
    assert.deepEqual(errorShape(backendError), errorShape(expressError),
      'backendBoot native TypeError own/inherited properties must match Express')
    assert.throws(() => host.createApplication('callableAppCustomTypeErrorProbe'), error => {
      assert.ok(error instanceof Error, `received ${error?.constructor?.name}: ${error?.message}`)
      assert.ok(!(error instanceof TypeError), 'consumer-defined same-named record was converted to TypeError')
      assert.equal(error.name, 'Error')
      return true
    })
    const expectedCustomNamedError = new TypeError('consumer-defined custom name')
    expectedCustomNamedError.name = 'BackendBootError'
    assert.throws(() => host.createApplication('callableAppCustomNamedTypeErrorProbe'), error => {
      assert.deepEqual(errorShape(error), errorShape(expectedCustomNamedError),
        'non-default VJ TypeError name must retain native Error own-property behavior')
      return true
    })
    process.stdout.write(`${JSON.stringify({
      mode,
      nodeVersion: process.version,
      expressError: 'native TypeError',
      backendBootError: 'native TypeError',
      consumerRecord: 'not converted to native TypeError',
      customName: 'BackendBootError',
      customNameOwn: Object.hasOwn(expectedCustomNamedError, 'name'),
      customNameToString: Error.prototype.toString.call(expectedCustomNamedError),
      message: expressMessage,
      typeErrorShape: errorShape(backendError),
    })}\n`)
  } finally {
    host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
