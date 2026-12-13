import { MarkdownEditor } from "./markdown-editor"
import { useBlocker } from "@tanstack/react-router"
import { useEffect, useRef, useState } from 'react'
import { zodResolver } from '@hookform/resolvers/zod'
import { useQuery, useQueryClient } from '@tanstack/react-query'
import { Link, useNavigate } from '@tanstack/react-router'
import { ArrowLeftIcon, Trash2Icon } from 'lucide-react'
import { useForm } from 'react-hook-form'
import { Failure, Loading } from '@/components/status'
import {
  AlertDialog,
  AlertDialogAction,
  AlertDialogCancel,
  AlertDialogContent,
  AlertDialogDescription,
  AlertDialogFooter,
  AlertDialogHeader,
  AlertDialogTitle,
  AlertDialogTrigger,
} from '@/components/ui/alert-dialog'
import { Button } from '@/components/ui/button'
import {
  Form,
  FormControl,
  FormDescription,
  FormField,
  FormItem,
  FormLabel,
  FormMessage,
} from '@/components/ui/form'
import { Input } from '@/components/ui/input'
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '@/components/ui/select'
import { Textarea } from '@/components/ui/textarea'
import { useAdminMutation } from '@/hooks/use-admin-mutation'
import { ApiError, deleteEntry, entryQuery, saveEntry } from '@/lib/api'
import { collections, editorSchema, emptyContent, type Collection, type ContentValues, type Entry } from '@/lib/content'

const fields = [
  { name: 'title', label: 'Title', hint: '', multiline: false },
  { name: 'slug', label: 'Slug', hint: 'Lowercase letters, numbers, and single hyphens. This forms the public URL.', multiline: false },
  { name: 'summary', label: 'Summary (optional)', hint: 'Shown in the public listing.', multiline: true },
  { name: 'body', label: 'Body', hint: 'Use Markdown to format headings, links, and code blocks.', multiline: true },
] as const

function entryFields(entry: Entry): ContentValues {
  return {
    title: entry.title,
    slug: entry.slug,
    summary: entry.summary,
    body: entry.body,
    status: entry.status,
  }
}

export function ExistingEditor({ collection, id }: { collection: Collection; id: string }) {
  const query = useQuery(entryQuery(collection, id))
  if (query.data) {
    return (
      <>
        {query.isError && (
          <div className='mx-auto mb-5 max-w-4xl'>
            <Failure error={query.error} retry={() => void query.refetch()} />
          </div>
        )}
        <ContentEditor key={query.data.id} collection={collection} entry={query.data} />
      </>
    )
  }

  if (query.isPending) return <Loading>Loading editor…</Loading>

  const missing = query.error instanceof ApiError && query.error.status === 404
  return (
    <section className='grid gap-4'>
      <BackLink collection={collection} />
      <Failure error={query.error} retry={missing ? undefined : () => void query.refetch()} />
    </section>
  )
}

export function ContentEditor({ collection, entry }: { collection: Collection; entry?: Entry }) {
  const group = collections[collection]
  const navigate = useNavigate()
  const client = useQueryClient()
  const form = useForm<ContentValues>({
    defaultValues: entry ? entryFields(entry) : emptyContent,
    resolver: zodResolver(editorSchema()),
  })
  const [uploading, setUploading] = useState(false)
  const leaving = useRef(false)
  const { reset } = form
  const { isDirty } = form.formState
  useBlocker({
    disabled: !isDirty && !uploading,
    shouldBlockFn: () => !leaving.current && !window.confirm('Leave this post and discard unsaved changes?'),
  })
  useEffect(() => {
    if (entry && !isDirty) reset(entryFields(entry))
  }, [entry, isDirty, reset])
  const save = useAdminMutation({
    mutationFn: (values: ContentValues) => saveEntry(collection, values, entry?.id),
    onSuccess: async (saved) => {
      void client.cancelQueries({ queryKey: ['admin', collection, saved.id], exact: true })
      client.setQueryData(['admin', collection, saved.id], saved)
      await client.invalidateQueries({ queryKey: ['admin', collection], exact: true })
    },
    successMessage: (saved) => saved.status === 'published' ? 'Published on the website.' : 'Draft saved.',
    onError: (error) => {
      if (error instanceof ApiError && error.status === 409) {
        form.setError('slug', { message: error.message })
      }
    },
  })

  function submit(values: ContentValues) {
    if (uploading || save.isPending) return
    save.mutate(values, () => {
      leaving.current = true
      void navigate({ to: '/$collection', params: { collection } })
    })
  }

  return (
    <section className='mx-auto grid max-w-4xl gap-5'>
      <BackLink collection={collection} />
      <div>
        <h1 className='page-title'>{entry ? 'Edit' : 'New'} {group.singular}</h1>
        {entry && <p className='page-description wrap-anywhere'>{entry.title}</p>}
      </div>
      <Form {...form}>
        <form
          noValidate
          className='grid gap-6 rounded-xl border bg-card p-4 shadow-xs sm:p-6'
          onSubmit={event => void form.handleSubmit(submit)(event)}
        >
          <fieldset disabled={save.isPending} className='grid min-w-0 gap-5'>
            {fields.map(({ name, label, hint, multiline }) => (
              <FormField
                key={name}
                name={name}
                control={form.control}
                render={({ field }) => (
                  <FormItem>
                    <FormLabel>{label}</FormLabel>
                    <FormControl>
                      {name === 'body' ? (
                        <MarkdownEditor name={field.name} value={field.value} onBlur={field.onBlur}
                          onChange={field.onChange} onBusy={setUploading} />
                      ) : multiline ? (
                        <Textarea {...field} className='resize-y' />
                      ) : (
                        <Input
                          {...field}
                          aria-required='true'
                          spellCheck={name === 'title'}
                          className={name === 'slug' ? 'font-mono' : undefined}
                        />
                      )}
                    </FormControl>
                    {hint && <FormDescription>{hint}</FormDescription>}
                    <FormMessage />
                  </FormItem>
                )}
              />
            ))}
            <FormField
              name='status'
              control={form.control}
              render={({ field }) => (
                <FormItem>
                  <FormLabel>Status</FormLabel>
                  <Select value={field.value} onValueChange={field.onChange} disabled={field.disabled || save.isPending}>
                    <FormControl>
                      <SelectTrigger ref={field.ref} onBlur={field.onBlur} className='w-44'>
                        <SelectValue />
                      </SelectTrigger>
                    </FormControl>
                    <SelectContent>
                      <SelectItem value='draft'>Draft</SelectItem>
                      <SelectItem value='published'>Published</SelectItem>
                    </SelectContent>
                  </Select>
                  <FormDescription>Published entries appear on the public website.</FormDescription>
                  <FormMessage />
                </FormItem>
              )}
            />
          </fieldset>
          {save.error && <Failure error={save.error} />}
          <div className='flex flex-wrap items-center justify-between gap-3 border-t pt-4'>
            <div>
              {entry && <DeleteEntry collection={collection} entry={entry} disabled={save.isPending || uploading || isDirty} />}
            </div>
            <div className='ml-auto flex gap-2'>
              <Button asChild variant='outline'>
                <Link to='/$collection' params={{ collection }}>Cancel</Link>
              </Button>
              <Button type='submit' disabled={save.isPending || uploading}>{save.isPending ? 'Saving…' : 'Save'}</Button>
            </div>
          </div>
        </form>
      </Form>
    </section>
  )
}

function BackLink({ collection }: { collection: Collection }) {
  return (
    <Button asChild variant='ghost' className='-ml-2 w-fit px-2 text-muted-foreground'>
      <Link to='/$collection' params={{ collection }}>
        <ArrowLeftIcon aria-hidden='true' /> {collections[collection].label}
      </Link>
    </Button>
  )
}

function DeleteEntry({ collection, entry, disabled }: { collection: Collection; entry: Entry; disabled: boolean }) {
  const navigate = useNavigate()
  const client = useQueryClient()
  const [open, setOpen] = useState(false)
  const deletion = useAdminMutation({
    mutationFn: () => deleteEntry(collection, entry.id),
    onSuccess: async () => {
      client.removeQueries({ queryKey: ['admin', collection, entry.id], exact: true })
      await client.invalidateQueries({ queryKey: ['admin', collection], exact: true })
    },
    successMessage: () => 'Entry deleted.',
  })

  return (
    <AlertDialog
      open={open}
      onOpenChange={(next) => {
        if (deletion.isPending) return
        if (next) deletion.reset()
        setOpen(next)
      }}
    >
      <AlertDialogTrigger asChild>
        <Button type='button' variant='ghost' disabled={disabled} className='-ml-2 text-destructive hover:text-destructive'>
          <Trash2Icon aria-hidden='true' /> Delete
        </Button>
      </AlertDialogTrigger>
      <AlertDialogContent>
        <AlertDialogHeader>
          <AlertDialogTitle>Delete this {collections[collection].singular}?</AlertDialogTitle>
          <AlertDialogDescription className='wrap-anywhere'>
            “{entry.title}” will be permanently deleted.
          </AlertDialogDescription>
        </AlertDialogHeader>
        {deletion.error && <Failure error={deletion.error} />}
        <AlertDialogFooter>
          <AlertDialogCancel disabled={deletion.isPending}>Cancel</AlertDialogCancel>
          <AlertDialogAction
            disabled={deletion.isPending}
            className='bg-destructive text-white hover:bg-destructive/90'
            onClick={(event) => {
              event.preventDefault()
              deletion.mutate(undefined, () => {
                setOpen(false)
                void navigate({ to: '/$collection', params: { collection } })
              })
            }}
          >
            {deletion.isPending ? 'Deleting…' : 'Delete'}
          </AlertDialogAction>
        </AlertDialogFooter>
      </AlertDialogContent>
    </AlertDialog>
  )
}
