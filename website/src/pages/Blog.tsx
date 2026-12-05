import HeroBadges from '../components/HeroBadges'
import { ArrowUpRight, BookOpen, ExternalLink, Rss } from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import { EditorialFeed } from '../components/Editorial'
import GradientText from '../components/GradientText'
import { HistoricalPageNotice } from '../components/Layout'
import { Badge } from '../components/ui/badge'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import ManagedLink from '../components/ManagedLink'
import { ContentIcon } from '../components/ContentIcon'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

export default function Blog({ page }: { page: PublicPage }) {
  const signalsSection = section(page, 'signals', 'group')
  const productSignals = section(signalsSection, 'productSignals', 'cards').cards
  const publicRoutesSection = section(page, 'publicRoutes', 'group')
  const routeCards = section(publicRoutesSection, 'routeCards', 'cards').cards
  const informationArchitectureSection = section(page, 'informationArchitecture', 'group')
  const informationArchitectureCards = section(informationArchitectureSection, 'informationArchitectureCards', 'cards').cards
  const sourceLanesSection = section(page, 'sourceLanes', 'group')
  const sourceLanes = section(sourceLanesSection, 'sourceLanes', 'cards').cards
  const renderingSection = section(page, 'rendering', 'group')
  const publicStoryCards = section(renderingSection, 'publicStoryCards', 'cards').cards
  const evidenceSection = section(page, 'evidence', 'group')
  const websiteStructure = section(evidenceSection, 'websiteStructure', 'list').items
  const publicContractSection = section(page, 'publicContract', 'group')
  const publicContract = section(publicContractSection, 'publicContract', 'list').items
  const informationArchitectureRules = section(informationArchitectureSection, 'informationArchitectureRules', 'list').items
  const evidenceLinks = section(evidenceSection, 'evidenceLinks', 'cards').cards
  const seoBaseline = section(sourceLanesSection, 'seoBaseline', 'list').items

  const feedSection = section(page, 'feed', 'feed')

  return (
    <div className="flex min-h-screen flex-col">
      <EditorialFeed collection="posts" emptyLabel={feedSection.emptyLabel} />
      {page.archiveNotice && <HistoricalPageNotice notice={page.archiveNotice} />}

      <section className="relative bg-gradient-to-br from-background via-background to-vj-blue-50/20 py-20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-5xl">
            <AnimatedSection animation="fade">
              <div className="mb-6 inline-flex items-center justify-center rounded-full bg-gradient-to-br from-vj-blue-500/10 to-vj-purple-500/10 p-3">
                <Rss className="h-8 w-8 text-vj-blue-500" />
              </div>
              <div className="mb-5 flex flex-wrap items-center gap-3">
                <HeroBadges badges={page.hero.badges} blog />
              </div>
              <h2 className="mb-6 max-w-4xl text-4xl font-bold md:text-5xl">
                <GradientText animate={true}>
                  {page.hero.title}
                </GradientText>
              </h2>
              <p className="max-w-3xl text-xl text-muted-foreground">
                {page.hero.body}
              </p>
              <div className="mt-8 flex flex-col gap-3 sm:flex-row">
                {page.hero.actions?.map(action => (
                  <ManagedLink
                    key={action.id}
                    action={action}
                    className={action.id === 'vjblog-source'
                      ? 'inline-flex items-center justify-center gap-2 rounded-lg bg-primary px-4 py-3 text-sm font-medium text-primary-foreground transition hover:opacity-90'
                      : 'inline-flex items-center justify-center gap-2 rounded-lg border border-border/70 px-4 py-3 text-sm font-medium transition hover:bg-accent/60'}
                  >
                    {action.label}
                    {action.id === 'vjblog-source' ? <ExternalLink className="size-4" aria-hidden="true" /> : <ArrowUpRight className="size-4" aria-hidden="true" />}
                  </ManagedLink>
                ))}
              </div>
            </AnimatedSection>
          </div>
        </div>
      </section>

      <AnimatedSection animation="slideUp" className="bg-muted/30 py-12">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-5xl">
            <Card className="border-border/70 bg-card/95">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {publicContractSection.fields?.contractTitle}
                </CardTitle>
                <CardDescription>
                  {publicContractSection.fields?.contractDescription}
                </CardDescription>
              </CardHeader>
              <CardContent>
                <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                  {publicContract.map((item) => (
                    <li key={item} className="flex gap-3">
                      <span className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]" aria-hidden="true" />
                      <span>{item}</span>
                    </li>
                  ))}
                </ul>
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto grid max-w-6xl gap-8 lg:grid-cols-3">
            {productSignals.map((signal) => {
              return (
                <Card key={signal.id} className="h-full border-border/70 bg-card/90">
                  <CardHeader>
                    <div className="mb-2 inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                      <ContentIcon icon={signal.icon} className="h-5 w-5" />
                    </div>
                    <CardTitle className="text-xl">{signal.title}</CardTitle>
                  </CardHeader>
                  <CardContent>
                    <p className="text-sm leading-7 text-muted-foreground">
                      {signal.body}
                    </p>
                  </CardContent>
                </Card>
              )
            })}
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="bg-muted/30 py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl">
            <div className="mb-8 max-w-3xl">
              <Badge variant="outline">{renderingSection.fields?.archiveBadge}</Badge>
              <h2 className="mt-4 text-3xl font-semibold tracking-tight">
                {renderingSection.intro?.title}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {renderingSection.fields?.description}
              </p>
            </div>
            <div className="grid gap-6 lg:grid-cols-2">
              {publicStoryCards.map((card) => {
                const points = (card.items ?? [])
                return (
                  <Card key={card.id} className="h-full border-border/70 bg-card/95">
                    <CardHeader>
                      <div className="mb-2 inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                        <ContentIcon icon={card.icon} className="h-5 w-5" />
                      </div>
                      <CardTitle className="text-xl">{card.title}</CardTitle>
                      <CardDescription>{card.body}</CardDescription>
                    </CardHeader>
                    <CardContent>
                      <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                        {points.map((point) => (
                          <li key={point} className="flex gap-3">
                            <span
                              className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]"
                              aria-hidden="true"
                            />
                            <span>{point}</span>
                          </li>
                        ))}
                      </ul>
                    </CardContent>
                  </Card>
                )
              })}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="bg-muted/30 py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl">
            <div className="mb-8 max-w-3xl">
              <Badge variant="outline">{informationArchitectureSection.fields?.archiveBadge}</Badge>
              <h2 className="mt-4 text-3xl font-semibold tracking-tight">
                {informationArchitectureSection.intro?.title}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {informationArchitectureSection.fields?.description}
              </p>
            </div>
            <div className="grid gap-6 lg:grid-cols-2">
              {informationArchitectureCards.map((card) => {
                const points = (card.items ?? [])
                return (
                  <Card key={card.id} className="h-full border-border/70 bg-card/95">
                    <CardHeader>
                      <div className="flex items-center justify-between gap-4">
                        <div className="inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                          <ContentIcon icon={card.icon} className="h-5 w-5" />
                        </div>
                        <code className="rounded bg-muted px-2 py-1 text-xs text-foreground">{card.fields?.route}</code>
                      </div>
                      <CardTitle className="text-xl">{card.title}</CardTitle>
                      <CardDescription>{card.body}</CardDescription>
                    </CardHeader>
                    <CardContent>
                      <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                        {points.map((point) => (
                          <li key={point} className="flex gap-3">
                            <span
                              className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]"
                              aria-hidden="true"
                            />
                            <span>{point}</span>
                          </li>
                        ))}
                      </ul>
                    </CardContent>
                  </Card>
                )
              })}
            </div>
            <Card className="mt-6 border-border/70 bg-card/95">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {informationArchitectureSection.fields?.rulesTitle}
                </CardTitle>
                <CardDescription>
                  {informationArchitectureSection.fields?.rulesDescription}
                </CardDescription>
              </CardHeader>
              <CardContent>
                <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                  {informationArchitectureRules.map((rule) => (
                    <li key={rule} className="flex gap-3">
                      <span className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]" aria-hidden="true" />
                      <span>{rule}</span>
                    </li>
                  ))}
                </ul>
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl">
            <div className="mb-8 max-w-3xl">
              <Badge variant="outline">{sourceLanesSection.fields?.archiveBadge}</Badge>
              <h2 className="mt-4 text-3xl font-semibold tracking-tight">
                {sourceLanesSection.intro?.title}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {sourceLanesSection.fields?.metadataDescription}
              </p>
            </div>
            <Card className="border-border/70 bg-card/95">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {sourceLanesSection.fields?.metadataFieldsTitle}
                </CardTitle>
                <CardDescription>
                  {sourceLanesSection.fields?.metadataFieldsDescription}
                </CardDescription>
              </CardHeader>
              <CardContent>
                <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                  {seoBaseline.map((item) => (
                    <li key={item} className="flex gap-3">
                      <span className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]" aria-hidden="true" />
                      <span>{item}</span>
                    </li>
                  ))}
                </ul>
              </CardContent>
            </Card>
            <div className="mb-8 max-w-3xl">
              <Badge variant="outline">{sourceLanesSection.fields?.implementationBadge}</Badge>
              <h2 className="mt-4 text-3xl font-semibold tracking-tight">
                {sourceLanesSection.fields?.implementationTitle}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {sourceLanesSection.fields?.implementationDescription}
              </p>
            </div>
            <div className="grid gap-6 lg:grid-cols-3">
              {sourceLanes.map((lane) => {
                const points = (lane.items ?? [])
                return (
                  <Card key={lane.id} className="h-full border-border/70 bg-card/95">
                    <CardHeader>
                      <div className="mb-2 inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                        <ContentIcon icon={lane.icon} className="h-5 w-5" />
                      </div>
                      <CardTitle className="text-xl">{lane.title}</CardTitle>
                      <CardDescription>{lane.body}</CardDescription>
                    </CardHeader>
                    <CardContent>
                      <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                        {points.map((point) => (
                          <li key={point} className="flex gap-3">
                            <span
                              className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]"
                              aria-hidden="true"
                            />
                            <span>{point}</span>
                          </li>
                        ))}
                      </ul>
                    </CardContent>
                  </Card>
                )
              })}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="bg-muted/30 py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl">
            <div className="mb-8 max-w-3xl">
              <Badge variant="outline">{publicRoutesSection.fields?.archiveBadge}</Badge>
              <h2 className="mt-4 text-3xl font-semibold tracking-tight">
                {publicRoutesSection.intro?.title}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {publicRoutesSection.fields?.description}
              </p>
            </div>
            <div className="grid gap-6 md:grid-cols-2">
              {routeCards.map((card) => {
                return (
                  <Card key={card.id} className="border-border/70 bg-card/95">
                    <CardHeader>
                      <div className="flex items-center justify-between gap-4">
                        <div className="inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                          <ContentIcon icon={card.icon} className="h-5 w-5" />
                        </div>
                        <code className="rounded bg-muted px-2 py-1 text-xs text-foreground">{card.fields?.route}</code>
                      </div>
                      <CardTitle className="text-xl">{card.title}</CardTitle>
                    </CardHeader>
                    <CardContent>
                      <p className="text-sm leading-7 text-muted-foreground">
                        {card.body}
                      </p>
                    </CardContent>
                  </Card>
                )
              })}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto grid max-w-6xl gap-6 lg:grid-cols-[minmax(0,1.2fr)_minmax(0,0.8fr)]">
            <Card className="border-border/70 bg-card/95">
              <CardHeader>
                <div className="flex items-center gap-3">
                  <BookOpen className="h-5 w-5 text-[var(--vj-accent)]" />
                  <CardTitle className="text-2xl">
                    {evidenceSection.fields?.sourcesTitle}
                  </CardTitle>
                </div>
                <CardDescription>
                  {evidenceSection.fields?.sourcesDescription}
                </CardDescription>
              </CardHeader>
              <CardContent className="grid gap-4 sm:grid-cols-2">
                {evidenceLinks.map(item => (
                    <div key={item.id} className="rounded-2xl border border-border/70 bg-background/80 p-5">
                      <div className="mb-3 inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                        <ContentIcon icon={item.icon} className="h-5 w-5" />
                      </div>
                      <h3 className="text-base font-semibold">{item.title}</h3>
                      <p className="mt-2 text-sm leading-7 text-muted-foreground">
                        {item.body}
                      </p>
                      <div className="mt-4 flex flex-wrap gap-3">
                        {item.actions?.map(action => (
                          <ManagedLink key={action.id} action={action} aria-label={action.label}
                            className="text-sm font-medium text-[var(--vj-accent)] underline-offset-4 hover:underline">
                            {action.label}
                          </ManagedLink>
                        ))}
                      </div>
                    </div>
                  ))}
              </CardContent>
            </Card>

            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <div className="flex items-center gap-3">
                  <Rss className="h-5 w-5 text-[var(--vj-accent)]" />
                  <CardTitle className="text-2xl">
                    {evidenceSection.fields?.workflowTitle}
                  </CardTitle>
                </div>
              </CardHeader>
              <CardContent>
                <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                  {websiteStructure.map((item) => (
                    <li key={item} className="flex gap-3">
                      <span className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]" aria-hidden="true" />
                      <span>{item}</span>
                    </li>
                  ))}
                </ul>
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}
