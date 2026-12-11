'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { createRequire } = require('node:module')
const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, sourcePath, vjpPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && sourcePath && vjpPath && executablePath,
  'expected source|vjp, Node addon, VJ source, VJP artifact, and compiler')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)

const host = mode === 'source'
  ? loadSource(path.resolve(addonPath), path.resolve(sourcePath), path.resolve(executablePath))
  : load(path.resolve(addonPath), path.resolve(vjpPath), path.resolve(executablePath))

async function main() {
  assert.equal(process.versions.node, '26.13.0')
  assert.doesNotThrow(() => host.invokeResult('nodeValueJsonPropertyProbe'))
  assert.equal(await host.invoke('nodeValueAsyncJsonPropertyProbe'), 'after-async')
  const dictionary = await host.invoke('nodeValueAsyncDictionaryProbe')
  assert.equal(Object.getPrototypeOf(dictionary), null)
  assert.deepEqual(Object.keys(dictionary), ['value'])
  assert.equal(dictionary.value, 'dictionary')
  assert.deepEqual(Object.getOwnPropertyDescriptor(dictionary, 'value'), {
    value: 'dictionary', writable: true, enumerable: true, configurable: true,
  })
  const parsed = await host.invoke('nodeValueAsyncJsonObjectProbe')
  assert.equal(Object.getPrototypeOf(parsed), Object.prototype)
  assert.deepEqual(parsed, { value: 'json', nested: [1, true, null] })

  const copyTarget = {}
  const copiedValue = { identity: 'source-value' }
  const copySymbol = Symbol('copy-symbol')
  const copySource = Object.create({ inherited: 'excluded' })
  Object.defineProperty(copySource, 'copied', {
    enumerable: true,
    get() {
      return copiedValue
    },
  })
  copySource[copySymbol] = copiedValue
  const copyResult = await host.invoke('nodeValueAsyncCopyPropertiesProbe', copyTarget, copySource)
  assert.strictEqual(copyResult, copyTarget)
  assert.strictEqual(copyTarget.copied, copiedValue)
  assert.strictEqual(copyTarget[copySymbol], copiedValue)
  assert.equal(Object.hasOwn(copyTarget, 'inherited'), false)

  for (const functionName of ['nodeValueAsyncSetPropertyProbe']) {
    const receiver = {}
    const assigned = { source: functionName }
    let setterReceiver
    let setterValue
    Object.defineProperty(receiver, 'selected', {
      get() {
        return setterValue
      },
      set(value) {
        setterReceiver = this
        setterValue = value
      },
    })
    const result = await host.invoke(functionName, receiver, 'selected', assigned)
    assert.strictEqual(setterReceiver, receiver, `${functionName} retains the original setter receiver`)
    assert.strictEqual(setterValue, assigned, `${functionName} retains the assigned Node object`)
    assert.strictEqual(result, assigned, `${functionName} reads the exact assigned object back`)
  }

  const fixed = Object.defineProperty({}, 'fixed', { value: 'before', writable: false })
  for (const functionName of ['nodeValueAsyncSetPropertyProbe']) {
    let failure
    try {
      await host.invoke(functionName, fixed, 'fixed', 'after')
    } catch (error) {
      failure = error
    }
    assert.ok(failure instanceof TypeError, `${functionName} rejects a read-only assignment as TypeError`)
    assert.equal(failure.message, 'JavaScript property assignment was rejected')
  }

  process.stdout.write(`${JSON.stringify({ mode, status: 'passed', assertions: 18,
    node: process.version, synchronousJson: 'after', asynchronousJson: 'after-async',
    propertySetterReceiverIdentity: true, assignedValueIdentity: true,
    readOnlyAssignmentType: 'TypeError' })}\n`)
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
}).finally(() => host.close())
