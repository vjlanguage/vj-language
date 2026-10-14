import React from 'react'
import { Link } from 'react-router-dom'
import { Menu, X, Github, Download, BookOpen, Code, FileText } from 'lucide-react'
import { useTranslation } from 'react-i18next'
import { Button } from './ui/button'
import { cn } from '@/lib/utils'
import LanguageSwitcher from './LanguageSwitcher'
import ThemeToggle from './ThemeToggle'
import { getBrandContent } from '../lib/brand'
import { getPrimaryNavigation } from '../lib/site-map'

interface NavigationProps {
  className?: string
}

const Navigation: React.FC<NavigationProps> = ({ className }) => {
  const [isOpen, setIsOpen] = React.useState(false)
  const { t, i18n } = useTranslation()
  const brand = getBrandContent(i18n.language)

  const navigationItems = getPrimaryNavigation(i18n.language).map((item) => {
    switch (item.href) {
      case '/getting-started':
        return { ...item, icon: BookOpen }
      case '/download':
        return { ...item, icon: Download }
      case '/releases':
        return { ...item, icon: FileText }
      default:
        return { ...item, icon: Code }
    }
  })

  return (
    <header className={cn(
      'vj-site-header sticky top-0 z-50 w-full border-b backdrop-blur',
      className
    )}>
      <div className="mx-auto max-w-7xl px-4 sm:px-6 lg:px-8">
        <div className="flex min-h-[4.75rem] items-center justify-between gap-6">
          <Link to="/" className="flex items-center gap-4">
            <div className="vj-mark flex h-10 w-10 items-center justify-center rounded-xl text-sm font-semibold text-white">
              VJ
            </div>
            <div className="space-y-0.5">
              <span className="vj-brand-lockup block text-lg font-semibold tracking-tight">{brand.siteTitle}</span>
              <span className="block text-[0.68rem] uppercase tracking-[0.32em] text-muted-foreground">
                {brand.languageLabel}
              </span>
            </div>
          </Link>

          <nav className="hidden items-center gap-5 md:flex">
            {navigationItems.map((item) => {
              const Icon = item.icon
              return (
                <Link
                  key={item.href}
                  to={item.href}
                  className="vj-nav-link flex items-center gap-2 text-xs font-medium uppercase tracking-[0.22em] text-muted-foreground transition-colors hover:text-foreground"
                >
                  <Icon className="w-4 h-4" />
                  <span>{item.label}</span>
                </Link>
              )
            })}
          </nav>

          <div className="hidden items-center gap-3 md:flex">
            <Button variant="ghost" size="sm" asChild>
              <a href="https://github.com/vjlanguage/vj" target="_blank" rel="noopener noreferrer">
                <Github className="w-4 h-4" />
              </a>
            </Button>
            <LanguageSwitcher />
            <ThemeToggle />
            <Button variant="gradient" size="sm" className="min-w-[10rem]" asChild>
              <Link to="/getting-started">
                {brand.heroPrimaryCta}
              </Link>
            </Button>
          </div>

          <Button
            variant="ghost"
            size="sm"
            className="md:hidden"
            onClick={() => setIsOpen(!isOpen)}
          >
            {isOpen ? <X className="w-5 h-5" /> : <Menu className="w-5 h-5" />}
          </Button>
        </div>

        {isOpen && (
          <div className="md:hidden">
            <div className="vj-mobile-nav space-y-1 border-t px-2 pb-4 pt-3">
              {navigationItems.map((item) => {
                const Icon = item.icon
                return (
                  <Link
                    key={item.href}
                    to={item.href}
                    className="flex items-center space-x-2 rounded-lg px-3 py-3 text-sm font-medium uppercase tracking-[0.18em] text-muted-foreground transition-colors hover:bg-accent/60 hover:text-foreground"
                    onClick={() => setIsOpen(false)}
                  >
                    <Icon className="w-5 h-5" />
                    <span>{item.label}</span>
                  </Link>
                )
              })}
              <div className="flex items-center justify-between space-x-2 px-3 py-2">
                <Button variant="ghost" size="sm" className="flex-1" asChild>
                  <a href="https://github.com/vjlanguage/vj" target="_blank" rel="noopener noreferrer">
                    <Github className="w-4 h-4 mr-2" />
                    {t('nav.github')}
                  </a>
                </Button>
                <div className="flex items-center space-x-2">
                  <LanguageSwitcher />
                  <ThemeToggle />
                </div>
              </div>
              <div className="px-3 pt-1">
                <Button variant="gradient" size="sm" className="w-full" asChild>
                  <Link to="/getting-started">
                    {brand.heroPrimaryCta}
                  </Link>
                </Button>
              </div>
            </div>
          </div>
        )}
      </div>
    </header>
  )
}

export default Navigation
