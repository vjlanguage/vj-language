'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')

const [mode, scenario, addonPath, inputPath, executablePath] = process.argv.slice(2)
assert.ok(mode && scenario && addonPath && inputPath && executablePath)

const host = mode === 'source'
  ? loadSource(addonPath, inputPath, executablePath)
  : load(addonPath, inputPath, executablePath)
let nextCalls = 0
let server

async function run() {
  const appResult = host.invokeResult('callableAppProbe')
  const handler = await host.invokeWithResult('callableAppLiveHandlerFrom', appResult)
  const routerHandler = await host.invokeWithResult('callableAppLiveRouterHandlerFrom', appResult)
  const app = host.liveApp(handler, routerHandler)
  server = http.createServer((request, response) => {
    if (scenario === 'finish-listener') response.once('finish', () => host.close())
    const next = error => {
      if (error) {
        response.destroy(error)
        return
      }
      nextCalls += 1
      host.close()
      response.writeHead(200, ['content-type', 'text/plain'])
      response.end('parent-next-closed-host')
    }
    if (scenario === 'finish-listener') app(request, response, next)
    else app.router(request, response, next)
  }).listen(0, '127.0.0.1')
  await new Promise((resolve, reject) => {
    server.once('listening', resolve)
    server.once('error', reject)
  })
  const response = await new Promise((resolve, reject) => {
    const request = http.get({ host: '127.0.0.1', port: server.address().port,
      path: scenario === 'finish-listener' ? '/health' : '/missing', agent: false }, incoming => {
      const chunks = []
      incoming.on('data', chunk => chunks.push(chunk))
      incoming.once('error', reject)
      incoming.once('end', () => resolve({ status: incoming.statusCode,
        body: Buffer.concat(chunks).toString('utf8') }))
    })
    request.once('error', reject)
  })
  if (scenario === 'parent-next') {
    assert.equal(nextCalls, 1)
    assert.deepEqual(response, { status: 200, body: 'parent-next-closed-host' })
  } else {
    assert.deepEqual(response, { status: 200, body: 'node-app-root-ok' })
  }
  await new Promise(resolve => setImmediate(resolve))
  process.stdout.write(`${JSON.stringify({ mode, scenario, nextCalls, ...response })}\n`)
}

run().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
}).finally(async () => {
  host.close()
  if (server?.listening) {
    server.closeAllConnections()
    await new Promise(resolve => server.close(resolve))
  }
})
