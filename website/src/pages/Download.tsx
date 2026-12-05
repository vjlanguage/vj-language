import HeroBadges from '../components/HeroBadges'
import ActionButtons from '../components/ActionButtons'
import { AlertTriangle, ArrowRight, CheckCircle2, Download, ExternalLink, FileText, Github, Package, Terminal } from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import GradientText from '../components/GradientText'
import CodeBlock from '../components/CodeBlock'
import { Button } from '../components/ui/button'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import ManagedLink from '../components/ManagedLink'
import ReleaseDownloads from '../components/ReleaseDownloads'
import { ContentIcon } from '../components/ContentIcon'
import type { PublicPage } from '../../content/contracts'
import { placement, section } from '../lib/public-content'

export default function DownloadPage({ page }: { page: PublicPage }) {
  const bundleSection = section(page, 'bundle', 'group')
  const releaseBundleFacts = section(bundleSection, 'releaseBundleFacts', 'list').items
  const sourceSection = section(page, 'source', 'group')
  const notPublicInstallFacts = section(sourceSection, 'notPublicInstallFacts', 'list').items
  const overviewSection = section(page, 'overview', 'group')
  const bundleCards = section(overviewSection, 'bundleCards', 'cards').cards
  const relatedDocsSection = section(page, 'relatedDocs', 'group')
  const relatedDocsActions = section(relatedDocsSection, 'actions', 'actions')
  const bundleSnippets = section(bundleSection, 'snippets', 'code')
  const sourceSnippets = section(sourceSection, 'snippets', 'code')
  const downloadsSection = section(page, 'downloads', 'downloads')

  return (
    <div className="flex flex-col min-h-screen">
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="max-w-5xl mx-auto">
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
                    'github-releases': { variant: 'gradient', leading: Download, trailing: ExternalLink },
                    'releases': { variant: 'outline', trailing: ArrowRight },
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
          <div className="max-w-6xl mx-auto grid grid-cols-1 md:grid-cols-3 gap-6">
            {bundleCards.map((card) => (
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
          <div className="max-w-6xl mx-auto grid grid-cols-1 lg:grid-cols-[1.1fr_0.9fr] gap-10 items-start">
            <div className="space-y-6">
              <div>
                <h2 className="text-3xl font-bold mb-4">
                  {bundleSection.intro?.title}
                </h2>
                <p className="text-muted-foreground">
                  {bundleSection.fields?.description}
                </p>
              </div>

              <div className="space-y-3">
                {releaseBundleFacts.map((fact) => (
                  <div key={fact} className="flex items-start gap-3 rounded-2xl border border-border/60 bg-background/70 p-4">
                    <CheckCircle2 className="w-5 h-5 mt-0.5 text-vj-blue-500 flex-shrink-0" />
                    <p className="text-sm text-muted-foreground">{fact}</p>
                  </div>
                ))}
              </div>
            </div>

            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <CardTitle className="flex items-center gap-2">
                  <Terminal className="w-5 h-5" />
                  {bundleSection.fields?.quickStartTitle}
                </CardTitle>
                <CardDescription>
                  {bundleSection.fields?.quickStartDescription}
                </CardDescription>
              </CardHeader>
              <CardContent>
                {bundleSnippets.snippets.map((snippet, index) => <CodeBlock key={snippet.id ?? index} {...snippet} />)}
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto grid grid-cols-1 lg:grid-cols-[0.95fr_1.05fr] gap-10 items-start">
            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <CardTitle className="flex items-center gap-2">
                  <Github className="w-5 h-5" />
                  {sourceSection.fields?.pathTitle}
                </CardTitle>
                <CardDescription>
                  {sourceSection.fields?.pathDescription}
                </CardDescription>
              </CardHeader>
              <CardContent>
                {sourceSnippets.snippets.map((snippet, index) => <CodeBlock key={snippet.id ?? index} {...snippet} />)}
              </CardContent>
            </Card>

            <div className="space-y-6">
              <div>
                <h2 className="text-3xl font-bold mb-4">
                  {sourceSection.intro?.title}
                </h2>
                <p className="text-muted-foreground">
                  {sourceSection.fields?.boundaryDescription}
                </p>
              </div>

              <div className="space-y-3">
                {notPublicInstallFacts.map((fact) => (
                  <div key={fact} className="flex items-start gap-3 rounded-2xl border border-amber-200/70 bg-amber-50/60 p-4 dark:border-amber-900/50 dark:bg-amber-950/20">
                    <AlertTriangle className="w-5 h-5 mt-0.5 text-amber-600 flex-shrink-0" />
                    <p className="text-sm text-muted-foreground">{fact}</p>
                  </div>
                ))}
              </div>
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-10">
              <h2 className="text-3xl font-bold mb-4">
                {relatedDocsSection.intro?.title}
              </h2>
              <p className="mx-auto max-w-3xl text-muted-foreground">
                {relatedDocsSection.fields?.description}
              </p>
            </div>

            <div className="grid grid-cols-1 md:grid-cols-3 gap-6">
              <Card className="h-full">
                <CardHeader>
                  <CardTitle className="flex items-center gap-2 text-xl">
                    <Package className="w-5 h-5 text-vj-blue-500" />
                    {relatedDocsSection.fields?.releaseTitle}
                  </CardTitle>
                  <CardDescription>
                    {relatedDocsSection.fields?.releaseDescription}
                  </CardDescription>
                </CardHeader>
                <CardContent>
                  <Button variant="outline" className="w-full" asChild>
                    <ManagedLink action={placement(relatedDocsActions.actions, 'releases')}>
                      {placement(relatedDocsActions.actions, 'releases')?.label}
                    </ManagedLink>
                  </Button>
                </CardContent>
              </Card>

              <Card className="h-full">
                <CardHeader>
                  <CardTitle className="flex items-center gap-2 text-xl">
                    <FileText className="w-5 h-5 text-vj-blue-500" />
                    {relatedDocsSection.fields?.guidesTitle}
                  </CardTitle>
                  <CardDescription>
                    {relatedDocsSection.fields?.guidesDescription}
                  </CardDescription>
                </CardHeader>
                <CardContent>
                  <Button variant="outline" className="w-full" asChild>
                    <ManagedLink action={placement(relatedDocsActions.actions, 'getting-started')}>
                      {placement(relatedDocsActions.actions, 'getting-started')?.label}
                    </ManagedLink>
                  </Button>
                </CardContent>
              </Card>

              <Card className="h-full">
                <CardHeader>
                  <CardTitle className="flex items-center gap-2 text-xl">
                    <Github className="w-5 h-5 text-vj-blue-500" />
                    {relatedDocsSection.fields?.archiveTitle}
                  </CardTitle>
                  <CardDescription>
                    {relatedDocsSection.fields?.archiveDescription}
                  </CardDescription>
                </CardHeader>
                <CardContent>
                  <Button variant="outline" className="w-full" asChild>
                    <ManagedLink action={placement(relatedDocsActions.actions, 'github-releases')}>
                      {placement(relatedDocsActions.actions, 'github-releases')?.label}
                      <ExternalLink className="w-4 h-4 ml-2" />
                    </ManagedLink>
                  </Button>
                </CardContent>
              </Card>
            </div>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}
