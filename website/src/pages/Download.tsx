import ExternalEntry from '../components/ExternalEntry'
import React from 'react'
import { Link } from 'react-router-dom'
import { useTranslation } from 'react-i18next'
import {
  AlertTriangle,
  ArrowRight,
  CheckCircle2,
  Download,
  ExternalLink,
  FileText,
  Github,
  Package,
  Terminal,
  Wrench,
} from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import GradientText from '../components/GradientText'
import CodeBlock from '../components/CodeBlock'
import { Button } from '../components/ui/button'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import { Badge } from '../components/ui/badge'
import { SITE_PATHS } from '../lib/site-map'

const DownloadPage: React.FC = () => {
  const { i18n } = useTranslation()
  const isChinese = i18n.language.startsWith('zh')

  const releaseQuickStart = `cd vj-<version>-<platform>
./bin/vj --version
# expected: vjlanguage v1.0.0-beta.1

cat > health.vj <<'EOF'
import { createApp } from "express/app";
import { getRoute } from "express/appRoutes";
import { Request } from "express/request";
import { run } from "express/appServer";
import { Response, sendText } from "express/response";

func handle_health(req: Request, res: Response) -> void {
    sendText(res, "ok");
}

func main() -> void {
    let app = createApp();
    app = getRoute(app, "/health", handle_health);
    run(app, 3000);
}

main();
EOF

./bin/vj run health.vj`

  const sourceCheckoutPath = `git clone <repo-url> vj
cd vj
./scripts/build/tooling/vendor_phase92.sh
bash scripts/build/tooling/vendor_re2_fat.sh    # only if the re2 step failed
cp .env.example .env
# set LLVM_CONFIG if you want native LLVM codegen

zig build
zig build test`

  const releaseBundleFacts = isChinese
    ? [
        '当前公开安装路径仍然是解压后的 release bundle，不是系统包管理器。',
        '目标包根目录应直接暴露 `bin/`、`docs/`、`CHANGELOG.md`、`VERSION`、`VERSION-NOTES.md`。',
        '实际可执行文件应位于 `bin/vj` 或 `bin/vj.exe`，而不是 bundle 根目录。',
        '`SHA256SUMS` 是发布资产旁边的伴随文件，不应复制进每个平台 bundle 根目录。',
      ]
    : [
        'The current public install path is still the unpacked release bundle, not a system package-manager lane.',
        'Each target bundle root should expose `bin/`, `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md`.',
        'The shipped executable should live at `bin/vj` or `bin/vj.exe`, not at the bundle root.',
        '`SHA256SUMS` is a release companion file beside the published assets, not duplicated inside every bundle root.',
      ]

  const notPublicInstallFacts = isChinese
    ? [
        '`./scripts/distribution/install-local.sh` 与 `./scripts/distribution/install.sh` 只是源码仓库里的本地辅助脚本。',
        '`vjpm` 仍然是 Beta/manual 的源码与开发安装辅助工具，不是公开发布安装器。',
        '当前网站不应宣称存在 Homebrew、APT、Scoop、curl pipe install、`.pkg`、`.exe` 等正式公开安装通道。',
      ]
    : [
        '`./scripts/distribution/install-local.sh` and `./scripts/distribution/install.sh` are repo-local helpers for source checkouts only.',
        '`vjpm` remains a Beta/manual source and developer-install helper, not a public release installer.',
        'The website should not claim official Homebrew, APT, Scoop, curl-pipe installers, `.pkg`, or `.exe` lanes yet.',
      ]

  const bundleCards = [
    {
      icon: Download,
      title: isChinese ? '公开安装入口' : 'Public install entrypoint',
      description: isChinese
        ? '面向公开用户的当前路径是 release 资产解压后直接运行 `bin/vj`。'
        : 'The current public path is to unpack a release artifact and run `bin/vj` directly.',
    },
    {
      icon: Package,
      title: isChinese ? '当前发布身份' : 'Current release identity',
      description: isChinese
        ? '公开版本线当前仍是 `v1.0.0-beta.1` 预发布，不是 `1.0` 稳定版。'
        : 'The public line is still the `v1.0.0-beta.1` prerelease, not a `1.0` stable release.',
    },
    {
      icon: Wrench,
      title: isChinese ? '源码开发路径' : 'Source checkout path',
      description: isChinese
        ? '维护者与开发者可使用源码 checkout、vendor bootstrap 与 `zig build`。'
        : 'Maintainers and developers can use the source checkout, vendor bootstrap, and `zig build` path.',
    },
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
                    {isChinese ? 'Stage 10 下载真相对齐' : 'Stage 10 download truth alignment'}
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
                    {isChinese ? '下载与分发路径' : 'Download & Distribution'}
                  </GradientText>
                </h1>

                <p className="mx-auto max-w-3xl text-lg text-muted-foreground">
                  {isChinese
                    ? '当前网站应先准确描述 VJ 真实的公开安装路径：公开用户使用解压后的 release bundle；源码 checkout 与本地辅助脚本属于开发者路径，不应被包装成已经完成的通用安装器。'
                    : 'The public site should describe the real VJ install path first: public users start from an unpacked release bundle, while source checkouts and local helper scripts remain developer lanes rather than finished universal installers.'}
                </p>

                <div className="flex flex-wrap items-center justify-center gap-3">
                  <Button variant="gradient" size="lg" asChild>
                    <ExternalEntry href="https://github.com/vjlanguage/vj/releases" target="_blank" rel="noopener noreferrer">
                      <Download className="w-4 h-4 mr-2" />
                      {isChinese ? '打开发布资产' : 'Open release assets'}
                      <ExternalLink className="w-4 h-4 ml-2" />
                    </ExternalEntry>
                  </Button>
                  <Button variant="outline" size="lg" asChild>
                    <Link to={SITE_PATHS.releases}>
                      {isChinese ? '查看版本线状态' : 'View release-line status'}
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
            {bundleCards.map((card) => (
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
          <div className="max-w-6xl mx-auto grid grid-cols-1 lg:grid-cols-[1.1fr_0.9fr] gap-10 items-start">
            <div className="space-y-6">
              <div>
                <h2 className="text-3xl font-bold mb-4">
                  {isChinese ? '当前公开安装路径' : 'Current public install path'}
                </h2>
                <p className="text-muted-foreground">
                  {isChinese
                    ? '从 release 页面下载目标平台资产后，解压 bundle 根目录并直接运行 `bin/vj`。当前公开合同不是单命令在线安装器，也不是系统包仓库。'
                    : 'Download the target release asset, unpack the bundle root, and run `bin/vj` directly. The current public contract is not a one-line network installer or a system package-repository lane.'}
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
                  {isChinese ? 'release bundle quick start' : 'Release bundle quick start'}
                </CardTitle>
                <CardDescription>
                  {isChinese
                    ? '这条路径直接来自 repo 文档里的 release artifact quick start。'
                    : 'This path comes directly from the repo release artifact quick-start contract.'}
                </CardDescription>
              </CardHeader>
              <CardContent>
                <CodeBlock code={releaseQuickStart} language="bash" filename="release-bundle" showHeader={true} />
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
                  {isChinese ? '源码 checkout 开发路径' : 'Source-checkout developer path'}
                </CardTitle>
                <CardDescription>
                  {isChinese
                    ? '这是开发者与维护者路径，不是面向公众的即装即用安装故事。'
                    : 'This is the maintainer/developer path, not the public turnkey install story.'}
                </CardDescription>
              </CardHeader>
              <CardContent>
                <CodeBlock code={sourceCheckoutPath} language="bash" filename="source-checkout" showHeader={true} />
              </CardContent>
            </Card>

            <div className="space-y-6">
              <div>
                <h2 className="text-3xl font-bold mb-4">
                  {isChinese ? '不要把这些路径说成公开安装器' : 'Do not present these as public installers'}
                </h2>
                <p className="text-muted-foreground">
                  {isChinese
                    ? '仓库里已经明确区分了公开 release 路径与开发辅助路径。下载页需要保留这个边界，而不是为了看起来完整就虚构通道。'
                    : 'The repo already separates the public release path from developer helpers. The download page should preserve that boundary instead of inventing lanes just to look complete.'}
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
                {isChinese ? '同一发行线下的相关入口' : 'Adjacent entrypoints on the same release line'}
              </h2>
              <p className="mx-auto max-w-3xl text-muted-foreground">
                {isChinese
                  ? '下载页只负责安装与分发故事。版本身份、变更说明、文档入口和 VS Code 扩展真相分别在各自页面收敛。'
                  : 'The download page should only own install and distribution truth. Release identity, notes, docs entry, and VS Code extension truth tighten on their own pages.'}
              </p>
            </div>

            <div className="grid grid-cols-1 md:grid-cols-3 gap-6">
              <Card className="h-full">
                <CardHeader>
                  <CardTitle className="flex items-center gap-2 text-xl">
                    <Package className="w-5 h-5 text-vj-blue-500" />
                    {isChinese ? '版本与发布线' : 'Releases & version story'}
                  </CardTitle>
                  <CardDescription>
                    {isChinese
                      ? '查看 `v1.0.0-beta.1` 的预发布身份、版本说明与后续 release 页面收敛。'
                      : 'Track the `v1.0.0-beta.1` prerelease identity, release notes, and the dedicated releases page.'}
                  </CardDescription>
                </CardHeader>
                <CardContent>
                  <Button variant="outline" className="w-full" asChild>
                    <Link to={SITE_PATHS.releases}>
                      {isChinese ? '查看版本页' : 'Open releases page'}
                    </Link>
                  </Button>
                </CardContent>
              </Card>

              <Card className="h-full">
                <CardHeader>
                  <CardTitle className="flex items-center gap-2 text-xl">
                    <FileText className="w-5 h-5 text-vj-blue-500" />
                    {isChinese ? '快速开始' : 'Getting started'}
                  </CardTitle>
                  <CardDescription>
                    {isChinese
                      ? '面向从安装完成到首个程序的 onboarding 路径。'
                      : 'Own the onboarding path from a successful install to the first program.'}
                  </CardDescription>
                </CardHeader>
                <CardContent>
                  <Button variant="outline" className="w-full" asChild>
                    <Link to={SITE_PATHS['getting-started']}>
                      {isChinese ? '打开快速开始' : 'Open getting started'}
                    </Link>
                  </Button>
                </CardContent>
              </Card>

              <Card className="h-full">
                <CardHeader>
                  <CardTitle className="flex items-center gap-2 text-xl">
                    <Github className="w-5 h-5 text-vj-blue-500" />
                    {isChinese ? 'GitHub 发布资产' : 'GitHub release assets'}
                  </CardTitle>
                  <CardDescription>
                    {isChinese
                      ? '当前公开安装资产仍通过 GitHub releases 分发。'
                      : 'The current public install assets still ship through GitHub releases.'}
                  </CardDescription>
                </CardHeader>
                <CardContent>
                  <Button variant="outline" className="w-full" asChild>
                    <ExternalEntry href="https://github.com/vjlanguage/vj/releases" target="_blank" rel="noopener noreferrer">
                      {isChinese ? '打开 releases' : 'Open GitHub releases'}
                      <ExternalLink className="w-4 h-4 ml-2" />
                    </ExternalEntry>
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

export default DownloadPage
