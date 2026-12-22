import { useLayoutEffect, type ReactNode } from 'react'
import { Link, useLocation } from 'react-router-dom'
import { useTranslation } from 'react-i18next'
import { routePath, routePaths, type PublicPage, type RouteId } from '../../content/contracts'
import { useLocale, useSite } from '../lib/public-content'
import { publicPagePath } from '../lib/public-resource'
import { usePublicResource } from '../lib/use-public-resource'
import PageMetadata from './PageMetadata'
import { Button } from './ui/button'

function validManagedPage(page: PublicPage) {
  return typeof page.seo?.title === 'string' && typeof page.hero?.title === 'string' && Array.isArray(page.sections)
}

export function ContentStatus({ status, retry }: { status: string; retry: () => void }) {
  const { t } = useTranslation()
  return (
    <div className="mx-auto flex max-w-5xl flex-wrap items-center gap-4 px-6 py-6">
      {status === 'loading'
        ? <p role="status" className="text-sm text-muted-foreground">{t('content.loading')}</p>
        : <>
            <p role="alert" className="text-sm text-muted-foreground">{t('content.unavailable')}</p>
            <Button type="button" variant="outline" size="sm" onClick={retry}>{t('editorial.retry')}</Button>
          </>}
    </div>
  )
}

export function MissingPage() {
  const { t } = useTranslation()
  return (
    <section className="mx-auto grid max-w-5xl gap-5 px-6 py-16">
      <PageMetadata title={t('content.missing')} description={t('content.missing')} />
      <h1 className="vj-section-title">{t('content.missing')}</h1>
      <Link className="w-fit underline" to={routePaths.home}>{t('content.home')}</Link>
    </section>
  )
}

export default function ManagedPage({ id, children }: {
  id: RouteId
  children: (page: PublicPage) => ReactNode
}) {
  const locale = useLocale()
  const site = useSite()
  const { resource, retry } = usePublicResource<PublicPage>(publicPagePath(id, locale), validManagedPage)
  const { hash } = useLocation()
  useLayoutEffect(() => {
    if (resource.status !== 'ready' || !hash || !site) return
    document.getElementById(hash.slice(1))?.scrollIntoView({ behavior: 'instant' })
  }, [id, hash, resource.status, site])
  if (resource.status === 'missing') return <MissingPage />
  if (resource.status !== 'ready') return <ContentStatus status={resource.status} retry={retry} />

  return (
    <>
      <PageMetadata canonicalPath={routePath(id)} title={resource.value.seo.title} description={resource.value.seo.description} siteName={site?.siteName} />
      {children(resource.value)}
    </>
  )
}
