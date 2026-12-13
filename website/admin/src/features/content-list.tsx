import { useState } from 'react'
import { useQuery } from '@tanstack/react-query'
import { Link } from '@tanstack/react-router'
import { ArrowUpRightIcon, FileTextIcon, PlusIcon, SearchIcon } from 'lucide-react'
import { Failure, Loading } from '@/components/status'
import { Badge } from '@/components/ui/badge'
import { Button } from '@/components/ui/button'
import { Input } from '@/components/ui/input'
import { Table, TableBody, TableCell, TableHead, TableHeader, TableRow } from '@/components/ui/table'
import { entriesQuery } from '@/lib/api'
import { collections, type Collection, type Status } from '@/lib/content'

const dateFormat = new Intl.DateTimeFormat('en', { dateStyle: 'medium', timeZone: 'UTC' })
const filters = [
  { value: 'all', label: 'All' },
  { value: 'draft', label: 'Drafts' },
  { value: 'published', label: 'Published' },
] as const

export function ContentList({ collection }: { collection: Collection }) {
  const group = collections[collection]
  const entries = useQuery(entriesQuery(collection))
  const [search, setSearch] = useState('')
  const [status, setStatus] = useState<Status | 'all'>('all')
  const items = entries.data?.items ?? []
  const drafts = items.filter((entry) => entry.status === 'draft').length
  const counts = { all: items.length, draft: drafts, published: items.length - drafts }
  const keyword = search.trim().toLowerCase()
  const visible = items.filter((entry) =>
    (status === 'all' || entry.status === status) &&
    (entry.title.toLowerCase().includes(keyword) ||
      entry.slug.includes(keyword) || entry.summary.toLowerCase().includes(keyword)),
  )

  return (
    <section className='grid gap-6'>
      <div className='flex flex-col items-start justify-between gap-4 sm:flex-row sm:items-end'>
        <div>
          <h1 className='page-title'>{group.label}</h1>
          <p className='page-description'>{group.description}</p>
        </div>
        <Button asChild>
          <Link to='/$collection/new' params={{ collection }}><PlusIcon aria-hidden='true' /> New {group.singular}</Link>
        </Button>
      </div>

      {entries.isPending ? <Loading>Loading content…</Loading> : entries.isError ? (
        <Failure error={entries.error} retry={() => void entries.refetch()} />
      ) : (
        <div className='rounded-xl border bg-card shadow-xs'>
          <div className='flex flex-col-reverse gap-3 border-b p-3 sm:flex-row sm:items-center sm:justify-between sm:p-4'>
            <div className='inline-flex w-fit max-w-full flex-wrap items-center gap-1 rounded-lg bg-muted p-1' role='group' aria-label='Filter by status'>
              {filters.map((filter) => (
                <Button
                  key={filter.value}
                  type='button'
                  variant='ghost'
                  size='sm'
                  aria-pressed={status === filter.value}
                  onClick={() => setStatus(filter.value)}
                  className='h-8 gap-1.5 px-2 text-xs aria-pressed:bg-card aria-pressed:shadow-xs sm:px-3 sm:text-sm'
                >
                  {filter.label} <span className='tabular-nums text-muted-foreground'>{counts[filter.value]}</span>
                </Button>
              ))}
            </div>
            <div className='relative w-full sm:max-w-64'>
              <SearchIcon className='pointer-events-none absolute top-2.5 left-3 size-4 text-muted-foreground' aria-hidden='true' />
              <Input
                type='search'
                aria-label={`Search ${group.label.toLowerCase()}`}
                value={search}
                onChange={(event) => setSearch(event.target.value)}
                placeholder='Search posts'
                className='pl-9'
              />
            </div>
          </div>

          {visible.length === 0 ? (
            <div className='flex flex-col items-center gap-2 px-4 py-14 text-center'>
              <div className='grid size-10 place-items-center rounded-lg border bg-background text-muted-foreground'>
                <FileTextIcon className='size-5' aria-hidden='true' />
              </div>
              <p className='mt-1 font-medium'>
                {items.length ? 'No matching entries' : `No ${group.label.toLowerCase()} yet`}
              </p>
              <p className='text-sm text-muted-foreground'>
                {items.length ? 'Try a different search or status.' : `Create your first ${group.singular} to get started.`}
              </p>
            </div>
          ) : (
            <Table aria-label={group.label}>
              <TableHeader className='bg-muted/40'>
                <TableRow>
                  <TableHead className='px-4 sm:px-6'>Title</TableHead>
                  <TableHead>Status</TableHead>
                  <TableHead className='hidden sm:table-cell'>Updated (UTC)</TableHead>
                  <TableHead><span className='sr-only'>Open editor</span></TableHead>
                </TableRow>
              </TableHeader>
              <TableBody>
                {visible.map((entry) => (
                  <TableRow key={entry.id}>
                    <TableCell className='max-w-0 w-full px-4 py-3 whitespace-normal sm:px-6'>
                      <Link to='/$collection/$id' params={{ collection, id: entry.id }}
                        className='block truncate font-medium hover:underline'>{entry.title}</Link>
                      <div className='mt-0.5 truncate font-mono text-xs text-muted-foreground'>/blog/{entry.slug}</div>
                    </TableCell>
                    <TableCell>
                      <Badge
                        variant='outline'
                        className={entry.status === 'published'
                          ? 'border-published/20 bg-published/10 text-published'
                          : 'bg-muted/50 text-muted-foreground'}
                      >
                        <span className='size-1.5 rounded-full bg-current' aria-hidden='true' />
                        {entry.status === 'published' ? 'Published' : 'Draft'}
                      </Badge>
                    </TableCell>
                    <TableCell className='hidden text-muted-foreground sm:table-cell'>
                      <time dateTime={entry.updatedAt}>{dateFormat.format(new Date(entry.updatedAt))}</time>
                    </TableCell>
                    <TableCell className='pr-3 sm:pr-5'>
                      <Button asChild variant='ghost' size='icon' className='size-9'>
                        <Link to='/$collection/$id' params={{ collection, id: entry.id }} aria-label={`Edit ${entry.title}`}>
                          <ArrowUpRightIcon aria-hidden='true' />
                        </Link>
                      </Button>
                    </TableCell>
                  </TableRow>
                ))}
              </TableBody>
            </Table>
          )}
        </div>
      )}
    </section>
  )
}
