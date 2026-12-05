import { useState, type ReactNode } from 'react'
import { useLocation } from 'react-router-dom'
import type { PublicSite, RouteId } from '../../content/contracts'
import Navigation from './Navigation'
import ManagedLink from './ManagedLink'
import { ContentStatus } from './ManagedPage'
import { SiteContext, useLocale } from '../lib/public-content'
import { usePublicResource } from '../lib/public-editorial'
import { SITE_PATHS } from '../lib/site-map'

export function HistoricalPageNotice({ notice }: { notice: string }) {
  return (
    <aside className="mx-auto max-w-7xl border-b px-6 py-4 text-sm leading-7 text-muted-foreground">
      {notice}
    </aside>
  )
}

function SiteFooter({ site }: { site: PublicSite }) {
  return (
    <footer className="vj-site-footer border-t">
      <div className="mx-auto max-w-7xl px-4 py-10 sm:px-6 lg:px-8">
        <div className="grid grid-cols-1 gap-10 md:grid-cols-[minmax(0,1.2fr)_repeat(3,minmax(0,0.75fr))]">
          <div>
            <div className="mb-5 flex items-center gap-3">
              <div className="vj-mark flex h-8 w-8 items-center justify-center rounded-lg text-xs font-semibold text-white">VJ</div>
              <div>
                <span className="block wrap-anywhere text-base font-semibold tracking-tight">{site.siteName}</span>
                <span className="block text-[0.68rem] uppercase tracking-[0.28em] text-muted-foreground">{site.languageLabel}</span>
              </div>
            </div>
            <p className="max-w-sm text-sm leading-7 text-muted-foreground">{site.description}</p>
          </div>
          {site.footerGroups.map(group => (
            <div key={group.id}>
              <h3 className="mb-4 text-xs font-semibold uppercase tracking-[0.24em] text-foreground/90">{group.title}</h3>
              <ul className="space-y-3 text-sm text-muted-foreground">
                {group.links.filter(link => link.href).map(link => (
                  <li key={link.id}>
                    <ManagedLink action={link} className="transition-colors hover:text-foreground" />
                  </li>
                ))}
              </ul>
            </div>
          ))}
        </div>
        <div className="mt-10 flex flex-wrap justify-between gap-3 border-t pt-6 text-sm text-muted-foreground">
          <p>{site.copyright}</p>
          {site.legalLinks.map(link => (
            <ManagedLink key={link.id} action={link} lang={link.id === 'icp' ? 'zh-CN' : undefined} className="underline underline-offset-4 hover:text-foreground" />
          ))}
        </div>
      </div>
    </footer>
  )
}

export default function Layout({ children }: { children: ReactNode }) {
  const [menuOpen, setMenuOpen] = useState(false)
  const locale = useLocale()
  const { pathname } = useLocation()
  const path = pathname.replace(/\/+$/, '') || '/'
  const route = Object.keys(SITE_PATHS).find(id => SITE_PATHS[id as RouteId] === path) as RouteId | undefined
  const { resource, retry } = usePublicResource<PublicSite>(`/api/public/site/${locale}`)
  const site = resource.status === 'ready' ? resource.value : null
  const notice = site && route ? site.notices[route] : undefined

  return (
    <SiteContext.Provider value={site}>
      <div className="flex min-h-screen flex-col bg-background antialiased">
        {site ? <Navigation site={site} menuOpen={menuOpen} onMenuChange={setMenuOpen} /> : <ContentStatus status={resource.status} retry={retry} />}
        <main className="relative grow">
          {notice && <HistoricalPageNotice notice={notice} />}
          {children}
        </main>
        {site && <SiteFooter site={site} />}
      </div>
    </SiteContext.Provider>
  )
}
