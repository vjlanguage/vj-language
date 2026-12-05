import AnimatedSection from '../components/AnimatedSection'
import FeatureCard from '../components/FeatureCard'
import GradientText from '../components/GradientText'
import CodeBlock from '../components/CodeBlock'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

export default function Features({ page }: { page: PublicPage }) {
  const coreSection = section(page, 'core', 'group')
  const coreFeatures = section(coreSection, 'coreFeatures', 'cards').cards
  const advancedSection = section(page, 'advanced', 'group')
  const advancedFeatures = section(advancedSection, 'advancedFeatures', 'cards').cards
  const performanceSection = section(page, 'performance', 'group')
  const unicodeSection = section(page, 'unicode', 'group')
  const performanceSnippets = section(performanceSection, 'snippets', 'code')
  const unicodeSnippets = section(unicodeSection, 'snippets', 'code')
  const metrics = section(performanceSection, 'metrics', 'list').items
  const properties = section(unicodeSection, 'properties', 'list').items

  return (
    <div className="flex flex-col min-h-screen">
      {/* Hero Section */}
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="max-w-4xl mx-auto text-center">
            <AnimatedSection animation="fade">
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

      {/* Core Features */}
      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-16">
              <h2 className="text-3xl font-bold mb-4">
                {coreSection.intro?.title}
              </h2>
              <p className="text-lg text-muted-foreground">
                {coreSection.fields?.description}
              </p>
            </div>
            <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-8">
              {coreFeatures.map((feature, index) => (
                <FeatureCard
                  key={feature.id}
                  icon={feature.icon}
                  title={feature.title}
                  description={feature.body}
                  badges={feature.badges}
                  index={index}
                  variant="gradient"
                />
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Advanced Features */}
      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-16">
              <h2 className="text-3xl font-bold mb-4">
                {advancedSection.intro?.title}
              </h2>
              <p className="text-lg text-muted-foreground">
                {advancedSection.fields?.description}
              </p>
            </div>
            <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-8">
              {advancedFeatures.map((feature, index) => (
                <FeatureCard
                  key={feature.id}
                  icon={feature.icon}
                  title={feature.title}
                  description={feature.body}
                  badges={feature.badges}
                  index={index}
                  variant="default"
                />
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Performance Example */}
      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="grid grid-cols-1 lg:grid-cols-2 gap-12 items-start">
              <div>
                <h2 className="text-3xl font-bold mb-6">
                  {performanceSection.intro?.title}
                </h2>
                <div className="space-y-4 text-muted-foreground">
                  <p>
                    {performanceSection.fields?.llvmDescription}
                  </p>
                  <p>
                    {performanceSection.fields?.compilerDescription}
                  </p>
                  <div className="pt-4">
                    <h3 className="font-semibold mb-2">
                      {performanceSection.fields?.listTitle}
                    </h3>
                    <ul className="space-y-2">
                      {metrics.map((item, index) => (
                        <li key={index} className="flex items-center gap-2">
                          <div className={["bg-green-500", "bg-blue-500", "bg-purple-500"][index % 3] + " h-2 w-2 rounded-full"} />
                          <span>{item}</span>
                        </li>
                      ))}
                    </ul>
                  </div>
                </div>
              </div>
              <div>
                {performanceSnippets.snippets.map((snippet, index) => <CodeBlock key={snippet.id ?? index} {...snippet} />)}
              </div>
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Unicode Support */}
      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="grid grid-cols-1 lg:grid-cols-2 gap-12 items-start">
              <div className="order-2 lg:order-1">
                {unicodeSnippets.snippets.map((snippet, index) => <CodeBlock key={snippet.id ?? index} {...snippet} />)}
              </div>
              <div className="order-1 lg:order-2">
                <h2 className="text-3xl font-bold mb-6">
                  {unicodeSection.intro?.title}
                </h2>
                <div className="space-y-4 text-muted-foreground">
                  <p>
                    {unicodeSection.fields?.identifierDescription}
                  </p>
                  <p>
                    {unicodeSection.fields?.encodingDescription}
                  </p>
                  <div className="pt-4">
                    <h3 className="font-semibold mb-2">
                      {unicodeSection.fields?.listTitle}
                    </h3>
                    <ul className="space-y-2">
                      {properties.map((item, index) => (
                        <li key={index} className="flex items-center gap-2">
                          <div className={["bg-green-500", "bg-blue-500", "bg-purple-500"][index % 3] + " h-2 w-2 rounded-full"} />
                          <span>{item}</span>
                        </li>
                      ))}
                    </ul>
                  </div>
                </div>
              </div>
            </div>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}
