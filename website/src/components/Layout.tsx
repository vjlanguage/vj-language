import React from 'react'
import { Link, useLocation } from 'react-router-dom'
import Navigation from './Navigation'
import { useTranslation } from 'react-i18next'
import { getBrandContent } from '../lib/brand'
import { getFooterGroups, SITE_PATHS } from '../lib/site-map'

interface LayoutProps {
  children: React.ReactNode
}

const Layout: React.FC<LayoutProps> = ({ children }) => {
  const { t, i18n } = useTranslation()
  const { pathname } = useLocation()
  const path = pathname.replace(/\/+$/, '') || '/'
  const showHistoricalNotice = path !== SITE_PATHS.home && path !== SITE_PATHS.roadmap
  const brand = getBrandContent(i18n.language)
  const footerGroups = getFooterGroups(i18n.language)

  return (
    <div className="flex min-h-screen flex-col bg-background antialiased">
      <Navigation />
      <main className="relative grow">
        {showHistoricalNotice && (
          <aside className="mx-auto max-w-7xl border-b px-6 py-4 text-sm leading-7 text-muted-foreground">
            {t('historicalPage')}
          </aside>
        )}
        {children}
      </main>
      <footer className="vj-site-footer border-t">
        <div className="mx-auto max-w-7xl px-4 py-10 sm:px-6 lg:px-8">
          <div className="grid grid-cols-1 gap-10 md:grid-cols-[minmax(0,1.2fr)_repeat(3,minmax(0,0.75fr))]">
            <div>
              <div className="mb-5 flex items-center gap-3">
                <div className="vj-mark flex h-8 w-8 items-center justify-center rounded-lg text-xs font-semibold text-white">
                  VJ
                </div>
                <div>
                  <span className="block text-base font-semibold tracking-tight">{brand.siteTitle}</span>
                  <span className="block text-[0.68rem] uppercase tracking-[0.28em] text-muted-foreground">
                    {brand.languageLabel}
                  </span>
                </div>
              </div>
              <p className="max-w-sm text-sm leading-7 text-muted-foreground">
                {brand.footerTagline}
              </p>
            </div>

            {footerGroups.map((group) => (
              <div key={group.title}>
                <h3 className="mb-4 text-xs font-semibold uppercase tracking-[0.24em] text-foreground/90">{group.title}</h3>
                <ul className="space-y-3 text-sm text-muted-foreground">
                  {group.links.map((link) => (
                    <li key={link.href + link.label}>
                      <Link to={link.href} className="transition-colors hover:text-foreground">
                        {link.label}
                      </Link>
                    </li>
                  ))}
                </ul>
              </div>
            ))}
          </div>

          <div className="mt-10 flex flex-wrap justify-between gap-3 border-t pt-6 text-sm text-muted-foreground">
            <p>{t('footer.copyright')}</p>
            <a
              href="https://beian.miit.gov.cn/"
              target="_blank"
              rel="noopener noreferrer"
              lang="zh-CN"
              className="underline underline-offset-4 hover:text-foreground"
            >
              京ICP备15053742号-7
            </a>
          </div>
        </div>
      </footer>
    </div>
  )
}

export default Layout
