import type { PublicPage } from '../../content/contracts'
import ActionButtons from '../components/ActionButtons'
import { ContentIcon } from '../components/ContentIcon'

export default function CustomPage({ page }: { page: PublicPage }) {
  return (
    <article className="mx-auto max-w-5xl space-y-10 px-6 py-14">
      <header className="space-y-4">
        {page.hero.eyebrow && <p className="text-sm text-primary">{page.hero.eyebrow}</p>}
        <h1 className="text-4xl font-semibold tracking-tight sm:text-5xl">{page.hero.title}</h1>
        {page.hero.body && <p className="whitespace-pre-line text-lg text-muted-foreground">{page.hero.body}</p>}
        <ActionButtons actions={page.hero.actions} />
      </header>
      {page.sections.map(block => (
        <section key={block.id} id={block.id} className="space-y-4 border-t pt-6">
          {block.intro?.title && <h2 className="text-2xl font-semibold">{block.intro.title}</h2>}
          {block.intro?.body && <p className="whitespace-pre-line text-muted-foreground">{block.intro.body}</p>}
          <ActionButtons actions={block.intro?.actions} />
          {block.kind === 'prose' && block.paragraphs.map((paragraph, index) => (
            <p key={index} className="whitespace-pre-line leading-relaxed">{paragraph}</p>
          ))}
          {block.kind === 'cards' && <div className="grid gap-4 sm:grid-cols-2">
            {block.cards.map(card => <article key={card.id} className="space-y-3 rounded-xl border bg-card p-5">
              <ContentIcon icon={card.icon} className="size-5 text-primary" />
              <h3 className="font-semibold">{card.title}</h3>
              <p className="whitespace-pre-line text-muted-foreground">{card.body}</p>
              <ActionButtons actions={card.actions} />
            </article>)}
          </div>}
          {block.kind === 'actions' && <ActionButtons actions={block.actions} />}
          {block.kind === 'list' && (block.ordered ? (
            <ol className="list-decimal space-y-2 ps-5">{block.items.map((item, index) => <li key={index}>{item}</li>)}</ol>
          ) : (
            <ul className="list-disc space-y-2 ps-5">{block.items.map((item, index) => <li key={index}>{item}</li>)}</ul>
          ))}
          {block.kind === 'code' && block.snippets.map((snippet, index) => (
            <pre key={snippet.id ?? index} className="overflow-auto rounded-lg border bg-muted p-4"><code>{snippet.code}</code></pre>
          ))}
        </section>
      ))}
    </article>
  )
}
