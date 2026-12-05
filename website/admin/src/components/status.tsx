import { CircleAlertIcon, LoaderCircleIcon } from 'lucide-react'
import { Alert, AlertDescription } from '@/components/ui/alert'
import { Button } from '@/components/ui/button'

export function Loading({ children }: { children: string }) {
  return (
    <div className='flex items-center gap-2 py-6 text-sm text-muted-foreground' role='status'>
      <LoaderCircleIcon className='size-4 motion-safe:animate-spin' aria-hidden='true' />
      {children}
    </div>
  )
}

export function Failure({ error, retry }: { error: Error; retry?: () => void }) {
  return (
    <Alert variant='destructive'>
      <CircleAlertIcon aria-hidden='true' />
      <AlertDescription>
        {error.message}
        {retry && <Button type='button' size='sm' variant='outline' className='mt-2 w-fit' onClick={retry}>Try again</Button>}
      </AlertDescription>
    </Alert>
  )
}
