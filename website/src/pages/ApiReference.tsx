import ActionButtons from '../components/ActionButtons'
import ManagedLink from '../components/ManagedLink'
import React from 'react'
import {
  ArrowRight,
  BookOpen,
  Boxes,
  ExternalLink,
  FileCode2,
  Flag,
  FolderTree,
  Library,
  Map,
  Rocket,
  Scale,
  Wrench,
} from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import GradientText from '../components/GradientText'
import { Button } from '../components/ui/button'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import type { PublicPage } from '../../content/contracts'
import { placement, section } from '../lib/public-content'

interface DocLinkCard {
  description: string
  descriptionZh: string
  actionId: string
  icon: React.ComponentType<{ className?: string }>
  label: string
  labelZh: string
}

interface DocSection {
  entries: DocLinkCard[]
  title: string
  titleZh: string
}

const ownerSources: DocLinkCard[] = [
  {
    label: 'Documentation Index',
    labelZh: '文档总索引',
    actionId: 'docsIndex',
    icon: Map,
    description: 'Find tutorials and reference material by topic.',
    descriptionZh: '按主题查找教程与参考资料。',
  },
  {
    label: 'Release guide',
    labelZh: '发布指南',
    actionId: 'releaseOwner',
    icon: Flag,
    description: 'Check release packaging and platform requirements.',
    descriptionZh: '查看发布包结构和平台要求。',
  },
  {
    label: 'First-Time Setup',
    labelZh: '首次搭建指南',
    actionId: 'firstTimeSetup',
    icon: Rocket,
    description: 'Prepare a toolchain or a development environment.',
    descriptionZh: '准备工具链或开发环境。',
  },
  {
    label: 'Language Reference',
    labelZh: '语言参考',
    actionId: 'languageReference',
    icon: Library,
    description: 'Look up syntax and language semantics.',
    descriptionZh: '查询语法与语言语义。',
  },
]

const documentationSections: DocSection[] = [
  {
    title: 'Language and API reference',
    titleZh: '参考与 API 入口',
    entries: [
      {
        label: 'API Reference',
        labelZh: 'API 参考',
        actionId: 'apiReference',
        icon: FileCode2,
        description: 'Look up API usage and examples.',
        descriptionZh: '查看 API 用法与示例。',
      },
      {
        label: 'Stdlib Reference',
        labelZh: '标准库参考',
        actionId: 'stdlibReference',
        icon: BookOpen,
        description: 'Explore standard library modules and functions.',
        descriptionZh: '查找标准库模块与函数。',
      },
      {
        label: 'API Directory Index',
        labelZh: 'API 目录索引',
        actionId: 'apiDirectory',
        icon: Boxes,
        description: 'Find detailed guides for individual APIs.',
        descriptionZh: '查看特定 API 的详细说明。',
      },
    ],
  },
  {
    title: 'Guides & Operations',
    titleZh: '指南与操作文档',
    entries: [
      {
        label: 'Guides Index',
        labelZh: '指南索引',
        actionId: 'guidesIndex',
        icon: Map,
        description: 'Find guides for setup, modules and development tools.',
        descriptionZh: '查找安装、模块与开发工具指南。',
      },
      {
        label: 'Troubleshooting',
        labelZh: '故障排查',
        actionId: 'troubleshootingGuide',
        icon: Wrench,
        description: 'Investigate build and runtime errors.',
        descriptionZh: '排查构建和运行错误。',
      },
      {
        label: 'Testing Guide',
        labelZh: '测试指南',
        actionId: 'testingGuide',
        icon: Scale,
        description: 'Choose tests for the code you changed.',
        descriptionZh: '为修改的代码选择合适的测试。',
      },
    ],
  },
  {
    title: 'Architecture and project history',
    titleZh: '架构与项目历史',
    entries: [
      {
        label: 'Architecture Overview',
        labelZh: '架构总览',
        actionId: 'architectureOverview',
        icon: FolderTree,
        description: 'Explore compiler and runtime components.',
        descriptionZh: '了解编译器与运行时组件。',
      },
      {
        label: 'Stages Index',
        labelZh: '阶段索引',
        actionId: 'stagesIndex',
        icon: Flag,
        description: 'Read historical project milestones.',
        descriptionZh: '查阅项目历史里程碑。',
      },
      {
        label: 'Contributing',
        labelZh: '贡献指南',
        actionId: 'contributingGuide',
        icon: BookOpen,
        description: 'Review the contribution process.',
        descriptionZh: '了解参与开发的流程。',
      },
    ],
  },
]

const DocsEntryPage: React.FC<{ page: PublicPage }> = ({ page }) => {
  const documentationActions = section(page, 'documentationLinks', 'actions').actions
  const siteActions = section(page, 'relatedPages', 'actions').actions
  const isChinese = page.locale === 'zh'
  const visibleSources = ownerSources.filter(source => placement(documentationActions, source.actionId)?.href)
  const visibleSections = documentationSections
    .map(group => ({
      ...group,
      entries: group.entries.filter(entry => placement(documentationActions, entry.actionId)?.href),
    }))
    .filter(group => group.entries.length > 0)

  const structureFacts = isChinese
    ? [
        '语言指南介绍基础语法和常用功能。',
        'API 参考收录标准库模块与接口。',
        '开始使用页面介绍安装和第一个程序。',
      ]
    : [
        'The language guide covers syntax and common features.',
        'The API reference lists standard library modules and interfaces.',
        'The getting started pages cover installation and your first program.',
      ]

  return (
    <div className="flex flex-col min-h-screen">
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="max-w-5xl mx-auto">
            <AnimatedSection animation="fade">
              <div className="flex flex-col gap-6 text-center">
                <h1 className="text-4xl md:text-5xl font-bold">
                  <GradientText animate={true}>
                    {page.hero.title}
                  </GradientText>
                </h1>

                <p className="mx-auto max-w-3xl text-lg text-muted-foreground">
                  {isChinese ? '查阅语言教程、标准库与开发工具的公开文档。' : 'Explore public guides for the language, standard library and tools.'}
                </p>

                <div className="flex flex-wrap items-center justify-center gap-3">
                  <ActionButtons actions={page.hero.actions} size="lg" styles={{
                    'docs-index': { variant: 'gradient', leading: BookOpen, trailing: ExternalLink },
                    'getting-started': { trailing: ArrowRight },
                  }} />
                </div>
              </div>
            </AnimatedSection>
          </div>
        </div>
      </section>

      <AnimatedSection animation="slideUp" className="py-16">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto grid grid-cols-1 md:grid-cols-2 xl:grid-cols-4 gap-6">
            {visibleSources.map((source) => (
              <Card key={source.label} className="h-full border-border/70 bg-card/85">
                <CardHeader>
                  <CardTitle className="flex items-center gap-3 text-xl">
                    <source.icon className="w-5 h-5 text-vj-blue-500" />
                    {isChinese ? source.labelZh : source.label}
                  </CardTitle>
                  <CardDescription>{isChinese ? source.descriptionZh : source.description}</CardDescription>
                </CardHeader>
                <CardContent>
                  <Button variant="outline" size="sm" asChild>
                    <ManagedLink action={placement(documentationActions, source.actionId)}>
                      {placement(documentationActions, source.actionId)?.label}
                      <ExternalLink className="w-4 h-4 ml-2" />
                    </ManagedLink>
                  </Button>
                </CardContent>
              </Card>
            ))}
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-5xl mx-auto">
            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {isChinese ? '查找文档' : 'Explore the documentation'}
                </CardTitle>
                <CardDescription>
                  {isChinese ? '请阅读与你的工具链版本对应的文档。' : 'Use the documentation for your toolchain version.'}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-4">
                {structureFacts.map((fact) => (
                  <div key={fact} className="rounded-2xl border border-border/60 bg-background/75 p-4 text-sm text-muted-foreground">
                    {fact}
                  </div>
                ))}
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto space-y-10">
            {visibleSections.map((section) => (
              <div key={section.title} className="space-y-5">
                <div className="space-y-2">
                  <h2 className="text-3xl font-bold">{isChinese ? section.titleZh : section.title}</h2>
                  <p className="text-muted-foreground">
                    {isChinese ? '从以下文档中选择一个主题。' : 'Choose a topic to explore.'}
                  </p>
                </div>

                <div className="grid grid-cols-1 md:grid-cols-3 gap-6">
                  {section.entries.map((entry) => (
                    <Card key={entry.label} className="h-full border-border/70 bg-card/85">
                      <CardHeader>
                        <CardTitle className="flex items-center gap-3 text-xl">
                          <entry.icon className="w-5 h-5 text-vj-blue-500" />
                          {isChinese ? entry.labelZh : entry.label}
                        </CardTitle>
                        <CardDescription>{isChinese ? entry.descriptionZh : entry.description}</CardDescription>
                      </CardHeader>
                      <CardContent>
                        <Button variant="outline" size="sm" asChild>
                          <ManagedLink action={placement(documentationActions, entry.actionId)}>
                            {placement(documentationActions, entry.actionId)?.label}
                            <ExternalLink className="w-4 h-4 ml-2" />
                          </ManagedLink>
                        </Button>
                      </CardContent>
                    </Card>
                  ))}
                </div>
              </div>
            ))}
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="pb-20">
        <div className="container mx-auto px-4">
          <div className="max-w-5xl mx-auto">
            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {isChinese ? '相关页面' : 'Related pages'}
                </CardTitle>
                <CardDescription>
                  {isChinese ? '下载工具链、查看版本说明或了解开发计划。' : 'Download a toolchain, check release notes or explore development plans.'}
                </CardDescription>
              </CardHeader>
              <CardContent className="flex flex-wrap gap-3">
                <ActionButtons actions={siteActions} />
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}

export default DocsEntryPage
