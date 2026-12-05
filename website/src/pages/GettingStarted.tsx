import HeroBadges from '../components/HeroBadges'
import ActionButtons from '../components/ActionButtons'
import { AlertTriangle, ArrowRight, CheckCircle2, Download, ExternalLink, Github, Terminal, Wrench } from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import CodeBlock from '../components/CodeBlock'
import GradientText from '../components/GradientText'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import { ContentIcon } from '../components/ContentIcon'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

export default function GettingStarted({ page }: { page: PublicPage }) {
  const overviewSection = section(page, 'overview', 'group')
  const overviewCards = section(overviewSection, 'overviewCards', 'cards').cards
  const bundleSection = section(page, 'bundle', 'group')
  const publicFacts = section(bundleSection, 'publicFacts', 'list').items
  const sourceSection = section(page, 'source', 'group')
  const sourceFacts = section(sourceSection, 'sourceFacts', 'list').items
  const firstProgramSection = section(page, 'firstProgram', 'group')
  const notClaimedFacts = section(firstProgramSection, 'notClaimedFacts', 'list').items
  const relatedDocsSection = section(page, 'relatedDocs', 'group')
  const docsLinks = section(relatedDocsSection, 'docsLinks', 'cards').cards
  const relatedDocsActions = section(relatedDocsSection, 'actions', 'actions')
  const bundleSnippets = section(bundleSection, 'snippets', 'code')
  const sourceSnippets = section(sourceSection, 'snippets', 'code')
  const firstProgramSnippets = section(firstProgramSection, 'snippets', 'code')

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
            {overviewCards.map((card) => (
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
          <div className="max-w-6xl mx-auto grid grid-cols-1 lg:grid-cols-[1.05fr_0.95fr] gap-10 items-start">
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
                {publicFacts.map((fact) => (
                  <div key={fact} className="flex items-start gap-3 rounded-2xl border border-border/60 bg-background/75 p-4">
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
                {sourceFacts.map((fact) => (
                  <div key={fact} className="flex items-start gap-3 rounded-2xl border border-border/60 bg-background/75 p-4">
                    <Wrench className="w-5 h-5 mt-0.5 text-vj-blue-500 flex-shrink-0" />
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
          <div className="max-w-6xl mx-auto grid grid-cols-1 lg:grid-cols-2 gap-10 items-start">
            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <CardTitle>
                  {firstProgramSection.fields?.programTitle}
                </CardTitle>
                <CardDescription>
                  {firstProgramSection.fields?.programDescription}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-6">
                {firstProgramSnippets.snippets.map((snippet, index) => <CodeBlock key={snippet.id ?? index} {...snippet} />)}
              </CardContent>
            </Card>

            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <CardTitle className="flex items-center gap-2">
                  <AlertTriangle className="w-5 h-5 text-amber-500" />
                  {firstProgramSection.fields?.scopeTitle}
                </CardTitle>
                <CardDescription>
                  {firstProgramSection.fields?.scopeDescription}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-3">
                {notClaimedFacts.map((fact) => (
                  <div key={fact} className="flex items-start gap-3 rounded-2xl border border-border/60 bg-background/75 p-4">
                    <AlertTriangle className="w-5 h-5 mt-0.5 text-amber-500 flex-shrink-0" />
                    <p className="text-sm text-muted-foreground">{fact}</p>
                  </div>
                ))}
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto space-y-8">
            <div className="max-w-3xl">
              <h2 className="text-3xl font-bold mb-4">
                {relatedDocsSection.intro?.title}
              </h2>
              <p className="text-muted-foreground">
                {relatedDocsSection.fields?.description}
              </p>
            </div>

            <div className="grid grid-cols-1 md:grid-cols-2 xl:grid-cols-4 gap-6">
              {docsLinks.map((item) => (
                <Card key={item.id} className="h-full border-border/70 bg-card/85">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <ContentIcon icon={item.icon} className="w-5 h-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.body}</CardDescription>
                  </CardHeader>
                  <CardContent>
                    <ActionButtons actions={item.actions} variant="outline" className="w-full" trailing={ExternalLink} />
                  </CardContent>
                </Card>
              ))}
            </div>

            <div className="flex flex-col sm:flex-row gap-4">
              <ActionButtons actions={relatedDocsActions.actions} size="lg" styles={{
                'download': { variant: 'gradient', trailing: ArrowRight },
                'releases': { variant: 'outline' },
              }} />
            </div>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}
