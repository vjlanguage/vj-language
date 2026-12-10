'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { createRequire } = require('node:module')
const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')

const [mode, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && addonPath && inputPath && executablePath,
  'expected source|vjp mode, addon, VJ input, and compiler')

const addon = path.resolve(addonPath)
const input = path.resolve(inputPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, input, executable)
  : mode === 'vjp'
    ? load(addon, input, executable)
    : null
assert.ok(host, `unsupported mode: ${mode}`)

async function main() {
  const router = host.invokeResult('callableAppProbe')
  const liveHandler = await host.invokeWithResult('callableAppLiveHandlerFrom', router)
  assert.equal(host.prepareLiveHandler(liveHandler), true)
  assert.equal(host.prepareLiveHandler(liveHandler), true,
    'preparing the same retained handler must preserve its coordinator identity')
  process.stdout.write(`${JSON.stringify({ mode, preparedLiveHandler: true,
    repeatedPreparationStable: true })}\n`)
}

main().finally(() => host.close()).catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
