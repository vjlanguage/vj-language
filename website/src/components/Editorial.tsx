import { ArrowLeft, ArrowUpRight } from 'lucide-react'
import { useTranslation } from 'react-i18next'
import { Link, useParams } from 'react-router-dom'
import {
  editorialCollections,
  type EditorialCollection,
  type EditorialEntry,
  type EditorialSummary,
} from '../lib/public-editorial'
import { usePublicResource } from '../lib/use-public-resource'
import PageMetadata from './PageMetadata'
import { ReleaseAssetLinks } from './ReleaseDownloads'
import { useLocale, useSite } from '../lib/public-content'
import { Button } from './ui/button'

function validPublication(item: EditorialSummary) {
  return typeof item.slug === 'string' && typeof item.title === 'string' && Number.isFinite(Date.parse(item.publishedAt))
}

function validFeed(data: { items: EditorialSummary[] }) {
  return Array.isArray(data.items) && data.items.every(validPublication)
}

function validEntry(data: EditorialEntry) {
  return validPublication(data) && typeof data.bodyHtml === 'string' && (!data.assets || Array.isArray(data.assets))
}

interface EditorialProps {
  collection: EditorialCollection
}

function PublicationDate({ value }: { value: string }) {
  const { i18n } = useTranslation()
  const date = new Intl.DateTimeFormat(i18n.resolvedLanguage, {
    dateStyle: 'medium',
    timeZone: 'UTC',
  }).format(new Date(value))

  return <time className="font-mono text-xs text-muted-foreground" dateTime={value}>{date}</time>
}

function LoadError({ retry }: { retry: () => void }) {
  const { t } = useTranslation()

  return (
    <div className="flex flex-wrap items-center gap-4">
      <p role="alert" className="text-sm text-muted-foreground">{t('editorial.loadError')}</p>
      <Button type="button" variant="outline" size="sm" onClick={retry}>{t('editorial.retry')}</Button>
    </div>
  )
}

export function EditorialFeed({ collection, emptyLabel }: EditorialProps & { emptyLabel: string }) {
  const { t } = useTranslation()
  const site = useSite()
  const locale = useLocale()
  const { apiPath, pagePath } = editorialCollections[collection]
  const { resource, retry } = usePublicResource<{ items: EditorialSummary[] }>(`${apiPath}?locale=${locale}`, validFeed)
  const framing = site?.editorial[collection]

  if (!framing) return null

  return (
    <section className="vj-shell px-4 py-14 sm:px-6 sm:py-20" aria-labelledby="editorial-title">
      <div className="mx-auto max-w-4xl">
        <h1 id="editorial-title" className="vj-display text-5xl sm:text-7xl">{framing.title}</h1>
        <p className="mt-4 max-w-xl text-base leading-relaxed text-muted-foreground">{framing.description}</p>

        <div className="mt-8 border-t sm:mt-10" aria-busy={resource.status === 'loading'}>
          {resource.status === 'ready' && resource.value.items.length > 0 ? (
            <ul className="divide-y border-b">
              {resource.value.items.map((item) => (
                <li key={item.slug}>
                  <Link
                    to={`${pagePath}/${encodeURIComponent(item.slug)}`}
                    aria-labelledby={`publication-${item.slug}`}
                    className="group grid grid-cols-[minmax(0,1fr)_auto] items-start gap-x-4 py-5 focus-visible:outline-2 focus-visible:outline-offset-4 sm:grid-cols-[8rem_minmax(0,1fr)_auto] sm:gap-x-6"
                  >
                    <div className="col-span-2 mb-2 flex flex-wrap items-center gap-x-3 gap-y-1 sm:col-span-1 sm:mb-0 sm:flex-col sm:items-start sm:pt-1">
                      <PublicationDate value={item.publishedAt} />
                      {item.version && <span className="wrap-anywhere font-mono text-xs text-primary">{item.version}</span>}
                    </div>
                    <div className="min-w-0">
                      <h2 id={`publication-${item.slug}`} className="wrap-anywhere text-lg font-semibold tracking-tight group-hover:underline group-hover:underline-offset-4 sm:text-xl">
                        {item.title}
                      </h2>
                      {item.summary && <p className="mt-1 wrap-anywhere text-sm leading-relaxed text-muted-foreground">{item.summary}</p>}
                    </div>
                    <ArrowUpRight className="size-5 text-muted-foreground group-hover:text-foreground" aria-hidden="true" />
                  </Link>
                </li>
              ))}
            </ul>
          ) : (
            <div className="py-5">
              {resource.status === 'loading' && <p role="status" className="text-sm text-muted-foreground">{t('editorial.loading')}</p>}
              {resource.status === 'ready' && <p className="text-sm text-muted-foreground">{emptyLabel}</p>}
              {(resource.status === 'error' || resource.status === 'missing') && <LoadError retry={retry} />}
            </div>
          )}
        </div>
      </div>
    </section>
  )
}

export function EditorialDetail({ collection }: EditorialProps) {
  const { t } = useTranslation()
  const site = useSite()
  const locale = useLocale()
  const framing = site?.editorial[collection]
  const { slug = '' } = useParams<'slug'>()
  const encodedSlug = encodeURIComponent(slug)
  const { apiPath, pagePath } = editorialCollections[collection]
  const { resource, retry } = usePublicResource<EditorialEntry>(`${apiPath}/${encodedSlug}?locale=${locale}`, validEntry)
  const entry = resource.status === 'ready' ? resource.value : null

  if (!framing) return null

  return (
    <section className="px-4 py-12 sm:px-6 sm:py-16">
      <PageMetadata
        canonicalPath={`${pagePath}/${encodedSlug}`}
        ogType={entry ? 'article' : 'website'}
        title={[entry?.title ?? framing.title, site?.siteName].filter(Boolean).join(' · ')}
        description={entry?.summary || framing.description || ''}
        siteName={site?.siteName}
      />
      <div className="mx-auto max-w-3xl">
        <Link to={pagePath} className="inline-flex items-center gap-2 text-sm font-medium text-muted-foreground hover:text-foreground hover:underline hover:underline-offset-4">
          <ArrowLeft className="size-4" aria-hidden="true" />
          {framing.back}
        </Link>

        {entry ? (
          <article className="mt-8">
            <header className="border-b pb-7">
              <div className="mb-3 flex flex-wrap items-center gap-x-4 gap-y-1">
                <PublicationDate value={entry.publishedAt} />
                {entry.version && <span className="wrap-anywhere font-mono text-xs text-primary">{entry.version}</span>}
              </div>
              <h1 className="vj-section-title wrap-anywhere leading-tight">{entry.title}</h1>
              {entry.summary && <p className="mt-4 wrap-anywhere text-lg leading-relaxed text-muted-foreground">{entry.summary}</p>}
            </header>
            {/* The public API renders Markdown with its safe HTML renderer. */}
            <div
              className="prose prose-neutral mt-7 max-w-none wrap-anywhere prose-pre:overflow-x-auto dark:prose-invert"
              dangerouslySetInnerHTML={{ __html: entry.bodyHtml }}
            />
            {entry.assets?.length ? <ReleaseAssetLinks assets={entry.assets} /> : null}
          </article>
        ) : (
          <div className="mt-8" aria-busy={resource.status === 'loading'}>
            {resource.status === 'loading' && <p role="status" className="text-sm text-muted-foreground">{t('editorial.loading')}</p>}
            {resource.status === 'error' && <LoadError retry={retry} />}
            {resource.status === 'missing' && <h1 className="vj-section-title">{framing.missing}</h1>}
          </div>
        )}
      </div>
    </section>
  )
}
