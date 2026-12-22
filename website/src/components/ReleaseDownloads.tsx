import { Link } from 'react-router-dom'
import { Download } from 'lucide-react'
import type { PublicAsset, PublicRelease, ResolvedAction, Section } from '../../content/contracts'
import { useLocale } from '../lib/public-content'
import { usePublicResource } from '../lib/use-public-resource'
import { SITE_PATHS } from '../lib/site-map'
import { ContentStatus } from './ManagedPage'

function validReleaseDownloads(data: { items: PublicRelease[] }) {
  return Array.isArray(data.items) && data.items.every(item => Array.isArray(item.assets))
}

export function ReleaseAssetLinks({ assets }: { assets: PublicAsset[] }) {
  const locale = useLocale()
  const labels: Record<string, string> = {
    'docs-mcp': locale === 'zh' ? 'VJ 文档 MCP' : 'VJ Documentation MCP',
    'agent-skills': 'VJ Skills',
  }
  return (
    <ul className="mt-3 divide-y rounded-lg border">
      {assets.map(asset => (
        <li key={asset.id}>
          <a href={asset.href} className="flex flex-wrap items-center gap-x-3 gap-y-1 px-4 py-3 text-sm hover:bg-accent/60">
            <Download className="size-4 shrink-0" aria-hidden="true" />
            <span className="wrap-anywhere font-medium">{labels[asset.target ?? ''] ?? asset.filename}</span>
            {asset.target && (
              <span className="wrap-anywhere font-mono text-xs text-muted-foreground">
                {labels[asset.target] ? asset.filename : asset.target}
              </span>
            )}
          </a>
        </li>
      ))}
    </ul>
  )
}

export default function ReleaseDownloads({ content }: { content: Extract<Section<ResolvedAction>, { kind: 'downloads' }> }) {
  const locale = useLocale()
  const { resource, retry } = usePublicResource<{ items: PublicRelease[] }>(`/api/public/downloads/${content.product}?locale=${locale}`, validReleaseDownloads)
  return (
    <section className="mx-auto w-full max-w-6xl px-4 py-12" aria-busy={resource.status === 'loading'}>
      <h2 className="text-3xl font-bold">{content.intro?.title}</h2>
      {content.intro?.body && <p className="mt-3 text-muted-foreground">{content.intro.body}</p>}
      {resource.status === 'ready' ? (
        resource.value.items.length > 0 ? (
          <ul className="mt-6 grid gap-4 lg:grid-cols-2">
            {resource.value.items.map(release => (
              <li key={release.id} className="rounded-xl border bg-card p-5">
                <h3 className="text-xl font-semibold">
                  <Link className="hover:underline" to={`${SITE_PATHS.releases}/${encodeURIComponent(release.slug)}`}>{release.title}</Link>
                </h3>
                <p className="mt-1 text-sm text-muted-foreground">{release.version}</p>
                <ReleaseAssetLinks assets={release.assets} />
              </li>
            ))}
          </ul>
        ) : <p className="mt-4 text-sm text-muted-foreground">{content.emptyLabel}</p>
      ) : <ContentStatus status={resource.status} retry={retry} />}
    </section>
  )
}
