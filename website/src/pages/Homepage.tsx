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
                <svg
                    viewBox="0 0 460 400"
                    className="vj-plot"
                    aria-hidden="true"
                >
                    <defs>
                        <pattern
                            id="plot-grid"
                            width="20"
                            height="20"
                            patternUnits="userSpaceOnUse"
                        >
                            <path
                                d="M20 0H0V20"
                                fill="none"
                                stroke="#ffffff"
                                strokeOpacity=".14"
                            />
                        </pattern>
                    </defs>
                    <rect width="460" height="400" fill="url(#plot-grid)" />
                    <g fill="none" strokeLinejoin="round">
                        {Array.from({ length: 19 }, (_, i) => (
                            <path
                                key={i}
                                transform={`translate(${i * 2.5} ${-i * 3})`}
                                d="M40 160L125 340 210 160 M245 160H367V274C367 360 252 362 239 288"
                                stroke={i === 18 ? '#fff' : '#ec4899'}
                                strokeWidth={i === 18 ? 4 : 1.5}
                            />
                        ))}
                    </g>
                    <path
                        d="M20 40h40M40 20v40M400 360h40M420 340v40"
                        stroke="white"
                    />
                </svg>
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
