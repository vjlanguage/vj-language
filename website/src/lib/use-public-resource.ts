import { useEffect, useState } from 'react'
import { useLoaderData } from 'react-router-dom'
import { readResource, type Resource } from './public-resource'

export function usePublicResource<T>(path: string, valid: (data: T) => boolean) {
  const loaded = useLoaderData() as Record<string, Resource<unknown>> | undefined
  const [retryState, setRetryState] = useState<{ path: string; loaded: typeof loaded; attempt: number }>()
  const attempt = retryState?.path === path && retryState.loaded === loaded ? retryState.attempt : 0
  const [result, setResult] = useState<{ path: string; attempt: number; resource: Resource<T> }>()
  const initial = attempt === 0 ? loaded?.[path] : undefined

  useEffect(() => {
    if (initial) return
    const controller = new AbortController()

    function publish(resource: Resource<T>) {
      if (!controller.signal.aborted) setResult({ path, attempt, resource })
    }

    void readResource(path, controller.signal, valid).then(publish)
    return () => controller.abort()
  }, [path, attempt, valid, initial])

  let resource: Resource<T> = { status: 'loading' }
  if (initial?.status === 'ready') {
    const value = initial.value as T
    resource = valid(value) ? { status: 'ready', value } : { status: 'error' }
  } else if (initial) {
    resource = initial
  } else if (result?.path === path && result.attempt === attempt) {
    resource = result.resource
  }

  return { resource, retry: () => setRetryState({ path, loaded, attempt: attempt + 1 }) }
}
