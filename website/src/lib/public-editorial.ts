import type { Locale, PublicAsset } from '../../content/contracts'
import { SITE_PATHS } from './site-map'

export const editorialCollections = {
  posts: { apiPath: '/api/public/posts', pagePath: SITE_PATHS.blog },
  releases: { apiPath: '/api/public/releases', pagePath: SITE_PATHS.releases },
}

export type EditorialCollection = keyof typeof editorialCollections

export function editorialPath(collection: EditorialCollection, locale: Locale, slug?: string) {
  const { apiPath } = editorialCollections[collection]
  const entry = slug === undefined ? apiPath : `${apiPath}/${encodeURIComponent(slug)}`
  return `${entry}?locale=${locale}`
}

export interface EditorialSummary {
  slug: string
  title: string
  summary: string
  publishedAt: string
  version?: string
}

export interface EditorialEntry extends EditorialSummary {
  bodyHtml: string
  assets?: PublicAsset[]
}
