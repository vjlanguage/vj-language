import ExternalEntry from '../components/ExternalEntry'
import React from 'react'
import { Link } from 'react-router-dom'
import { useTranslation } from 'react-i18next'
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
import { Badge } from '../components/ui/badge'
import { Button } from '../components/ui/button'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import { SITE_PATHS } from '../lib/site-map'

interface DocLinkCard {
  description: string
  descriptionZh: string
  href: string
  icon: React.ComponentType<{ className?: string }>
  label: string
  labelZh: string
}

interface DocSection {
  entries: DocLinkCard[]
  title: string
  titleZh: string
}

const DOCS_ROOT = 'https://github.com/vjlanguage/vj/blob/main/docs'

const ownerSources: DocLinkCard[] = [
  {
    label: 'Documentation Index',
    labelZh: '文档总索引',
    href: `${DOCS_ROOT}/README.md`,
    icon: Map,
    description: 'Start from the checked-in docs entrypoint that explains the real structure under `docs/`.',
    descriptionZh: '从仓库里的 `docs/README.md` 开始，先看 `docs/` 的真实结构入口。',
  },
  {
    label: 'Release Owner',
    labelZh: '发布 owner 文档',
    href: `${DOCS_ROOT}/project/RELEASE.md`,
    icon: Flag,
    description: 'Owns release identity, maturity boundary, public platform support, and artifact contract.',
    descriptionZh: '它负责版本身份、成熟度边界、公开平台支持与发布资产合同。',
  },
  {
    label: 'First-Time Setup',
    labelZh: '首次搭建指南',
    href: `${DOCS_ROOT}/guides/first-time-setup.md`,
    icon: Rocket,
    description: 'Owns the real onboarding path for bundle users and source-checkout contributors.',
    descriptionZh: '它负责真实的上手路径，包括 release bundle 用户与源码 checkout 贡献者。',
  },
  {
    label: 'Language Reference',
    labelZh: '语言参考',
    href: `${DOCS_ROOT}/reference/language-reference.md`,
    icon: Library,
    description: 'Reference surface for language constructs, syntax, and semantics.',
    descriptionZh: '语言结构、语法与语义的参考入口。',
  },
]

const documentationSections: DocSection[] = [
  {
    title: 'Reference & API Surfaces',
    titleZh: '参考与 API 入口',
    entries: [
      {
        label: 'API Reference',
        labelZh: 'API 参考',
        href: `${DOCS_ROOT}/reference/api-reference.md`,
        icon: FileCode2,
        description: 'General checked-in API reference material for the project surface.',
        descriptionZh: '项目表面的通用 API 参考资料。',
      },
      {
        label: 'Stdlib Reference',
        labelZh: '标准库参考',
        href: `${DOCS_ROOT}/reference/stdlib-reference.md`,
        icon: BookOpen,
        description: 'Language/library reference material for the current standard-library surface.',
        descriptionZh: '当前标准库表面的语言/库参考资料。',
      },
      {
        label: 'API Directory Index',
        labelZh: 'API 目录索引',
        href: `${DOCS_ROOT}/api/README.md`,
        icon: Boxes,
        description: 'Narrower API-specific docs such as the native linker API live here.',
        descriptionZh: '更窄的 API 专项文档在这里，例如 native linker API。',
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
        href: `${DOCS_ROOT}/guides/README.md`,
        icon: Map,
        description: 'Entry to setup, troubleshooting, modules, tooling, and contributor-focused guides.',
        descriptionZh: '进入 setup、troubleshooting、modules、tooling 与贡献者指南。',
      },
      {
        label: 'Troubleshooting',
        labelZh: '故障排查',
        href: `${DOCS_ROOT}/guides/TROUBLESHOOTING.md`,
        icon: Wrench,
        description: 'Current troubleshooting path for practical build/runtime/documentation issues.',
        descriptionZh: '面向真实构建、运行与文档问题的当前排查入口。',
      },
      {
        label: 'Testing Guide',
        labelZh: '测试指南',
        href: `${DOCS_ROOT}/guides/TESTING.md`,
        icon: Scale,
        description: 'Checked-in testing workflow and boundaries.',
        descriptionZh: '仓库内置的测试流程与边界说明。',
      },
    ],
  },
  {
    title: 'Architecture, Planning, and Stage Truth',
    titleZh: '架构、规划与阶段真相',
    entries: [
      {
        label: 'Architecture Overview',
        labelZh: '架构总览',
        href: `${DOCS_ROOT}/design/architecture-overview.md`,
        icon: FolderTree,
        description: 'High-level architecture owner for the current VJ compilation/runtime stack.',
        descriptionZh: '当前 VJ 编译/运行时栈的高层架构 owner。',
      },
      {
        label: 'Stages Index',
        labelZh: '阶段索引',
        href: `${DOCS_ROOT}/stages/README.md`,
        icon: Flag,
        description: 'Roadmap and stage-status entrypoint, separate from release-owner truth.',
        descriptionZh: '路线图与阶段状态入口，与 release owner 真相分开。',
      },
      {
        label: 'Contributing',
        labelZh: '贡献指南',
        href: `${DOCS_ROOT}/CONTRIBUTING.md`,
        icon: BookOpen,
        description: 'Contribution workflow, repo expectations, and working rules.',
        descriptionZh: '贡献流程、仓库约定与协作规则。',
      },
    ],
  },
]

const DocsEntryPage: React.FC = () => {
  const { i18n } = useTranslation()
  const isChinese = i18n.language.startsWith('zh')

  const structureFacts = isChinese
    ? [
        '当前公开文档入口的 owner 是 `docs/README.md`，不是网站里单独维护的一套虚构目录。',
        'API 材料目前分散在 `docs/reference/` 与 `docs/api/`，还不是一个完整生成的单页 API catalog。',
        'release、成熟度、平台支持与资产合同必须回到 `docs/project/RELEASE.md`，不能混进泛化 API 页面。',
      ]
    : [
        'The checked-in owner for the docs entrypoint is `docs/README.md`, not a separately invented website taxonomy.',
        'API material is currently split across `docs/reference/` and `docs/api/`, not a single complete generated API catalog.',
        'Release identity, maturity, platform support, and artifact contract must route back to `docs/project/RELEASE.md` rather than being folded into a generic API page.',
      ]

  return (
    <div className="flex flex-col min-h-screen">
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="max-w-5xl mx-auto">
            <AnimatedSection animation="fade">
              <div className="flex flex-col gap-6 text-center">
                <div className="flex flex-wrap items-center justify-center gap-3">
                  <Badge variant="vj" className="text-sm">
                    {isChinese ? 'Stage 10 文档入口对齐' : 'Stage 10 docs-entry alignment'}
                  </Badge>
                  <Badge variant="outline" className="text-sm">
                    {isChinese ? 'owner: docs/README.md' : 'Owner: docs/README.md'}
                  </Badge>
                  <Badge variant="outline" className="text-sm">
                    {isChinese ? '不是完整生成 API catalog' : 'Not a full generated API catalog'}
                  </Badge>
                </div>

                <h1 className="text-4xl md:text-5xl font-bold">
                  <GradientText animate={true}>
                    {isChinese ? '文档与 API 入口' : 'Docs & API Entry'}
                  </GradientText>
                </h1>

                <p className="mx-auto max-w-3xl text-lg text-muted-foreground">
                  {isChinese
                    ? '这个页面现在只做一件真实的事：把网站用户送进仓库中已经存在的文档结构。它不再假装自己拥有一份完整的标准库 API 搜索目录，而是如实反映 `docs/` 当前的入口、reference、guide、release owner 与架构文档。'
                    : 'This page now does one truthful job: send users into the documentation structure that already exists in the repository. It no longer pretends to own a complete searchable standard-library API catalog; it reflects the current `docs/` entrypoints, reference pages, guides, release owner, and architecture docs as they actually exist.'}
                </p>

                <div className="flex flex-wrap items-center justify-center gap-3">
                  <Button variant="gradient" size="lg" asChild>
                    <ExternalEntry href={`${DOCS_ROOT}/README.md`} target="_blank" rel="noopener noreferrer">
                      <BookOpen className="w-4 h-4 mr-2" />
                      {isChinese ? '打开 docs/README.md' : 'Open docs/README.md'}
                      <ExternalLink className="w-4 h-4 ml-2" />
                    </ExternalEntry>
                  </Button>
                  <Button variant="outline" size="lg" asChild>
                    <Link to={SITE_PATHS['getting-started']}>
                      {isChinese ? '返回安装与上手路径' : 'Back to getting started'}
                      <ArrowRight className="w-4 h-4 ml-2" />
                    </Link>
                  </Button>
                </div>
              </div>
            </AnimatedSection>
          </div>
        </div>
      </section>

      <AnimatedSection animation="slideUp" className="py-16">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto grid grid-cols-1 md:grid-cols-2 xl:grid-cols-4 gap-6">
            {ownerSources.map((source) => (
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
                    <ExternalEntry href={source.href} target="_blank" rel="noopener noreferrer">
                      {isChinese ? '查看 owner 文档' : 'Open owner doc'}
                      <ExternalLink className="w-4 h-4 ml-2" />
                    </ExternalEntry>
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
                  {isChinese ? '这个入口当前真实反映的结构' : 'What this entry now truthfully reflects'}
                </CardTitle>
                <CardDescription>
                  {isChinese
                    ? '网站上的 “Docs & API” 入口必须先反映仓库里已经存在的文档组织方式，而不是补造一个尚不存在的统一 API 门户。'
                    : 'The website’s Docs & API entry should reflect the documentation organization that already exists in the repo before inventing a unified API portal that does not yet exist.'}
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
            {documentationSections.map((section) => (
              <div key={section.title} className="space-y-5">
                <div className="space-y-2">
                  <h2 className="text-3xl font-bold">{isChinese ? section.titleZh : section.title}</h2>
                  <p className="text-muted-foreground">
                    {isChinese
                      ? '以下链接全部对应仓库里当前存在的文档位置。'
                      : 'Every link below points at a documentation location that currently exists in the repository.'}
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
                          <ExternalEntry href={entry.href} target="_blank" rel="noopener noreferrer">
                            {isChinese ? '打开文档' : 'Open doc'}
                            <ExternalLink className="w-4 h-4 ml-2" />
                          </ExternalEntry>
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
                  {isChinese ? '从网站继续往下走' : 'Continue from the website'}
                </CardTitle>
                <CardDescription>
                  {isChinese
                    ? '文档入口负责把结构说清楚；安装、版本与路线图则继续在各自页面收紧真相。'
                    : 'This page owns the structure handoff; install, release, and roadmap truth tighten on their own pages.'}
                </CardDescription>
              </CardHeader>
              <CardContent className="flex flex-wrap gap-3">
                <Button variant="outline" asChild>
                  <Link to={SITE_PATHS.download}>
                    {isChinese ? '下载与分发' : 'Download & Distribution'}
                  </Link>
                </Button>
                <Button variant="outline" asChild>
                  <Link to={SITE_PATHS.releases}>
                    {isChinese ? '发布线状态' : 'Release-line status'}
                  </Link>
                </Button>
                <Button variant="outline" asChild>
                  <Link to={SITE_PATHS.roadmap}>
                    {isChinese ? '路线图' : 'Roadmap'}
                  </Link>
                </Button>
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}

export default DocsEntryPage
