import type { ReactNode } from 'react'
import { useTranslation } from 'react-i18next'
import { routePaths, type PublicPage, type RouteId } from '../../content/contracts'
import { useLocale, useSite } from '../lib/public-content'
import { usePublicResource } from '../lib/public-editorial'
import PageMetadata from './PageMetadata'
import { Button } from './ui/button'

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

export default function ManagedPage({ id, children, detail }: {
  id: RouteId
  children: (page: PublicPage) => ReactNode
  detail?: boolean
}) {
  const locale = useLocale()
  const site = useSite()
  const { resource, retry } = usePublicResource<PublicPage>(`/api/public/pages/${id}/${locale}`)
  if (resource.status !== 'ready') return <ContentStatus status={resource.status} retry={retry} />

  return (
    <>
      {!detail && <PageMetadata canonicalPath={routePaths[id]} title={resource.value.seo.title} description={resource.value.seo.description} siteName={site?.siteName} />}
      {children(resource.value)}
    </>
  )
}
