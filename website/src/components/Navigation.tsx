import { useState } from 'react'
import { Link } from 'react-router-dom'
import { Menu, X, Bot, Download, BookOpen, Code, FileText, Github, Rss } from 'lucide-react'
import type { PublicSite, ResolvedAction } from '../../content/contracts'
import { Button } from './ui/button'
import LanguageSwitcher from './LanguageSwitcher'
import ThemeToggle from './ThemeToggle'
import ManagedLink from './ManagedLink'

const routeIcons = {
  'getting-started': BookOpen,
  download: Download,
  releases: FileText,
  blog: Rss,
  'agent-tools': Bot,
}

function icon(action: ResolvedAction) {
  return action.target.kind === 'route'
    ? routeIcons[action.target.routeId as keyof typeof routeIcons] ?? Code
    : Code
}

export default function Navigation({ site }: { site: PublicSite }) {
  const [menuOpen, setMenuOpen] = useState(false)
  const closeMenu = () => setMenuOpen(false)
  const navigationItems = site.navigation.filter(action => action.href)
  const headerLinks = site.headerLinks.filter(action => action.href)

  return (
    <header className="vj-site-header sticky top-0 z-50 w-full border-b backdrop-blur">
      <div className="mx-auto max-w-7xl px-4 sm:px-6 lg:px-8">
        <div className="flex min-h-[4.75rem] items-center justify-between gap-4 xl:gap-6">
          <Link onClick={closeMenu} to="/" title={site.tagline} className="flex min-w-0 items-center gap-3 xl:gap-4">
            <div className="vj-mark flex h-10 w-10 shrink-0 items-center justify-center rounded-xl text-sm font-semibold text-white">VJ</div>
            <div className="min-w-0 space-y-0.5">
              <span className="vj-brand-lockup block truncate text-lg font-semibold tracking-tight">{site.siteName}</span>
              <span className="block truncate text-[0.68rem] uppercase tracking-[0.2em] text-muted-foreground xl:tracking-[0.08em]">
                {site.languageLabel}
              </span>
            </div>
          </Link>

          <nav className="hidden min-w-0 flex-wrap items-center justify-center gap-x-4 gap-y-2 py-2 xl:flex">
            {navigationItems.map(item => {
              const Icon = icon(item)
              return (
                <ManagedLink key={item.id} action={item} className="vj-nav-link flex items-center gap-1.5 text-xs font-medium tracking-normal text-muted-foreground transition-colors hover:text-foreground xl:gap-1.5">
                  <Icon className="w-4 h-4" aria-hidden="true" />
                  <span>{item.label}</span>
                </ManagedLink>
              )
            })}
          </nav>

          <div className="hidden shrink-0 items-center gap-3 xl:flex">
            {headerLinks.map(link => (
              <Button key={link.id} variant="ghost" size="sm" asChild>
                <ManagedLink action={link} title={link.label} aria-label={link.label}>
                  <Github className="w-4 h-4" aria-hidden="true" />
                </ManagedLink>
              </Button>
            ))}
            <LanguageSwitcher label={site.menuLabels.language} />
            <ThemeToggle label={site.menuLabels.theme} />
            <Button variant="gradient" size="sm" className="xl:min-w-[10rem]" asChild>
              <ManagedLink action={site.primaryAction} />
            </Button>
          </div>

          <Button variant="ghost" size="sm" className="xl:hidden"
            aria-label={menuOpen ? site.menuLabels.close : site.menuLabels.open}
            aria-expanded={menuOpen} onClick={() => setMenuOpen(!menuOpen)}>
            {menuOpen ? <X className="w-5 h-5" /> : <Menu className="w-5 h-5" />}
          </Button>
        </div>

        {menuOpen && (
          <div className="xl:hidden">
            <div className="vj-mobile-nav space-y-1 border-t px-2 pb-4 pt-3">
              {navigationItems.map(item => {
                const Icon = icon(item)
                return (
                  <ManagedLink key={item.id} action={item} onClick={closeMenu}
                    className="flex items-center space-x-2 rounded-lg px-3 py-3 text-sm font-medium uppercase tracking-[0.18em] text-muted-foreground transition-colors hover:bg-accent/60 hover:text-foreground">
                    <Icon className="w-5 h-5" aria-hidden="true" />
                    <span>{item.label}</span>
                  </ManagedLink>
                )
              })}
              <div className="flex items-center justify-between space-x-2 px-3 py-2">
                {headerLinks.map(link => (
                  <Button key={link.id} variant="ghost" size="sm" className="flex-1" asChild>
                    <ManagedLink action={link} onClick={closeMenu}>
                      <Github className="w-4 h-4 mr-2" aria-hidden="true" />
                      {link.label}
                    </ManagedLink>
                  </Button>
                ))}
                <div className="flex items-center space-x-2">
                  <LanguageSwitcher label={site.menuLabels.language} />
                  <ThemeToggle label={site.menuLabels.theme} />
                </div>
              </div>
              <div className="px-3 pt-1">
                <Button variant="gradient" size="sm" className="w-full" asChild>
                  <ManagedLink action={site.primaryAction} onClick={closeMenu} />
                </Button>
              </div>
            </div>
          </div>
        )}
      </div>
    </header>
  )
}
