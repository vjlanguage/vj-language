import { useContext, createContext } from 'react'
import { useTranslation } from 'react-i18next'
import type { Locale, PublicPage, PublicSite, Section, ResolvedAction } from '../../content/contracts'

export const SiteContext = createContext<PublicSite | null>(null)
export const useSite = () => useContext(SiteContext)

export function useLocale(): Locale {
  return useTranslation().i18n.resolvedLanguage === 'zh' ? 'zh' : 'en'
}

type PublicSection = Section<ResolvedAction>
type SectionKind = PublicSection['kind']
type SectionOf<K extends SectionKind> = Extract<PublicSection, { kind: K extends 'cards' | 'facts' | 'steps' ? 'cards' | 'facts' | 'steps' : K }>

export function section<K extends SectionKind>(page: PublicPage | { sections: PublicSection[] }, id: string, kind: K): SectionOf<K> {
  const entry = page.sections.find(item => item.id === id)
  if (entry?.kind !== kind) throw new Error(`Invalid page section: ${id}`)
  return entry as SectionOf<K>
}

export function placement(actions: ResolvedAction[] | undefined, id: string) {
  return actions?.find(action => action.id === id)
}
