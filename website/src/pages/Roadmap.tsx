import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

export default function Roadmap({ page }: { page: PublicPage }) {
  const priorities = section(page, 'priorities', 'list')
  const review = section(page, 'review', 'list')
  const closing = section(page, 'closing', 'prose')

  return (
    <section className="mx-auto max-w-5xl space-y-8 px-6 py-16">
      <h1 className="text-4xl font-semibold tracking-tight">{page.hero.title}</h1>
      <p>{page.hero.body}</p>
      <ol className="list-decimal space-y-4 pl-6">
        {priorities.items.map((item, index) => <li key={index}>{item}</li>)}
      </ol>
      <h2 className="text-2xl font-semibold">{review.intro?.title}</h2>
      <ul className="list-disc space-y-3 pl-6">
        {review.items.map((item, index) => <li key={index}>{item}</li>)}
      </ul>
      {closing.paragraphs.map((paragraph, index) => <p key={index}>{paragraph}</p>)}
    </section>
  )
}
