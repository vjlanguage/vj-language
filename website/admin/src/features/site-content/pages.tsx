import { useState } from 'react'
import { useQuery, useQueryClient } from '@tanstack/react-query'
import { Link, useNavigate } from '@tanstack/react-router'
import { ArrowLeftIcon, ExternalLinkIcon, FileTextIcon } from 'lucide-react'
import { isCustomRouteId, locales, routePath, type CustomRouteId, type Locale, type PageDocument, type RouteId } from '../../../../content/contracts'
import { useAdminMutation } from '@/hooks/use-admin-mutation'
import { Failure, Loading } from '@/components/status'
import { Badge } from '@/components/ui/badge'
import { Button } from '@/components/ui/button'
import { pageQuery, pagesQuery, savePage, unpublishPage } from '@/lib/cms-api'
import { CustomSections, IntroFields, Sections } from './document-fields'
import { TextField } from './editor-fields'
import { contentPanel, localeLabels } from './field-labels'
import { PagePreview } from './page-preview'
import { useActionCatalog } from './use-action-catalog'
import { useContentDraft } from './use-content-draft'

export function Pages() {
  const pages = useQuery(pagesQuery)
  const navigate = useNavigate()
  const client = useQueryClient()
  const unpublish = useAdminMutation({
    mutationFn: unpublishPage,
    onSuccess: async () => {
      await client.invalidateQueries({ queryKey: pagesQuery.queryKey })
      await client.invalidateQueries({ queryKey: ['admin', 'site'] })
    },
    successMessage: () => 'Page unpublished.',
  })

  function remove(id: CustomRouteId) {
    if (window.confirm(`Unpublish ${routePath(id)}? This permanently removes all published languages and their navigation entries.`)) {
      unpublish.mutate(id)
    }
  }

  const [slug, setSlug] = useState('')
  const id = `page-${slug.trim()}`
  const ids = [...new Set(pages.data?.items.map(page => page.id) ?? [])]
  return (
    <section className='grid gap-6'>
      <div>
        <h1 className='page-title'>Pages</h1>
        <p className='page-description'>Edit each website page in English and Simplified Chinese.</p>
      </div>
      <form className={contentPanel} onSubmit={event => {
        event.preventDefault()
        if (isCustomRouteId(id) && !ids.includes(id)) void navigate({ to: '/pages/$page/$locale', params: { page: id, locale: 'en' } })
      }}>
        <TextField label='New page slug' value={slug} onChange={setSlug} />
        <p className='text-sm text-muted-foreground'>Use lowercase letters, numbers and hyphens. The page will be available at /pages/{slug.trim() || 'your-slug'} after publishing.</p>
        <Button type='submit' className='w-fit' disabled={!pages.data || !isCustomRouteId(id) || ids.includes(id)}>Create page</Button>
      </form>
      {unpublish.error && <Failure error={unpublish.error} />}
      {pages.isPending && <Loading>Loading pages…</Loading>}
      {pages.isError && <Failure error={pages.error} retry={() => void pages.refetch()} />}
      {pages.data && (
        <ul className='grid gap-3'>
          {ids.map((id) => {
            const variants = pages.data.items.filter((page) => page.id === id)
            return (
              <li key={id} className='flex min-w-0 flex-col gap-4 rounded-xl border bg-card p-4 shadow-xs sm:flex-row sm:items-center sm:justify-between'>
                <div className='flex min-w-0 items-start gap-3'>
                  <FileTextIcon className='mt-0.5 size-5 shrink-0 text-muted-foreground' aria-hidden='true' />
                  <div className='min-w-0'>
                    <h2 className='font-medium wrap-anywhere'>{variants.find(({ locale }) => locale === 'en')?.title ?? variants[0]?.title ?? routePath(id)}</h2>
                    <p className='font-mono text-xs text-muted-foreground'>{routePath(id)}</p>
                  </div>
                </div>
                <div className='flex flex-wrap items-center gap-2 sm:shrink-0'>
                  {locales.map((locale) => variants.some((variant) => variant.locale === locale)
                    ? (
                      <Button key={locale} variant='outline' size='sm' asChild>
                        <Link to='/pages/$page/$locale' params={{ page: id, locale }} aria-label={`Edit ${routePath(id)} in ${localeLabels[locale]}`}>{localeLabels[locale]}</Link>
                      </Button>
                    ) : isCustomRouteId(id) ? <Button key={locale} variant='ghost' size='sm' asChild><Link to='/pages/$page/$locale' params={{ page: id, locale }}>Add {localeLabels[locale]}</Link></Button> : <Badge key={locale} variant='outline'>{localeLabels[locale]} unavailable</Badge>)}
                  {isCustomRouteId(id) && <Button type='button' variant='outline' size='sm' disabled={unpublish.isPending}
                    aria-label={`Unpublish ${routePath(id)}`} onClick={() => remove(id)}>Unpublish</Button>}
                </div>
              </li>
            )
          })}
        </ul>
      )}
    </section>
  )
}

export function PageEditor({ id, locale }: { id: RouteId; locale: Locale }) {
  const query = useQuery(pageQuery(id, locale))
  const { catalog, error, isPending, retry } = useActionCatalog()

  return (
    <section className='mx-auto grid max-w-5xl gap-5'>
      <Button asChild variant='ghost' className='-ml-2 w-fit px-2 text-muted-foreground'>
        <Link to='/pages'><ArrowLeftIcon aria-hidden='true' /> Pages</Link>
      </Button>
      <div className='flex flex-wrap items-end justify-between gap-4'>
        <div>
          <h1 className='page-title'>Edit page</h1>
          <p className='page-description font-mono'>{routePath(id)}</p>
        </div>
        <div className='flex flex-wrap gap-2' role='group' aria-label='Page language'>
          {locales.map((language) => (
            <Button key={language} size='sm' variant={language === locale ? 'secondary' : 'outline'} asChild>
              <Link to='/pages/$page/$locale' params={{ page: id, locale: language }} aria-current={language === locale ? 'page' : undefined}>
                {localeLabels[language]}
              </Link>
            </Button>
          ))}
        </div>
      </div>
      {query.isError && <Failure error={query.error} retry={() => void query.refetch()} />}
      {error && <Failure error={error} retry={retry} />}
      {(query.isPending || isPending) && <Loading>Loading page editor…</Loading>}
      {query.data && !isPending && <PageForm key={`${id}/${locale}`} document={query.data} catalog={{ ...catalog, allowAnchors: id === 'vscode-vj' }} />}
    </section>
  )
}

function PageForm({ document, catalog }: { document: PageDocument; catalog: ReturnType<typeof useActionCatalog>['catalog'] }) {
  const client = useQueryClient()
  const [preview, setPreview] = useState(false)
  const draft = useContentDraft({
    value: document,
    queryKey: pageQuery(document.id, document.locale).queryKey,
    persist: savePage,
    message: 'Page published.',
    afterSave: () => client.invalidateQueries({ queryKey: pagesQuery.queryKey, exact: true }),
  })
  const page = draft.value

  return (
    <form className='grid min-w-0 gap-5' onSubmit={(event) => { event.preventDefault(); draft.save() }}>
      <div className='flex flex-wrap items-center gap-2'>
        <Badge variant='outline'>{draft.dirty ? 'Unpublished changes' : document.hero.title ? 'Published' : 'New page'}</Badge>
        <Button type='button' size='sm' variant='outline' onClick={() => setPreview(!preview)}>{preview ? 'Back to editor' : 'Preview changes'}</Button>
        {document.hero.title && <Button asChild size='sm' variant='ghost' className='ml-auto'>
          <a href={`${routePath(page.id)}?locale=${page.locale}`} target='_blank' rel='noreferrer'>View published page <ExternalLinkIcon aria-hidden='true' /></a>
        </Button>}
      </div>
      {page.id === 'api' && <p className='text-sm text-muted-foreground'>Edit the Language &amp; API content, links and search metadata.</p>}
      {preview ? <PagePreview document={page} catalog={catalog} /> : (
        <fieldset disabled={draft.isPending} className='grid min-w-0 gap-4'>
          <section className={contentPanel}>
            <h2 className='font-semibold'>Search metadata</h2>
            <TextField label='Page title' value={page.seo.title} onChange={(title) => draft.set({ ...page, seo: { ...page.seo, title } })} />
            <TextField label='Page description' value={page.seo.description} multiline onChange={(description) => draft.set({ ...page, seo: { ...page.seo, description } })} />
          </section>
          <section className={contentPanel}>
            <h2 className='font-semibold'>Hero</h2>
            <IntroFields value={page.hero} onChange={(hero) => draft.set({ ...page, hero })} catalog={catalog} />
            {page.archiveNotice !== undefined && <TextField label='Archive notice' value={page.archiveNotice} multiline
              onChange={(archiveNotice) => draft.set({ ...page, archiveNotice })} />}
          </section>
          {isCustomRouteId(page.id)
            ? <CustomSections value={page.sections} onChange={(sections) => draft.set({ ...page, sections })} catalog={catalog} page={page.id} />
            : <Sections value={page.sections} onChange={(sections) => draft.set({ ...page, sections })} catalog={catalog} page={page.id} />}
        </fieldset>
      )}
      {draft.error && <Failure error={draft.error} />}
      <div className='sticky bottom-0 flex flex-wrap items-center justify-end gap-2 rounded-xl border bg-card p-3 shadow-xs'>
        {draft.dirty && <Button type='button' variant='ghost' disabled={draft.isPending} onClick={draft.discard}>Discard changes</Button>}
        <Button type='submit' disabled={!draft.dirty || draft.isPending}>{draft.isPending ? 'Publishing…' : 'Publish page'}</Button>
      </div>
    </form>
  )
}
