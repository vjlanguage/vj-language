import { MutationCache, QueryCache, QueryClient, queryOptions, useIsMutating } from '@tanstack/react-query'
import { ApiError, readSession, type AdminIdentity } from '@/lib/api'

type AdminSession = { generation: number; user: AdminIdentity; client: QueryClient; lifetime: AbortController }

const sessionKey = ['session'] as const
const defaultOptions = { queries: { retry: false as const } }
let generation = 0

export const authMutationOptions = {
  mutationKey: ['auth'],
  scope: { id: 'auth' },
}

export function useAuthPending() {
  return useIsMutating({ mutationKey: authMutationOptions.mutationKey }, authQueryClient) > 0
}

function currentSession() {
  return authQueryClient.getQueryData<AdminSession | null>(sessionKey)
}

export function isCurrentSession(client: QueryClient) {
  return currentSession()?.client === client
}

export function sessionSignal(client: QueryClient) {
  const session = currentSession()
  return session?.client === client ? session.lifetime.signal : undefined
}

export function clearSession(client: QueryClient) {
  if (isCurrentSession(client)) replaceSession(null)
}

function createSession(user: AdminIdentity): AdminSession {
  const client = new QueryClient({
    defaultOptions,
    queryCache: new QueryCache({ onError: expire }),
    mutationCache: new MutationCache({ onError: expire }),
  })

  function expire(error: Error) {
    if (isUnauthorized(error)) clearSession(client)
  }

  return { generation: ++generation, user, client, lifetime: new AbortController() }
}

function isUnauthorized(error: Error) {
  return error instanceof ApiError && error.status === 401
}

function replaceSession(session: AdminSession | null) {
  const previous = currentSession()
  void authQueryClient.cancelQueries({ queryKey: sessionKey })
  authQueryClient.setQueryData(sessionKey, session)
  retireSession(previous)
}

function retireSession(session: AdminSession | null | undefined) {
  session?.lifetime.abort()
  session?.client.clear()
}

export function startSession(user: AdminIdentity) {
  replaceSession(createSession(user))
}

export const sessionQuery = queryOptions({
  queryKey: sessionKey,
  queryFn: async ({ signal }): Promise<AdminSession | null> => {
    const user = await readSession(signal)
    const session = currentSession()
    if (session?.user.id === user.id && session.user.username === user.username) return session
    signal.throwIfAborted()
    retireSession(session)
    return createSession(user)
  },
})

export const authQueryClient = new QueryClient({
  defaultOptions,
  queryCache: new QueryCache({ onError: (error) => {
    if (isUnauthorized(error)) replaceSession(null)
  } }),
})
