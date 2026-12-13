import AnimatedSection from '../components/AnimatedSection'
import CodeBlock from '../components/CodeBlock'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

import { ContentIcon } from '../components/ContentIcon'

export default function Features({ page }: { page: PublicPage }) {
    const core = section(page, 'core', 'group')
    const coreFeatures = section(core, 'coreFeatures', 'cards').cards
    const advanced = section(page, 'advanced', 'group')
    const advancedFeatures = section(
        advanced,
        'advancedFeatures',
        'cards',
    ).cards
    const performance = section(page, 'performance', 'group')
    const unicode = section(page, 'unicode', 'group')
    const performanceSnippets = section(performance, 'snippets', 'code')
    const unicodeSnippets = section(unicode, 'snippets', 'code')
    const metrics = section(performance, 'metrics', 'list').items
    const properties = section(unicode, 'properties', 'list').items

    return (
        <div className="vj-features-page">
            <header className="vj-features-hero vj-grid-lines">
                <div>
                    <h1 className="vj-display">{page.hero.title}</h1>
                    <p>{page.hero.body}</p>
                </div>
                <aside className="vj-feature-index">
                    <span>VJ</span>
                    <b>01—04</b>
                </aside>
            </header>

            <section className="vj-feature-section vj-core-section">
                <div className="vj-feature-heading">
                    <span className="vj-kicker">01</span>
                    <div>
                        <h2>{core.intro?.title}</h2>
                        <p>{core.fields?.description}</p>
                    </div>
                </div>
                <div className="vj-capability-list">
                    {coreFeatures.map((feature, index) => (
                        <article key={feature.id} className="vj-capability-row">
                            <span className="vj-capability-index">
                                0{index + 1}
                            </span>
                            <div>
                                <h3>{feature.title}</h3>
                                <p>{feature.body}</p>
                            </div>
                            <div className="vj-capability-tags">
                                {feature.badges?.map((badge) => (
                                    <span key={badge}>{badge}</span>
                                ))}
                            </div>
                            <span
                                className="vj-capability-glyph"
                                aria-hidden="true"
                            >
                                <ContentIcon icon={feature.icon} />
                            </span>
                        </article>
                    ))}
                </div>
            </section>

            <section className="vj-feature-section vj-advanced-section">
                <div className="vj-feature-heading">
                    <span className="vj-kicker">02</span>
                    <div>
                        <h2>{advanced.intro?.title}</h2>
                        <p>{advanced.fields?.description}</p>
                    </div>
                </div>
                <div className="vj-advanced-grid">
                    {advancedFeatures.map((feature, index) => (
                        <article key={feature.id} className="vj-advanced-card">
                            <span className="vj-advanced-number">
                                0{index + 1}
                            </span>
                            <span
                                className="vj-advanced-icon"
                                aria-hidden="true"
                            >
                                <ContentIcon icon={feature.icon} />
                            </span>
                            <h3>{feature.title}</h3>
                            <p>{feature.body}</p>
                            <div>
                                {feature.badges?.map((badge) => (
                                    <span key={badge}>{badge}</span>
                                ))}
                            </div>
                        </article>
                    ))}
                </div>
            </section>

            <AnimatedSection
                animation="slideUp"
                className="vj-feature-section vj-detail-section"
            >
                <div className="vj-feature-heading">
                    <span className="vj-kicker">03</span>
                    <div>
                        <h2>{performance.intro?.title}</h2>
                        <p>
                            {performance.fields?.llvmDescription}{' '}
                            {performance.fields?.compilerDescription}
                        </p>
                    </div>
                </div>
                <div className="vj-detail-grid">
                    <div>
                        <h3>{performance.fields?.listTitle}</h3>
                        <ol>
                            {metrics.map((item, index) => (
                                <li key={index}>
                                    <span>0{index + 1}</span>
                                    {item}
                                </li>
                            ))}
                        </ol>
                    </div>
                    <div className="vj-code-stack">
                        {performanceSnippets.snippets.map((snippet, index) => (
                            <CodeBlock key={snippet.id ?? index} {...snippet} />
                        ))}
                    </div>
                </div>
            </AnimatedSection>

            <AnimatedSection
                animation="slideUp"
                className="vj-feature-section vj-unicode-section"
            >
                <div className="vj-feature-heading">
                    <span className="vj-kicker">04</span>
                    <div>
                        <h2>{unicode.intro?.title}</h2>
                        <p>
                            {unicode.fields?.identifierDescription}{' '}
                            {unicode.fields?.encodingDescription}
                        </p>
                    </div>
                </div>
                <div className="vj-detail-grid">
                    <div>
                        <h3>{unicode.fields?.listTitle}</h3>
                        <ul>
                            {properties.map((item, index) => (
                                <li key={index}>
                                    <span>↗</span>
                                    {item}
                                </li>
                            ))}
                        </ul>
                    </div>
                    <div className="vj-code-stack">
                        {unicodeSnippets.snippets.map((snippet, index) => (
                            <CodeBlock key={snippet.id ?? index} {...snippet} />
                        ))}
                    </div>
                </div>
            </AnimatedSection>
        </div>
    )
}
