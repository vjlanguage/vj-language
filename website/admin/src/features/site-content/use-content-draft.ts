import { useState } from 'react'
import { useBlocker } from '@tanstack/react-router'
import { useQueryClient, type QueryKey } from '@tanstack/react-query'
import { useAdminMutation } from '@/hooks/use-admin-mutation'
import { isCurrentSession } from '@/lib/query'

export function useContentDraft<T>({
  value, queryKey, persist, message, afterSave,
}: {
  value: T
  queryKey: QueryKey
  persist: (value: T) => Promise<T>
  message: string
  afterSave?: () => Promise<void>
}) {
  const client = useQueryClient()
  const [draft, setDraft] = useState<T | null>(null)
  useBlocker({
    disabled: draft === null,
    shouldBlockFn: () => !window.confirm('Discard your unpublished changes?'),
  })
  const mutation = useAdminMutation({
    mutationFn: persist,
    onSuccess: async (saved) => {
      await client.cancelQueries({ queryKey, exact: true })
      if (!isCurrentSession(client)) return
      client.setQueryData(queryKey, saved)
      await afterSave?.()
    },
    successMessage: () => message,
  })

  return {
    value: draft ?? value,
    dirty: draft !== null,
    set: setDraft,
    discard: () => { setDraft(null); mutation.reset() },
    save: () => {
      if (draft !== null && !mutation.isPending) mutation.mutate(draft, () => setDraft(null))
    },
    isPending: mutation.isPending,
    error: mutation.error,
  }
}
