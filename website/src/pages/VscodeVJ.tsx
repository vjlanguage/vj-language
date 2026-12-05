import CodeBlock from '../components/CodeBlock'
import HeroBadges from '../components/HeroBadges'
import ActionButtons from '../components/ActionButtons'
import { ArrowRight, CheckCircle2, ExternalLink } from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import GradientText from '../components/GradientText'
import { Badge } from '../components/ui/badge'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import ManagedLink from '../components/ManagedLink'
import ReleaseDownloads from '../components/ReleaseDownloads'
import { ContentIcon } from '../components/ContentIcon'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

export default function VscodeVJPage({ page }: { page: PublicPage }) {
  const signalsSection = section(page, 'signals', 'group')
  const productSignals = section(signalsSection, 'productSignals', 'cards').cards
  const shippedSection = section(page, 'shipped', 'group')
  const metadataSnapshot = section(shippedSection, 'metadataSnapshot', 'cards').cards
  const installSection = section(page, 'install', 'group')
  const installPaths = section(installSection, 'installPaths', 'cards').cards
  const installCtas = section(installSection, 'installCtas', 'steps').cards
  const installNotesSection = section(page, 'installNotes', 'group')
  const shippedSurface = section(installNotesSection, 'shippedSurface', 'cards').cards
  const limitationsSection = section(page, 'limitations', 'group')
  const knownLimitations = section(limitationsSection, 'knownLimitations', 'cards').cards
  const evidenceSection = section(page, 'evidence', 'group')
  const evidenceLinks = section(evidenceSection, 'evidenceLinks', 'cards').cards
  const landingChecklistSection = section(page, 'landingChecklist', 'group')
  const landingChecklist = section(landingChecklistSection, 'landingChecklist', 'cards').cards
  const evidenceActions = section(evidenceSection, 'actions', 'actions')
  const limitationsActions = section(limitationsSection, 'actions', 'actions')
  const downloadsSection = section(page, 'downloads', 'downloads')

  return (
    <div className="flex min-h-screen flex-col">
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-5xl">
            <AnimatedSection animation="fade">
              <div className="flex flex-col gap-6 text-center">
                <div className="flex flex-wrap items-center justify-center gap-3">
                  <HeroBadges badges={page.hero.badges} />
                </div>

                <h1 className="text-4xl md:text-5xl font-bold">
                  <GradientText animate={true}>
                    {page.hero.title}
                  </GradientText>
                </h1>

                <p className="mx-auto max-w-3xl text-lg text-muted-foreground">
                  {page.hero.body}
                </p>

                <div className="flex flex-wrap items-center justify-center gap-3">
                  <ActionButtons actions={page.hero.actions} size="lg" styles={{
                    'vscode-marketplace': { variant: 'gradient', trailing: ExternalLink },
                    'install-lanes': { variant: 'outline', trailing: ArrowRight },
                    'vscode-readme': { variant: 'outline', trailing: ExternalLink },
                  }} />
                </div>
              </div>
            </AnimatedSection>
          </div>
        </div>
      </section>

      <ReleaseDownloads content={downloadsSection} />

      <AnimatedSection animation="slideUp" className="py-16">
        <div className="container mx-auto px-4">
          <div className="mx-auto grid max-w-6xl grid-cols-1 gap-6 md:grid-cols-3">
            {productSignals.map((signal) => (
              <Card key={signal.id} className="h-full border-border/70 bg-card/90">
                <CardHeader>
                  <CardTitle className="flex items-center gap-3 text-xl">
                    <ContentIcon icon={signal.icon} className="h-5 w-5 text-vj-blue-500" />
                    {signal.title}
                  </CardTitle>
                  <CardDescription>{signal.body}</CardDescription>
                </CardHeader>
              </Card>
            ))}
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-16 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl space-y-6">
            <div className="max-w-3xl">
              <h2 className="text-3xl font-bold">
                {landingChecklistSection.intro?.title}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {landingChecklistSection.fields?.description}
              </p>
            </div>

            <div className="grid gap-6 md:grid-cols-2 xl:grid-cols-4">
              {landingChecklist.map((item) => (
                <Card key={item.id} className="h-full border-border/70 bg-card/95">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <ContentIcon icon={item.icon} className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.body}</CardDescription>
                  </CardHeader>
                  <CardContent>
                    <ActionButtons actions={item.actions} variant="outline" trailing={ArrowRight} />
                  </CardContent>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto grid max-w-6xl gap-10 lg:grid-cols-[minmax(0,1.05fr)_minmax(0,0.95fr)]">
            <Card className="border-border/70 bg-card/95">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {evidenceSection.fields?.sourcesTitle}
                </CardTitle>
                <CardDescription>
                  {evidenceSection.fields?.archiveSummary}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-4 text-sm leading-7 text-muted-foreground">
                <p>
                  {evidenceSection.fields?.archiveScope}
                </p>
                <div className="flex flex-col gap-3 sm:flex-row">
                  <ActionButtons actions={evidenceActions.actions} styles={{
                    'releases': { variant: 'outline', trailing: ArrowRight },
                    'download': { variant: 'outline', trailing: ArrowRight },
                  }} />
                </div>
              </CardContent>
            </Card>

            <div className="space-y-6">
              {evidenceLinks.map((item) => (
                <Card key={item.id} className="border-border/70 bg-card/90">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <ContentIcon icon={item.icon} className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.body}</CardDescription>
                  </CardHeader>
                  <CardContent>
                    {item.actions?.map(action => (
                      <ManagedLink key={action.id} action={action} className="inline-flex items-center gap-2 text-sm font-medium text-vj-blue-600 transition hover:text-vj-blue-500">
                        {action.label}
                        <ExternalLink className="size-4" aria-hidden="true" />
                      </ManagedLink>
                    ))}
                  </CardContent>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="scroll-mt-20 py-16" id="shipped-surface">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl space-y-6">
            <div className="max-w-3xl">
              <h2 className="text-3xl font-bold">
                {shippedSection.intro?.title}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {shippedSection.fields?.description}
              </p>
            </div>

            <div className="grid gap-6 md:grid-cols-3">
              {metadataSnapshot.map((item) => (
                <Card key={item.id} className="h-full border-border/70 bg-card/90">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <ContentIcon icon={item.icon} className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.body}</CardDescription>
                  </CardHeader>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="scroll-mt-20 py-16 bg-muted/30" id="install-lanes">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl space-y-6">
            <div className="max-w-3xl">
              <h2 className="text-3xl font-bold">
                {installSection.intro?.title}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {installSection.fields?.description}
              </p>
            </div>

            <div className="grid gap-6 lg:grid-cols-3">
              {installCtas.map((item) => (
                <Card key={item.id} className="h-full border-border/70 bg-card/95">
                  <CardHeader>
                    <CardTitle className="text-xl">{item.title}</CardTitle>
                    <CardDescription>{item.body}</CardDescription>
                  </CardHeader>
                  <CardContent className="space-y-4">
                    <Badge variant="outline" className="w-fit text-xs">
                      {item.label}
                    </Badge>
                    {item.snippets?.map((snippet, index) => (
                      <div key={snippet.id ?? index} className="rounded-2xl border border-border/70 bg-muted/30 p-4">
                        <p className="text-xs uppercase tracking-[0.18em] text-muted-foreground">
                          {installSection.fields?.commandLabel}
                        </p>
                        <CodeBlock {...snippet} showHeader={Boolean(snippet.filename)} className="mt-2" />
                      </div>
                    ))}
                    <ActionButtons actions={item.actions} trailing={ExternalLink} />
                  </CardContent>
                </Card>
              ))}
            </div>

            <div className="grid gap-6 md:grid-cols-3">
              {installPaths.map((item) => (
                <Card key={item.id} className="h-full border-border/70 bg-card/90">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <ContentIcon icon={item.icon} className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.body}</CardDescription>
                  </CardHeader>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-16">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl space-y-6">
            <div className="max-w-3xl">
              <h2 className="text-3xl font-bold">
                {installNotesSection.intro?.title}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {installNotesSection.fields?.description}
              </p>
            </div>

            <div className="grid gap-6 md:grid-cols-2">
              {shippedSurface.map((item) => (
                <Card key={item.id} className="h-full border-border/70 bg-card/95">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <ContentIcon icon={item.icon} className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.body}</CardDescription>
                  </CardHeader>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-16 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="mx-auto grid max-w-6xl gap-10 lg:grid-cols-[minmax(0,1fr)_minmax(0,0.9fr)]">
            <Card className="border-border/70 bg-card/95">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {limitationsSection.fields?.scopeTitle}
                </CardTitle>
                <CardDescription>
                  {limitationsSection.fields?.scopeDescription}
                </CardDescription>
              </CardHeader>
              <CardContent className="grid gap-4">
                {knownLimitations.map((item) => (
                  <div
                    key={item.id}
                    className="rounded-2xl border border-border/70 bg-muted/30 p-4"
                  >
                    <div className="flex items-center gap-3 text-base font-semibold">
                      <ContentIcon icon={item.icon} className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </div>
                    <p className="mt-2 text-sm leading-7 text-muted-foreground">
                      {item.body}
                    </p>
                  </div>
                ))}
              </CardContent>
            </Card>

            <Card className="scroll-mt-20 border-border/70 bg-card/95" id="owner-links">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {limitationsSection.fields?.supportTitle}
                </CardTitle>
                <CardDescription>
                  {limitationsSection.fields?.supportDescription}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-3 text-sm leading-7 text-muted-foreground">
                <div className="flex items-start gap-3">
                  <CheckCircle2 className="mt-1 h-4 w-4 shrink-0 text-vj-blue-500" />
                  <p>
                    {limitationsSection.fields?.installBoundary}
                  </p>
                </div>
                <div className="flex items-start gap-3">
                  <CheckCircle2 className="mt-1 h-4 w-4 shrink-0 text-vj-blue-500" />
                  <p>
                    {limitationsSection.fields?.capabilityBoundary}
                  </p>
                </div>
                <div className="flex items-start gap-3">
                  <CheckCircle2 className="mt-1 h-4 w-4 shrink-0 text-vj-blue-500" />
                  <p>
                    {limitationsSection.fields?.knownLimitations}
                  </p>
                </div>
                <div className="pt-2">
                  <ActionButtons actions={limitationsActions.actions} styles={{
                    'issues': { variant: 'outline', trailing: ExternalLink },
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
