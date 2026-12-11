'use strict'

const assert = require('node:assert/strict')
const path = require('node:path')
const { createRequire } = require('node:module')
const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')

const [mode, phase, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && phase && addonPath && inputPath && executablePath,
  'expected source|vjp, baseline|final, addon, VJ input, and compiler')
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)
assert.ok(['baseline', 'final'].includes(phase), `unsupported phase: ${phase}`)

const addon = path.resolve(addonPath)
const input = path.resolve(inputPath)
const executable = path.resolve(executablePath)
const host = mode === 'source'
  ? loadSource(addon, input, executable)
  : load(addon, input, executable)

function observeHandleDelegation(target, request, response, next, expectedHandler) {
  let observation
  target.handle = function (...args) {
    observation = {
      receiverIsTarget: this === target,
      argumentCount: args.length,
      requestIdentity: args[0] === request,
      responseIdentity: args[1] === response,
      nextIdentity: args[2] === next,
      extraArgumentCount: Math.max(0, args.length - 3),
      firstExtraIsRetainedHandler: args.length > 3 && args[3] === expectedHandler,
    }
    return 'handled'
  }
  target(request, response, next)
  assert.ok(observation, 'callable app delegates to its handle function')
  return observation
}

async function main() {
  const routerValue = host.invokeResult('callableAppProbe')
  const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', routerValue)
  const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', routerValue)
  const app = host.liveApp(handler, routerHandler)
  const request = {}
  const response = {}
  const next = () => {}

  const appHandle = observeHandleDelegation(app, request, response, next, handler)
  const appRouter = app.router
  const routerHandle = observeHandleDelegation(appRouter, request, response, next, routerHandler)

  const expressRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
  const express = rootRequire(path.join(expressRoot, 'express'))
  const expressVersion = rootRequire(path.join(expressRoot, 'express/package.json')).version
  const routerVersion = rootRequire(path.join(expressRoot, 'router/package.json')).version
  assert.equal(process.versions.node, '26.13.0')
  assert.equal(expressVersion, '5.3.0')
  assert.equal(routerVersion, '2.3.0')

  const referenceApp = express()
  const expressAppHandle = observeHandleDelegation(referenceApp, request, response, next)
  const referenceRouter = referenceApp.router
  const expressRouterHandle = observeHandleDelegation(referenceRouter, request, response, next)

  const vj = { app: appHandle, router: routerHandle }
  const reference = { app: expressAppHandle, router: expressRouterHandle }
  if (phase === 'final') {
    assert.deepEqual(reference.app, {
      receiverIsTarget: true,
      argumentCount: 3,
      requestIdentity: true,
      responseIdentity: true,
      nextIdentity: true,
      extraArgumentCount: 0,
      firstExtraIsRetainedHandler: false,
    })
    assert.deepEqual(reference.router, reference.app)
    assert.deepEqual(vj, reference, 'VJ app and router forwarding matches Express')
  }

  process.stdout.write(`${JSON.stringify({ mode, phase, node: process.version,
    expressVersion, routerVersion, vj, express: reference })}\n`)
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
}).finally(() => host.close())
