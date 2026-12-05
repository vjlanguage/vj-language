import { CancelledError, useMutation, useQueryClient } from '@tanstack/react-query'
import { useEffect, useRef } from 'react'
import { toast } from 'sonner'
import { isCurrentSession } from '@/lib/query'

type AdminMutationOptions<TData, TVariables> = {
  mutationFn: (variables: TVariables) => Promise<TData>
  onSuccess?: (data: TData) => void | Promise<void>
  onError?: (error: Error) => void
  successMessage?: (data: TData) => string
}

export function useAdminMutation<TData, TVariables = void>({
  mutationFn,
  onSuccess,
  onError,
  successMessage,
}: AdminMutationOptions<TData, TVariables>) {
  const client = useQueryClient()
  const mounted = useRef(false)
  useEffect(() => {
    mounted.current = true
    return () => { mounted.current = false }
  }, [])

  const { isPending, error, reset, mutate } = useMutation({
    mutationFn: (variables: TVariables) => {
      if (!isCurrentSession(client)) throw new CancelledError()
      return mutationFn(variables)
    },
    onSuccess: async (data) => {
      if (!isCurrentSession(client)) return
      await onSuccess?.(data)
      if (successMessage && isCurrentSession(client)) toast.success(successMessage(data))
    },
    onError: (failure) => {
      if (!isCurrentSession(client)) return
      if (mounted.current) onError?.(failure)
      else toast.error(failure.message)
    },
  })

  return {
    isPending,
    error,
    reset,
    mutate: (variables: TVariables, onMountedSuccess?: (data: TData) => void) => mutate(variables, {
      onSuccess: (data) => {
        if (isCurrentSession(client)) onMountedSuccess?.(data)
      },
    }),
  }
}
