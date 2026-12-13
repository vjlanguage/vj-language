import { useState } from 'react'
import { useQuery, useQueryClient } from '@tanstack/react-query'
import { PlusIcon, Trash2Icon } from 'lucide-react'
import type { Destination } from '../../../../content/contracts'
import { ConfirmAction } from '@/components/confirm-action'
import { Accordion, AccordionContent, AccordionItem, AccordionTrigger } from '@/components/ui/accordion'
import { Failure, Loading } from '@/components/status'
import { Badge } from '@/components/ui/badge'
import { Button } from '@/components/ui/button'
import { Input } from '@/components/ui/input'
import { useAdminMutation } from '@/hooks/use-admin-mutation'
import { deleteDestination, destinationsQuery, saveDestination } from '@/lib/cms-api'
import { isCurrentSession } from '@/lib/query'
import { CheckField, TextField } from './editor-fields'
import { contentPanel } from './field-labels'

const newDestination: Destination = { id: '', url: '', enabled: true, newTab: true }

export function Destinations() {
  const query = useQuery(destinationsQuery)
  const [adding, setAdding] = useState(false)
  const [search, setSearch] = useState('')
  const keyword = search.trim().toLowerCase()
  const matches = ({ id, url }: Destination) => (id + ' ' + url).toLowerCase().includes(keyword)

  return (
    <section className='grid gap-5'>
      <div className='flex flex-wrap items-end justify-between gap-3'>
        <div>
          <h1 className='page-title'>Destinations</h1>
          <p className='page-description'>Update shared URLs and control their visibility across the website.</p>
        </div>
        <Button type='button' disabled={adding} onClick={() => setAdding(true)}>
          <PlusIcon aria-hidden='true' /> New destination
        </Button>
      </div>
      {adding && (
        <section className={contentPanel}>
          <h2 className='font-semibold'>New destination</h2>
          <DestinationForm value={newDestination} onCancel={() => setAdding(false)} />
        </section>
      )}
      <Input type='search' value={search} onChange={(event) => setSearch(event.target.value)}
        aria-label='Search destinations' placeholder='Search by identifier or URL' className='max-w-md' />
      {query.isPending && <Loading>Loading destinations…</Loading>}
      {query.isError && <Failure error={query.error} retry={() => void query.refetch()} />}
      {query.data && !query.data.items.some(matches) && <p className='text-sm text-muted-foreground'>{keyword ? 'No matching destinations.' : 'No destinations yet.'}</p>}
      <Accordion type='multiple' className='grid gap-2'>
      {query.data?.items.map((destination) => (
        <AccordionItem hidden={!matches(destination)} value={destination.id} key={destination.id} className='rounded-xl border bg-card px-4 shadow-xs'>
          <AccordionTrigger className='py-3'>
            <span className='ml-2 inline-flex max-w-[90%] flex-wrap items-center gap-x-3 gap-y-1 align-middle'>
              <span className='font-medium wrap-anywhere'>{destination.id}</span>
              <Badge variant={destination.enabled ? 'outline' : 'secondary'}>{destination.enabled ? 'Visible' : 'Hidden'}</Badge>
              <span className='text-xs wrap-anywhere text-muted-foreground'>{destination.url}</span>
            </span>
          </AccordionTrigger>
          <AccordionContent className='border-t pt-4'><DestinationForm value={destination} existing /></AccordionContent>
        </AccordionItem>
      ))}
      </Accordion>
    </section>
  )
}

function DestinationForm({ value, existing = false, onCancel }: { value: Destination; existing?: boolean; onCancel?: () => void }) {
  const client = useQueryClient()
  const [edit, setEdit] = useState<Destination | null>(null)
  const destination = edit ?? value
  const save = useAdminMutation({
    mutationFn: (pending: Destination) => saveDestination(pending, existing),
    onSuccess: async (saved) => {
      await client.cancelQueries({ queryKey: destinationsQuery.queryKey, exact: true })
      if (!isCurrentSession(client)) return
      client.setQueryData(destinationsQuery.queryKey, (data) => {
        if (!data) return data
        return { items: existing ? data.items.map((item) => item.id === saved.id ? saved : item) : [...data.items, saved] }
      })
      if (!client.getQueryData(destinationsQuery.queryKey)) await client.invalidateQueries({ queryKey: destinationsQuery.queryKey })
    },
    successMessage: () => 'Destination saved.',
  })

  return (
    <form className='grid gap-4' onSubmit={(event) => {
      event.preventDefault()
      if (!edit) return
      save.mutate({ ...edit, id: edit.id.trim(), url: edit.url.trim() }, () => { setEdit(null); onCancel?.() })
    }}>
      <fieldset className='grid min-w-0 gap-4' disabled={save.isPending}>
        {!existing && <TextField label='Destination identifier' value={destination.id}
          placeholder='projectDocumentation' code onChange={(id) => setEdit({ ...destination, id })} />}
        <TextField label='Destination URL' value={destination.url} code type='url' onChange={(url) => setEdit({ ...destination, url })} />
        <div className='flex flex-wrap gap-4'>
          <CheckField label='Visible on the website' checked={destination.enabled} onChange={(enabled) => setEdit({ ...destination, enabled })} />
          <CheckField label='Open in a new tab' checked={destination.newTab} onChange={(newTab) => setEdit({ ...destination, newTab })} />
        </div>
      </fieldset>
      {save.error && <Failure error={save.error} />}
      <div className='flex flex-wrap items-center justify-end gap-2'>
        {existing && <ConfirmAction
          trigger={<Button type='button' variant='ghost' disabled={save.isPending} className='mr-auto text-destructive'><Trash2Icon aria-hidden='true' /> Delete</Button>}
          title='Delete this destination?' description={`Links using “${destination.id}” will be hidden on the public website.`}
          label='Delete destination' mutationFn={() => deleteDestination(value.id)}
          onSuccess={() => client.invalidateQueries({ queryKey: destinationsQuery.queryKey, exact: true })}
          successMessage='Destination deleted.' />}
        {existing && edit && <Button type='button' variant='ghost' disabled={save.isPending}
          onClick={() => { setEdit(null); save.reset() }}>Discard changes</Button>}
        {onCancel && <Button type='button' variant='outline' disabled={save.isPending} onClick={onCancel}>Cancel</Button>}
        <Button type='submit' disabled={save.isPending || !edit || !destination.id.trim() || !destination.url.trim()}>
          {save.isPending ? 'Saving…' : 'Save destination'}
        </Button>
      </div>
    </form>
  )
}
