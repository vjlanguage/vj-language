import ExternalEntry from '../components/ExternalEntry'
import React from 'react'
import { Link } from 'react-router-dom'
import { useTranslation } from 'react-i18next'
import {
  AlertTriangle,
  ArrowRight,
  BookOpen,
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
import CodeBlock from '../components/CodeBlock'
import GradientText from '../components/GradientText'
import { Badge } from '../components/ui/badge'
import { Button } from '../components/ui/button'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import { SITE_PATHS } from '../lib/site-map'

const releaseBundleQuickStart = `cd vj-<version>-<platform>
./bin/vj --version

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

const sourceCheckoutQuickStart = `git clone <repo-url> vj
cd vj
./scripts/build/tooling/vendor_phase92.sh
bash scripts/build/tooling/vendor_re2_fat.sh    # only if the re2 step failed
cp .env.example .env
# set LLVM_CONFIG in .env if you want native LLVM codegen

zig build
zig build test`

const firstProgram = `func main() -> void {
    println("Hello, VJ!")
}

main();`

const runFirstProgram = `# public release bundle
./bin/vj run hello.vj

# source checkout after zig build (use the selected artifact namespace)
$VJ_ARTIFACT_ROOT/bin/vj run hello.vj`

const GettingStarted: React.FC = () => {
  const { i18n } = useTranslation()
  const isChinese = i18n.language.startsWith('zh')

  const overviewCards = [
    {
      icon: Download,
      title: isChinese ? '公开入门路径' : 'Public onboarding path',
      description: isChinese
        ? '当前公开用户从解压后的 release bundle 开始，直接运行 `bin/vj`。'
        : 'Public users currently start from an unpacked release bundle and run `bin/vj` directly.',
    },
    {
      icon: Wrench,
      title: isChinese ? '源码开发路径' : 'Source-checkout path',
      description: isChinese
        ? '贡献者与维护者使用源码 checkout、vendor bootstrap 与 `zig build`。'
        : 'Contributors and maintainers use the source checkout, vendor bootstrap, and `zig build` path.',
    },
    {
      icon: FileText,
      title: isChinese ? '真相来源' : 'Truth sources',
      description: isChinese
        ? '以 `README.md`、`docs/guides/first-time-setup.md` 与 `docs/project/RELEASE.md` 为准。'
        : 'Use `README.md`, `docs/guides/first-time-setup.md`, and `docs/project/RELEASE.md` as the owner sources.',
    },
  ]

  const publicFacts = isChinese
    ? [
        '当前公开版本线仍是 `v1.0.0-beta.1`，成熟度边界是 Alpha / early Beta。',
        '真实公开安装入口是 release 页面上的目标平台资产，解压后从 bundle 根目录运行 `bin/vj`。',
        'bundle 根目录应暴露 `bin/`、`docs/`、`CHANGELOG.md`、`VERSION` 与 `VERSION-NOTES.md`。',
      ]
    : [
        'The current public line is still `v1.0.0-beta.1` on the Alpha / early Beta boundary.',
        'The real public install entrypoint is a target release asset unpacked to a bundle root where you run `bin/vj`.',
        'That bundle root should expose `bin/`, `docs/`, `CHANGELOG.md`, `VERSION`, and `VERSION-NOTES.md`.',
      ]

  const sourceFacts = isChinese
    ? [
        '源码 checkout 不是“更简单的安装器”，而是面向开发者的构建路径。',
        '首次构建前需要 vendor bootstrap，必要时还要补跑 `scripts/build/tooling/vendor_re2_fat.sh`。',
        '仓库本地辅助脚本 `./scripts/distribution/install-local.sh` 与 `./scripts/distribution/install.sh` 只属于源码 checkout 路径。',
      ]
    : [
        'A source checkout is not a simpler public installer; it is the developer build path.',
        'First build requires the vendor bootstrap, and sometimes `scripts/build/tooling/vendor_re2_fat.sh` if the re2 step fails.',
        '`./scripts/distribution/install-local.sh` and `./scripts/distribution/install.sh` belong to the source-checkout helper lane only.',
      ]

  const notClaimedFacts = isChinese
    ? [
        '当前网站不应宣称 Homebrew、APT、DNF、Pacman、Scoop、`curl | sh`、`.pkg` 或 `.exe` 是已完成公开安装通道。',
        '`vjpm` 仍是 Beta/manual 的源码与开发安装辅助工具，不是 Stage 9 公共发布安装器。',
        '当前入门页也不应虚构 `vj new` 之类尚未确立为公开起步合同的项目脚手架路径。',
      ]
    : [
        'The site should not claim Homebrew, APT, DNF, Pacman, Scoop, `curl | sh`, `.pkg`, or `.exe` lanes as finished public installers.',
        '`vjpm` remains a Beta/manual source and developer-install helper, not the Stage 9 public release installer.',
        'This page should not invent a `vj new` project-scaffold path before that becomes a real public contract.',
      ]

  const docsLinks = [
    {
      href: 'https://github.com/vjlanguage/vj/releases',
      icon: Download,
      title: isChinese ? '发布资产' : 'Release assets',
      description: isChinese
        ? '公开用户从这里下载目标平台的 release bundle。'
        : 'Public users download the target release bundle here.',
    },
    {
      href: 'https://github.com/vjlanguage/vj/blob/main/README.md',
      icon: BookOpen,
      title: isChinese ? 'README' : 'README',
      description: isChinese
        ? '仓库入口说明源码构建、工具链与当前版本状态。'
        : 'The repo entrypoint explains source builds, toolchain scope, and current release status.',
    },
    {
      href: 'https://github.com/vjlanguage/vj/blob/main/docs/guides/first-time-setup.md',
      icon: Terminal,
      title: isChinese ? '首次设置指南' : 'First-time setup guide',
      description: isChinese
        ? '这里记录 source checkout 与 release bundle quick start 的详细命令。'
        : 'This guide records the detailed source-checkout and release-bundle quick-start commands.',
    },
    {
      href: 'https://github.com/vjlanguage/vj/blob/main/docs/project/RELEASE.md',
      icon: Package,
      title: isChinese ? 'Release Owner' : 'Release owner',
      description: isChinese
        ? '发布身份、成熟度边界与安装合同都以这个 owner 为准。'
        : 'Release identity, maturity boundary, and install contract all come from this owner doc.',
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
                    {isChinese ? 'Stage 10 入门路径对齐' : 'Stage 10 onboarding truth alignment'}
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
                    {isChinese ? '真实入门路径' : 'Getting Started the truthful way'}
                  </GradientText>
                </h1>

                <p className="mx-auto max-w-3xl text-lg text-muted-foreground">
                  {isChinese
                    ? '当前公开入门路径很明确：公开用户从解压后的 release bundle 启动 `bin/vj`；维护者与贡献者从源码 checkout、vendor bootstrap 与 `zig build` 开始。网站不应为了看起来完整而虚构包管理器或一键安装故事。'
                    : 'The onboarding story is narrow on purpose: public users start from an unpacked release bundle and run `bin/vj`, while contributors start from a source checkout with vendor bootstrap and `zig build`. The site should not invent package-manager or one-line installer stories just to look complete.'}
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
                    <Link to={SITE_PATHS.download}>
                      {isChinese ? '查看安装边界' : 'View install boundary'}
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
            {overviewCards.map((card) => (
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
          <div className="max-w-6xl mx-auto grid grid-cols-1 lg:grid-cols-[1.05fr_0.95fr] gap-10 items-start">
            <div className="space-y-6">
              <div>
                <h2 className="text-3xl font-bold mb-4">
                  {isChinese ? '1. 公开 release bundle 路径' : '1. Public release-bundle path'}
                </h2>
                <p className="text-muted-foreground">
                  {isChinese
                    ? '这是当前对外发布的真实入门入口。先下载目标平台 bundle，进入解压后的根目录，再直接运行 `bin/vj`。'
                    : 'This is the real public entrypoint today. Download the target bundle, enter the unpacked root, and run `bin/vj` directly.'}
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
                  {isChinese ? 'release bundle quick start' : 'Release bundle quick start'}
                </CardTitle>
                <CardDescription>
                  {isChinese
                    ? '这段命令直接对齐仓库中的 release artifact quick start。'
                    : 'These commands align directly with the repo release-artifact quick-start owner.'}
                </CardDescription>
              </CardHeader>
              <CardContent>
                <CodeBlock code={releaseBundleQuickStart} language="bash" filename="release-bundle" showHeader={true} />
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
                  {isChinese ? '2. 源码 checkout 路径' : '2. Source-checkout path'}
                </CardTitle>
                <CardDescription>
                  {isChinese
                    ? '这是开发者与贡献者路径，不是公开 turnkey installer。'
                    : 'This is the contributor/developer path, not a public turnkey installer.'}
                </CardDescription>
              </CardHeader>
              <CardContent>
                <CodeBlock code={sourceCheckoutQuickStart} language="bash" filename="source-checkout" showHeader={true} />
              </CardContent>
            </Card>

            <div className="space-y-6">
              <div>
                <h2 className="text-3xl font-bold mb-4">
                  {isChinese ? '开发者路径的真实边界' : 'The real boundary of the developer path'}
                </h2>
                <p className="text-muted-foreground">
                  {isChinese
                    ? '仓库中的源码构建路径是真实且重要的，但它服务于贡献、调试与开发，不应在公开网站上被包装成已经完成的通用安装故事。'
                    : 'The source-build path is real and important, but it serves contribution, debugging, and development. The public site should not repackage it as if it were a finished universal install story.'}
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
                  {isChinese ? '3. 运行第一个文件' : '3. Run a first file'}
                </CardTitle>
                <CardDescription>
                  {isChinese
                    ? '无论你来自 release bundle 还是源码 checkout，真实的最小起步动作都是运行一个 `.vj` 文件。'
                    : 'Whether you came from a release bundle or a source checkout, the smallest real next step is to run a `.vj` file.'}
                </CardDescription>
              </CardHeader>
              <CardContent className="space-y-6">
                <CodeBlock code={firstProgram} language="vj" filename="hello.vj" showHeader={true} />
                <CodeBlock code={runFirstProgram} language="bash" filename="run-hello" showHeader={true} />
              </CardContent>
            </Card>

            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <CardTitle className="flex items-center gap-2">
                  <AlertTriangle className="w-5 h-5 text-amber-500" />
                  {isChinese ? '当前不该宣称这些路径' : 'What this page should not claim'}
                </CardTitle>
                <CardDescription>
                  {isChinese
                    ? 'Stage 10 网站应服从当前真实产品边界，而不是补齐幻想中的安装故事。'
                    : 'The Stage 10 website should obey the current product boundary instead of filling gaps with imagined installer stories.'}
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
                {isChinese ? '继续沿着 owner 文档前进' : 'Continue from the owner docs'}
              </h2>
              <p className="text-muted-foreground">
                {isChinese
                  ? '这几个入口共同定义了当前真实的入门路径。网站的 Getting Started 页面应该把用户带到这些已拥有的真相，而不是生成第二套产品故事。'
                  : 'These entrypoints define the real onboarding path today. The website should route users into those owner sources rather than creating a second product story.'}
              </p>
            </div>

            <div className="grid grid-cols-1 md:grid-cols-2 xl:grid-cols-4 gap-6">
              {docsLinks.map((item) => (
                <Card key={item.href} className="h-full border-border/70 bg-card/85">
                  <CardHeader>
                    <CardTitle className="flex items-center gap-3 text-xl">
                      <item.icon className="w-5 h-5 text-vj-blue-500" />
                      {item.title}
                    </CardTitle>
                    <CardDescription>{item.description}</CardDescription>
                  </CardHeader>
                  <CardContent>
                    <Button variant="outline" asChild className="w-full">
                      <ExternalEntry href={item.href} target="_blank" rel="noopener noreferrer">
                        {isChinese ? '打开入口' : 'Open source'}
                        <ExternalLink className="w-4 h-4 ml-2" />
                      </ExternalEntry>
                    </Button>
                  </CardContent>
                </Card>
              ))}
            </div>

            <div className="flex flex-col sm:flex-row gap-4">
              <Button variant="gradient" size="lg" asChild>
                <Link to={SITE_PATHS.download}>
                  {isChinese ? '回到下载路径' : 'Return to download path'}
                  <ArrowRight className="w-4 h-4 ml-2" />
                </Link>
              </Button>
              <Button variant="outline" size="lg" asChild>
                <Link to={SITE_PATHS.releases}>
                  {isChinese ? '查看发布线真相' : 'Review release truth'}
                </Link>
              </Button>
            </div>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}

export default GettingStarted
