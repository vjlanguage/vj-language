import Flux from '../components/Flux'
import type { PublicPage } from '../../content/contracts'
import ManagedLink from '../components/ManagedLink'
import { section } from '../lib/public-content'

export default function Homepage({ page }: { page: PublicPage }) {
    const priorities = section(page, 'priorities', 'cards')
    const scope = section(page, 'scope', 'prose')

    return (
        <div className="vj-homepage">
            <section className="vj-home-hero vj-grid-lines">
                <div className="vj-home-hero-copy">
                    {page.hero.eyebrow && (
                        <p className="vj-kicker">{page.hero.eyebrow}</p>
                    )}
                    <h1 className="vj-display">{page.hero.title}</h1>
                    <p className="vj-home-lede">{page.hero.body}</p>
                    <div className="vj-home-actions">
                        {page.hero.actions?.map((action, index) => (
                            <ManagedLink
                                key={action.id}
                                action={action}
                                className={
                                    index === 0
                                        ? 'vj-home-primary'
                                        : 'vj-home-secondary'
                                }
                            />
                        ))}
                    </div>
                </div>
                <Flux />
            </section>
            <section className="vj-home-priorities">
                {priorities.cards.map((card, index) => (
                    <article key={card.id} className="vj-priority-row">
                        <span className="vj-priority-number">0{index + 1}</span>
                        <h2>{card.title}</h2>
                        <p>{card.body}</p>
                    </article>
                ))}
            </section>

            {scope.paragraphs.length > 0 && (
                <section className="vj-home-manifesto">
                    <div>
                        {scope.paragraphs.map((paragraph, index) => (
                            <p key={index}>{paragraph}</p>
                        ))}
                    </div>
                </section>
            )}
        </div>
    )
}
