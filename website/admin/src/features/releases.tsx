import { useState } from 'react'
import { useQuery, useQueryClient } from '@tanstack/react-query'
import { Link, useBlocker, useNavigate } from '@tanstack/react-router'
import { ArrowLeftIcon, ArrowUpRightIcon, DownloadIcon, PlusIcon, Trash2Icon } from 'lucide-react'
import { locales, type Locale } from '../../../content/contracts'
import { ConfirmAction } from '@/components/confirm-action'
import { Failure, Loading } from '@/components/status'
import { Badge } from '@/components/ui/badge'
import { Button } from '@/components/ui/button'
import { Table, TableBody, TableCell, TableHead, TableHeader, TableRow } from '@/components/ui/table'
import { useAdminMutation } from '@/hooks/use-admin-mutation'
import {
  assetDownloadUrl, assetsQuery, deleteRelease, releaseQuery, releasesQuery, saveRelease, setReleaseStatus,
  type AdminRelease, type ReleaseValues,
} from '@/lib/cms-api'
import { candidateAssociation, incompatibleFiles } from '@/lib/release-files'
import { isCurrentSession } from '@/lib/query'
import { SelectField, TextField } from './site-content/editor-fields'
import { contentPanel, localeLabels, twoColumns } from './site-content/field-labels'

const productLabels = { toolchain: 'VJ toolchain', vscode: 'VS Code extension' } as const
const channelLabels = { candidate: 'Candidate', production: 'Production' } as const
const statusLabels = { draft: 'Draft', published: 'Published', withdrawn: 'Withdrawn' } as const
const products = [
  { value: 'toolchain', label: productLabels.toolchain },
  { value: 'vscode', label: productLabels.vscode },
] as const
const channels = [
  { value: 'candidate', label: channelLabels.candidate },
  { value: 'production', label: channelLabels.production },
] as const
const emptyRelease: ReleaseValues = {
  slug: '', version: '', product: 'toolchain', channel: 'candidate', issuerEvidence: '', translations: [], assets: [],
}

function ReleaseStatus({ status }: { status: AdminRelease['status'] }) {
  return <Badge variant='outline' className={status === 'published' ? 'border-published/20 bg-published/10 text-published' : 'text-muted-foreground'}>{statusLabels[status]}</Badge>
}

export function Releases() {
  const query = useQuery(releasesQuery)

  return (
    <section className='grid gap-5'>
      <div className='flex flex-wrap items-end justify-between gap-3'>
        <div>
          <h1 className='page-title'>Releases</h1>
          <p className='page-description'>Manage compiler, Agent tools, and VS Code extension downloads.</p>
        </div>
        <Button asChild><Link to='/releases/new'><PlusIcon aria-hidden='true' /> New release</Link></Button>
      </div>
      {query.isPending && <Loading>Loading releases…</Loading>}
      {query.isError && <Failure error={query.error} retry={() => void query.refetch()} />}
      {query.data?.items.length === 0 && <p className='rounded-xl border bg-card p-5 text-sm text-muted-foreground'>No release records yet.</p>}
      {!!query.data?.items.length && (
        <div className='rounded-xl border bg-card shadow-xs'>
          <Table aria-label='Release versions'>
            <TableHeader className='bg-muted/40'>
              <TableRow>
                <TableHead>Version</TableHead>
                <TableHead className='hidden sm:table-cell'>Product</TableHead>
                <TableHead>Status</TableHead>
                <TableHead className='hidden md:table-cell'>Channel</TableHead>
                <TableHead className='hidden md:table-cell'>Files</TableHead>
                <TableHead><span className='sr-only'>Open release</span></TableHead>
              </TableRow>
            </TableHeader>
            <TableBody>
              {query.data.items.map((release) => (
                <TableRow key={release.id}>
                  <TableCell className='whitespace-normal'>
                    <div className='font-mono font-medium wrap-anywhere'>{release.version || release.slug}</div>
                    <div className='text-xs text-muted-foreground'>{release.legacy ? 'Legacy release note' : release.translations.find(({ locale }) => locale === 'en')?.title ?? release.translations[0]?.title}</div>
                    <div className='text-xs text-muted-foreground sm:hidden'>{productLabels[release.product]}</div>
                  </TableCell>
                  <TableCell className='hidden sm:table-cell'>{productLabels[release.product]}</TableCell>
                  <TableCell><ReleaseStatus status={release.status} /></TableCell>
                  <TableCell className='hidden md:table-cell'>{channelLabels[release.channel]}</TableCell>
                  <TableCell className='hidden md:table-cell'>{release.assets.length}</TableCell>
                  <TableCell>
                    <Button asChild variant='ghost' size='icon'>
                      <Link to='/releases/$id' params={{ id: release.id }} aria-label={`Edit ${release.version || release.slug}`}>
                        <ArrowUpRightIcon aria-hidden='true' />
                      </Link>
                    </Button>
                  </TableCell>
                </TableRow>
              ))}
            </TableBody>
          </Table>
        </div>
      )}
    </section>
  )
}

export function NewRelease() {
  return <ReleaseForm />
}

export function ExistingRelease({ id }: { id: string }) {
  const query = useQuery(releaseQuery(id))

  return (
    <>
      {query.isPending && <Loading>Loading release…</Loading>}
      {query.isError && <Failure error={query.error} retry={() => void query.refetch()} />}
      {query.data && <ReleaseForm key={query.data.id} release={query.data} />}
    </>
  )
}

function releaseValues(release: AdminRelease): ReleaseValues {
  const { slug, version, product, channel, issuerEvidence, translations, assets } = release
  return {
    slug, version, product, channel, issuerEvidence, translations,
    assets: assets.map(({ assetId, kind, target }) => ({ assetId, kind, target })),
  }
}

function useReleaseCache() {
  const client = useQueryClient()

  return async (saved: AdminRelease) => {
    const key = releaseQuery(saved.id).queryKey
    await client.cancelQueries({ queryKey: key, exact: true })
    if (!isCurrentSession(client)) return
    client.setQueryData(key, saved)
    await client.invalidateQueries({ queryKey: releasesQuery.queryKey, exact: true })
  }
}

function useAssetCatalog(enabled: boolean) {
  return useQuery({ ...assetsQuery, enabled })
}

function ReleaseForm({ release }: { release?: AdminRelease }) {
  const navigate = useNavigate()
  const client = useQueryClient()
  const updateRelease = useReleaseCache()
  const [draft, setDraft] = useState<ReleaseValues | null>(null)
  const value = draft ?? (release ? releaseValues(release) : emptyRelease)
  const files = useAssetCatalog(!release?.legacy)
  const incompatible = !release?.legacy && files.data ? incompatibleFiles(value, files.data.items) : []
  const published = release?.status === 'published'
  const identityLocked = release?.publishedAt != null || release?.legacy
  const save = useAdminMutation({
    mutationFn: (values: ReleaseValues) => saveRelease(values, release?.id),
    onSuccess: updateRelease,
    successMessage: () => release ? 'Release saved.' : 'Release draft saved.',
  })
  const publication = useAdminMutation({
    mutationFn: (operation: 'publish' | 'withdraw') => {
      if (!release) throw new Error('Save the release draft first.')
      return setReleaseStatus(release.id, operation)
    },
    onSuccess: updateRelease,
    successMessage: (result) => result.status === 'published' ? 'Release published.' : 'Release withdrawn.',
  })
  const pending = save.isPending || publication.isPending
  const manifestOnly = value.assets.length > 0 && value.assets.every(({ kind }) => kind === 'checksum-manifest')
  useBlocker({
    disabled: !draft,
    shouldBlockFn: () => !window.confirm('Discard unsaved release changes?'),
  })

  function updateTranslation(locale: Locale, field: 'title' | 'summary' | 'notes', text: string) {
    const current = value.translations.find((entry) => entry.locale === locale) ?? { locale, title: '', summary: '', notes: '' }
    const updated = { ...current, [field]: text }
    setDraft({ ...value, translations: [...value.translations.filter((entry) => entry.locale !== locale), updated] })
  }

  return (
    <section className='mx-auto grid max-w-5xl gap-5'>
      <Button asChild variant='ghost' className='-ml-2 w-fit px-2 text-muted-foreground'>
        <Link to='/releases'><ArrowLeftIcon aria-hidden='true' /> Releases</Link>
      </Button>
      <div className='flex flex-wrap items-center justify-between gap-3'>
        <div>
          <h1 className='page-title'>{release ? 'Edit release' : 'New release'}</h1>
          {release && <p className='page-description font-mono'>{release.version || release.slug}</p>}
        </div>
        <ReleaseStatus status={release?.status ?? 'draft'} />
      </div>
      {release?.legacy && <p className='text-sm text-muted-foreground'>Legacy release note. Create a versioned release to attach verified downloads.</p>}
      <form className='grid min-w-0 gap-4' onSubmit={(event) => {
        event.preventDefault()
        if (!draft || pending || incompatible.length) return
        save.mutate({
          ...draft,
          slug: draft.slug.trim(),
          version: draft.version.trim(),
          translations: draft.translations.filter((entry) => entry.title.trim() || entry.summary.trim() || entry.notes.trim()),
        }, (saved) => {
          setDraft(null)
          publication.reset()
          if (!release) void navigate({ to: '/releases/$id', params: { id: saved.id }, ignoreBlocker: true })
        })
      }}>
        <fieldset disabled={pending} className='grid min-w-0 gap-4'>
          <section className={contentPanel}>
            <h2 className='font-semibold'>Release identity</h2>
            <fieldset className={twoColumns} disabled={identityLocked}>
              <SelectField label='Product' value={value.product} options={products} onChange={(product) => setDraft({ ...value, product, assets: [] })} />
              <SelectField label='Channel' value={value.channel} options={channels} onChange={(channel) => setDraft({ ...value, channel })} />
              <TextField label='Version' value={value.version} code placeholder={value.product === 'toolchain' ? 'v1.0.0-rc.1' : '0.2.156'}
                onChange={(version) => setDraft({ ...value, version })} />
              <TextField label='Release slug' value={value.slug} code onChange={(slug) => setDraft({ ...value, slug })} />
            </fieldset>
            <TextField label='Issuer evidence' value={value.issuerEvidence} multiline onChange={(issuerEvidence) => setDraft({ ...value, issuerEvidence })} />
          </section>
          {locales.map((locale) => {
            const translation = value.translations.find((entry) => entry.locale === locale)
            return (
              <section key={locale} className={contentPanel} aria-label={`${localeLabels[locale]} release notes`}>
                <h2 className='font-semibold'>{localeLabels[locale]} release notes</h2>
                <TextField label='Title' value={translation?.title ?? ''} onChange={(text) => updateTranslation(locale, 'title', text)} />
                <TextField label='Summary' value={translation?.summary ?? ''} multiline onChange={(text) => updateTranslation(locale, 'summary', text)} />
                <TextField label='Notes (Markdown)' value={translation?.notes ?? ''} multiline code onChange={(text) => updateTranslation(locale, 'notes', text)} />
              </section>
            )
          })}
          {!release?.legacy && (
            <ReleaseFiles query={files} value={value} releaseId={release?.id} locked={published} onChange={(assets) => setDraft({ ...value, assets })} />
          )}
        </fieldset>
        {incompatible.length > 0 && (
          <p role='alert' className='text-sm text-destructive'>Attached files do not match the current version or are unavailable. Restore the version or detach the affected files before saving.</p>
        )}
        {manifestOnly && <p className='text-sm text-muted-foreground'>Attach a toolchain bundle or remove the checksum manifest before publishing. You can still save this draft.</p>}
        {save.error && <Failure error={save.error} />}
        {publication.error && <Failure error={publication.error} />}
        <div className='sticky bottom-0 flex flex-wrap items-center justify-end gap-2 rounded-xl border bg-card p-3 shadow-xs'>
          {release?.status === 'draft' && <ConfirmAction
            trigger={<Button type='button' variant='ghost' disabled={pending || Boolean(draft)} className='mr-auto text-destructive'><Trash2Icon aria-hidden='true' /> Delete draft</Button>}
            title='Delete this release draft?' description={`The draft for “${release.version}” will be deleted. Its files remain in the resource library.`}
            label='Delete draft' mutationFn={() => deleteRelease(release.id)}
            onSuccess={async () => {
              client.removeQueries({ queryKey: releaseQuery(release.id).queryKey, exact: true })
              await client.invalidateQueries({ queryKey: releasesQuery.queryKey, exact: true })
            }}
            onMountedSuccess={() => void navigate({ to: '/releases' })}
            successMessage='Release draft deleted.' />}
          {draft && <Button type='button' variant='ghost' disabled={pending} onClick={() => { setDraft(null); save.reset() }}>Discard changes</Button>}
          <Button type='submit' disabled={!draft || pending || incompatible.length > 0} variant={release ? 'outline' : 'default'}>
            {save.isPending ? 'Saving…' : release ? 'Save changes' : 'Save draft'}
          </Button>
          {release && (
            <Button type='button' disabled={pending || Boolean(draft) || (manifestOnly && !published)} variant={published ? 'outline' : 'default'}
              onClick={() => publication.mutate(published ? 'withdraw' : 'publish')}>
              {publication.isPending ? (published ? 'Withdrawing…' : 'Publishing…') : published ? 'Withdraw release' : 'Publish release'}
            </Button>
          )}
        </div>
      </form>
    </section>
  )
}

function ReleaseFiles({ query, value, releaseId, locked, onChange }: {
  query: ReturnType<typeof useAssetCatalog>
  value: ReleaseValues
  releaseId?: string
  locked: boolean
  onChange: (assets: ReleaseValues['assets']) => void
}) {
  const ownership = useQuery({ ...releasesQuery, enabled: !locked })
  const catalog = query.data?.items ?? []
  const assignedElsewhere = new Set(ownership.data?.items.filter(({ id }) => id !== releaseId)
    .flatMap(({ assets }) => assets.map(({ assetId }) => assetId)))
  const associations = ownership.data && !ownership.isError ? catalog.flatMap((asset) => {
    if (assignedElsewhere.has(asset.id)) return []
    const association = candidateAssociation(asset, value.product, value.version.trim())
    return association && !value.assets.some((item) => item.kind === association.kind && item.target === association.target)
      ? [{ ...association, label: `${asset.filename} · ${asset.id.slice(0, 8)}` }]
      : []
  }) : []
  return (
    <section className={contentPanel}>
      <div className='flex flex-wrap items-center justify-between gap-2'>
        <h2 className='font-semibold'>Release files</h2>
        <Button asChild variant='ghost' size='sm'><Link to='/resources' target='_blank' rel='noreferrer'>Resource library <ArrowUpRightIcon aria-hidden='true' /></Link></Button>
      </div>
      {query.isError && <Failure error={query.error} retry={() => void query.refetch()} />}
      {!locked && ownership.isError && <Failure error={ownership.error} retry={() => void ownership.refetch()} />}
      {(query.isPending || (!locked && ownership.isPending)) && <Loading>Loading ready files…</Loading>}
      {!value.assets.length && <p className='text-sm text-muted-foreground'>No files attached.</p>}
      {value.assets.length > 0 && (
        <ul className='grid gap-2'>
          {value.assets.map((association) => (
            <li key={association.assetId} className='flex min-w-0 flex-wrap items-center justify-between gap-2 rounded-lg border px-3 py-2'>
              <div className='min-w-0'>
                <p className='font-mono text-sm wrap-anywhere'>{catalog.find((asset) => asset.id === association.assetId)?.filename ?? association.assetId}</p>
                <p className='text-xs text-muted-foreground'>{association.target === 'docs-mcp' ? 'VJ Documentation MCP' : association.target === 'agent-skills' ? 'VJ Skills' : association.target ?? (association.kind === 'vsix' ? 'VS Code extension' : 'Checksum manifest')}</p>
              </div>
              <div className='flex items-center gap-1'>
                <Button asChild variant='ghost' size='icon'>
                  <a href={assetDownloadUrl(association.assetId)} target='_blank' rel='noreferrer' aria-label={`Download ${association.target ?? association.kind}`}><DownloadIcon aria-hidden='true' /></a>
                </Button>
                {!locked && <Button type='button' variant='ghost' size='icon' className='text-destructive'
                  aria-label={`Detach ${association.target ?? association.kind}`}
                  onClick={() => onChange(value.assets.filter(({ assetId }) => assetId !== association.assetId))}><Trash2Icon aria-hidden='true' /></Button>}
              </div>
            </li>
          ))}
        </ul>
      )}
      {!locked && (
        <>
          <SelectField label='Attach a verified file' value='' disabled={!associations.length}
            options={[{ value: '', label: associations.length ? 'Choose a file…' : 'No matching ready files', disabled: true },
              ...associations.map(({ assetId, label }) => ({ value: assetId, label }))]}
            onChange={(id) => {
              const selected = associations.find(({ assetId }) => assetId === id)
              if (selected) {
                const { assetId, kind, target } = selected
                onChange([...value.assets, { assetId, kind, target }])
              }
            }} />
          {value.version && (
            <p className='text-xs text-muted-foreground'>
              {value.product === 'vscode'
                ? `Upload vj-language-${value.version.trim()}.vsix to attach it here.`
                : `Upload vj-${value.version.trim()}-<target>.tar.gz for compilers, vjlanguage-docs-mcp-${value.version.trim().replace(/^v/, '')}.tgz or vj-skills-${value.version.trim()}.tar.gz for Agent tools, and the publisher’s SHA256SUMS when available.`}
            </p>
          )}
        </>
      )}
    </section>
  )
}
