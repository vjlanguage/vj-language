import HeroBadges from '../components/HeroBadges'
import ActionButtons from '../components/ActionButtons'
import { AlertTriangle, ArrowRight, Download, ExternalLink, FileText, GitCommitHorizontal, Package } from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import { EditorialFeed } from '../components/Editorial'
import GradientText from '../components/GradientText'
import { HistoricalPageNotice } from '../components/Layout'
import { Badge } from '../components/ui/badge'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import { ContentIcon } from '../components/ContentIcon'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

export default function ReleasesPage({ page }: { page: PublicPage }) {
  const historySection = section(page, 'history', 'group')
  const releaseEntries = section(historySection, 'releaseEntries', 'cards').cards
  const summarySection = section(page, 'summary', 'group')
  const summaryCards = section(summarySection, 'summaryCards', 'cards').cards
  const supportSection = section(page, 'support', 'group')
  const truthNotes = section(supportSection, 'truthNotes', 'list').items
  const supportActions = section(supportSection, 'actions', 'actions')
  const feedSection = section(page, 'feed', 'feed')

  return (
    <div className="flex flex-col min-h-screen">
      <EditorialFeed collection="releases" emptyLabel={feedSection.emptyLabel} />
      {page.archiveNotice && <HistoricalPageNotice notice={page.archiveNotice} />}
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="max-w-5xl mx-auto">
            <AnimatedSection animation="fade">
              <div className="flex flex-col gap-6 text-center">
                <div className="flex flex-wrap items-center justify-center gap-3">
                  <HeroBadges badges={page.hero.badges} />
                </div>

                <h2 className="text-4xl md:text-5xl font-bold">
                  <GradientText animate={true}>
                    {page.hero.title}
                  </GradientText>
                </h2>

                <p className="mx-auto max-w-3xl text-lg text-muted-foreground">
                  {page.hero.body}
                </p>

                <div className="flex flex-wrap items-center justify-center gap-3">
                  <ActionButtons actions={page.hero.actions} size="lg" styles={{
                    'github-releases': { variant: 'gradient', leading: Download, trailing: ExternalLink },
                    'download': { variant: 'outline', trailing: ArrowRight },
                  }} />
                </div>
              </div>
            </AnimatedSection>
          </div>
        </div>
      </section>

      <AnimatedSection animation="slideUp" className="py-16">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto grid grid-cols-1 md:grid-cols-3 gap-6">
            {summaryCards.map((card) => (
              <Card key={card.id} className="h-full border-border/70 bg-card/80">
                <CardHeader>
                  <CardTitle className="flex items-center gap-3 text-xl">
                    <ContentIcon icon={card.icon} className="w-5 h-5 text-vj-blue-500" />
                    {card.title}
                  </CardTitle>
                  <CardDescription>{card.body}</CardDescription>
                </CardHeader>
              </Card>
            ))}
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-5xl mx-auto space-y-8">
            {releaseEntries.map((release, index) => (
              <Card key={release.id} className={index === 0 ? 'border-vj-blue-500/50 bg-card/95' : 'border-border/70 bg-card/90'}>
                <CardHeader className="space-y-5">
                  <div className="flex flex-wrap items-center gap-3">
                    <Badge variant={index === 0 ? 'vj' : 'outline'}>{release.fields?.version}</Badge>
                    <Badge variant="outline">{release.fields?.status}</Badge>
                    <span className="text-sm text-muted-foreground">{release.fields?.date}</span>
                  </div>

                  <div className="grid gap-4 md:grid-cols-[1.2fr_0.8fr]">
                    <div className="space-y-3">
                      <CardTitle className="text-2xl">
                        {release.title}
                      </CardTitle>
                      <CardDescription>
                        {historySection.fields?.artifactDescription}
                      </CardDescription>
                    </div>

                    <div className="rounded-2xl border border-border/60 bg-background/70 p-4">
                      <div className="flex items-center gap-2 text-sm font-semibold">
                        <Package className="w-4 h-4 text-vj-blue-500" />
                        {historySection.fields?.artifactLabel}
                      </div>
                      <p className="mt-2 font-mono text-sm text-muted-foreground">{release.fields?.artifactStem}</p>
                    </div>
                  </div>
                </CardHeader>

                <CardContent className="space-y-4">
                  {(release.items ?? []).map((note) => (
                    <div key={note} className="flex items-start gap-3 rounded-2xl border border-border/60 bg-background/75 p-4">
                      <GitCommitHorizontal className="w-5 h-5 mt-0.5 text-vj-blue-500 flex-shrink-0" />
                      <p className="text-sm text-muted-foreground">{note}</p>
                    </div>
                  ))}
                </CardContent>
              </Card>
            ))}
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto grid grid-cols-1 lg:grid-cols-[0.95fr_1.05fr] gap-10 items-start">
            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <CardTitle className="flex items-center gap-2">
                  <AlertTriangle className="w-5 h-5 text-amber-500" />
                  {supportSection.fields?.scopeTitle}
                </CardTitle>
                <CardDescription>
                  {supportSection.fields?.scopeDescription}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-3">
                {truthNotes.map((note) => (
                  <div key={note} className="flex items-start gap-3 rounded-2xl border border-border/60 bg-background/75 p-4">
                    <AlertTriangle className="w-5 h-5 mt-0.5 text-amber-500 flex-shrink-0" />
                    <p className="text-sm text-muted-foreground">{note}</p>
                  </div>
                ))}
              </CardContent>
            </Card>

            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <CardTitle className="flex items-center gap-2">
                  <FileText className="w-5 h-5" />
                  {supportSection.fields?.sourcesTitle}
                </CardTitle>
                <CardDescription>
                  {supportSection.fields?.sourcesDescription}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-4">
                <div className="rounded-2xl border border-border/60 bg-background/75 p-4">
                  <p className="font-semibold">{supportSection.fields?.mirrorTitle}</p>
                  <p className="mt-2 text-sm text-muted-foreground">
                    {supportSection.fields?.mirrorDescription}</p>
                </div>
                <div className="rounded-2xl border border-border/60 bg-background/75 p-4">
                  <p className="font-semibold">{supportSection.fields?.governanceTitle}</p>
                  <p className="mt-2 text-sm text-muted-foreground">
                    {supportSection.fields?.governanceDescription}
                  </p>
                </div>
                <div className="flex flex-wrap gap-3 pt-2">
                  <ActionButtons actions={supportActions.actions} styles={{
                    'download': { variant: 'outline' },
                    'getting-started': { variant: 'outline' },
                    'changelog': { variant: 'gradient', trailing: ExternalLink },
                  }} />
                </div>
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}
