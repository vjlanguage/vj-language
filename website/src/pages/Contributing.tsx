import ActionButtons from '../components/ActionButtons'
import { Heart } from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import CodeBlock from '../components/CodeBlock'
import GradientText from '../components/GradientText'
import { Card, CardContent, CardHeader, CardTitle } from '../components/ui/card'
import { ContentIcon } from '../components/ContentIcon'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

export default function Contributing({ page }: { page: PublicPage }) {
  const waysSection = section(page, 'ways', 'group')
  const ways = section(waysSection, 'ways', 'cards').cards
  const guidelinesSection = section(page, 'guidelines', 'group')
  const guidelines = section(guidelinesSection, 'guidelines', 'cards').cards
  const setupSection = section(page, 'setup', 'group')
  const setupSetupCode = section(setupSection, 'setupCode', 'code')
  const setupPrCode = section(setupSection, 'prCode', 'code')
  const communitySection = section(page, 'community', 'group')
  const communityActions = section(communitySection, 'actions', 'actions')
  const conduct = section(communitySection, 'conduct', 'list').items

  return (
    <div className="flex flex-col min-h-screen">
      {/* Hero Section */}
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="max-w-4xl mx-auto text-center">
            <AnimatedSection animation="fade">
              <div className="inline-flex items-center justify-center p-3 bg-gradient-to-br from-vj-blue-500/10 to-vj-purple-500/10 rounded-full mb-6">
                <Heart className="w-8 h-8 text-vj-blue-500" />
              </div>
              <h1 className="text-4xl md:text-5xl font-bold mb-6">
                <GradientText animate={true}>
                  {page.hero.title}
                </GradientText>
              </h1>
              <p className="text-xl text-muted-foreground">
                {page.hero.body}
              </p>
            </AnimatedSection>
          </div>
        </div>
      </section>

      {/* Ways to Contribute */}
      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-12">
              <h2 className="text-3xl font-bold mb-4">
                {waysSection.intro?.title}
              </h2>
              <p className="text-lg text-muted-foreground">
                {waysSection.fields?.description}
              </p>
            </div>

            <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-6">
              {ways.map((way, index) => (
                <Card key={index} className="hover:shadow-lg transition-shadow">
                  <CardHeader>
                    <div className="p-3 bg-gradient-to-br from-vj-blue-500/10 to-vj-purple-500/10 rounded-lg w-fit mb-3">
                      <ContentIcon icon={way.icon} className="w-6 h-6 text-vj-blue-500" />
                    </div>
                    <CardTitle className="text-lg">{way.title}</CardTitle>
                  </CardHeader>
                  <CardContent>
                    <p className="text-sm text-muted-foreground">{way.body}</p>
                  </CardContent>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Getting Started */}
      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-12">
              <h2 className="text-3xl font-bold mb-4">
                {setupSection.intro?.title}
              </h2>
              <p className="text-lg text-muted-foreground">
                {setupSection.fields?.description}
              </p>
            </div>

            <div className="space-y-8">
              <Card>
                <CardHeader>
                  <CardTitle>
                    {setupSection.fields?.environmentTitle}
                  </CardTitle>
                </CardHeader>
                <CardContent>
                  {setupSetupCode.snippets.map((snippet, index) => <CodeBlock key={snippet.id ?? index} {...snippet} showHeader={Boolean(snippet.filename)} />)}
                </CardContent>
              </Card>

              <Card>
                <CardHeader>
                  <CardTitle>
                    {setupSection.fields?.pullRequestTitle}
                  </CardTitle>
                </CardHeader>
                <CardContent>
                  {setupPrCode.snippets.map((snippet, index) => <CodeBlock key={snippet.id ?? index} {...snippet} showHeader={Boolean(snippet.filename)} />)}
                </CardContent>
              </Card>
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Guidelines */}
      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-12">
              <h2 className="text-3xl font-bold mb-4">
                {guidelinesSection.intro?.title}
              </h2>
              <p className="text-lg text-muted-foreground">
                {guidelinesSection.fields?.description}
              </p>
            </div>

            <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
              {guidelines.map((guideline, index) => (
                <Card key={index}>
                  <CardHeader>
                    <CardTitle className="text-xl">{guideline.title}</CardTitle>
                  </CardHeader>
                  <CardContent>
                    <ul className="space-y-2">
                      {(guideline.items ?? []).map((item, idx) => (
                        <li key={idx} className="flex items-start gap-2">
                          <div className="w-1.5 h-1.5 bg-vj-blue-500 rounded-full mt-2 shrink-0"></div>
                          <span className="text-sm text-muted-foreground">{item}</span>
                        </li>
                      ))}
                    </ul>
                  </CardContent>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Code of Conduct */}
      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-4xl mx-auto text-center">
            <h2 className="text-3xl font-bold mb-6">
              {communitySection.intro?.title}
            </h2>
            <div className="text-muted-foreground space-y-4 text-left">
              <p>
                {communitySection.fields?.description}
              </p>
              <ul className="list-disc list-inside space-y-2 ml-4">
                    {conduct.map((item, index) => (
                      <li key={index}>
                      {item}
                      </li>
                    ))}
                  </ul>
            </div>

            <div className="mt-8 flex flex-col sm:flex-row gap-4 justify-center">
              <ActionButtons actions={communityActions.actions} size="lg" styles={{
                'repository': { variant: 'gradient' },
                'discord': { variant: 'outline' },
              }} />

            </div>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}
