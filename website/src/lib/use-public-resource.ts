import { useEffect, useState } from 'react'
import { readResource, type Resource } from './public-resource'

export function usePublicResource<T>(path: string, valid: (data: T) => boolean) {
  const [attempt, setAttempt] = useState(0)
  const [result, setResult] = useState<{ path: string; attempt: number; resource: Resource<T> }>()

  useEffect(() => {
    const controller = new AbortController()

    function publish(resource: Resource<T>) {
      if (!controller.signal.aborted) setResult({ path, attempt, resource })
    }

    void readResource(path, controller.signal, valid).then(publish)
    return () => controller.abort()
  }, [path, attempt, valid])

  const resource: Resource<T> = result?.path === path && result.attempt === attempt
    ? result.resource
    : { status: 'loading' }

  return { resource, retry: () => setAttempt((previous) => previous + 1) }
}
