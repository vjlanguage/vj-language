'use strict'

const { types: nodeTypes } = require('node:util')
const NativePromise = Promise

function load(addonPath, artifactPath, producerPath) {
  const addon = require(addonPath)
  const nativeHost = addon.load(artifactPath, producerPath)

  return createHost(nativeHost)
}

function loadSource(addonPath, sourcePath, executablePath) {
  const addon = require(addonPath)
  const nativeHost = addon.loadSource(sourcePath, executablePath)

  return createHost(nativeHost)
}

function createHost(nativeHost) {
  let closed = false
  const ensureOpen = () => {
    if (closed) throw new Error('VJ Node host is closed')
  }
  const liveApps = new Set()
  const liveRequests = new Map()
  const pendingNodeEffects = new Map()
  const pendingDrivers = new Set()
  const pendingLiveDispatches = new Set()
  let livePumpRunning = false
  let livePumpRequested = false
  let livePumpRequestedUrgent = false
  let livePumpScheduled = false
  let livePumpScheduledImmediate = false
  let livePumpScheduledHandle = null
  const createCloseAbort = () => {
    let abort
    const promise = new Promise((_, reject) => { abort = reject })
    promise.catch(() => {})
    return { promise, abort }
  }
  const closeNow = closeError => {
    if (livePumpScheduledImmediate) clearImmediate(livePumpScheduledHandle)
    livePumpScheduled = false
    livePumpScheduledImmediate = false
    livePumpScheduledHandle = null
    livePumpRequested = false
    livePumpRequestedUrgent = false
    for (const app of liveApps) app.close()
    for (const [ticket, invocation] of pendingNodeEffects) {
      try { invocation.reject(ticket, closeError) } catch {}
    }
    pendingNodeEffects.clear()
    nativeHost.close()
  }
  const pumpLiveRequests = () => {
    if (closed) return { turn: 0, effects: [] }
    return nativeHost.pumpLiveRequests()
  }
  const liveEffectInvocation = {
    resume(ticket, value) { nativeHost.resumeLiveEffect(ticket, value) },
    reject(ticket, value) { nativeHost.rejectLiveEffect(ticket, value) },
    resumeString(ticket, value) { nativeHost.resumeLiveString(ticket, value) },
  }
  const failLiveRequests = error => {
    for (const app of liveApps) {
      for (const request of app.requests) request.fail?.(error)
    }
  }
  const pumpLiveRequestsNow = () => {
    if (closed) return
    if (livePumpRunning) {
      livePumpRequested = true
      livePumpRequestedUrgent = true
      return
    }
    livePumpRunning = true
    let rethrowExternalCallback = false
    let hasPendingExternalCallback = false
    let pendingExternalCallbackValue
    try {
      while (!closed) {
        const outcome = pumpLiveRequests()
        let synchronousEffect = false
        for (const effect of outcome.effects) {
          if (dispatchLiveEffect(effect)) synchronousEffect = true
        }
        if (closed) return
        if (Object.prototype.hasOwnProperty.call(outcome, 'externalCallbackValue')) {
          hasPendingExternalCallback = true
          pendingExternalCallbackValue = outcome.externalCallbackValue
        }
        if (hasPendingExternalCallback && outcome.turn === 4) {
          rethrowExternalCallback = true
          throw pendingExternalCallbackValue
        }
        if (hasPendingExternalCallback && synchronousEffect) continue
        if (hasPendingExternalCallback) {
          rethrowExternalCallback = true
          throw pendingExternalCallbackValue
        }
        if (outcome.turn === 4) continue
        if (synchronousEffect || outcome.turn === 1) continue
        if (outcome.turn === 2 && pendingNodeEffects.size === 0) {
          throw new Error('VJ scheduler is waiting without a pending Node host effect')
        }
        return
      }
    } catch (error) {
      if (rethrowExternalCallback) throw error
      failLiveRequests(error)
    } finally {
      livePumpRunning = false
      if (livePumpRequested && !closed) {
        const urgent = livePumpRequestedUrgent
        livePumpRequested = false
        livePumpRequestedUrgent = false
        scheduleLivePump(urgent)
      }
    }
  }
  const runScheduledLivePump = () => {
    livePumpScheduled = false
    livePumpScheduledImmediate = false
    livePumpScheduledHandle = null
    pumpLiveRequestsNow()
  }
  const scheduleLivePump = (urgent = true) => {
    if (closed) return
    if (livePumpRunning) {
      livePumpRequested = true
      livePumpRequestedUrgent = livePumpRequestedUrgent || urgent
      return
    }
    if (livePumpScheduled) {
      if (!urgent || !livePumpScheduledImmediate) return
      clearImmediate(livePumpScheduledHandle)
      livePumpScheduled = false
      livePumpScheduledImmediate = false
      livePumpScheduledHandle = null
    }
    livePumpScheduled = true
    if (urgent) {
      queueMicrotask(runScheduledLivePump)
      return
    }
    livePumpScheduledImmediate = true
    livePumpScheduledHandle = setImmediate(runScheduledLivePump)
  }
  const trackNodeEffect = (ticket, invocation) => {
    if (pendingNodeEffects.has(ticket)) throw new Error('VJ Node host reused a pending effect ticket')
    pendingNodeEffects.set(ticket, invocation)
  }
  const settleNodeEffect = (ticket, shouldPump = true) => {
    if (!pendingNodeEffects.delete(ticket) || !shouldPump) return
    scheduleLivePump()
  }
  const driveHostInvocation = (invocation, initialEvent = null) => drive(invocation, initialEvent, {
    onEffectStart: ticket => trackNodeEffect(ticket, invocation),
    onEffectSettled: ticket => settleNodeEffect(ticket),
    onDriverStart: cancel => pendingDrivers.add(cancel),
    onDriverSettled: cancel => pendingDrivers.delete(cancel),
    isClosed: () => closed,
  })
  const dispatchLiveEffect = event => {
    trackNodeEffect(event.ticket, liveEffectInvocation)
    const abort = createCloseAbort()
    pendingLiveDispatches.add(abort.abort)
    if (closed) {
      pendingLiveDispatches.delete(abort.abort)
      settleNodeEffect(event.ticket, false)
      return
    }
    const active = activeRouteTraces.get(liveRequests.get(event.requestId))
    const dispatch = () => dispatchEffect(liveEffectInvocation, event, error => {
      settleNodeEffect(event.ticket, false)
      failLiveRequests(error)
    }, () => closed, abort.promise)
    const dispatched = active ? active.resume(dispatch) : dispatch()
    if (!dispatched) {
      pendingLiveDispatches.delete(abort.abort)
      settleNodeEffect(event.ticket, false)
      return true
    }
    dispatched.then(() => {
      pendingLiveDispatches.delete(abort.abort)
      settleNodeEffect(event.ticket)
    }, error => {
      pendingLiveDispatches.delete(abort.abort)
      settleNodeEffect(event.ticket, false)
      failLiveRequests(error)
    })
    return false
  }

  const host = {
    close() {
      if (closed) return
      closed = true
      const closeError = new Error('VJ Node host closed while an external effect was pending')
      for (const abort of [...pendingLiveDispatches]) abort(closeError)
      pendingLiveDispatches.clear()
      for (const cancel of [...pendingDrivers]) cancel(closeError)
      pendingDrivers.clear()
      setImmediate(() => closeNow(closeError))
    },

    invoke(functionName, ...values) {
      ensureOpen()
      const invocation = nativeHost.invoke(functionName, ...values)
      return driveHostInvocation(invocation)
    },

    invokeResult(functionName) {
      ensureOpen()
      return nativeHost.invokeResult(functionName)
    },

    invokeSync(functionName, ...values) {
      ensureOpen()
      const invocation = nativeHost.invokeSync(functionName, ...values)
      const event = invocation.step()
      if (event.kind === 'thrown' || event.kind === 'rejected') throw event.value
      if (event.kind !== 'fulfilled') throw new TypeError('Unexpected asynchronous VJ effect')
      return event.value
    },

    invokeWithResult(functionName, result, ...values) {
      ensureOpen()
      const invocation = nativeHost.invokeWithResult(functionName, result, ...values)
      return driveHostInvocation(invocation)
    },

    prepareLiveHandler(handler) {
      ensureOpen()
      return nativeHost.prepareLiveHandler(handler)
    },

    liveApp(handler, routerHandler = handler) {
      ensureOpen()
      nativeHost.prepareLiveHandler(handler)
      const requests = new Set()
      const appState = {
        requests,
        close() {
          for (const request of [...requests]) request.close()
          requests.clear()
          liveApps.delete(appState)
        },
      }

      function dispatch(request, response, next, selectedHandler) {
        if (closed) {
          response.destroy()
          return
        }
        const flowingAtAdmission = request.readableFlowing === true
        let id
        let stopped = false
        let discardBody = false
        let bodyAttached = false
        let bodyDemand = false
        let bodyWasRead = false
        let bodyEnded = false
        let requestAborted = false
        let requestErrorReceived = false
        let handedOff = false
        let responseFinished = false
        const state = {
          close() {
            if (stopped) return
            cleanup()
            try { request.destroy() } catch {}
            try { response.destroy() } catch {}
          },
        }

        const cleanupRequest = () => {
          request.off('data', onFlowingData)
          request.off('readable', onReadable)
          request.off('end', onEnd)
          request.off('end', onRequestEnd)
          request.off('close', onRequestClose)
          request.off('aborted', onAborted)
          request.off('error', onError)
        }
        const detachBodyInput = () => {
          if (!bodyAttached) return
          bodyAttached = false
          request.off('readable', onReadable)
          request.off('end', onEnd)
        }
        const forwardingNext = typeof next === 'function'
          ? (...args) => {
            if (handedOff || stopped) return
            handedOff = true
            discardBody = true
            detachBodyInput()
            cleanup()
            nativeHost.handoffLiveRequest(id)
            setImmediate(() => {
              const original = nodeFailures.get(request)
              nodeFailures.delete(request)
              if (original && args[0]) {
                args[0] = original
                const origin = pendingRouteTraces.get(request)?.[0]
                if (origin && origin.ctx.incomingError !== original) origin.trace.thrown = true
              }
              finishRouteTrace(request, args[0], () => next(...args))
            })
            return undefined
          }
          : undefined
        const cleanupResponse = () => {
          response.off('finish', onFinish)
          response.off('close', onClose)
        }
        const cleanup = () => {
          if (stopped) return
          stopped = true
          cleanupRequest()
          cleanupResponse()
          liveRequests.delete(id)
          requests.delete(state)
          if (requests.size === 0) liveApps.delete(appState)
        }
        const fail = error => {
          if (stopped) return
          cleanup()
          try { request.destroy() } catch {}
          if (typeof next === 'function') next(error)
          else response.destroy(error)
        }
        state.fail = fail
        const callNative = operation => {
          if (closed || stopped) return false
          try {
            operation()
            return true
          } catch (error) {
            fail(error)
            return false
          }
        }

        const onData = chunk => {
          if (closed || stopped || discardBody || !bodyDemand) return
          bodyDemand = false
          bodyWasRead = true
          if (!callNative(() => nativeHost.receiveLiveRequestBody(id, chunk))) return
          scheduleLivePump(false)
        }
        const onFlowingData = chunk => {
          if (closed || stopped || discardBody) return
          bodyWasRead = true
          if (!callNative(() => nativeHost.receiveLiveRequestBody(id, chunk))) return
          scheduleLivePump(false)
        }
        const onReadable = () => {
          if (closed || stopped || discardBody || !bodyDemand) return
          const chunk = request.read()
          if (chunk === null) {
            if (request.complete) request.read(0)
            return
          }
          onData(chunk)
        }
        const onEnd = () => {
          bodyAttached = false
          request.off('readable', onReadable)
          request.off('end', onRequestEnd)
          if (!bodyEnded && !closed && !stopped && !discardBody &&
              !callNative(() => nativeHost.endLiveRequestBody(id, request.rawTrailers))) return
          bodyEnded = true
          scheduleLivePump(false)
          if (responseFinished || response.destroyed) cleanup()
        }
        const onRequestEnd = () => {
          if (!bodyEnded && !closed && !stopped && !discardBody &&
              !callNative(() => nativeHost.endLiveRequestBody(id, request.rawTrailers))) return
          bodyEnded = true
          scheduleLivePump(false)
          if (responseFinished || response.destroyed) cleanup()
        }
        const onRequestClose = () => {
          if (requestAborted && !requestErrorReceived) return
          if (responseFinished || response.destroyed) cleanup()
        }
        const releaseRequestAfterResponse = () => {
          if (requestErrorReceived) {
            cleanup()
            return
          }
          if (requestAborted) {
            detachBodyInput()
            request.off('end', onRequestEnd)
            return
          }
          if (!bodyWasRead) {
            detachBodyInput()
            if (flowingAtAdmission) {
              discardBody = true
              request.off('data', onFlowingData)
              request.off('end', onRequestEnd)
              if (!bodyEnded && !closed) nativeHost.abortLiveRequestBody(id)
              cleanup()
              return
            }
            if (request.readableEnded || request.destroyed) cleanup()
            return
          }
          detachBodyInput()
          request.off('end', onRequestEnd)
          if (!bodyEnded && !closed) nativeHost.abortLiveRequestBody(id)
          cleanup()
        }
        const onAborted = () => {
          requestAborted = true
          bodyAttached = false
          request.off('readable', onReadable)
          request.off('end', onEnd)
        }
        const onError = error => {
          if (closed || stopped) return
          if (discardBody) {
            cleanup()
            return
          }
          requestErrorReceived = true
          if (!callNative(() => nativeHost.abortLiveRequestBody(id, error))) return
          scheduleLivePump(false)
          if (requestAborted) {
            if (responseFinished || response.destroyed) cleanup()
            return
          }
          fail(error)
        }
        const onFinish = () => {
          responseFinished = true
          finishRouteTrace(request)
          nativeHost.completeLiveResponse(id, false)
          response.off('finish', onFinish)
          response.off('close', onClose)
          releaseRequestAfterResponse()
        }
        const onClose = () => {
          if (!response.writableFinished) {
            responseFinished = true
            if (!closed && !stopped && !discardBody) {
              if (!requestAborted && !requestErrorReceived)
                callNative(() => nativeHost.abortLiveRequestBody(id))
              nativeHost.completeLiveResponse(id, true)
            }
            if (requestAborted && !requestErrorReceived) {
              cleanupResponse()
              if (!request.complete && !request.destroyed) request.destroy()
              return
            }
            cleanup()
            if (!request.complete && !request.destroyed) request.destroy()
            return
          }
          responseFinished = true
          releaseRequestAfterResponse()
        }

        const attachBodyInput = () => {
          if (bodyAttached || discardBody || stopped || bodyEnded) return
          bodyAttached = true
          request.on('readable', onReadable)
          request.once('end', onEnd)
          if (request.readableLength > 0 || request.complete) queueMicrotask(onReadable)
        }
        const onInputDemand = () => {
          if (closed || stopped || discardBody || bodyEnded || bodyDemand) return
          if (flowingAtAdmission) return
          bodyDemand = true
          if (!bodyAttached) attachBodyInput()
          if (request.readableLength > 0 || request.complete) queueMicrotask(onReadable)
        }

        request.res = response
        response.req = request
        id = nativeHost.admitLiveRequest(request, response, selectedHandler, forwardingNext, onInputDemand)
        liveRequests.set(id, request)
        requests.add(state)
        liveApps.add(appState)
        request.once('end', onRequestEnd)
        request.once('close', onRequestClose)
        request.once('aborted', onAborted)
        request.once('error', onError)
        response.once('finish', onFinish)
        response.once('close', onClose)
        if (flowingAtAdmission) request.on('data', onFlowingData)
        pumpLiveRequestsNow()
      }

      function app(request, response, next) {
        app.handle(request, response, next)
      }

      app.handle = function handle(request, response, next) {
        return dispatch(request, response, next, handler)
      }

      let router
      Object.defineProperty(app, 'router', {
        configurable: true,
        enumerable: true,
        get() {
          if (!router) {
            router = function router(request, response, next) {
              router.handle(request, response, next)
            }
            router.handle = function handle(request, response, next) {
              return dispatch(request, response, next, routerHandler)
            }
          }
          return router
        },
      })
      app.listen = listen.bind(app)
      return app
    },

    middleware(functionName, ...boundValues) {
      ensureOpen()
      if (typeof functionName !== 'string' || functionName.length === 0) {
        throw new TypeError('VJ middleware requires a non-empty exported function name')
      }

      return function vjMiddleware(request, response, next) {
        ensureOpen()
        const invocation = nativeHost.invoke(functionName, request, response, next, ...boundValues)
        if (invocation.synchronous) {
          const event = invocation.step()
          if (event.kind === 'thrown') throw event.value
          return driveHostInvocation(invocation, event)
        }
        return driveHostInvocation(invocation)
      }
    },
  }

  host.createApplication = function createApplication(factoryFunctionName = 'application') {
    ensureOpen()
    if (typeof factoryFunctionName !== 'string' || factoryFunctionName.length === 0) {
      throw new TypeError('VJ application factory requires a non-empty exported function name')
    }
    const application = nativeHost.invokeResult(factoryFunctionName)
    const handler = nativeHost.resultField(application, 'handler')
    const routerHandler = nativeHost.resultField(application, 'routerHandler')
    const app = host.liveApp(handler, routerHandler)
    attachRouteStackHandlers(application)
    return attachNodeMiddlewareComposition(app, application)
  }

  host.createApplicationAsync = function createApplicationAsync(factoryFunctionName = 'applicationAsync') {
    ensureOpen()
    if (typeof factoryFunctionName !== 'string' || factoryFunctionName.length === 0) {
      throw new TypeError('VJ application factory requires a non-empty exported function name')
    }
    return host.invoke(factoryFunctionName).then(application => {
      ensureOpen()
      const handler = nativeHost.resultField(application, 'handler')
      const routerHandler = nativeHost.resultField(application, 'routerHandler')
      const app = host.liveApp(handler, routerHandler)
      attachRouteStackHandlers(application)
      return attachNodeMiddlewareComposition(app, application)
    })
  }

  function attachNodeMiddlewareComposition(app, application) {
    const manifest = nativeHost.resultNodeValue(nativeHost.resultField(application, 'routeManifest'))
    if (manifest.layers) manifest.layers.listen = listen.bind(app)
    const baseHandle = app.handle
    const baseRouter = app.router
    let router
    nodeApplications.add(app)
    addEventEmitterSurface(app)
    initializeApplication(app)
    app.set('x-powered-by', nativeHost.resultNodeValue(nativeHost.resultField(application, 'poweredBy')))

    const ensureRouter = () => {
      if (router) return router
      const Router = require('router')
      router = Router()
      function backendBootApplication(request, response, next) {
        try {
          return baseRouter.handle(request, response, next)
        } catch (error) {
          next(error)
        }
      }
      router.use(backendBootApplication)
      // The dispatcher traces its own user layers. Keep the internal dispatch
      // boundary out of middleware tracing without changing route matching.
      router.stack.at(-1).handleRequest = backendBootApplication
      return router
    }

    Object.defineProperty(app, 'router', {
      configurable: true,
      enumerable: true,
      get: ensureRouter,
    })

    app.handle = function handle(request, response, next) {
      prepareExchange(app, request, response)
      if (app.enabled('x-powered-by')) response.setHeader('X-Powered-By', 'Express')
      if (!router) return baseHandle.call(app, request, response, next)
      const done = typeof next === 'function'
        ? next
        : require('finalhandler')(request, response)
      return router.handle(request, response, done)
    }

    app.render = function render(name, options, callback) {
      let done = callback
      let renderOptions = options || {}
      if (typeof options === 'function') {
        done = options
        renderOptions = {}
      }
      host.invokeWithResult('application::nodeApplicationRenderFrom', application, name, renderOptions, createRenderError)
        .then(html => done(null, html), error => done(error))
    }

    app.use = use.bind(app)
    return app
  }

  function attachRouteStackHandlers(application) {
    const routeManifest = nativeHost.resultNodeValue(nativeHost.resultField(application, 'routeManifest'))
    const routeHandlers = nativeHost.resultField(application, 'routeHandlers')
    if (!Array.isArray(routeManifest)) {
      throw new TypeError('VJ Node route manifest must be an Array')
    }
    const Router = require('router')
    const endpoints = new Map()
    const owners = new Map()
    const routeFactory = Router()
    let handlerIndex = 0
    for (let routeIndex = 0; routeIndex < routeManifest.length; routeIndex += 1) {
      const route = routeManifest[routeIndex]
      if (!route || !Array.isArray(route.stack)) {
        throw new TypeError(`VJ Node route ${routeIndex} must contain a stack Array`)
      }
      const projectedRoute = routeFactory.route(materializeNodeRoutePath(route.path))
      const endpoint = routeFactory.stack.at(-1)
      endpoints.set(route, endpoint)
      for (let stackIndex = 0; stackIndex < route.stack.length; stackIndex += 1) {
        const layer = route.stack[stackIndex]
        const selectedHandler = nativeHost.resultArrayIndex(routeHandlers, handlerIndex)
        handlerIndex += 1
        const routeHandler = host.liveApp(selectedHandler)
        const name = typeof layer.name === 'string' && layer.name.length > 0 ? layer.name : '<anonymous>'
        const handler = function vjRouteStackHandler(request, response, next) {
          return routeHandler(request, response, next)
        }
        Object.defineProperty(handler, 'name', { value: name, configurable: true })
        const method = layer.method === null ? 'all' : layer.method
        if (typeof projectedRoute[method] === 'function') {
          projectedRoute[method](handler)
        } else {
          const sampleRoute = routeFactory.route('/')
          sampleRoute.get(function routeLayerConstructorProbe() {})
          const Layer = Object.getPrototypeOf(sampleRoute.stack[0]).constructor
          const routeLayer = Layer('/', {}, handler)
          routeLayer.method = method
          projectedRoute.methods[method] = true
          projectedRoute.stack.push(routeLayer)
        }
      }
      Object.setPrototypeOf(route, Object.getPrototypeOf(projectedRoute))
      route.path = projectedRoute.path
      route.stack.splice(0, route.stack.length, ...projectedRoute.stack)
      route.methods = projectedRoute.methods
      Object.defineProperty(route, 'retainNodeFailure', {
        configurable: true,
        value(request, error) { nodeFailures.set(request, error) },
      })
      Object.defineProperty(route, 'beginVjHandler', {
        configurable: true,
        value: beginVjHandler.bind(null, endpoint, () => owners.get(route)),
      })
    }
    const root = routeManifest.layers
    function attachLayers(manifest) {
      if (manifest.beginLayer) return
      const layers = manifest.layers.map(item => {
        if (item.route) {
          owners.set(item.route, manifest)
          return endpoints.get(item.route)
        }
        const handler = function middleware(req, res, next) { next() }
        Object.defineProperty(handler, 'name', { value: item.name })
        routeFactory.use(materializeNodeRoutePath(item.path), handler)
        return routeFactory.stack.at(-1)
      })
      const params = manifest.params.map(name => {
        const callback = function parameter(req, res, next, value, key) { next() }
        return Object.defineProperty(callback, 'name', { value: name })
      })
      manifest.beginLayer = function (req, index, alternative, position, param) {
        if (!requestTrace.hasSubscribers) return
        const layer = layers[index]
        const route = Array.isArray(layer.rawPath) ? layer.rawPath[alternative] : layer.rawPath
        const handler = position === undefined ? layer.handle : params[position]
        const ctx = { req, res: req.res, layer, handler, route }
        if (position !== undefined) ctx.param = param
        return beginTrace(manifest, ctx)
      }
      manifest.leaveRouter = function (req) {
        let trace = activeRouteTraces.get(req)
        if (!trace || trace.owner !== manifest) return
        const parent = trace.parentMount
        while (trace && trace.owner === manifest) {
          trace.complete()
          trace = activeRouteTraces.get(req)
        }
        if (parent && trace === parent) trace.complete()
      }
      for (const child of manifest.children) attachLayers(child)
    }
    if (root) attachLayers(root)
  }

  function materializeNodeRoutePath(path) {
    if (Array.isArray(path)) return path.map(materializeNodeRoutePath)
    if (path && typeof path === 'object' && path.__vjBackendBootPathKind === 'regexp') {
      return new RegExp(path.source, path.flags)
    }
    return path
  }

  nativeHost.setLivePumpNotifier(scheduleLivePump, pumpLiveRequestsNow)
  return host
}

function drive(invocation, initialEvent = null, effects = {}) {
  return new Promise((resolve, reject) => {
    let settled = false
    let rejectAbort
    const abortPromise = new Promise((_, rejectAbortPromise) => {
      rejectAbort = rejectAbortPromise
    })
    abortPromise.catch(() => {})
    let cancel
    const cleanup = () => effects.onDriverSettled?.(cancel)
    const finishResolve = value => {
      if (settled) return
      settled = true
      cleanup()
      resolve(value)
    }
    const finishReject = error => {
      if (settled) return
      settled = true
      cleanup()
      reject(error)
    }
    cancel = error => {
      if (settled) return
      settled = true
      rejectAbort(error)
      cleanup()
      reject(error)
    }
    try {
      effects.onDriverStart?.(cancel)
    } catch (error) {
      finishReject(error)
      return
    }

    const step = nextEvent => {
      if (settled) return
      let event
      try {
        event = nextEvent || invocation.step()
      } catch (error) {
        finishReject(error)
        return
      }

      if (event.kind === 'effect') {
        try {
          effects.onEffectStart?.(event.ticket, invocation)
        } catch (error) {
          finishReject(error)
          return
        }
        setImmediate(() => {
          if (settled) {
            effects.onEffectSettled?.(event.ticket)
            return
          }
          if (effects.isClosed?.()) {
            effects.onEffectSettled?.(event.ticket)
            finishReject(new Error('VJ Node host closed while an external effect was pending'))
            return
          }
          let dispatched
          try {
            dispatched = dispatchEffect(invocation, event, finishReject,
              effects.isClosed || (() => false), abortPromise)
          } catch (error) {
            effects.onEffectSettled?.(event.ticket)
            finishReject(error)
            return
          }
          NativePromise.resolve(dispatched).then(() => {
              effects.onEffectSettled?.(event.ticket)
              queueMicrotask(step)
            }, error => {
              effects.onEffectSettled?.(event.ticket)
              finishReject(error)
            })
        })
        return
      }

      if (event.kind === 'pending') {
        setImmediate(step)
        return
      }

      if (event.kind === 'fulfilled') {
        finishResolve(event.value)
        return
      }

      if (event.kind === 'rejected') {
        finishReject(event.value)
        return
      }

      if (event.kind === 'thrown') {
        finishReject(event.value)
        return
      }

      finishReject(new Error(`Unknown VJ invocation state ${event.kind}`))
    }

    step(initialEvent)
  })
}

function dispatchEffect(invocation, event, reject, isClosed = () => false, abortPromise = null,
  trace = () => {}) {
  const failEffect = error => {
    if (isClosed()) return
    try {
      invocation.reject(event.ticket, error)
    } catch (completionError) {
      reject(completionError)
    }
  }
  try {
    if (isClosed()) return
    let value
    if (event.operation === 'toString' && event.arguments.length === 1) {
      invocation.resumeString(event.ticket, String(event.arguments[0]))
      return
    }
    if (event.operation === 'stringify' && event.arguments.length === 1) {
      const serialized = JSON.stringify(event.arguments[0])
      if (typeof serialized !== 'string') {
        throw new TypeError('JavaScript JSON.stringify did not produce a string')
      }
      invocation.resumeString(event.ticket, serialized)
      return
    }
    if (event.operation === 'typeOf' && event.arguments.length === 1) {
      invocation.resumeString(event.ticket, typeof event.arguments[0])
      return
    }
    if (event.operation === 'logError' && event.arguments.length === 1) {
      setImmediate(console.error.bind(console), event.arguments[0])
      invocation.resume(event.ticket, undefined)
      return
    }
    if (event.operation === 'truncateNumber' && event.arguments.length === 1) {
      const [number] = event.arguments
      if (typeof number !== 'number') {
        throw new TypeError('truncateNumber requires a JavaScript number')
      }
      invocation.resume(event.ticket, Math.trunc(number))
      return
    }
    if (event.operation === 'loadViewEngine' && event.arguments.length === 1) {
      const moduleName = event.arguments[0]
      const engine = require(moduleName).__express
      if (typeof engine !== 'function') {
        throw new Error(`Module "${moduleName}" does not provide a view engine.`)
      }
      value = engine
    } else if (event.operation === 'callFunctionWithCallback' && event.arguments.length === 2) {
      const [callback, args] = event.arguments
      const pending = new NativePromise((resolve, reject) => {
        Reflect.apply(callback, undefined, [...args, (error, result) => {
          if (error) reject(error)
          else resolve(result)
        }])
      })
      const result = abortPromise ? NativePromise.race([pending, abortPromise]) : pending
      trace(`effect-await operation=callFunctionWithCallback name=${callback.name || 'anonymous'}`)
      return result.then(resolved => {
        trace(`effect-promise-resolved operation=callFunctionWithCallback name=${callback.name || 'anonymous'}`)
        if (!isClosed()) invocation.resume(event.ticket, resolved)
      }).catch(error => {
        trace(`effect-promise-rejected operation=callFunctionWithCallback name=${callback.name || 'anonymous'} error=${error?.message || String(error)}`)
        failEffect(error)
      })
    } else if (event.operation === 'fromJson' && event.arguments.length === 1) {
      value = JSON.parse(event.arguments[0])
    } else if (event.operation === 'createDictionary' && event.arguments.length === 0) {
      value = Object.create(null)
    } else if (event.operation === 'isObject' && event.arguments.length === 1) {
      value = event.arguments[0] !== null && typeof event.arguments[0] === 'object'
    } else if (event.operation === 'copyProperties' && event.arguments.length === 2) {
      value = Object.assign(event.arguments[0], event.arguments[1])
    } else if (event.operation === 'setProperty' && event.arguments.length === 3) {
      if (!Reflect.set(event.arguments[0], event.arguments[1], event.arguments[2])) {
        throw new TypeError('JavaScript property assignment was rejected')
      }
      value = undefined
    } else if (event.operation === 'getProperty' && event.arguments.length === 2) {
      value = Reflect.get(event.arguments[0], event.arguments[1])
    } else if (event.operation === 'callMethod' && event.arguments.length === 3) {
      const [receiver, key, args] = event.arguments
      value = Reflect.apply(Reflect.get(receiver, key), receiver, args)
      const result = nodeCallResult(value, abortPromise)
      if (!result.synchronous) {
        trace(`effect-await operation=callMethod`)
        return result.promise.then(resolved => {
          trace(`effect-promise-resolved operation=callMethod`)
          if (!isClosed()) invocation.resume(event.ticket, resolved)
        }).catch(error => {
          trace(`effect-promise-rejected operation=callMethod error=${error?.message || String(error)}`)
          failEffect(error)
        })
      }
      value = result.value
    } else if (event.operation === 'callFunction' && event.arguments.length === 2) {
      const [callback, args] = event.arguments
      value = Reflect.apply(callback, undefined, args)
      const result = nodeCallResult(value, abortPromise)
      if (!result.synchronous) {
        trace(`effect-await operation=callFunction name=${callback.name || 'anonymous'}`)
        return result.promise.then(resolved => {
          trace(`effect-promise-resolved operation=callFunction name=${callback.name || 'anonymous'}`)
          if (!isClosed()) invocation.resume(event.ticket, resolved)
        }).catch(error => {
          trace(`effect-promise-rejected operation=callFunction name=${callback.name || 'anonymous'} error=${error?.message || String(error)}`)
          failEffect(error)
        })
      }
      value = result.value
    } else {
      throw new Error(`Unsupported VJ Node host operation ${event.module}:${event.ordinal}`)
    }
    if (!isClosed()) invocation.resume(event.ticket, value)
  } catch (error) {
    failEffect(error)
  }
}

function nodeCallResult(value, abortPromise) {
  if (value === null || (typeof value !== 'object' && typeof value !== 'function')) {
    return { synchronous: true, value }
  }

  let promise
  if (nodeTypes.isPromise(value) && Reflect.get(value, 'constructor') === NativePromise) {
    promise = value
  } else {
    const then = Reflect.get(value, 'then')
    if (typeof then !== 'function') return { synchronous: true, value }
    promise = NativePromise.resolve({
      then(resolve, reject) {
        return Reflect.apply(then, value, [resolve, reject])
      },
    })
  }
  if (abortPromise) promise = NativePromise.race([promise, abortPromise])
  return { synchronous: false, promise }
}

const nodeApplications = new WeakSet()

function listen(...args) {
  const server = require('node:http').createServer(this)
  if (typeof args[args.length - 1] === 'function') {
    const callback = args[args.length - 1]
    let called = false
    const done = function (...values) {
      if (called) return
      called = true
      return Reflect.apply(callback, this, values)
    }
    args[args.length - 1] = done
    server.once('error', done)
  }
  return server.listen(...args)
}

function use(...args) {
  const app = this
  let offset = 0
  let mountPath = '/'
  if (typeof args[0] !== 'function') {
    let first = args[0]
    while (Array.isArray(first) && first.length > 0) first = first[0]
    if (typeof first !== 'function') {
      offset = 1
      mountPath = args[0]
    }
  }

  const handlers = args.slice(offset).flat(Infinity)
  if (handlers.length === 0) throw new TypeError('app.use() requires a middleware function')
  const selectedRouter = app.router
  for (const handler of handlers) {
    if (!nodeApplications.has(handler)) {
      selectedRouter.use(mountPath, handler)
      continue
    }

    handler.mountpath = mountPath
    handler.parent = app
    selectedRouter.use(mountPath, function mountedApplication(request, response, next) {
      const originalRequest = Object.getPrototypeOf(request)
      const originalResponse = Object.getPrototypeOf(response)
      handler.handle(request, response, error => {
        Object.setPrototypeOf(request, originalRequest)
        Object.setPrototypeOf(response, originalResponse)
        next(error)
      })
    })
    handler.emit('mount', app)
  }
  return app
}

function addEventEmitterSurface(app) {
  const EventEmitter = require('node:events')
  for (const key of Object.getOwnPropertyNames(EventEmitter.prototype)) {
    if (key === 'constructor' || key in app) continue
    Object.defineProperty(app, key, Object.getOwnPropertyDescriptor(EventEmitter.prototype, key))
  }
  EventEmitter.call(app)
}

const http = require('node:http')

const requestTrace = require('node:diagnostics_channel').tracingChannel('express.router.request')

const { AsyncLocalStorage } = require('node:async_hooks')
const nodeFailures = new WeakMap()
const pendingRouteTraces = new WeakMap()
const activeRouteTraces = new WeakMap()

function finishRouteTrace(request, error, forward) {
  const pending = pendingRouteTraces.get(request)
  if (!pending) return forward?.()
  pendingRouteTraces.delete(request)
  const [origin, ...parents] = pending
  origin.resume(() => {
    try {
      if (error) {
        const seen = request[Symbol.for('router.tracing.publishedErrors')] ??= new Set()
        if (!seen.has(error)) {
          seen.add(error)
          origin.ctx.error = error
          requestTrace.error.publish(origin.ctx)
        }
      }
      forward?.()
    } finally {
      origin.end()
      for (const parent of parents) parent.resume(parent.end)
    }
  })
}

function beginVjHandler(endpoint, owner, req, index, alternative, status, message, original) {
  if (!requestTrace.hasSubscribers) return
  const layer = endpoint.route.stack[index]
  const route = Array.isArray(endpoint.rawPath) ? endpoint.rawPath[alternative] : endpoint.rawPath
  const ctx = { req, res: req.res, layer, handler: layer.handle, route }
  return beginTrace(owner(), ctx, status, message, original)
}

function beginTrace(owner, ctx, status, message, original) {
  const { req } = ctx
  const previous = activeRouteTraces.get(req)
  if (status !== undefined) {
    const prior = previous?.ctx.incomingError
    const incoming = original ?? (prior?.status === status && prior?.message === message
      ? prior : Object.assign(new Error(message), { status }))
    ctx.errorHandler = true
    ctx.incomingError = incoming
    const seen = req[Symbol.for('router.tracing.publishedErrors')] ??= new Set()
    if (prior !== incoming) seen.delete(prior)
    if (previous && !seen.has(incoming)) {
      seen.add(incoming)
      previous.ctx.error = incoming
      previous.thrown = original != null
      previous.resume(() => requestTrace.error.publish(previous.ctx))
    }
  }
  if (status === undefined && previous?.ctx.errorHandler) {
    req[Symbol.for('router.tracing.publishedErrors')]?.delete(previous.ctx.incomingError)
  }
  const resume = requestTrace.start.runStores(ctx, () => AsyncLocalStorage.snapshot())
  const trace = { resume, ctx, owner, parentMount: previous?.owner === owner ? previous?.parentMount : previous }
  activeRouteTraces.set(req, trace)
  let completed = false
  let suspended = false
  queueMicrotask(() => {
    if (completed) return
    suspended = true
    resume(() => requestTrace.end.publish(ctx))
  })
  function end() {
    if (!trace.thrown && (!suspended || !Object.hasOwn(ctx, 'error'))) ctx.result = undefined
    if (suspended) {
      requestTrace.asyncStart.runStores(ctx, () => requestTrace.asyncEnd.publish(ctx))
    } else {
      requestTrace.end.publish(ctx)
    }
  }
  trace.complete = endVjHandler
  return endVjHandler
  function endVjHandler(failed) {
    if (completed) return
    completed = true
    if (previous) activeRouteTraces.set(req, previous)
    else activeRouteTraces.delete(req)
    if (!failed) return resume(end)
    // The live handoff creates the Error object seen by downstream handlers.
    const pending = pendingRouteTraces.get(req) || []
    pending.push({ ctx, resume, end, trace })
    pendingRouteTraces.set(req, pending)
  }
}

function createRenderError(message, status, name) {
  if (status != null) return Object.assign(new Error(message), { status })
  const error = new TypeError(message)
  if (name !== error.name) error.name = name
  return error
}

function prepareExchange(app, req, res) {
  req.res = res
  res.req = req
  Object.setPrototypeOf(req, app.request)
  Object.setPrototypeOf(res, app.response)
  res.locals ||= Object.create(null)
}

function initializeApplication(app) {
  const methods = require('express').application
  for (const name of ['set', 'enable', 'disable', 'enabled', 'disabled', 'engine', 'render']) {
    app[name] = methods[name]
  }
  app.get = name => app.set(name)
  app.cache = Object.create(null)
  app.engines = Object.create(null)
  app.settings = Object.create(null)
  app.request = Object.assign(Object.create(createApplication.request), { app })
  app.response = Object.assign(Object.create(createApplication.response), { app })
  // Use Express's settings compilers and mount inheritance while retaining VJ dispatch.
  methods.defaultConfiguration.call(app)
}

function createApplication() {
  function app(req, res, next) {
    app.handle(req, res, next)
  }
  addEventEmitterSurface(app)
  nodeApplications.add(app)
  app.use = use
  app.listen = listen
  initializeApplication(app)
  let router
  Object.defineProperty(app, 'router', {
    configurable: true, enumerable: true,
    get() {
      return router ??= createApplication.Router({
        caseSensitive: app.enabled('case sensitive routing'),
        strict: app.enabled('strict routing'),
      })
    },
  })
  app.handle = (req, res, next) => {
    const done = next || require('finalhandler')(req, res, { env: app.get('env') })
    if (app.enabled('x-powered-by')) res.setHeader('X-Powered-By', 'Express')
    prepareExchange(app, req, res)
    app.router.handle(req, res, done)
  }
  app.route = path => app.router.route(path)
  app.param = (names, fn) => {
    for (const name of [names].flat()) app.router.param(name, fn)
    return app
  }
  for (const method of [...http.METHODS.map(name => name.toLowerCase()), 'all']) {
    app[method] = function (path, ...handlers) {
      if (method === 'get' && arguments.length === 1) return app.set(path)
      const route = app.route(path)
      if (method === 'all') {
        for (const verb of http.METHODS) route[verb.toLowerCase()](...handlers)
      } else route[method](...handlers)
      return app
    }
  }
  return app
}

let requestPrototype, responsePrototype
Object.assign(createApplication, { load, loadSource })
Object.defineProperties(createApplication, {
  request: { enumerable: true, get: () => requestPrototype ??= Object.create(require('express').request) },
  response: { enumerable: true, get: () => responsePrototype ??= Object.create(require('express').response) },
  Router: { enumerable: true, get: () => require('router') },
  Route: { enumerable: true, get: () => require('router').Route },
})
module.exports = createApplication
