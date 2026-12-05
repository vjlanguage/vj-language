import { useEffect, useState } from 'react'
import type { PublicAsset } from '../../content/contracts'
import { SITE_PATHS } from './site-map'

export const editorialCollections = {
  posts: { apiPath: '/api/public/posts', pagePath: SITE_PATHS.blog },
  releases: { apiPath: '/api/public/releases', pagePath: SITE_PATHS.releases },
}

export type EditorialCollection = keyof typeof editorialCollections

export interface EditorialSummary {
  slug: string
  title: string
  summary: string
  publishedAt: string
  version?: string
}

export interface EditorialEntry extends EditorialSummary {
  bodyHtml: string
  assets?: PublicAsset[]
}

type Resource<T> =
  | { status: 'loading' | 'missing' | 'error' }
  | { status: 'ready'; value: T }

export function usePublicResource<T>(path: string) {
  const [attempt, setAttempt] = useState(0)
  const [result, setResult] = useState<{ path: string; attempt: number; resource: Resource<T> }>()

  useEffect(() => {
    const controller = new AbortController()

    async function request(): Promise<Resource<T>> {
      const response = await fetch(path, {
        headers: { Accept: 'application/json' },
        signal: controller.signal,
      })
      if (response.status === 404) return { status: 'missing' }
      if (!response.ok) return { status: 'error' }
      return { status: 'ready', value: await response.json() as T }
    }

    function publish(resource: Resource<T>) {
      if (!controller.signal.aborted) setResult({ path, attempt, resource })
    }

    void request().then(publish, () => publish({ status: 'error' }))
    return () => controller.abort()
  }, [path, attempt])

  const resource: Resource<T> = result?.path === path && result.attempt === attempt
    ? result.resource
    : { status: 'loading' }

  return { resource, retry: () => setAttempt((previous) => previous + 1) }
}
