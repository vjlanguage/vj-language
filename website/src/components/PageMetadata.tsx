import { useEffect } from 'react'

interface PageMetadataProps {
  canonicalPath?: string
  description: string
  ogType?: 'article' | 'website'
  title: string
  siteName?: string
}

function upsertMeta(selector: string, attributeName: 'name' | 'property', attributeValue: string, content: string) {
  const existing = document.head.querySelector<HTMLMetaElement>(selector)
  const element = existing ?? document.createElement('meta')
  const originalContent = element.content
  if (!existing) {
    element.setAttribute(attributeName, attributeValue)
    document.head.appendChild(element)
  }
  element.content = content
  return () => {
    if (existing) element.content = originalContent
    else element.remove()
  }
}

function upsertCanonicalLink(href: string) {
  const existing = document.head.querySelector<HTMLLinkElement>('link[rel="canonical"]')
  const element = existing ?? document.createElement('link')
  const originalHref = element.href
  if (!existing) {
    element.rel = 'canonical'
    document.head.appendChild(element)
  }
  element.href = href
  return () => {
    if (existing) element.href = originalHref
    else element.remove()
  }
}

function absoluteUrl(path: string) {
  const base = new URL(import.meta.env.BASE_URL, window.location.origin)
  return new URL(path.replace(/^\//, ''), base).href
}

export default function PageMetadata({
  canonicalPath,
  description,
  ogType = 'website',
  title,
  siteName,
}: PageMetadataProps) {
  useEffect(() => {
    const originalTitle = document.title
    document.title = title

    const restore = [
      upsertMeta('meta[name="description"]', 'name', 'description', description),
      upsertMeta('meta[property="og:title"]', 'property', 'og:title', title),
      upsertMeta('meta[property="og:description"]', 'property', 'og:description', description),
      upsertMeta('meta[property="og:type"]', 'property', 'og:type', ogType),
      upsertMeta('meta[name="twitter:card"]', 'name', 'twitter:card', 'summary'),
      upsertMeta('meta[name="twitter:title"]', 'name', 'twitter:title', title),
      upsertMeta('meta[name="twitter:description"]', 'name', 'twitter:description', description),
    ]

    if (siteName) restore.push(upsertMeta('meta[property="og:site_name"]', 'property', 'og:site_name', siteName))

    if (canonicalPath) {
      const canonicalUrl = absoluteUrl(canonicalPath)
      restore.push(upsertCanonicalLink(canonicalUrl))
      restore.push(upsertMeta('meta[property="og:url"]', 'property', 'og:url', canonicalUrl))
    }

    return () => {
      document.title = originalTitle
      restore.forEach((reset) => reset())
    }
  }, [canonicalPath, description, ogType, siteName, title])

  return null
}
