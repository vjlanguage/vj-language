'use strict'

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
  return {
    close() {
      nativeHost.close()
    },

    invoke(functionName, ...values) {
      const invocation = nativeHost.invoke(functionName, ...values)
      return drive(invocation)
    },

    invokeResult(functionName) {
      return nativeHost.invokeResult(functionName)
    },

    invokeWithResult(functionName, result, ...values) {
      const invocation = nativeHost.invokeWithResult(functionName, result, ...values)
      return drive(invocation)
    },

    prepareLiveHandler(handler) {
      return nativeHost.prepareLiveHandler(handler)
    },

    middleware(functionName, ...boundValues) {
      if (typeof functionName !== 'string' || functionName.length === 0) {
        throw new TypeError('VJ middleware requires a non-empty exported function name')
      }

      return function vjMiddleware(request, response, next) {
        const invocation = nativeHost.invoke(functionName, request, response, next, ...boundValues)
        if (invocation.synchronous) {
          const event = invocation.step()
          if (event.kind === 'thrown') throw event.value
          return drive(invocation, event)
        }
        return drive(invocation)
      }
    },
  }
}

function drive(invocation, initialEvent = null) {
  return new Promise((resolve, reject) => {
    const step = nextEvent => {
      let event
      try {
        event = nextEvent || invocation.step()
      } catch (error) {
        reject(error)
        return
      }

      if (event.kind === 'effect') {
        setImmediate(() => {
          dispatchEffect(invocation, event, reject)
            .then(() => queueMicrotask(step), reject)
        })
        return
      }

      if (event.kind === 'pending') {
        setImmediate(step)
        return
      }

      if (event.kind === 'fulfilled') {
        resolve(event.value)
        return
      }

      if (event.kind === 'rejected') {
        reject(event.value)
        return
      }

      if (event.kind === 'thrown') {
        reject(event.value)
        return
      }

      reject(new Error(`Unknown VJ invocation state ${event.kind}`))
    }

    step(initialEvent)
  })
}

async function dispatchEffect(invocation, event, reject) {
  try {
    let value
    if (event.operation === 'toString' && event.arguments.length === 1) {
      invocation.resumeString(event.ticket, String(event.arguments[0]))
      return
    }
    if (event.operation === 'getProperty' && event.arguments.length === 2) {
      value = Reflect.get(event.arguments[0], event.arguments[1])
    } else if (event.operation === 'callMethod' && event.arguments.length === 3) {
      const [receiver, key, args] = event.arguments
      value = await Reflect.apply(Reflect.get(receiver, key), receiver, args)
    } else if (event.operation === 'callFunction' && event.arguments.length === 2) {
      const [callback, args] = event.arguments
      value = await Reflect.apply(callback, undefined, args)
    } else {
      throw new Error(`Unsupported VJ Node host operation ${event.module}:${event.ordinal}`)
    }
    invocation.resume(event.ticket, value)
  } catch (error) {
    try {
      invocation.reject(event.ticket, error)
    } catch (completionError) {
      reject(completionError)
    }
  }
}

module.exports = { load, loadSource }
