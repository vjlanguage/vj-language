'use strict'

const assert = require('node:assert/strict')
const http = require('node:http')
const path = require('node:path')
const { createRequire } = require('node:module')
const { once } = require('node:events')
const { isDeepStrictEqual } = require('node:util')

const rootRequire = createRequire(path.join(process.cwd(), 'package.json'))
const nodeAdapterPath = path.resolve(process.env.VJ_BACKENDBOOT_NODE_ADAPTER ??
  './vj_packages/backendBoot/node/index.cjs')
const { load, loadSource } = rootRequire(nodeAdapterPath)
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
  const prototype = Object.getPrototypeOf(route)
  return {
    state: 'object',
    prototypeName: prototype?.constructor?.name ?? null,
    prototypeKeys: prototype ? Object.getOwnPropertyNames(prototype).sort() : null,
    path: routePathShape(route.path),
    ownKeys: Object.keys(route),
    methodsPrototype: Object.getPrototypeOf(route.methods) === null ? null : 'Object.prototype',
    methods: Object.keys(route.methods).sort().map(key => [key, route.methods[key]]),
    stack: route.stack.map((layer, index) => ({
      index,
      ownKeys: Object.keys(layer),
      prototypeName: Object.getPrototypeOf(layer)?.constructor?.name ?? null,
      prototypeKeys: Object.getOwnPropertyNames(Object.getPrototypeOf(layer)).sort(),
      rawPath: routePathShape(layer.rawPath),
      slash: layer.slash ?? null,
      matchers: Array.isArray(layer.matchers) ? layer.matchers.map(matcher => matcher.name || '<anonymous>') : null,
      method: layer.method ?? null,
      handleType: typeof layer.handle,
      handleName: layer.handle?.name || '<anonymous>',
      name: layer.name,
    })),
  }
}

function routePathShape(path) {
  if (path instanceof RegExp) {
    return { type: 'regexp', source: path.source, flags: path.flags }
  }
  if (Array.isArray(path)) return path.map(routePathShape)
  return path
}

function comparableRouteShape(route) {
  const shape = routeShape(route)
  return {
    state: shape.state,
    prototypeName: shape.prototypeName,
    prototypeKeys: shape.prototypeKeys,
    path: shape.path,
    ownKeys: shape.ownKeys,
    methodsPrototype: shape.methodsPrototype,
    methods: shape.methods,
    stack: shape.stack.map(({ index, ownKeys, prototypeName, prototypeKeys, rawPath, slash, matchers, method, handleType, handleName, name }) => ({
      index, ownKeys, prototypeName, prototypeKeys, rawPath, slash, matchers, method, handleType, handleName, name,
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
  app.route('/route-methods')
    .all(function routeAll(_req, _res, next) { next() })
    .get(function routeGet(_req, res) {
      res.setHeader('content-type', 'text/plain; charset=utf-8')
      res.end('get')
    })
    .post(function routePost(_req, res) {
      res.setHeader('content-type', 'text/plain; charset=utf-8')
      res.end('post')
    })
  app.get('/users/:userId', function userParamsFirst(req, _res, next) {
    req.params.userId = 'mutated'
    req.params.handoff = 'same-object'
    next()
  }, function userParamsLast(_req, res) {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end('mutated|same-object|null')
  })
  app.get('/route-error', function routeStackFailure(_req, res, next) {
    res.statusCode = 202
    res.setHeader('X-VJ-Staged', 'before-next-error')
    const error = new Error('direct failure')
    error.status = 418
    next(error)
  })
  const regexPath = /^\/regex\/(?<slug>[^/]+)\/([A-Za-z0-9_]+)$/mi
  app.get(regexPath, function regexParams(req, res) {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(`${req.params.slug}|${req.params[0]}|ordinary`)
  })
  const alternativePath = ['/alias/:id', /^\/alt\/(?<id>[A-Za-z]+)$/i]
  app.get(alternativePath, function alternativeParams(req, res) {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(req.params.id)
  })
  const child = express.Router({ mergeParams: true })
  child.get('/:tenant/:itemId', function mergedParams(req, res) {
    res.setHeader('content-type', 'text/plain; charset=utf-8')
    res.end(`${req.params.tenant}|${req.params.itemId}|${req.params.toString === undefined ? 'null' : 'ordinary'}`)
  })
  app.use('/org/:tenant', child)
  return app
}

async function listen(app, observations, routeObjects) {
  const server = http.createServer((request, response) => {
    const finishRoute = watchRoute(request)
    const originalPath = request.url
    response.once('finish', () => {
      observations.push({ path: originalPath, ...finishRoute() })
      routeObjects?.set(originalPath, request.route)
    })
    app(request, response, error => {
      response.statusCode = error?.status || 404
      response.end(error?.message || 'not-found')
    })
  })
  server.listen(0, '127.0.0.1')
  await once(server, 'listening')
  return server
}

async function listenDirect(route, mode) {
  const server = http.createServer((request, response) => {
    request.params = {}
    route.stack[0].handle(request, response, error => {
      const outcome = mode === 'success'
        ? {
            error: error ? { name: error.name, message: error.message } : null,
            params: { userId: request.params.userId, handoff: request.params.handoff },
          }
        : {
            error: error ? {
              isError: error instanceof Error,
              name: error.name,
              message: error.message,
              text: String(error),
              status: error.status ?? null,
              statusCode: error.statusCode ?? null,
            } : null,
            responseStatus: response.statusCode,
            stagedHeader: response.getHeader('X-VJ-Staged') ?? null,
          }
      response.end(JSON.stringify(outcome))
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
  let actualDirectServer
  let expectedDirectServer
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
    const adapterRequire = createRequire(nodeAdapterPath)
    const RuntimeRouter = adapterRequire('router')
    assert.equal(adapterRequire('router/package.json').version, versions.router)
    if (process.env.VJ_BACKENDBOOT_EXPECT_ROUTER_ROOT) {
      const expectedRoot = path.resolve(process.env.VJ_BACKENDBOOT_EXPECT_ROUTER_ROOT)
      const resolvedRouter = createRequire(nodeAdapterPath).resolve('router')
      const relativeRouter = path.relative(expectedRoot, resolvedRouter)
      assert.ok(relativeRouter !== '..' && !relativeRouter.startsWith(`..${path.sep}`) && !path.isAbsolute(relativeRouter),
        'the installed backendBoot adapter must resolve router from the consumer module tree')
    }

    const actual = host.createApplication('api4NodeParamsFactory')
    const expected = referenceApplication(express)
    const actualObservations = []
    const expectedObservations = []
    const actualRoutes = new Map()
    const expectedRoutes = new Map()
    actualServer = await listen(actual, actualObservations, actualRoutes)
    expectedServer = await listen(expected, expectedObservations, expectedRoutes)
    const cases = ['/users/amy', '/route-methods', '/route-error', '/REGEX/alpha/Beta_1', '/ALT/Widget', '/org/parent/child/entry']
    const responses = {}
    const routeDataComparisons = []
    const routeShapeComparisons = []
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
    for (let index = 0; index < cases.length; index += 1) {
      const expectedObservation = expectedObservations[index]
      const actualObservation = actualObservations[index]
      assert.equal(actualObservation.writeCount, expectedObservation.writeCount,
        `${actualObservation.path}: req.route assignment count`)
      assert.equal(actualObservation.sameRouteIdentityAcrossWrites, true,
        `${actualObservation.path}: route object identity across assignments`)
      assert.equal(actualObservation.finalMatchesLastWrite, true)
      const expectedRouteShape = comparableRouteShape(expectedRoutes.get(expectedObservation.path))
      const actualRouteShape = comparableRouteShape(actualRoutes.get(actualObservation.path))
      assert.equal(Object.getPrototypeOf(actualRoutes.get(actualObservation.path)), RuntimeRouter.Route.prototype,
        `${actualObservation.path}: runtime Router Route prototype identity`)
      const routeData = {
        path: isDeepStrictEqual(actualRouteShape.path, expectedRouteShape.path),
        methodsPrototype: actualRouteShape.methodsPrototype === expectedRouteShape.methodsPrototype,
        methods: isDeepStrictEqual(actualRouteShape.methods, expectedRouteShape.methods),
      }
      assert.deepEqual(routeData, { path: true, methodsPrototype: true, methods: true },
        `${actualObservation.path}: req.route path and methods`)
      routeDataComparisons.push({
        path: actualObservation.path,
        matches: true,
        pathValue: actualRouteShape.path,
        methods: actualRouteShape.methods,
        methodsPrototype: actualRouteShape.methodsPrototype,
      })
      routeShapeComparisons.push({
        path: actualObservation.path,
        matches: isDeepStrictEqual(actualRouteShape, expectedRouteShape),
        express: expectedRouteShape,
        vj: actualRouteShape,
      })
      for (const layer of actualRoutes.get(actualObservation.path).stack) {
        assert.equal(typeof layer.handle, 'function', `${actualObservation.path}: callable route stack layer`)
        assert.equal(layer.handle.name, layer.name, `${actualObservation.path}: handler and layer names`)
      }
    }

    actualDirectServer = await listenDirect(actualRoutes.get('/users/amy'), 'success')
    expectedDirectServer = await listenDirect(expectedRoutes.get('/users/amy'), 'success')
    const [expectedDirect, actualDirect] = await Promise.all([
      get(expectedDirectServer, '/'), get(actualDirectServer, '/'),
    ])
    assert.deepEqual(actualDirect, expectedDirect, 'direct route stack handler next()')

    await Promise.all([close(actualDirectServer), close(expectedDirectServer)])
    actualDirectServer = await listenDirect(actualRoutes.get('/route-error'), 'error')
    expectedDirectServer = await listenDirect(expectedRoutes.get('/route-error'), 'error')
    const [expectedErrorDirect, actualErrorDirect] = await Promise.all([
      get(expectedDirectServer, '/'), get(actualDirectServer, '/'),
    ])
    assert.deepEqual(actualErrorDirect, expectedErrorDirect, 'direct route stack handler next(error)')

    process.stdout.write(`${JSON.stringify({
      mode,
      versions,
      status: routeShapeComparisons.every(comparison => comparison.matches)
        ? 'req.route object shape and handler behavior match Express'
        : 'response, path type, and handler behavior match; req.route structure differences recorded',
      routeDataComparisons,
      routeShapeComparisons,
      responses,
      directHandlers: { next: actualDirect, nextError: actualErrorDirect },
      express: expectedObservations,
      vj: actualObservations,
    })}\n`)
  } finally {
    await Promise.all([close(actualServer), close(expectedServer), close(actualDirectServer), close(expectedDirectServer)])
    await host.close()
  }
}

main().catch(error => {
  process.stderr.write(`${error.stack || error}\n`)
  process.exitCode = 1
})
