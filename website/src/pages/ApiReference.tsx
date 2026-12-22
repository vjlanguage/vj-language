import { ExternalLink } from 'lucide-react'
import type { PublicPage } from '../../content/contracts'
import ActionButtons from '../components/ActionButtons'
import { ContentIcon } from '../components/ContentIcon'
import { section } from '../lib/public-content'

export default function ApiReference({ page }: { page: PublicPage }) {
  const links = section(page, 'documentationLinks', 'actions').actions
  const sources = section(page, 'ownerSources', 'cards')
  const guide = section(page, 'documentationGuide', 'list')
  const topics = section(page, 'documentationTopics', 'group')
  const related = section(page, 'relatedPages', 'actions')

  return (
    <div className="mx-auto max-w-6xl space-y-12 px-6 py-16">
      <header className="space-y-4">
        <h1 className="text-4xl font-semibold tracking-tight sm:text-5xl">{page.hero.title}</h1>
        <p className="text-lg text-muted-foreground">{page.hero.body}</p>
        <ActionButtons actions={page.hero.actions} />
      </header>
      {[sources, ...topics.sections].map(group => {
        if (group.kind !== 'cards') return null
        const cards = group.cards.map(card => ({
          ...card,
          actions: card.actions?.length ? card.actions : links.filter(link => link.id === card.id),
        })).filter(card => card.actions.length)
        if (!cards.length) return null
        return (
          <section key={group.id} className="space-y-4">
            {group.intro && <h2 className="text-2xl font-semibold">{group.intro.title}</h2>}
            {group.intro?.body && <p className="text-muted-foreground">{group.intro.body}</p>}
            <div className="grid gap-4 md:grid-cols-2 xl:grid-cols-3">
              {cards.map(card => (
                <article key={card.id} className="rounded-xl border bg-card p-5">
                  <h3 className="flex items-center gap-3 text-lg font-semibold">
                    <ContentIcon icon={card.icon} className="size-5 text-primary" />
                    {card.title}
                  </h3>
                  <p className="my-3 text-sm text-muted-foreground">{card.body}</p>
                  <ActionButtons actions={card.actions} size="sm" trailing={ExternalLink} />
                </article>
              ))}
            </div>
          </section>
        )
      })}
      <section className="rounded-xl border p-6">
        <h2 className="text-2xl font-semibold">{guide.intro?.title}</h2>
        <p className="mt-2 text-muted-foreground">{guide.intro?.body}</p>
        <ul className="mt-3 list-disc space-y-2 ps-5">
          {guide.items.map((item, index) => <li key={index}>{item}</li>)}
        </ul>
      </section>
      <section className="space-y-3 border-t pt-8">
        <h2 className="text-2xl font-semibold">{related.intro?.title}</h2>
        <p className="text-muted-foreground">{related.intro?.body}</p>
        <ActionButtons actions={related.actions} />
      </section>
    </div>
  )
}
