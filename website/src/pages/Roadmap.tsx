import { Flag, GitBranch } from 'lucide-react'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

export default function Roadmap({ page }: { page: PublicPage }) {
  const vision = section(page, 'vision', 'prose')
  const timeline = section(page, 'timeline', 'group')
  const community = section(page, 'community', 'prose')

  return (
    <article className="mx-auto w-full max-w-6xl px-5 py-12 sm:px-8 sm:py-20">
      <header className="max-w-4xl">
        <p className="mb-4 font-mono text-sm font-semibold text-primary">{page.hero.eyebrow}</p>
        <h1 className="text-4xl font-semibold tracking-tight sm:text-6xl">{page.hero.title}</h1>
        <p className="mt-5 max-w-3xl text-lg leading-relaxed text-muted-foreground">{page.hero.body}</p>
      </header>

      <section className="mt-10 rounded-2xl border border-primary/30 bg-primary/5 p-6 sm:p-8">
        <GitBranch className="mb-4 size-6 text-primary" aria-hidden="true" />
        <h2 className="text-2xl font-semibold">{vision.intro?.title}</h2>
        {vision.paragraphs.map((paragraph, index) => <p key={index} className="mt-3 max-w-4xl leading-relaxed text-muted-foreground">{paragraph}</p>)}
      </section>

      <ol className="ml-2 mt-12 space-y-12 border-s border-primary/40 ps-6 sm:ml-4 sm:ps-10">
        {timeline.sections.map(milestone => {
          if (milestone.kind !== 'group') return null
          const annualPlans = section(milestone, 'annualPlans', 'cards')
          return (
            <li key={milestone.id} id={milestone.id} className="relative scroll-mt-28">
              <span aria-hidden="true" className="absolute start-[-2.15rem] top-1 flex size-5 items-center justify-center rounded-full border border-primary bg-background sm:start-[-3.15rem]">
                <span className="size-2 rounded-full bg-primary" />
              </span>
              <p className="font-mono text-sm font-semibold text-primary">{milestone.intro?.eyebrow}</p>
              <h2 className="mt-2 text-2xl font-semibold sm:text-3xl">{milestone.intro?.title}</h2>
              <ol className="mt-5 grid gap-4 lg:grid-cols-2">
                {annualPlans.cards.map(year => (
                  <li key={year.id} className="rounded-xl border bg-card p-5 sm:p-6">
                    <p className="font-mono text-sm text-primary">{year.label}</p>
                    <h3 className="mt-2 text-lg font-semibold">{year.title}</h3>
                    <ul className="mt-4 list-disc space-y-2 ps-5 text-sm leading-relaxed text-muted-foreground">
                      {year.items?.map((task, index) => <li key={index}>{task}</li>)}
                    </ul>
                    <p className="mt-5 border-t pt-4 text-sm leading-relaxed">
                      <strong className="mb-1 block">{timeline.fields?.outcomeLabel}</strong>
                      {year.body}
                    </p>
                  </li>
                ))}
              </ol>
              <div className="mt-4 flex gap-3 rounded-lg bg-muted/50 p-4">
                <Flag className="mt-0.5 size-4 shrink-0 text-primary" aria-hidden="true" />
                <p className="text-sm leading-relaxed">
                  <strong className="mb-1 block">{timeline.fields?.milestoneLabel}</strong>
                  {milestone.intro?.body}
                </p>
              </div>
            </li>
          )
        })}
      </ol>

      <section className="mt-14 border-t pt-8">
        <h2 className="text-2xl font-semibold">{community.intro?.title}</h2>
        {community.paragraphs.map((paragraph, index) => <p key={index} className="mt-3 max-w-4xl leading-relaxed text-muted-foreground">{paragraph}</p>)}
      </section>
    </article>
  )
}
