import type { PublicPage } from '../../content/contracts'
import ManagedLink from '../components/ManagedLink'
import { section } from '../lib/public-content'

export default function Homepage({ page }: { page: PublicPage }) {
  const priorities = section(page, 'priorities', 'cards')
  const scope = section(page, 'scope', 'prose')

  return (
    <section className="mx-auto max-w-5xl space-y-8 px-6 py-16">
      {page.hero.eyebrow && <p className="text-sm font-semibold uppercase tracking-wider text-muted-foreground">{page.hero.eyebrow}</p>}
      <h1 className="text-4xl font-semibold tracking-tight">{page.hero.title}</h1>
      <p className="max-w-3xl text-lg leading-8">{page.hero.body}</p>
      <div className="grid gap-6 md:grid-cols-2">
        {priorities.cards.map(card => (
          <article key={card.id} className="space-y-3 rounded-xl border p-6">
            <h2 className="text-xl font-semibold">{card.title}</h2>
            <p>{card.body}</p>
          </article>
        ))}
      </div>
      {scope.paragraphs.map((paragraph, index) => <p key={index}>{paragraph}</p>)}
      <div className="flex flex-wrap gap-6">
        {page.hero.actions?.map(action => <ManagedLink key={action.id} action={action} className="underline" />)}
      </div>
    </section>
  )
}
