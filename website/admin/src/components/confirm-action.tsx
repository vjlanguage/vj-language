import { useState, type ReactNode } from 'react'
import { Failure } from '@/components/status'
import {
  AlertDialog, AlertDialogAction, AlertDialogCancel, AlertDialogContent, AlertDialogDescription,
  AlertDialogFooter, AlertDialogHeader, AlertDialogTitle, AlertDialogTrigger,
} from '@/components/ui/alert-dialog'
import { useAdminMutation } from '@/hooks/use-admin-mutation'

export function ConfirmAction({
  trigger, title, description, label, mutationFn, onSuccess, onMountedSuccess, successMessage,
}: {
  trigger: ReactNode
  title: string
  description: string
  label: string
  mutationFn: () => Promise<unknown>
  onSuccess?: () => void | Promise<void>
  onMountedSuccess?: () => void
  successMessage: string
}) {
  const [open, setOpen] = useState(false)
  const action = useAdminMutation({ mutationFn, onSuccess, successMessage: () => successMessage })

  return (
    <AlertDialog open={open} onOpenChange={(next) => {
      if (action.isPending) return
      if (next) action.reset()
      setOpen(next)
    }}>
      <AlertDialogTrigger asChild>{trigger}</AlertDialogTrigger>
      <AlertDialogContent>
        <AlertDialogHeader>
          <AlertDialogTitle>{title}</AlertDialogTitle>
          <AlertDialogDescription className='wrap-anywhere'>{description}</AlertDialogDescription>
        </AlertDialogHeader>
        {action.error && <Failure error={action.error} />}
        <AlertDialogFooter>
          <AlertDialogCancel disabled={action.isPending}>Cancel</AlertDialogCancel>
          <AlertDialogAction
            disabled={action.isPending} className='bg-destructive text-white hover:bg-destructive/90'
            onClick={(event) => {
              event.preventDefault()
              action.mutate(undefined, () => {
                setOpen(false)
                onMountedSuccess?.()
              })
            }}
          >
            {action.isPending ? 'Working…' : label}
          </AlertDialogAction>
        </AlertDialogFooter>
      </AlertDialogContent>
    </AlertDialog>
  )
}
