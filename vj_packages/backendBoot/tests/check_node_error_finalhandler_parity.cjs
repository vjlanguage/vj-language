'use strict'

const assert = require('node:assert/strict')
const fs = require('node:fs')
const path = require('node:path')
const { spawnSync } = require('node:child_process')

function stableResponse(response) {
  const headers = []
  for (let index = 0; index < response.rawHeaders.length; index += 2) {
    const name = response.rawHeaders[index]
    headers.push([name, name.toLowerCase() === 'date' ? '<date>' : response.rawHeaders[index + 1]])
  }
  return {
    statusCode: response.statusCode,
    headers,
    bodyBase64: response.bodyBase64,
    bodyBytes: response.bodyBytes,
    errorMiddlewareCalls: response.errorMiddlewareCalls,
    errorIdentity: response.errorIdentity,
  }
}

function stableRecovery(response) {
  const headers = []
  for (let index = 0; index < response.rawHeaders.length; index += 2) {
    const name = response.rawHeaders[index]
    headers.push([name, name.toLowerCase() === 'date' ? '<date>' : response.rawHeaders[index + 1]])
  }
  return {
    statusCode: response.statusCode,
    headers,
    bodyBase64: response.bodyBase64,
    bodyBytes: response.bodyBytes,
  }
}

function stableLane(lane) {
  return {
    errorMiddlewareCalls: lane.errorMiddlewareCalls,
    errorIdentities: lane.errorIdentities,
    secondErrorIdentities: lane.secondErrorIdentities,
    errorMiddlewareOrder: lane.errorMiddlewareOrder,
    errorMiddlewareSideEffects: lane.errorMiddlewareSideEffects,
    syncErrorForwardedBeforeMiddlewareReturn: lane.syncErrorForwardedBeforeMiddlewareReturn,
    responses: lane.responses.map(stableResponse),
    recoveryResponse: stableRecovery(lane.recoveryResponse),
  }
}

function runLane({ addon, compiler, modules, program, mode, evidenceDir }) {
  const consumer = path.join(__dirname, 'check_node_error_finalhandler.cjs')
  const child = spawnSync(process.execPath, [consumer, addon, mode, program, compiler, modules], {
    encoding: 'utf8',
    timeout: 10000,
  })
  fs.writeFileSync(path.join(evidenceDir, `${mode}.log`), `${child.stdout || ''}${child.stderr || ''}`)
  fs.writeFileSync(path.join(evidenceDir, `${mode}-exit-code.txt`), `${child.status ?? 1}\n`)
  assert.equal(child.error, undefined, `${mode} consumer must finish without a spawn error`)
  assert.equal(child.status, 0, `${mode} consumer must pass: ${child.stderr}`)
  const result = (child.stdout || '').split(/\r?\n/).find(line => line.startsWith('{'))
  assert.ok(result, `${mode} consumer must emit a response record`)
  return JSON.parse(result)
}

function main() {
  const [addonArg, vjpArg, compilerArg, modulesArg, evidenceArg] = process.argv.slice(2)
  assert.ok(addonArg && vjpArg && compilerArg && modulesArg && evidenceArg,
    'pass addon, VJP, compiler, pinned node_modules, and evidence directory')
  const addon = path.resolve(addonArg)
  const vjp = path.resolve(vjpArg)
  const compiler = path.resolve(compilerArg)
  const modules = path.resolve(modulesArg)
  const evidenceDir = path.resolve(evidenceArg)
  fs.mkdirSync(evidenceDir, { recursive: true })

  const sourceProgram = path.resolve(__dirname, 'nodeErrorService.vj')
  const rows = Object.fromEntries(['express', 'source', 'vjp'].map(mode => [mode, runLane({
    addon,
    compiler,
    modules,
    program: mode === 'vjp' ? vjp : sourceProgram,
    mode,
    evidenceDir,
  })]))

  for (const mode of ['express', 'source', 'vjp']) {
    assert.equal(rows[mode].errorMiddlewareCalls, rows[mode].responses.length,
      `${mode} must dispatch each error once`)
    assert.equal(rows[mode].errorIdentities.length, rows[mode].responses.length)
    assert.equal(rows[mode].errorIdentities.every(Boolean), true,
      `${mode} error middleware must retain every Error identity`)
    assert.deepEqual(rows[mode].secondErrorIdentities, rows[mode].errorIdentities,
      `${mode} second error middleware must retain every Error identity`)
    fs.writeFileSync(path.join(evidenceDir, `${mode}-response.json`), `${JSON.stringify(rows[mode], null, 2)}\n`)
  }

  const reference = stableLane(rows.express)
  for (const mode of ['source', 'vjp']) {
    assert.deepEqual(stableLane(rows[mode]), reference,
      `${mode} must match Express status, ordered headers, response bytes, and error forwarding`)
  }
  const expectedSyncReturns = [
    { name: 'syncVoid', type: 'undefined', value: null },
    { name: 'syncBoolean', type: 'boolean', value: true },
    { name: 'syncInteger', type: 'number', value: 42 },
    { name: 'syncFloat', type: 'number', value: 3.5 },
    { name: 'syncString', type: 'string', value: 'node-host-sync-string' },
  ]
  for (const mode of ['source', 'vjp']) {
    assert.deepEqual(rows[mode].syncReturnValues, expectedSyncReturns,
      `${mode} must preserve sync void, boolean, integer, float, and string return values`)
  }

  const result = {
    nodeVersion: process.version,
    expressVersion: rows.express.expressVersion,
    finalhandlerVersion: rows.express.finalhandlerVersion,
    compared: ['statusCode', 'ordered raw headers with Date normalized', 'exact body bytes', 'error middleware count/order/side effects and identity', 'same-stack synchronous error forwarding', 'source/VJP synchronous return types and values against expected values', 'successful request after synchronous throw'],
    sourceMatchesExpress: true,
    vjpMatchesExpress: true,
  }
  fs.writeFileSync(path.join(evidenceDir, 'comparison-result.json'), `${JSON.stringify(result, null, 2)}\n`)
  process.stdout.write(`${JSON.stringify(result)}\n`)
}

try {
  main()
} catch (error) {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
}
