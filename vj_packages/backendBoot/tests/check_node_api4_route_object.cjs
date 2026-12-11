'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const { load, loadSource } = rootRequire('./vj_packages/backendBoot/node/index.cjs')
const [mode, addonPath, sourcePath, vjpPath, executablePath] = process.argv.slice(2)
assert.ok(['source', 'vjp'].includes(mode), `unsupported mode: ${mode}`)
assert.ok(addonPath && sourcePath && vjpPath && executablePath,
  'expected Node addon, VJ source, VJP artifact, and compiler')

const host = mode === 'source'
  ? loadSource(path.resolve(addonPath), path.resolve(sourcePath), path.resolve(executablePath))
  : load(path.resolve(addonPath), path.resolve(vjpPath), path.resolve(executablePath))

function routeShape(route) {
  if (route === undefined) return { state: 'undefined' }
  if (route === null) return { state: 'null' }
  return {
    state: 'object',
    path: typeof route.path === 'string' ? route.path : String(route.path),
    ownKeys: Object.keys(route),
    methodsPrototype: Object.getPrototypeOf(route.methods) === null ? null : 'Object.prototype',
    methods: Object.keys(route.methods).sort().map(key => [key, route.methods[key]]),
    stack: route.stack.map((layer, index) => ({
      index,
      method: layer.method ?? null,
      handleType: typeof layer.handle,
      handleName: layer.handle?.name || '<anonymous>',
    })),
  }
}

function watchRoute(request) {
  let current
  const assignments = []
  Object.defineProperty(request, 'route', {
    configurable: true,
    enumerable: true,
    get() { return current },
    set(value) {
      current = value
      assignments.push({ identity: value, shape: routeShape(value) })
    },
  })
  return () => ({
    writeCount: assignments.length,
    finalMatchesLastWrite: assignments.length > 0 && current === assignments[assignments.length - 1].identity,
    sameRouteIdentityAcrossWrites: assignments.length > 0 &&
      assignments.every(entry => entry.identity === assignments[0].identity),
    writes: assignments.map(entry => entry.shape),
    final: routeShape(current),
  })
}

function referenceApplication(express) {
  const app = express()
  app.get('/users/:userId', function first(req, _res, next) {
    req.params.userId = 'mutated'
    req.params.handoff = 'same-object'
    next()
  }, function last(_req, res) {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end('mutated|same-object|null')
  })
  const child = express.Router({ mergeParams: true })
  child.get('/:tenant/:itemId', (req, res) => {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(`${req.params.tenant}|${req.params.itemId}|${req.params.toString === undefined ? 'null' : 'ordinary'}`)
  })
  app.use('/org/:tenant', child)
  return app
}

async function listen(app, observations) {
  const server = http.createServer((request, response) => {
    const finishRoute = watchRoute(request)
    const originalPath = request.url
    response.once('finish', () => observations.push({ path: originalPath, ...finishRoute() }))
    app(request, response, error => {
      response.statusCode = error?.status || 404
      response.end(error?.message || 'not-found')
    })
  })
  server.listen(0, '127.0.0.1')
  await once(server, 'listening')
  return server
}

function get(server, pathname) {
  return new Promise((resolve, reject) => {
    const request = http.get({
      host: '127.0.0.1', port: server.address().port, path: pathname, agent: false,
    }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.once('error', reject)
      response.once('end', () => resolve({
        status: response.statusCode,
        bodyBytes: [...Buffer.concat(chunks)],
      }))
    })
    request.once('error', reject)
    request.setTimeout(3000, () => request.destroy(new Error(`request timed out: ${pathname}`)))
  })
}

async function close(server) {
  if (server?.listening) {
    await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()))
  }
}

async function main() {
  let actualServer
  let expectedServer
  try {
    assert.equal(process.versions.node, '26.13.0')
    const expressRoot = path.resolve('zig-out/backendBootExpressReference/node_modules')
    const express = rootRequire(path.join(expressRoot, 'express'))
    const versions = {
      express: rootRequire(path.join(expressRoot, 'express/package.json')).version,
      router: rootRequire(path.join(expressRoot, 'router/package.json')).version,
      pathToRegexp: rootRequire(path.join(expressRoot, 'path-to-regexp/package.json')).version,
    }
    assert.deepEqual(versions, { express: '5.3.0', router: '2.3.0', pathToRegexp: '8.4.2' })

    const actual = host.createApplication('api4NodeParamsFactory')
    const expected = referenceApplication(express)
    const actualObservations = []
    const expectedObservations = []
    actualServer = await listen(actual, actualObservations)
    expectedServer = await listen(expected, expectedObservations)
    const cases = ['/users/amy', '/org/parent/child/entry']
    const responses = {}
    for (const pathname of cases) {
      const [expectedResponse, actualResponse] = await Promise.all([
        get(expectedServer, pathname), get(actualServer, pathname),
      ])
      assert.deepEqual(actualResponse, expectedResponse, `${pathname}: response`)
      responses[pathname] = { express: expectedResponse, vj: actualResponse }
    }

    assert.deepEqual(expectedObservations.map(item => item.path), cases)
    for (const observation of expectedObservations) {
      assert.equal(observation.writeCount, 2, `${observation.path}: Express route-layer and Route.dispatch assignments`)
      assert.equal(observation.finalMatchesLastWrite, true)
      assert.equal(observation.sameRouteIdentityAcrossWrites, true)
      assert.equal(observation.final.state, 'object')
    }
    assert.deepEqual(actualObservations.map(item => item.path), cases)
    assert.ok(actualObservations.every(item => item.writeCount === 0 && item.final.state === 'undefined'),
      'expected current VJ Node route property to remain absent for this root-cause probe')

    process.stdout.write(`${JSON.stringify({
      mode,
      versions,
      status: 'req.route gap reproduced',
      responses,
      express: expectedObservations,
      vj: actualObservations,
    })}\n`)
  } finally {
    await Promise.all([close(actualServer), close(expectedServer)])
    await host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
