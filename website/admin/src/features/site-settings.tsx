import { useState } from 'react'
import { useQuery } from '@tanstack/react-query'
import { locales, routePaths, type Locale, type RouteId, type SiteDocument } from '../../../content/contracts'
import { Failure, Loading } from '@/components/status'
import { Button } from '@/components/ui/button'
import { saveSite, siteQuery } from '@/lib/cms-api'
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
  const [locale, setLocale] = useState<Locale>('en')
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
            <Button key={language} type='button' variant={locale === language ? 'secondary' : 'outline'}
              size='sm' aria-pressed={locale === language} onClick={() => setLocale(language)}>
              {localeLabels[language]}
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
        <details className='rounded-xl border bg-card shadow-xs'>
          <summary className='cursor-pointer rounded-xl px-4 py-4 font-semibold focus-visible:outline-2 focus-visible:outline-ring'>Header and navigation</summary>
          <div className='grid min-w-0 gap-5 border-t p-4 sm:p-6'>
            <ActionList actions={site.navigation} title='Navigation menu' catalog={catalog}
              onChange={(navigation) => draft.set({ ...site, navigation })} />
            <ActionList actions={site.headerLinks} title='Header links' catalog={catalog}
              onChange={(headerLinks) => draft.set({ ...site, headerLinks })} />
            <fieldset className='grid min-w-0 gap-3 rounded-lg border p-4'>
              <legend className='px-1 text-sm font-semibold'>Primary action</legend>
              <ActionFields action={site.primaryAction} catalog={catalog}
                onChange={(primaryAction) => draft.set({ ...site, primaryAction })} />
            </fieldset>
          </div>
        </details>
        <details className='rounded-xl border bg-card shadow-xs'>
          <summary className='cursor-pointer rounded-xl px-4 py-4 font-semibold focus-visible:outline-2 focus-visible:outline-ring'>Footer</summary>
          <div className='grid min-w-0 gap-5 border-t p-4 sm:p-6'>
            <OrderedFields title='Footer groups' itemLabel='group' values={site.footerGroups}
              create={() => ({ id: crypto.randomUUID(), title: '', links: [] })}
              identify={(group) => group.id} onChange={(footerGroups) => draft.set({ ...site, footerGroups })}
              render={(group, set) => (
                <>
                  <TextField label='Group heading' value={group.title} onChange={(title) => set({ ...group, title })} />
                  <ActionList actions={group.links} catalog={catalog} onChange={(links) => set({ ...group, links })} />
                </>
              )} />
            <TextField label='Copyright' value={site.copyright} onChange={(copyright) => draft.set({ ...site, copyright })} />
            <ActionList title='Legal and ICP links' actions={site.legalLinks} catalog={catalog}
              onChange={(legalLinks) => draft.set({ ...site, legalLinks })} />
          </div>
        </details>
        <details className='rounded-xl border bg-card shadow-xs'>
          <summary className='cursor-pointer rounded-xl px-4 py-4 font-semibold focus-visible:outline-2 focus-visible:outline-ring'>Accessibility labels</summary>
          <div className={`${twoColumns} border-t p-4 sm:p-6`}>
            {(Object.keys(menuFields) as (keyof typeof menuFields)[]).map((key) => (
              <TextField key={key} label={menuFields[key]} value={site.menuLabels[key]}
                onChange={(text) => draft.set({ ...site, menuLabels: { ...site.menuLabels, [key]: text } })} />
            ))}
          </div>
        </details>
        <details className='rounded-xl border bg-card shadow-xs'>
          <summary className='cursor-pointer rounded-xl px-4 py-4 font-semibold focus-visible:outline-2 focus-visible:outline-ring'>Editorial labels</summary>
          <div className='grid min-w-0 gap-4 border-t p-4 sm:p-6'>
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
          </div>
        </details>
        <details className='rounded-xl border bg-card shadow-xs'>
          <summary className='cursor-pointer rounded-xl px-4 py-4 font-semibold focus-visible:outline-2 focus-visible:outline-ring'>Page notices</summary>
          <div className={`${twoColumns} border-t p-4 sm:p-6`}>
            {(Object.keys(routePaths) as RouteId[]).map((id) => (
              <TextField key={id} label={routePaths[id]} value={site.notices[id] ?? ''} multiline
                onChange={(text) => draft.set({ ...site, notices: { ...site.notices, [id]: text || undefined } })} />
            ))}
          </div>
        </details>
      </fieldset>
      {draft.error && <Failure error={draft.error} />}
      <div className='sticky bottom-0 flex flex-wrap items-center justify-end gap-2 rounded-xl border bg-card p-3 shadow-xs'>
        {draft.dirty && <Button type='button' variant='ghost' disabled={draft.isPending} onClick={draft.discard}>Discard changes</Button>}
        <Button type='submit' disabled={draft.isPending || !draft.dirty}>{draft.isPending ? 'Saving…' : 'Save settings'}</Button>
      </div>
    </form>
  )
}
