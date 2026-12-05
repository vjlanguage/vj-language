import { useState } from 'react'
import ManagedPage from '../components/ManagedPage'
import AnimatedSection from '../components/AnimatedSection'
import CodeBlock from '../components/CodeBlock'
import GradientText from '../components/GradientText'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import { Badge } from '../components/ui/badge'
import { ContentIcon } from '../components/ContentIcon'
import type { PublicPage } from '../../content/contracts'
import { section } from '../lib/public-content'

function Examples({ page, selectedExample, setSelectedExample }: { page: PublicPage; selectedExample: string; setSelectedExample: (id: string) => void }) {
  const pickerSection = section(page, 'picker', 'group')
  const examples = section(pickerSection, 'examples', 'examples').items
  const currentExample = examples.find(example => example.id === selectedExample) ?? examples[0]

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

      {/* Examples Grid */}
      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-7xl mx-auto">
            <div className="grid grid-cols-1 lg:grid-cols-3 gap-8">
              {/* Sidebar */}
              <div className="lg:col-span-1 space-y-4">
                <h2 className="text-2xl font-bold mb-6">
                  {pickerSection.intro?.title}
                </h2>
                {examples.length === 0 && <p className="text-sm text-muted-foreground">{pickerSection.fields?.emptyLabel}</p>}
                <div className="space-y-2">
                  {examples.map((example) => (
                    <Card
                      key={example.id}
                      className={`cursor-pointer transition-all hover:shadow-lg ${
                        currentExample?.id === example.id
                          ? 'ring-2 ring-vj-blue-500 dark:ring-vj-blue-400'
                          : ''
                      }`}
                      role="button"
                      tabIndex={0}
                      aria-pressed={currentExample?.id === example.id}
                      onClick={() => setSelectedExample(example.id)}
                      onKeyDown={event => {
                        if (event.key === 'Enter' || event.key === ' ') {
                          event.preventDefault()
                          setSelectedExample(example.id)
                        }
                      }}
                    >
                      <CardHeader className="p-4">
                        <div className="flex items-start gap-3">
                          <div className="p-2 rounded-lg bg-gradient-to-br from-vj-blue-500/10 to-vj-purple-500/10">
                            <ContentIcon icon={example.icon} className="w-5 h-5 text-vj-blue-500" />
                          </div>
                          <div className="flex-1 min-w-0">
                            <CardTitle className="text-base mb-1">
                              {example.title}
                            </CardTitle>
                            <CardDescription className="text-xs">
                              {example.description}
                            </CardDescription>
                            <Badge variant="secondary" className="mt-2 text-xs">
                              {example.category}
                            </Badge>
                          </div>
                        </div>
                      </CardHeader>
                    </Card>
                  ))}
                </div>
              </div>

              {/* Code Display */}
              {currentExample && <div className="lg:col-span-2">
                <Card className="h-full">
                  <CardHeader>
                    <div className="flex items-start justify-between">
                      <div>
                        <CardTitle className="text-2xl mb-2">
                          {currentExample.title}
                        </CardTitle>
                        <CardDescription>
                          {currentExample.description}
                        </CardDescription>
                      </div>
                      <Badge variant="vj">
                        {currentExample.category}
                      </Badge>
                    </div>
                  </CardHeader>
                  <CardContent>
                    <CodeBlock {...currentExample.snippet} />
                  </CardContent>
                </Card>
              </div>}
            </div>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}

export default function ExamplesRoute() {
  const [selectedExample, setSelectedExample] = useState('')
  return (
    <ManagedPage id="examples">
      {page => <Examples page={page} selectedExample={selectedExample} setSelectedExample={setSelectedExample} />}
    </ManagedPage>
  )
}
