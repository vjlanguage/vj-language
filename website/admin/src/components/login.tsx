import { useMutation } from '@tanstack/react-query'
import { ArrowRightIcon, ExternalLinkIcon } from 'lucide-react'
import { useForm } from 'react-hook-form'
import { Brand } from '@/components/brand'
import { Failure } from '@/components/status'
import { Button } from '@/components/ui/button'
import { Input } from '@/components/ui/input'
import { Label } from '@/components/ui/label'
import { login } from '@/lib/api'
import { authMutationOptions, startSession, useAuthPending } from '@/lib/query'

export function Login() {
  const form = useForm({ defaultValues: { username: '', password: '' } })
  const authPending = useAuthPending()
  const mutation = useMutation({
    ...authMutationOptions,
    mutationFn: login,
    onSuccess: startSession,
  })

  return (
    <main className='grid min-h-svh lg:grid-cols-[minmax(21rem,1fr)_minmax(34rem,1.2fr)]'>
      <section className='relative flex min-h-[11rem] flex-col justify-between gap-6 bg-ink p-7 text-paper lg:m-3 lg:min-h-[calc(100svh-1.5rem)] lg:rounded-xl lg:p-10'>
        <div className='relative z-10 [&_.text-muted-foreground]:text-paper/70'><Brand /></div>
        <div className='login-art pointer-events-none absolute inset-0' aria-hidden='true'>
          <span>VJ</span>
        </div>
        <a className='relative z-10 flex w-fit items-center gap-2 rounded text-sm text-paper/80 underline-offset-4 hover:underline focus-visible:outline-2' href='/'>
          Visit VJ Language <ExternalLinkIcon className='size-3.5' aria-hidden='true' />
        </a>
      </section>
      <section className='flex items-center justify-center px-6 py-14 sm:px-10'>
        <div className='w-full max-w-sm'>
          <h1 className='text-3xl font-semibold tracking-tight'>Sign in</h1>
          <p className='mt-2 mb-8 text-sm text-muted-foreground'>Use your administrator account to manage the VJ website.</p>
          <form className='grid gap-5' onSubmit={form.handleSubmit((values) => mutation.mutate(values))}>
            <fieldset className='grid gap-5' disabled={authPending}>
              <div className='grid gap-2'>
                <Label htmlFor='username'>Username</Label>
                <Input id='username' autoComplete='username' autoCapitalize='none' required {...form.register('username')} />
              </div>
              <div className='grid gap-2'>
                <Label htmlFor='password'>Password</Label>
                <Input id='password' type='password' autoComplete='current-password' required {...form.register('password')} />
              </div>
              {mutation.error && <Failure error={mutation.error} />}
              <Button type='submit' className='w-full justify-between'>
                {mutation.isPending ? 'Signing in…' : authPending ? 'Signing out…' : 'Sign in'} <ArrowRightIcon aria-hidden='true' />
              </Button>
            </fieldset>
          </form>
        </div>
      </section>
    </main>
  )
}
