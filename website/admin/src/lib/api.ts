import { queryOptions } from '@tanstack/react-query'
import { z } from 'zod'
import {
  type Collection,
  type ContentValues,
  postSchema,
  postSummarySchema,
} from '@/lib/content'

const sessionSchema = z.object({ id: z.string(), username: z.string() })
export type AdminIdentity = z.output<typeof sessionSchema>
type Credentials = { username: string; password: string }

export class ApiError extends Error {
  constructor(readonly status: number, message: string) {
    super(message)
  }
}

export async function adminRequest<S extends z.ZodType>(
  path: string,
  schema: S,
  { method, body, signal }: { method?: string; body?: unknown; signal?: AbortSignal } = {},
): Promise<z.output<S>> {
  const deadline = AbortSignal.timeout(60000)
  const requestSignal = signal ? AbortSignal.any([signal, deadline]) : deadline
  let data: unknown
  let response: Response
  try {
    response = await fetch(`/api/admin${path}`, {
      method,
      signal: requestSignal,
      credentials: 'same-origin',
      headers: body === undefined ? undefined : { 'Content-Type': 'application/json' },
      body: body === undefined ? undefined : JSON.stringify(body),
    })
    data = response.status === 204 ? undefined : await response.json().catch(() => undefined)
    requestSignal.throwIfAborted()
  } catch (error) {
    if (signal?.aborted) throw error
    if (deadline.aborted) throw new Error('The request timed out. Check the current state before retrying.', { cause: error })
    throw new Error('Could not reach the website API.', { cause: error })
  }

  if (!response.ok) {
    const error = z.object({ message: z.string() }).safeParse(data)
    throw new ApiError(response.status, error.success ? error.data.message : `Request failed (${response.status}).`)
  }

  const parsed = schema.safeParse(data)
  if (!parsed.success) throw new Error('The website API returned an unexpected response.')
  return parsed.data
}

function entryPath(collection: Collection, id: string) {
  return `/${collection}/${encodeURIComponent(id)}`
}

export function readSession(signal: AbortSignal) {
  return adminRequest('/session', sessionSchema, { signal })
}

export function login(credentials: Credentials) {
  return adminRequest('/login', sessionSchema, { method: 'POST', body: credentials })
}

export function logout() {
  return adminRequest('/logout', z.undefined(), { method: 'POST' })
}

export function entriesQuery(collection: Collection) {
  return queryOptions({
    queryKey: ['admin', collection],
    queryFn: ({ signal }) =>
      adminRequest(`/${collection}`, z.object({ items: z.array(postSummarySchema) }), { signal }),
  })
}

export function entryQuery(collection: Collection, id: string) {
  return queryOptions({
    queryKey: ['admin', collection, id],
    queryFn: ({ signal }) => adminRequest(entryPath(collection, id), postSchema, { signal }),
  })
}

export function saveEntry(collection: Collection, values: ContentValues, id?: string) {
  return adminRequest(id ? entryPath(collection, id) : `/${collection}`, postSchema, {
    method: id ? 'PUT' : 'POST',
    body: values,
  })
}

export function deleteEntry(collection: Collection, id: string) {
  return adminRequest(entryPath(collection, id), z.undefined(), { method: 'DELETE' })
}
