import React from 'react'
import { Link, useLocation } from 'react-router-dom'
import Navigation from './Navigation'
import { useTranslation } from 'react-i18next'
import { getBrandContent } from '../lib/brand'
import { getFooterGroups } from '../lib/site-map'

interface LayoutProps {
  children: React.ReactNode
}

const Layout: React.FC<LayoutProps> = ({ children }) => {
  const { i18n } = useTranslation()
  const { pathname } = useLocation()
  const currentPath = pathname.replace(/\/+$/, '') || '/'
  const historicalPage = currentPath !== '/' && currentPath !== '/roadmap'
  const brand = getBrandContent(i18n.language)
  const footerGroups = getFooterGroups(i18n.language)

  return (
    <div className="min-h-screen bg-background antialiased">
      <Navigation />
      <main className="relative">
        {historicalPage && (
          <aside aria-label="Historical page scope" className="mx-auto max-w-7xl border-b px-6 py-6 text-sm leading-7">
            <strong>Historical product page.</strong> The content below retains earlier implementation, example, and release scope. Present-tense feature, installation, version, and stage claims are historical and have not been requalified for the current direction. Read the <Link className="underline" to="/">current product direction</Link> and <Link className="underline" to="/roadmap">development priorities</Link> before using these records.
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
                      {link.href.startsWith('http') ? (
                        <a
                          href={link.href}
                          target="_blank"
                          rel="noopener noreferrer"
                          className="transition-colors hover:text-foreground"
                        >
                          {link.label}
                        </a>
                      ) : (
                        <Link to={link.href} className="transition-colors hover:text-foreground">
                          {link.label}
                        </Link>
                      )}
                    </li>
                  ))}
                </ul>
              </div>
            ))}
          </div>
          
          <div className="mt-10 border-t pt-6">
            <div className="flex flex-col items-start justify-between gap-4 sm:flex-row sm:items-center">
              <p className="text-sm text-muted-foreground">
                © 2026 VJ Language. Open source under Apache License 2.0.
              </p>
              <div className="flex items-center space-x-4">
                <span className="text-sm text-muted-foreground">
                  {i18n.language.startsWith('zh')
                    ? '以真实产品状态为准'
                    : 'Shaped by real product state'}
                </span>
              </div>
            </div>
          </div>
        </div>
      </footer>
    </div>
  )
}

export default Layout
