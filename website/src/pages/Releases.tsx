import ExternalEntry from '../components/ExternalEntry'
import React from 'react'
import { Link } from 'react-router-dom'
import { useTranslation } from 'react-i18next'
import {
  AlertTriangle,
  ArrowRight,
  Download,
  ExternalLink,
  FileText,
  GitCommitHorizontal,
  Package,
  ShieldAlert,
  Tag,
} from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import GradientText from '../components/GradientText'
import { Badge } from '../components/ui/badge'
import { Button } from '../components/ui/button'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import { SITE_PATHS } from '../lib/site-map'

interface ReleaseEntry {
  artifactStem: string
  date: string
  maturity: string
  maturityZh: string
  notes: string[]
  notesZh: string[]
  status: string
  statusZh: string
  version: string
}

const releaseEntries: ReleaseEntry[] = [
  {
    version: 'v1.0.0-beta.1',
    date: '2026-07-02',
    status: 'Current public line',
    statusZh: '当前公开版本线',
    maturity: 'Stage 9 prerelease on the Alpha / early Beta track',
    maturityZh: 'Stage 9 预发布，处于 Alpha / early Beta 轨道',
    artifactStem: 'vj-v1.0.0-beta.1-<target>',
    notes: [
      'This is the current checked-in release identity and the latest public prerelease line.',
      'Public onboarding still starts from the unpacked release bundle, not a system package-manager installer.',
      'The active release story is still Stage 9 productization and GA-closing work, not a finished stable launch.',
    ],
    notesZh: [
      '这是当前仓库已对齐的 release identity，也是最新公开预发布线。',
      '公开用户的安装入口仍然是解压后的 release bundle，而不是系统包管理器安装器。',
      '当前版本故事仍然是 Stage 9 产品化与 GA 收口过程，不是已经完成的稳定版发布。',
    ],
  },
  {
    version: 'v0.2.0-beta.1',
    date: '2026-07-01',
    status: 'Previous prerelease baseline',
    statusZh: '上一个预发布基线',
    maturity: 'Earlier Stage 9 prerelease used as the first upgrade baseline',
    maturityZh: '更早的 Stage 9 预发布，用作首个升级验证基线',
    artifactStem: 'vj-v0.2.0-beta.1-<target>',
    notes: [
      'This line exists as the prior prerelease baseline for upgrade and release-identity checks.',
      'It is not a stable milestone; it remains on the same Stage 9 prerelease family.',
      'Historical pre-beta implementation work belongs in changelog backfill, not in the current public release train.',
    ],
    notesZh: [
      '这一版本线作为更早的预发布基线，用于升级与 release identity 校验。',
      '它不是稳定里程碑，仍属于同一个 Stage 9 预发布家族。',
      '更早的实现历史应归入 changelog backfill，而不是伪装成当前公开 release train。',
    ],
  },
]

const ReleasesPage: React.FC = () => {
  const { i18n } = useTranslation()
  const isChinese = i18n.language.startsWith('zh')

  const summaryCards = [
    {
      icon: Tag,
      title: isChinese ? '当前发布身份' : 'Current release identity',
      description: isChinese
        ? '仓库当前公开版本线是 `v1.0.0-beta.1`，不是 `1.0.0` 稳定版。'
        : 'The current public line is `v1.0.0-beta.1`, not a `1.0.0` stable release.',
    },
    {
      icon: Package,
      title: isChinese ? '公开资产合同' : 'Public artifact contract',
      description: isChinese
        ? '公开发行资产命名沿用 `vj-<version>-<target>`，bundle 根目录公开 `bin/`、`docs/`、`CHANGELOG.md`、`VERSION` 与 `VERSION-NOTES.md`。'
        : 'Public release assets follow `vj-<version>-<target>`, with the bundle root exposing `bin/`, `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md`.',
    },
    {
      icon: ShieldAlert,
      title: isChinese ? '成熟度边界' : 'Maturity boundary',
      description: isChinese
        ? '当前公开线仍是 Stage 9 的 Alpha / early Beta 预发布，不应被描述成 GA、stable 或 production-ready。'
        : 'The public line is still a Stage 9 Alpha / early Beta prerelease and should not be described as GA, stable, or production-ready.',
    },
  ]

  const truthNotes = isChinese
    ? [
        '真实的当前 release train 只有 `v1.0.0-beta.1` 与 `v0.2.0-beta.1` 这条已记录的 Stage 9 预发布线。',
        '`CHANGELOG.md` 的 Historical Backfill 是恢复的旧实现历史，不等于当前公开版本时间线。',
        '网站上的发布页必须从 `VERSION`、`VERSION-NOTES.md`、`CHANGELOG.md` 与 `docs/project/RELEASE.md` 取真相，而不是拼装 marketing milestone。',
      ]
    : [
        'The truthful current release train is the recorded Stage 9 prerelease pair `v1.0.0-beta.1` and `v0.2.0-beta.1`.',
        'The `Historical Backfill` section in `CHANGELOG.md` is recovered implementation history, not the live public release timeline.',
        'The website release page should take truth from `VERSION`, `VERSION-NOTES.md`, `CHANGELOG.md`, and `docs/project/RELEASE.md` rather than inventing marketing milestones.',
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
                    {isChinese ? 'Stage 10 版本线对齐' : 'Stage 10 release truth alignment'}
                  </Badge>
                  <Badge variant="outline" className="text-sm">
                    {isChinese ? '当前公开版本: v1.0.0-beta.1' : 'Current public line: v1.0.0-beta.1'}
                  </Badge>
                  <Badge variant="outline" className="text-sm">
                    Alpha / early Beta
                  </Badge>
                </div>

                <h1 className="text-4xl md:text-5xl font-bold">
                  <GradientText animate={true}>
                    {isChinese ? '发布线与版本真相' : 'Release Line & Version Truth'}
                  </GradientText>
                </h1>

                <p className="mx-auto max-w-3xl text-lg text-muted-foreground">
                  {isChinese
                    ? '这个页面只描述当前真实公开的 VJ 版本故事：Stage 9 预发布线、真实 bundle 命名、以及当前还没有进入 GA 的成熟度边界。它不应该虚构 `1.0` 稳定时间线或未发布的大版本里程碑。'
                    : 'This page describes the real public VJ version story only: the Stage 9 prerelease line, the real bundle naming contract, and the current not-yet-GA maturity boundary. It should not invent a `1.0` stable timeline or unpublished major milestones.'}
                </p>

                <div className="flex flex-wrap items-center justify-center gap-3">
                  <Button variant="gradient" size="lg" asChild>
                    <ExternalEntry href="https://github.com/vjlanguage/vj/releases" target="_blank" rel="noopener noreferrer">
                      <Download className="w-4 h-4 mr-2" />
                      {isChinese ? '打开 GitHub Releases' : 'Open GitHub Releases'}
                      <ExternalLink className="w-4 h-4 ml-2" />
                    </ExternalEntry>
                  </Button>
                  <Button variant="outline" size="lg" asChild>
                    <Link to={SITE_PATHS.download}>
                      {isChinese ? '查看安装入口' : 'View install entrypoint'}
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
          <div className="max-w-6xl mx-auto grid grid-cols-1 md:grid-cols-3 gap-6">
            {summaryCards.map((card) => (
              <Card key={card.title} className="h-full border-border/70 bg-card/80">
                <CardHeader>
                  <CardTitle className="flex items-center gap-3 text-xl">
                    <card.icon className="w-5 h-5 text-vj-blue-500" />
                    {card.title}
                  </CardTitle>
                  <CardDescription>{card.description}</CardDescription>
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
              <Card key={release.version} className={index === 0 ? 'border-vj-blue-500/50 bg-card/95' : 'border-border/70 bg-card/90'}>
                <CardHeader className="space-y-5">
                  <div className="flex flex-wrap items-center gap-3">
                    <Badge variant={index === 0 ? 'vj' : 'outline'}>{release.version}</Badge>
                    <Badge variant="outline">{isChinese ? release.statusZh : release.status}</Badge>
                    <span className="text-sm text-muted-foreground">{release.date}</span>
                  </div>

                  <div className="grid gap-4 md:grid-cols-[1.2fr_0.8fr]">
                    <div className="space-y-3">
                      <CardTitle className="text-2xl">
                        {isChinese ? release.maturityZh : release.maturity}
                      </CardTitle>
                      <CardDescription>
                        {isChinese
                          ? '发布资产命名与当前公开成熟度都必须跟随 repo 里的 release owner，而不是单独在网站里创造另一条时间线。'
                          : 'Artifact naming and public maturity both have to follow the repo release owner rather than creating a second timeline inside the website.'}
                      </CardDescription>
                    </div>

                    <div className="rounded-2xl border border-border/60 bg-background/70 p-4">
                      <div className="flex items-center gap-2 text-sm font-semibold">
                        <Package className="w-4 h-4 text-vj-blue-500" />
                        {isChinese ? '资产命名' : 'Artifact stem'}
                      </div>
                      <p className="mt-2 font-mono text-sm text-muted-foreground">{release.artifactStem}</p>
                    </div>
                  </div>
                </CardHeader>

                <CardContent className="space-y-4">
                  {(isChinese ? release.notesZh : release.notes).map((note) => (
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
                  {isChinese ? '这个页面明确不声称什么' : 'What this page explicitly does not claim'}
                </CardTitle>
                <CardDescription>
                  {isChinese
                    ? '公开发布故事必须尊重当前 Stage 9 状态边界。'
                    : 'Public release copy has to respect the current Stage 9 boundary.'}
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
                  {isChinese ? '版本真相来源' : 'Release truth sources'}
                </CardTitle>
                <CardDescription>
                  {isChinese
                    ? '这些入口共同定义当前版本身份、成熟度和公开资产合同。'
                    : 'These entrypoints jointly define the current release identity, maturity, and public artifact contract.'}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-4">
                <div className="rounded-2xl border border-border/60 bg-background/75 p-4">
                  <p className="font-semibold">{isChinese ? 'checked-in mirrors' : 'Checked-in mirrors'}</p>
                  <p className="mt-2 text-sm text-muted-foreground">
                    `VERSION`, `VERSION-NOTES.md`, and `CHANGELOG.md` all carry the current `v1.0.0-beta.1` line.
                  </p>
                </div>
                <div className="rounded-2xl border border-border/60 bg-background/75 p-4">
                  <p className="font-semibold">{isChinese ? '发布治理 owner' : 'Release-governance owner'}</p>
                  <p className="mt-2 text-sm text-muted-foreground">
                    {isChinese
                      ? '`docs/project/RELEASE.md` 是版本身份、成熟度边界、GA 状态与资产合同的规范 owner。'
                      : '`docs/project/RELEASE.md` is the owner for identity, maturity boundary, GA status, and artifact contract.'}
                  </p>
                </div>
                <div className="flex flex-wrap gap-3 pt-2">
                  <Button variant="outline" asChild>
                    <Link to={SITE_PATHS.download}>
                      {isChinese ? '查看下载路径' : 'See download path'}
                    </Link>
                  </Button>
                  <Button variant="outline" asChild>
                    <Link to={SITE_PATHS['getting-started']}>
                      {isChinese ? '查看入门路径' : 'See onboarding path'}
                    </Link>
                  </Button>
                  <Button variant="gradient" asChild>
                    <ExternalEntry href="https://github.com/vjlanguage/vj/blob/main/CHANGELOG.md" target="_blank" rel="noopener noreferrer">
                      {isChinese ? '打开 Changelog' : 'Open changelog'}
                      <ExternalLink className="w-4 h-4 ml-2" />
                    </ExternalEntry>
                  </Button>
                </div>
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}

export default ReleasesPage
