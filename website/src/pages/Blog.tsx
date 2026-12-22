import { EditorialFeed } from '../components/Editorial'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

export default function Blog({ page }: { page: PublicPage }) {
  const feed = section(page, 'feed', 'feed')
  return <EditorialFeed collection="posts" emptyLabel={feed.emptyLabel} />
}
