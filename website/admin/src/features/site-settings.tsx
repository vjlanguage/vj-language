import { contentId } from '@/lib/content-id'
import { Link, useSearch } from '@tanstack/react-router'
import { useRef, useState } from 'react'
import { useQuery, useQueryClient } from '@tanstack/react-query'
import { UploadIcon, XIcon } from 'lucide-react'
import { locales, routePaths, type BuiltinRouteId, type SiteDocument } from '../../../content/contracts'
import { Failure, Loading } from '@/components/status'
import { Button } from '@/components/ui/button'
import { Input } from '@/components/ui/input'
import { Label } from '@/components/ui/label'
import { Progress } from '@/components/ui/progress'
import { Accordion, AccordionContent, AccordionItem, AccordionTrigger } from '@/components/ui/accordion'
import { assetDownloadUrl, saveSite, siteQuery } from '@/lib/cms-api'
import { updateAsset, uploadAsset, type UploadProgress } from '@/lib/asset-upload'
import { useAdminMutation } from '@/hooks/use-admin-mutation'
import { ActionFields, ActionList, type ActionCatalog } from './site-content/action-editor'
import { OrderedFields, TextField } from './site-content/editor-fields'
import { contentPanel, fieldLabel, localeLabels, twoColumns } from './site-content/field-labels'
import { useActionCatalog } from './site-content/use-action-catalog'
import { useContentDraft } from './site-content/use-content-draft'

const identityFields = [
  { key: 'siteName', label: 'Site name' },
  { key: 'languageLabel', label: 'Language descriptor' },
  { key: 'tagline', label: 'Tagline' },
  { key: 'description', label: 'Site description' },
] as const
const menuFields = {
  open: 'Open navigation',
  close: 'Close navigation',
  language: 'Language control',
  theme: 'Theme control',
} as const

export function SiteSettings() {
  const { locale = 'en' } = useSearch({ from: '/_admin/settings' })
  const query = useQuery(siteQuery(locale))
  const { catalog, isPending, error, retry } = useActionCatalog()

  return (
    <section className='mx-auto grid max-w-5xl gap-6'>
      <div className='flex flex-wrap items-end justify-between gap-3'>
        <div>
          <h1 className='page-title'>Site settings</h1>
          <p className='page-description'>Manage shared website text, menus, footer, and accessibility labels.</p>
        </div>
        <div className='flex gap-2' role='group' aria-label='Site language'>
          {locales.map((language) => (
            <Button key={language} asChild variant={locale === language ? 'secondary' : 'outline'} size='sm'>
              <Link to='/settings' search={{ locale: language }} aria-current={language === locale ? 'page' : undefined}>
                {localeLabels[language]}
              </Link>
            </Button>
          ))}
        </div>
      </div>
      {(query.isPending || isPending) && <Loading>Loading site settings…</Loading>}
      {query.isError && <Failure error={query.error} retry={() => void query.refetch()} />}
      {error && <Failure error={error} retry={retry} />}
      {query.data && !isPending && <SiteForm key={locale} document={query.data} catalog={catalog} />}
    </section>
  )
}

function SiteForm({ document, catalog }: { document: SiteDocument; catalog: ActionCatalog }) {
  const draft = useContentDraft({
    value: document,
    queryKey: siteQuery(document.locale).queryKey,
    persist: saveSite,
    message: 'Site settings saved.',
  })
  const site = draft.value
  return (
    <form className='grid min-w-0 gap-4' onSubmit={(event) => { event.preventDefault(); draft.save() }}>
      <fieldset disabled={draft.isPending} className='grid min-w-0 gap-4'>
        <section className={contentPanel}>
          <h2 className='font-semibold'>Site identity</h2>
          {identityFields.map(({ key, label }) => (
            <TextField key={key} label={label} value={site[key]} multiline={key === 'description'}
              onChange={(text) => draft.set({ ...site, [key]: text })} />
          ))}
        </section>
        <Accordion type='multiple' className='grid gap-2'>
        <AccordionItem value='0' className='rounded-xl border bg-card px-4 shadow-xs'>
          <AccordionTrigger className='py-4'>Header and navigation</AccordionTrigger>
          <AccordionContent className='grid min-w-0 gap-5 border-t p-4 sm:p-6'>
            <ActionList actions={site.navigation} title='Navigation menu' catalog={catalog}
              onChange={(navigation) => draft.set({ ...site, navigation })} />
            <ActionList actions={site.headerLinks} title='Header links' catalog={catalog}
              onChange={(headerLinks) => draft.set({ ...site, headerLinks })} />
            <fieldset className='grid min-w-0 gap-3 rounded-lg border p-4'>
              <legend className='px-1 text-sm font-semibold'>Primary action</legend>
              <ActionFields action={site.primaryAction} catalog={catalog}
                onChange={(primaryAction) => draft.set({ ...site, primaryAction })} />
            </fieldset>
          </AccordionContent>
        </AccordionItem>
        <AccordionItem value='1' className='rounded-xl border bg-card px-4 shadow-xs'>
          <AccordionTrigger className='py-4'>Footer</AccordionTrigger>
          <AccordionContent className='grid min-w-0 gap-5 border-t p-4 sm:p-6'>
            <OrderedFields title='Footer groups' itemLabel='group' values={site.footerGroups}
              create={() => ({ id: contentId(), title: '', links: [] })}
              identify={(group) => group.id} onChange={(footerGroups) => draft.set({ ...site, footerGroups })}
              render={(group, set) => (
                <>
                  <TextField label='Group heading' value={group.title} onChange={(title) => set({ ...group, title })} />
                  <ActionList actions={group.links} catalog={catalog} onChange={(links) => set({ ...group, links })} />
                </>
              )} />
            <div className='grid gap-2'>
              <TextField label='Copyright HTML' value={site.copyright} multiline code
                onChange={(copyright) => draft.set({ ...site, copyright })} />
              <p className='text-sm text-muted-foreground'>HTML formatting is supported. Scripts, inline styles, and unsafe attributes are removed when displayed.</p>
            </div>
            <div className='grid gap-2'>
              <TextField label='Security declaration HTML' value={site.securityDeclaration} multiline code
                onChange={(securityDeclaration) => draft.set({ ...site, securityDeclaration })} />
              <p className='text-sm text-muted-foreground'>HTML formatting is supported. Scripts, inline styles, and unsafe attributes are removed when displayed.</p>
            </div>
            <SecurityDeclarationIconField
              assetId={site.securityDeclarationIconAssetId}
              onChange={(securityDeclarationIconAssetId) => draft.set({ ...site, securityDeclarationIconAssetId })}
            />
            <ActionList title='Legal and ICP links' actions={site.legalLinks} catalog={catalog}
              onChange={(legalLinks) => draft.set({ ...site, legalLinks })} />
          </AccordionContent>
        </AccordionItem>
        <AccordionItem value='2' className='rounded-xl border bg-card px-4 shadow-xs'>
          <AccordionTrigger className='py-4'>Accessibility labels</AccordionTrigger>
          <AccordionContent className={`${twoColumns} border-t p-4 sm:p-6`}>
            {(Object.keys(menuFields) as (keyof typeof menuFields)[]).map((key) => (
              <TextField key={key} label={menuFields[key]} value={site.menuLabels[key]}
                onChange={(text) => draft.set({ ...site, menuLabels: { ...site.menuLabels, [key]: text } })} />
            ))}
          </AccordionContent>
        </AccordionItem>
        <AccordionItem value='3' className='rounded-xl border bg-card px-4 shadow-xs'>
          <AccordionTrigger className='py-4'>Editorial labels</AccordionTrigger>
          <AccordionContent className='grid min-w-0 gap-4 border-t p-4 sm:p-6'>
            {(['posts', 'releases'] as const).map((group) => (
              <fieldset key={group} className={`${twoColumns} rounded-lg border p-4`}>
                <legend className='px-1 font-medium'>{group === 'posts' ? 'Blog posts' : 'Releases'}</legend>
                {(Object.keys(site.editorial[group]) as (keyof SiteDocument['editorial']['posts'])[]).map((key) => (
                  <TextField key={key} label={fieldLabel(key)} value={site.editorial[group][key]} multiline={key === 'description'}
                    onChange={(text) => draft.set({
                      ...site, editorial: { ...site.editorial, [group]: { ...site.editorial[group], [key]: text } },
                    })} />
                ))}
              </fieldset>
            ))}
          </AccordionContent>
        </AccordionItem>
        <AccordionItem value='4' className='rounded-xl border bg-card px-4 shadow-xs'>
          <AccordionTrigger className='py-4'>Page notices</AccordionTrigger>
          <AccordionContent className={`${twoColumns} border-t p-4 sm:p-6`}>
            {(Object.keys(routePaths) as BuiltinRouteId[]).map((id) => (
              <TextField key={id} label={routePaths[id]} value={site.notices[id] ?? ''} multiline
                onChange={(text) => draft.set({ ...site, notices: { ...site.notices, [id]: text || undefined } })} />
            ))}
          </AccordionContent>
        </AccordionItem>
        </Accordion>
      </fieldset>
      {draft.error && <Failure error={draft.error} />}
      <div className='sticky bottom-0 flex flex-wrap items-center justify-end gap-2 rounded-xl border bg-card p-3 shadow-xs'>
        {draft.dirty && <Button type='button' variant='ghost' disabled={draft.isPending} onClick={draft.discard}>Discard changes</Button>}
        <Button type='submit' disabled={draft.isPending || !draft.dirty}>{draft.isPending ? 'Saving…' : 'Save settings'}</Button>
      </div>
    </form>
  )
}

function SecurityDeclarationIconField({ assetId, onChange }: { assetId: string; onChange: (id: string) => void }) {
  const client = useQueryClient()
  const input = useRef<HTMLInputElement>(null)
  const [file, setFile] = useState<File | null>(null)
  const [progress, setProgress] = useState<UploadProgress | null>(null)
  const invalidFile = file !== null && (
    !['image/png', 'image/jpeg', 'image/webp'].includes(file.type) || file.size === 0 || file.size > 1024 ** 2
  )
  const upload = useAdminMutation({
    mutationFn: (selected: File) => uploadAsset(client, selected, 'media', setProgress),
    onSuccess: (asset) => updateAsset(client, asset),
    successMessage: (asset) => `${asset.filename} is ready.`,
  })

  return (
    <div className='grid gap-2'>
      <Label htmlFor='security-declaration-icon'>Security declaration icon</Label>
      <div className='flex flex-wrap items-center gap-3'>
        {assetId && (
          <img src={assetDownloadUrl(assetId)} alt='' aria-hidden='true' className='h-6 w-6 object-contain' />
        )}
        <Input id='security-declaration-icon' ref={input} type='file'
          accept='image/png,image/jpeg,image/webp' className='max-w-md'
          onChange={(event) => {
            setFile(event.target.files?.item(0) ?? null)
            setProgress(null)
            upload.reset()
          }} />
        <Button type='button' variant='outline' disabled={!file || invalidFile || upload.isPending}
          onClick={() => file && upload.mutate(file, (asset) => {
            onChange(asset.id)
            setFile(null)
            setProgress(null)
            if (input.current) input.current.value = ''
          })}>
          <UploadIcon aria-hidden='true' /> {upload.isPending ? 'Uploading…' : 'Upload icon'}
        </Button>
        {assetId && (
          <Button type='button' variant='ghost' size='icon' aria-label='Remove security declaration icon'
            onClick={() => onChange('')}>
            <XIcon aria-hidden='true' />
          </Button>
        )}
      </div>
      <p className='text-sm text-muted-foreground'>PNG, JPEG, or WebP; up to 1 MiB. The icon appears to the left of the security declaration.</p>
      {invalidFile && <p role='alert' className='text-sm text-destructive'>Choose a PNG, JPEG, or WebP image up to 1 MiB.</p>}
      {upload.isPending && progress && (
        <Progress value={Math.min(100, Math.round(progress.loaded * 100 / progress.total))}
          aria-label='Security icon upload progress' />
      )}
      {upload.error && <p role='alert' className='text-sm text-destructive'>{upload.error.message}</p>}
    </div>
  )
}
