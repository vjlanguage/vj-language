import { Download } from 'lucide-react'
import type { PublicPage, PublicRelease } from '../../content/contracts'
import { ContentStatus } from '../components/ManagedPage'
import ActionButtons from '../components/ActionButtons'
import { ContentIcon } from '../components/ContentIcon'
import { Button } from '../components/ui/button'
import { toolchainDownloadsPath, validReleaseDownloads } from '../lib/agent-downloads'
import { section } from '../lib/public-content'
import { usePublicResource } from '../lib/use-public-resource'

export default function AgentTools({ page }: { page: PublicPage }) {
  const tools = section(page, 'agentDownloads', 'cards')
  const { resource, retry } = usePublicResource<{ items: PublicRelease[] }>(
    toolchainDownloadsPath(page.locale), validReleaseDownloads,
  )

  return (
    <section className="mx-auto max-w-6xl px-6 py-14 sm:py-20" aria-busy={resource.status === 'loading'}>
      <h1 className="text-4xl font-semibold tracking-tight sm:text-5xl">{page.hero.title}</h1>
      {page.hero.body && <p className="mt-4 text-muted-foreground">{page.hero.body}</p>}
      <div className="mt-8 grid gap-5 md:grid-cols-2">
        {tools.cards.map(tool => {
          const target = tool.fields?.releaseTarget
          const asset = target && resource.status === 'ready'
            ? resource.value.items.flatMap(release => release.assets).find(item => item.target === target)
            : undefined
          const actions = tool.actions?.filter(action => action.href)
          return (
            <article key={tool.id} className="flex flex-col items-start rounded-xl border bg-card p-6 sm:p-8">
              <ContentIcon icon={tool.icon} className="size-6 text-primary" />
              <h2 className="mt-4 text-2xl font-semibold">{tool.title}</h2>
              <p className="mb-6 mt-2 leading-7 text-muted-foreground">{tool.body}</p>
              {asset ? (
                <div className="mt-auto w-full space-y-3">
                  <p className="wrap-anywhere font-mono text-xs text-muted-foreground">{asset.filename}</p>
                  <Button asChild>
                    <a href={asset.href} aria-label={`${tools.fields?.downloadLabel} ${tool.title}`}>
                      <Download className="size-4" aria-hidden="true" />
                      {tools.fields?.downloadLabel}
                    </a>
                  </Button>
                </div>
              ) : !actions?.length && resource.status === 'ready' && (
                <p className="mt-auto text-sm text-muted-foreground">{tools.fields?.emptyLabel}</p>
              )}
              <ActionButtons actions={actions} />
            </article>
          )
        })}
      </div>
      {resource.status !== 'ready' && <ContentStatus status={resource.status} retry={retry} />}
    </section>
  )
}
