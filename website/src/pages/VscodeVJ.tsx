import ExternalEntry from '../components/ExternalEntry'
import React from 'react'
import { Link } from 'react-router-dom'
import { useTranslation } from 'react-i18next'
import {
  ArrowRight,
  BookOpen,
  Bug,
  CheckCircle2,
  Cog,
  Code2,
  ExternalLink,
  FileSearch,
  FlaskConical,
  FolderTree,
  Keyboard,
  PackageCheck,
  PlayCircle,
  Package,
  PanelsTopLeft,
  ShieldCheck,
  TriangleAlert,
  Wrench,
} from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import GradientText from '../components/GradientText'
import { Badge } from '../components/ui/badge'
import { Button } from '../components/ui/button'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import { SITE_PATHS } from '../lib/site-map'

const MARKETPLACE_URL =
  'https://marketplace.visualstudio.com/items?itemName=vj-lang.vj-language'
const README_URL = 'https://github.com/vjlanguage/vj/tree/main/vscode-vj#readme'
const LIMITATIONS_URL =
  'https://github.com/vjlanguage/vj/blob/main/vscode-vj/docs/KNOWN_LIMITATIONS.md'
const PACKAGE_URL = 'https://github.com/vjlanguage/vj/blob/main/vscode-vj/package.json'
const CHANGELOG_URL = 'https://github.com/vjlanguage/vj/blob/main/vscode-vj/CHANGELOG.md'
const TROUBLESHOOTING_URL =
  'https://github.com/vjlanguage/vj/blob/main/vscode-vj/docs/TROUBLESHOOTING.md'
const ISSUES_URL = 'https://github.com/vjlanguage/vj/issues'

const VscodeVJPage: React.FC = () => {
  const { i18n } = useTranslation()
  const isZh = i18n.language.startsWith('zh')

  const productSignals = [
    {
      icon: PackageCheck,
      title: isZh ? '包身份与公开名称一致' : 'Package identity matches the public name',
      description: isZh
        ? '当前包元数据明确给出扩展 id `vj-language`、display name `VJ Language`、publisher `vj-lang`、版本 `0.2.27`，并且这些身份已经对应真实 VSIX 打包路径。'
        : 'The package metadata already defines the shipped identity directly: extension id `vj-language`, display name `VJ Language`, publisher `vj-lang`, and version `0.2.27`, all tied to a real VSIX packaging path.',
    },
    {
      icon: Code2,
      title: isZh ? 'README 所承认的编辑器能力已发出' : 'The README-backed editor surface is shipped',
      description: isZh
        ? '当前支持面不只是语法与诊断，还包括 completion、signature help、find references、workspace/document symbol、格式化入口与最小调试入口。'
        : 'The shipped support surface is broader than syntax plus diagnostics: it also includes completion, signature help, find references, workspace/document symbols, formatting entry, and a minimal debug entrypoint.',
    },
    {
      icon: ShieldCheck,
      title: isZh ? '网站文案回到 owner 文档' : 'Website copy now defers to owner docs',
      description: isZh
        ? '这个页面不再自己发明一套扩展故事，而是把 README、KNOWN_LIMITATIONS、package.json、CHANGELOG 已经声明的内容压缩成公共入口。'
        : 'This page no longer invents a second extension story; it compresses what the README, KNOWN_LIMITATIONS, package.json, and CHANGELOG already declare into one public entry.',
    },
  ]

  const metadataSnapshot = [
    {
      icon: Package,
      title: isZh ? '已发包身份' : 'Shipped package identity',
      description: isZh
        ? '扩展 id `vj-language`，display name `VJ Language`，publisher `vj-lang`，版本 `0.2.27`。'
        : 'Extension id `vj-language`, display name `VJ Language`, publisher `vj-lang`, version `0.2.27`.',
    },
    {
      icon: PanelsTopLeft,
      title: isZh ? '激活与宿主边界' : 'Activation and host boundary',
      description: isZh
        ? '包元数据当前声明 `onLanguage:vj`、`onDebug`、`onDebugResolve:vj` 激活事件，并要求 VS Code `^1.75.0`。'
        : 'Package metadata currently declares `onLanguage:vj`, `onDebug`, and `onDebugResolve:vj` activation events and targets VS Code `^1.75.0`.',
    },
    {
      icon: Cog,
      title: isZh ? '已发命令与设置' : 'Shipped commands and settings',
      description: isZh
        ? '扩展已发命令包括 `VJ: Restart Language Server`、`VJ: Show Syntax Tree`、`VJ: Format Document`；公开设置包括 `vj.maxNumberOfProblems`、`vj.trace.server`、`vj.compiler.path`、`vj.format.vjfmtPath`。'
        : 'The shipped commands are `VJ: Restart Language Server`, `VJ: Show Syntax Tree`, and `VJ: Format Document`; public settings include `vj.maxNumberOfProblems`, `vj.trace.server`, `vj.compiler.path`, and `vj.format.vjfmtPath`.',
    },
  ]

  const installPaths = [
    {
      icon: ExternalLink,
      title: isZh ? 'Marketplace 安装' : 'Marketplace install',
      description: isZh
        ? 'Marketplace 条目仍可访问，但当前 `0.2.27` 本地包尚未完成公开同步；GA 前不要把页面内容当作当前版本合同。'
        : 'The Marketplace listing is still reachable, but the local `0.2.27` package is not publicly synchronized yet; do not treat its page content as the current release contract before GA.',
    },
    {
      icon: Package,
      title: isZh ? '本地 VSIX 安装 / 升级' : 'Local VSIX install / upgrade',
      description: isZh
        ? '仓库里已有真实的本地打包与升级路径：`cd vscode-vj && npm run vs:local`。这会重新打包 `vj-language-<version>.vsix` 并使用 `--force` 覆盖本地已安装版本。'
        : 'The repo already ships a real local package and upgrade path: `cd vscode-vj && npm run vs:local`. That rebuilds `vj-language-<version>.vsix` and force-installs it over an existing local copy.',
    },
    {
      icon: FlaskConical,
      title: isZh ? 'Cursor 本地安装' : 'Cursor local install',
      description: isZh
        ? 'Cursor 的本地升级命令也已经收口到扩展 README：`cd vscode-vj && npm run cursor:local`。'
        : 'The local Cursor upgrade path is also documented in the extension README: `cd vscode-vj && npm run cursor:local`.',
    },
  ]

  const installCtas = [
    {
      title: isZh ? 'Marketplace 发布门禁' : 'Marketplace publication gate',
      audience: isZh ? 'GA 前的公开同步' : 'Public synchronization before GA',
      description: isZh
        ? '本地 VSIX 已通过编译、测试和包内容审计，但 Marketplace 仍等待具备 publisher 权限的 PAT 完成同步。'
        : 'The local VSIX passed compilation, tests, and package-content audits, but Marketplace synchronization still requires a publisher-authorized PAT.',
      actionLabel: isZh ? '查看 Marketplace 条目' : 'View Marketplace listing',
      href: MARKETPLACE_URL,
      code: null,
    },
    {
      title: isZh ? '本地 VS Code VSIX 安装 / 升级' : 'Local VS Code VSIX install / upgrade',
      audience: isZh ? '面向仓库 checkout 用户' : 'For repo checkout users',
      description: isZh
        ? '如果你正在这个仓库里验证或升级本地扩展，用 owner README 里的真实命令重打包并强制覆盖安装。'
        : 'If you are validating or upgrading the extension from this repo checkout, use the real owner-documented command to rebuild the VSIX and force-install it.',
      actionLabel: isZh ? '查看安装说明' : 'Read install docs',
      href: README_URL,
      code: 'cd vscode-vj && npm run vs:local',
    },
    {
      title: isZh ? '本地 Cursor VSIX 安装 / 升级' : 'Local Cursor VSIX install / upgrade',
      audience: isZh ? '面向 Cursor 用户' : 'For Cursor users',
      description: isZh
        ? 'Cursor 本地路径不是猜测出来的兼容说明，而是扩展 owner 文档已经给出的真实安装命令。'
        : 'The local Cursor lane is not a guessed compatibility note; it is a real install command already documented by the extension owner.',
      actionLabel: isZh ? '查看故障排查' : 'Read troubleshooting',
      href: TROUBLESHOOTING_URL,
      code: 'cd vscode-vj && npm run cursor:local',
    },
  ]

  const shippedSurface = [
    {
      icon: Code2,
      title: isZh ? '编辑与语言支持' : 'Editing and language support',
      description: isZh
        ? '当前已发能力包括 `.vj` 语法高亮、Markdown ` ```vj ` 代码块注入、诊断、hover、completion、signature help，以及 same-file 与已支持 import/module 路径下的 definition / references。'
        : 'The shipped surface includes `.vj` syntax highlighting, Markdown ` ```vj ` code-block injection, diagnostics, hover, completion, signature help, and definition / references support for same-file plus supported import/module paths.',
    },
    {
      icon: FolderTree,
      title: isZh ? '项目级符号能力' : 'Project-level symbol support',
      description: isZh
        ? 'workspace symbol / document symbol 已支持小型多文件工作区，但当前仍依赖已打开或已导入的工作区文档，不是完整全局索引。'
        : 'Workspace symbols and document symbols work on small multi-file workspaces, but they still depend on opened or imported workspace documents rather than full global indexing.',
    },
    {
      icon: Wrench,
      title: isZh ? '格式化入口' : 'Formatter entrypoint',
      description: isZh
        ? '扩展公开的是基础 `vjfmt` 格式化入口，而不是一个无风险的 format-on-save 承诺。真正使用时需要显式触发，并按 README 配置 `vj.format.vjfmtPath`。'
        : 'The extension ships a basic `vjfmt` formatter entrypoint, not a safe format-on-save promise. Use it explicitly and configure `vj.format.vjfmtPath` as described in the README.',
    },
    {
      icon: PlayCircle,
      title: isZh ? '最小调试能力' : 'Minimal debug surface',
      description: isZh
        ? '调试面当前只承诺最小 happy path：启动 `.vj` 程序、stop on entry、continue 和 pause。'
        : 'The debugger only claims the documented minimal happy path: launch a `.vj` program, stop on entry, continue, and pause.',
    },
  ]

  const knownLimitations = [
    {
      icon: TriangleAlert,
      title: isZh ? '格式化会剥离注释' : 'Formatting strips comments',
      description: isZh
        ? '`vjfmt` 当前会移除所有行注释和块注释，因此网站不能把它描述成安全的自动格式化能力。'
        : '`vjfmt` currently removes line and block comments, so the website cannot describe formatting as a safe automatic action.',
    },
    {
      icon: Bug,
      title: isZh ? '调试能力故意保持收窄' : 'Debug support is intentionally narrow',
      description: isZh
        ? '当前已知限制明确排除了 conditional breakpoints、function breakpoints，以及 step over / step in / step out。'
        : 'The current shipped contract explicitly excludes conditional breakpoints, function breakpoints, and step over / step in / step out.',
    },
    {
      icon: FileSearch,
      title: isZh ? '跨文件导航不是全量 import 解析器' : 'Cross-file navigation is not a full import resolver',
      description: isZh
        ? 'definition 与模块解析只覆盖当前已支持的 import/module 路径；未支持的 import 风格仍可能无法解析。'
        : 'Definition and module resolution only cover the currently supported import/module paths; unsupported import styles can still remain unresolved.',
    },
    {
      icon: Keyboard,
      title: isZh ? '工作区能力仍是小范围模型' : 'Workspace support is still small-scope',
      description: isZh
        ? 'workspace symbol 当前没有全工作区索引，搜索仍以小型工作区、前缀匹配和已打开文档为主。'
        : 'Workspace symbol support does not have full workspace indexing yet; it is still geared toward small workspaces, prefix matching, and opened documents.',
    },
  ]

  const evidenceLinks = [
    {
      icon: BookOpen,
      title: isZh ? 'README' : 'README',
      body: isZh
        ? '扩展的公开功能说明、VSIX 安装与本地升级命令都以这里为准。'
        : 'The public feature summary plus VSIX install and local-upgrade commands live here.',
      href: README_URL,
    },
    {
      icon: FileSearch,
      title: isZh ? '已知限制' : 'Known limitations',
      body: isZh
        ? '当前能力边界与未支持行为在这里收口，而不是由网站自行猜测。'
        : 'Current capability boundaries and unsupported behaviors are documented here rather than guessed by the website.',
      href: LIMITATIONS_URL,
    },
    {
      icon: Bug,
      title: isZh ? '扩展元数据' : 'Package metadata',
      body: isZh
        ? '扩展 display name、publisher、version、激活事件与调试贡献以包元数据为准。'
        : 'Display name, publisher, version, activation events, and debugger contributions are owned by the package metadata.',
      href: PACKAGE_URL,
    },
    {
      icon: CheckCircle2,
      title: isZh ? '变更记录' : 'Changelog',
      body: isZh
        ? '最新版本变更说明已经把 README 与元数据同步作为正式已发内容写进 changelog。'
        : 'The latest release notes explicitly record the metadata and README synchronization as shipped work.',
      href: CHANGELOG_URL,
    },
  ]

  const landingChecklist = [
    {
      icon: ExternalLink,
      title: isZh ? '先使用已验证本地 VSIX' : 'Start with the verified local VSIX',
      description: isZh
        ? 'Marketplace 页面正在等待当前版本同步；现在使用 owner 文档中的本地 VSIX 命令，避免安装过期公开包。'
        : 'The Marketplace page is waiting for the current version to be synchronized; use the owner-documented local VSIX command to avoid installing stale public content.',
      actionLabel: isZh ? '查看本地路径' : 'View local path',
      href: README_URL,
    },
    {
      icon: Package,
      title: isZh ? '仓库验证用户走本地 VSIX 路径' : 'Repo checkout users use the local VSIX lane',
      description: isZh
        ? '如果你在这个仓库里验证、调试或升级扩展，使用 owner 文档里的 `npm run vs:local` / `npm run cursor:local`。'
        : 'If you are validating, debugging, or upgrading from this repo checkout, use the owner-documented `npm run vs:local` or `npm run cursor:local` paths.',
      actionLabel: isZh ? '查看本地路径' : 'View local lanes',
      href: '#install-lanes',
    },
    {
      icon: CheckCircle2,
      title: isZh ? '在这里判断它是否适合你的当前需求' : 'Use this page to judge fit quickly',
      description: isZh
        ? '这个页面先把已发能力、版本边界、调试范围和已知限制放在一起，避免你在多个 owner 文档之间来回跳。'
        : 'This page puts the shipped surface, version boundary, debug scope, and known limitations together so you do not have to bounce across multiple owner docs first.',
      actionLabel: isZh ? '查看已发能力' : 'Review shipped surface',
      href: '#shipped-surface',
    },
    {
      icon: Bug,
      title: isZh ? '问题与边界回到 owner 文档和 issue tracker' : 'Problems and boundaries go back to owner docs',
      description: isZh
        ? '当你需要更细的能力边界、故障排查或反馈入口时，直接回到 README、KNOWN_LIMITATIONS、TROUBLESHOOTING 与 issue tracker。'
        : 'When you need more detail, troubleshooting, or a feedback path, go straight back to the README, KNOWN_LIMITATIONS, TROUBLESHOOTING docs, and the issue tracker.',
      actionLabel: isZh ? '查看支持路径' : 'Open support path',
      href: '#owner-links',
    },
  ]

  return (
    <div className="flex min-h-screen flex-col">
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-5xl">
            <AnimatedSection animation="fade">
              <div className="flex flex-col gap-6 text-center">
                <div className="flex flex-wrap items-center justify-center gap-3">
                  <Badge variant="vj" className="text-sm">
                    {isZh ? 'Stage 10 vscode-vj 产品页' : 'Stage 10 vscode-vj product page'}
                  </Badge>
                  <Badge variant="outline" className="text-sm">
                    {isZh ? '扩展版本: 0.2.27' : 'Extension version: 0.2.27'}
                  </Badge>
                  <Badge variant="outline" className="text-sm">
                    {isZh ? '公开支持面已成形' : 'Public-facing surface is real'}
                  </Badge>
                </div>

                <h1 className="text-4xl md:text-5xl font-bold">
                  <GradientText animate={true}>
                    {isZh ? 'vscode-vj / VS Code 扩展' : 'vscode-vj / VS Code Extension'}
                  </GradientText>
                </h1>

                <p className="mx-auto max-w-3xl text-lg text-muted-foreground">
                  {isZh
                    ? '网站现在用一个独立路由承接 `vscode-vj` 的公开入口：它直接复述已发包元数据与 owner 文档，并把 Marketplace 安装与本地 VSIX 安装/升级路径明确拆开，而不是再写一套不同的产品说法。'
                    : 'The website now uses a dedicated route as the public entry for `vscode-vj`: it repeats the shipped package metadata and owner docs directly, and it separates Marketplace install from local VSIX install and upgrade instead of writing a second product story.'}
                </p>

                <div className="flex flex-wrap items-center justify-center gap-3">
                  <Button variant="gradient" size="lg" asChild>
                    <ExternalEntry href={MARKETPLACE_URL} target="_blank" rel="noopener noreferrer">
                      {isZh ? '打开 Marketplace' : 'Open Marketplace'}
                      <ExternalLink className="ml-2 h-4 w-4" />
                    </ExternalEntry>
                  </Button>
                  <Button variant="outline" size="lg" asChild>
                    <a href="#install-lanes">
                      {isZh ? '查看本地 VSIX 路径' : 'View local VSIX paths'}
                      <ArrowRight className="ml-2 h-4 w-4" />
                    </a>
                  </Button>
                  <Button variant="outline" size="lg" asChild>
                    <ExternalEntry href={README_URL} target="_blank" rel="noopener noreferrer">
                      {isZh ? '查看扩展 README' : 'Read extension README'}
                      <ExternalLink className="ml-2 h-4 w-4" />
                    </ExternalEntry>
                  </Button>
                </div>
              </div>
            </AnimatedSection>
          </div>
        </div>
      </section>

      <AnimatedSection animation="slideUp" className="py-16">
        <div className="container mx-auto px-4">
          <div className="mx-auto grid max-w-6xl grid-cols-1 gap-6 md:grid-cols-3">
            {productSignals.map((signal) => (
              <Card key={signal.title} className="h-full border-border/70 bg-card/90">
                <CardHeader>
                  <CardTitle className="flex items-center gap-3 text-xl">
                    <signal.icon className="h-5 w-5 text-vj-blue-500" />
                    {signal.title}
                  </CardTitle>
                  <CardDescription>{signal.description}</CardDescription>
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
                {isZh ? '把它当作真正的公开落地页来用' : 'Use this route as the real public landing page'}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {isZh
                  ? '公共网站上的 `vscode-vj` 页面不该只是文案摘要。它需要先帮助访问者分流到正确安装路径，再让他们快速判断当前支持面是否符合需求。'
                  : 'The public `vscode-vj` route should do more than summarize docs. It should first route visitors into the correct install lane, then let them judge the current support surface quickly.'}
              </p>
            </div>

            <div className="grid gap-6 md:grid-cols-2 xl:grid-cols-4">
              {landingChecklist.map((item) => (
                <Card key={item.title} className="h-full border-border/70 bg-card/95">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <item.icon className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.description}</CardDescription>
                  </CardHeader>
                  <CardContent>
                    <Button variant="outline" asChild>
                      <ExternalEntry href={item.href}>
                        {item.actionLabel}
                        <ArrowRight className="ml-2 h-4 w-4" />
                      </ExternalEntry>
                    </Button>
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
                  {isZh ? '这个页面解决的是真实产品页缺口' : 'This page closes the real product-page gap'}
                </CardTitle>
                <CardDescription>
                  {isZh
                    ? '此前网站只是在首页、版本页和路线图里零散提到 `vscode-vj`。现在它有了一个真实、可链接、可被首页与页脚指向的独立产品入口。'
                    : 'Previously the website only mentioned `vscode-vj` in scattered homepage, releases, and roadmap copy. It now has a real standalone page that the homepage and footer can link to directly.'}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-4 text-sm leading-7 text-muted-foreground">
                <p>
                  {isZh
                    ? '这一页现在先把最关键的公开真相直接反映出来：真实安装路径、已发功能面，以及 README 和已知限制文档已经明确写下的能力边界。更细的元数据措辞和 CTA 组织仍然继续由后续 Stage 10 checkbox 收口。'
                    : 'This page now reflects the most important public truth directly: the real install paths, the shipped feature surface, and the capability boundaries already documented in the README and known-limitations file. Finer metadata wording and CTA structure still belong to the next Stage 10 checkboxes.'}
                </p>
                <div className="flex flex-col gap-3 sm:flex-row">
                  <Button variant="outline" asChild>
                    <Link to={SITE_PATHS.releases}>
                      {isZh ? '回到版本页' : 'Back to releases'}
                      <ArrowRight className="ml-2 h-4 w-4" />
                    </Link>
                  </Button>
                  <Button variant="outline" asChild>
                    <Link to={SITE_PATHS.download}>
                      {isZh ? '查看语言下载入口' : 'View language download page'}
                      <ArrowRight className="ml-2 h-4 w-4" />
                    </Link>
                  </Button>
                </div>
              </CardContent>
            </Card>

            <div className="space-y-6">
              {evidenceLinks.map((item) => (
                <Card key={item.title} className="border-border/70 bg-card/90">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <item.icon className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.body}</CardDescription>
                  </CardHeader>
                  <CardContent>
                    <ExternalEntry
                      href={item.href}
                      target="_blank"
                      rel="noopener noreferrer"
                      className="inline-flex items-center gap-2 text-sm font-medium text-vj-blue-600 transition hover:text-vj-blue-500"
                    >
                      {isZh ? '打开来源' : 'Open source'}
                      <ExternalLink className="h-4 w-4" />
                    </ExternalEntry>
                  </CardContent>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-16" id="shipped-surface">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl space-y-6">
            <div className="max-w-3xl">
              <h2 className="text-3xl font-bold">
                {isZh ? '元数据与文档快照' : 'Metadata and docs snapshot'}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {isZh
                  ? '这里直接引用扩展当前公开契约里最重要的包元数据、激活边界、命令与设置名，避免网站文案与实际 shipped contract 漂移。'
                  : 'This section pulls the highest-signal package metadata, activation boundary, commands, and settings names directly into the website so the public copy does not drift from the shipped contract.'}
              </p>
            </div>

            <div className="grid gap-6 md:grid-cols-3">
              {metadataSnapshot.map((item) => (
                <Card key={item.title} className="h-full border-border/70 bg-card/90">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <item.icon className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.description}</CardDescription>
                  </CardHeader>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-16 bg-muted/30" id="install-lanes">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl space-y-6">
            <div className="max-w-3xl">
              <h2 className="text-3xl font-bold">
                {isZh ? '清晰且真实的安装路径' : 'Clear and truthful install paths'}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {isZh
                  ? '扩展 owner 文档已经把公开安装入口和本地开发安装入口写清楚。网站在这里直接把三条路径拆开：公开 Marketplace、本地 VS Code VSIX、本地 Cursor VSIX。'
                  : 'The extension owner docs already define the public and local-development install paths. The website now breaks them into three explicit lanes here: public Marketplace, local VS Code VSIX, and local Cursor VSIX.'}
              </p>
            </div>

            <div className="grid gap-6 lg:grid-cols-3">
              {installCtas.map((item) => (
                <Card key={item.title} className="h-full border-border/70 bg-card/95">
                  <CardHeader>
                    <CardTitle className="text-xl">{item.title}</CardTitle>
                    <CardDescription>{item.description}</CardDescription>
                  </CardHeader>
                  <CardContent className="space-y-4">
                    <Badge variant="outline" className="w-fit text-xs">
                      {item.audience}
                    </Badge>
                    {item.code ? (
                      <div className="rounded-2xl border border-border/70 bg-muted/30 p-4">
                        <p className="text-xs uppercase tracking-[0.18em] text-muted-foreground">
                          {isZh ? '真实命令' : 'Real command'}
                        </p>
                        <p className="mt-2 font-mono text-sm text-foreground">{item.code}</p>
                      </div>
                    ) : null}
                    <Button variant="outline" asChild>
                      <ExternalEntry href={item.href} target="_blank" rel="noopener noreferrer">
                        {item.actionLabel}
                        <ExternalLink className="ml-2 h-4 w-4" />
                      </ExternalEntry>
                    </Button>
                  </CardContent>
                </Card>
              ))}
            </div>

            <div className="grid gap-6 md:grid-cols-3">
              {installPaths.map((item) => (
                <Card key={item.title} className="h-full border-border/70 bg-card/90">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <item.icon className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.description}</CardDescription>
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
                {isZh ? '当前已发功能面' : 'Current shipped feature surface'}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {isZh
                  ? '这里描述的是扩展 README 当前明确承认的已发支持面，而不是对未来功能的预告。'
                  : 'This section describes the support surface the extension README explicitly claims today, not roadmap features.'}
              </p>
            </div>

            <div className="grid gap-6 md:grid-cols-2">
              {shippedSurface.map((item) => (
                <Card key={item.title} className="h-full border-border/70 bg-card/95">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <item.icon className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.description}</CardDescription>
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
                  {isZh ? '已知限制必须和扩展文档一致' : 'Known limitations must stay aligned with the extension docs'}
                </CardTitle>
                <CardDescription>
                  {isZh
                    ? '网站这里不再只做抽象“有局限”提示，而是直接反映当前 owner 文档已经确认的关键边界。'
                    : 'The website no longer hints at abstract limitations only; it now reflects the key boundaries already confirmed by the owner docs.'}
                </CardDescription>
              </CardHeader>
              <CardContent className="grid gap-4">
                {knownLimitations.map((item) => (
                  <div
                    key={item.title}
                    className="rounded-2xl border border-border/70 bg-muted/30 p-4"
                  >
                    <div className="flex items-center gap-3 text-base font-semibold">
                      <item.icon className="h-5 w-5 text-vj-blue-500" />
                      {item.title}
                    </div>
                    <p className="mt-2 text-sm leading-7 text-muted-foreground">
                      {item.description}
                    </p>
                  </div>
                ))}
              </CardContent>
            </Card>

            <Card className="border-border/70 bg-card/95" id="owner-links">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {isZh ? '当前公开契约' : 'Current public contract'}
                </CardTitle>
                <CardDescription>
                  {isZh
                    ? '网站在这里把当前公开承诺压缩成一个可扫描的边界，而不是让用户在多个页面里猜。'
                    : 'The website now compresses the current public promise into one scannable boundary instead of making users guess across multiple pages.'}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-3 text-sm leading-7 text-muted-foreground">
                <div className="flex items-start gap-3">
                  <CheckCircle2 className="mt-1 h-4 w-4 shrink-0 text-vj-blue-500" />
                  <p>
                    {isZh
                      ? '当前公开安装状态：Marketplace 同步待完成；验证安装使用 `npm run vs:local` / `npm run cursor:local`。'
                      : 'Current public install status: Marketplace synchronization is pending; verified installs use `npm run vs:local` / `npm run cursor:local`.'}
                  </p>
                </div>
                <div className="flex items-start gap-3">
                  <CheckCircle2 className="mt-1 h-4 w-4 shrink-0 text-vj-blue-500" />
                  <p>
                    {isZh
                      ? '当前已发能力：语法、诊断、hover、definition、symbol、基础格式化、最小调试入口。'
                      : 'Shipped capabilities: syntax, diagnostics, hover, definition, symbols, basic formatting, and a minimal debug entrypoint.'}
                  </p>
                </div>
                <div className="flex items-start gap-3">
                  <CheckCircle2 className="mt-1 h-4 w-4 shrink-0 text-vj-blue-500" />
                  <p>
                    {isZh
                      ? '关键限制：格式化会丢注释；debug 不承诺高级 breakpoint / stepping；workspace 与跨文件能力仍有边界。'
                      : 'Key limitations: formatting loses comments; debug does not promise advanced breakpoint or stepping controls; workspace and cross-file support still have boundaries.'}
                  </p>
                </div>
                <div className="pt-2">
                  <Button variant="outline" asChild>
                    <ExternalEntry href={ISSUES_URL} target="_blank" rel="noopener noreferrer">
                      {isZh ? '提交问题或查看反馈' : 'Open issues and feedback'}
                      <ExternalLink className="ml-2 h-4 w-4" />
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

export default VscodeVJPage
