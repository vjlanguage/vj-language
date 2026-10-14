import { useEffect } from 'react'

interface PageMetadataProps {
  canonicalPath?: string
  description: string
  ogType?: 'article' | 'website'
  title: string
}

const DEFAULT_TITLE = 'VJ Language'
const DEFAULT_DESCRIPTION =
  'A public site aligned to the real VJ language, vscode-vj, and vjblog product state.'

function upsertMeta(selector: string, attributeName: 'name' | 'property', attributeValue: string, content: string) {
  let element = document.head.querySelector<HTMLMetaElement>(selector)
  if (!element) {
    element = document.createElement('meta')
    element.setAttribute(attributeName, attributeValue)
    document.head.appendChild(element)
  }
  element.setAttribute('content', content)
}

function upsertCanonicalLink(href: string) {
  let element = document.head.querySelector<HTMLLinkElement>('link[rel="canonical"]')
  if (!element) {
    element = document.createElement('link')
    element.setAttribute('rel', 'canonical')
    document.head.appendChild(element)
  }
  element.setAttribute('href', href)
}

function absoluteUrl(path: string) {
  const base = window.location.origin.replace(/\/$/, '')
  const normalizedPath = path.startsWith('/') ? path : `/${path}`
  return `${base}${normalizedPath}`
}

export default function PageMetadata({
  canonicalPath,
  description,
  ogType = 'website',
  title,
}: PageMetadataProps) {
  useEffect(() => {
    document.title = title

    upsertMeta('meta[name="description"]', 'name', 'description', description)
    upsertMeta('meta[property="og:title"]', 'property', 'og:title', title)
    upsertMeta('meta[property="og:description"]', 'property', 'og:description', description)
    upsertMeta('meta[property="og:type"]', 'property', 'og:type', ogType)
    upsertMeta('meta[property="og:site_name"]', 'property', 'og:site_name', 'VJ Language')
    upsertMeta('meta[name="twitter:card"]', 'name', 'twitter:card', 'summary')
    upsertMeta('meta[name="twitter:title"]', 'name', 'twitter:title', title)
    upsertMeta('meta[name="twitter:description"]', 'name', 'twitter:description', description)

    if (canonicalPath) {
      const canonicalUrl = absoluteUrl(canonicalPath)
      upsertCanonicalLink(canonicalUrl)
      upsertMeta('meta[property="og:url"]', 'property', 'og:url', canonicalUrl)
    }

    return () => {
      document.title = DEFAULT_TITLE
      upsertMeta('meta[name="description"]', 'name', 'description', DEFAULT_DESCRIPTION)
    }
  }, [canonicalPath, description, ogType, title])

  return null
}
