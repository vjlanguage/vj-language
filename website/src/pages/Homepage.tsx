import ExternalEntry from '../components/ExternalEntry'
import { Link } from 'react-router-dom'

export default function Homepage() {
  return (
    <section className="mx-auto max-w-5xl space-y-8 px-6 py-16">
      <p className="text-sm font-semibold uppercase tracking-wider text-muted-foreground">VJ Language · Direction accepted October 2, 2026</p>
      <h1 className="text-4xl font-semibold tracking-tight">Built for agents developing backend services and automation tools</h1>
      <p className="max-w-3xl text-lg leading-8">VJ is being developed to help AI agents understand, modify, verify, and deliver programs reliably, with code people can review.</p>
      <div className="grid gap-6 md:grid-cols-2">
        <article className="space-y-3 rounded-xl border p-6">
          <h2 className="text-xl font-semibold">Foundations first</h2>
          <p>Values and sharing, errors, task lifecycle, and resource release come before ecosystem expansion. Real backend and automation tasks will validate these contracts.</p>
        </article>
        <article className="space-y-3 rounded-xl border p-6">
          <h2 className="text-xl font-semibold">A bounded core with room to grow</h2>
          <p>Packages and independent platforms can build on public interfaces. Performance work includes feedback speed, startup, deployment, and runtime stability.</p>
        </article>
      </div>
      <p>This is the product direction, not a claim of complete language support or release readiness. Earlier product pages retain historical examples and release records under their original scope.</p>
      <div className="flex flex-wrap gap-6">
        <ExternalEntry className="underline" href="https://github.com/vjlanguage/vj">Browse the repository</ExternalEntry>
        <Link className="underline" to="/roadmap">Read the development priorities</Link>
      </div>
    </section>
  )
}
