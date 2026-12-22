import ActionButtons from '../components/ActionButtons'
import ReleaseDownloads from '../components/ReleaseDownloads'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

export default function VscodeVJPage({ page }: { page: PublicPage }) {
  return (
    <>
      <header className="mx-auto max-w-6xl space-y-4 px-6 py-12">
        <h1 className="text-4xl font-semibold tracking-tight">{page.hero.title}</h1>
        <p className="max-w-2xl text-lg text-muted-foreground">{page.hero.body}</p>
        <ActionButtons actions={page.hero.actions} />
      </header>
      <ReleaseDownloads content={section(page, 'downloads', 'downloads')} />
    </>
  )
}
