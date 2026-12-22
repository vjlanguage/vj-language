import type { Locale, RouteId } from '../../content/contracts'

export const publicSitePath = (locale: Locale) => `/api/public/site/${locale}`
export const publicPagePath = (id: RouteId, locale: Locale) => `/api/public/pages/${id}/${locale}`

export type Resource<T> =
  | { status: 'loading' | 'missing' | 'error' }
  | { status: 'ready'; value: T }

export async function readResource<T>(
  path: string,
  signal: AbortSignal,
  valid: (data: T) => boolean,
): Promise<Resource<T>> {
  try {
    const response = await fetch(path, {
      headers: { Accept: 'application/json' },
      signal: AbortSignal.any([signal, AbortSignal.timeout(15000)]),
    })
    if (response.status === 404) return { status: 'missing' }
    if (!response.ok) return { status: 'error' }
    const data = await response.json() as T
    if (!data || !valid(data)) return { status: 'error' }
    return { status: 'ready', value: data }
  } catch {
    return { status: 'error' }
  }
}
