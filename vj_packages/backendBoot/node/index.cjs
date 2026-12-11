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
    try {
      while (!closed) {
        const outcome = pumpLiveRequests()
        let synchronousEffect = false
        for (const effect of outcome.effects) {
          if (dispatchLiveEffect(effect)) synchronousEffect = true
        }
        if (closed) return
        if (synchronousEffect || outcome.turn === 1) continue
        if (outcome.turn === 2 && pendingNodeEffects.size === 0) {
          throw new Error('VJ scheduler is waiting without a pending Node host effect')
        }
        return
      }
    } catch (error) {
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
    const dispatched = dispatchEffect(liveEffectInvocation, event, error => {
      settleNodeEffect(event.ticket, false)
      failLiveRequests(error)
    }, () => closed, abort.promise)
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
              next(...args)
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

        id = nativeHost.admitLiveRequest(request, response, selectedHandler, forwardingNext, onInputDemand)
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
      app.listen = (...args) => {
        const server = require('node:http').createServer(app)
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
    return host.liveApp(handler, routerHandler)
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
      return host.liveApp(handler, routerHandler)
    })
  }

  nativeHost.setLivePumpNotifier(scheduleLivePump)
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
    if (event.operation === 'fromJson' && event.arguments.length === 1) {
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

module.exports = { load, loadSource }
