import ExternalEntry from '../components/ExternalEntry'
import React from 'react'
import { Link } from 'react-router-dom'
import { useTranslation } from 'react-i18next'
import {
  ArrowUpRight,
  BookOpen,
  ExternalLink,
  FileText,
  Gauge,
  Globe,
  LayoutTemplate,
  LockKeyhole,
  PanelsTopLeft,
  Route,
  Rss,
  ShieldCheck,
  Sparkles,
} from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import GradientText from '../components/GradientText'
import PageMetadata from '../components/PageMetadata'
import { Badge } from '../components/ui/badge'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import { SITE_PATHS } from '../lib/site-map'

const VJBLOG_ROOT_URL = 'https://github.com/vjlanguage/vj/tree/main/vjblog'
const VJBLOG_APP_URL = 'https://github.com/vjlanguage/vj/blob/main/vjblog/app.vj'
const VJBLOG_SCHEMA_URL = 'https://github.com/vjlanguage/vj/blob/main/vjblog/src/db/schema.vj'
const VJBLOG_THEME_URL =
  'https://github.com/vjlanguage/vj/blob/main/vjblog/src/public/views/default_theme.vj'
const VJBLOG_POST_TEST_URL =
  'https://github.com/vjlanguage/vj/blob/main/vjblog/tests/integration/test_post_detail_page.vj'
const VJBLOG_PUBLIC_STORY_TEST_URL =
  'https://github.com/vjlanguage/vj/blob/main/vjblog/tests/integration/test_public_rendering_contract.vj'

interface ProductSignal {
  body: string
  bodyZh: string
  icon: React.ComponentType<{ className?: string }>
  title: string
  titleZh: string
}

interface RouteCard {
  body: string
  bodyZh: string
  icon: React.ComponentType<{ className?: string }>
  route: string
  title: string
  titleZh: string
}

interface EvidenceLink {
  body: string
  bodyZh: string
  href: string
  icon: React.ComponentType<{ className?: string }>
  title: string
  titleZh: string
}

interface InformationArchitectureCard {
  body: string
  bodyZh: string
  icon: React.ComponentType<{ className?: string }>
  points: string[]
  pointsZh: string[]
  route: string
  title: string
  titleZh: string
}

interface SourceLane {
  body: string
  bodyZh: string
  icon: React.ComponentType<{ className?: string }>
  points: string[]
  pointsZh: string[]
  title: string
  titleZh: string
}

interface PublicStoryCard {
  body: string
  bodyZh: string
  icon: React.ComponentType<{ className?: string }>
  points: string[]
  pointsZh: string[]
  title: string
  titleZh: string
}

const Blog: React.FC = () => {
  const { i18n } = useTranslation()
  const isZh = i18n.language.startsWith('zh')
  const pageTitle = isZh ? 'VJ Blog 公开入口 | VJ Language' : 'VJ Blog Public Entry | VJ Language'
  const pageDescription = isZh
    ? '真实的 VJ Blog 公开入口：对齐已种入的 Hello VJ Blog 基线、/post/:slug 详情契约、已存储 body_html 渲染，以及明确的 404 与后台边界。'
    : 'Public entry for the real VJ Blog surface: seeded Hello VJ Blog baseline, /post/:slug detail contract, stored body_html rendering, and explicit 404 plus admin boundaries.'

  const productSignals: ProductSignal[] = [
    {
      icon: Globe,
      title: 'Real public surface exists',
      titleZh: '真实公开表面已经存在',
      body:
        '`vjblog` already ships a real server-rendered public home page and real `/post/:slug` detail routes. This website page can now describe that product truth instead of only warning that a blog does not exist.',
      bodyZh:
        '`vjblog` 已经提供了真实的服务端渲染首页，以及真实的 `/post/:slug` 详情路由。这个网站页现在可以描述这条产品真相，而不是只会提醒“博客还不存在”。',
    },
    {
      icon: Sparkles,
      title: 'Stored HTML is the public rendering contract',
      titleZh: '公开渲染契约是已存储的 HTML',
      body:
        'Posts keep markdown source internally, persist rendered `body_html`, and publish that stored HTML on the public detail page. The website should reflect that contract directly.',
      bodyZh:
        '文章会在内部保留 markdown 源文本，持久化渲染后的 `body_html`，并在公开详情页输出那份已存储 HTML。网站应该直接反映这个契约。',
    },
    {
      icon: ShieldCheck,
      title: 'Scheduling and auth boundaries are real',
      titleZh: '定时发布与鉴权边界都是真实的',
      body:
        'Future scheduled posts stay hidden until their publish time, missing/unpublished slugs return explicit `404`, and admin/CMS routes are guarded behind the real auth layer.',
      bodyZh:
        '未来的定时文章会在发布时间前保持隐藏，缺失或未公开的 slug 会返回明确的 `404`，后台与 CMS 路由也已经放在真实鉴权层之后。',
    },
  ]

  const routeCards: RouteCard[] = [
    {
      icon: Route,
      route: '/',
      title: 'Public home',
      titleZh: '公开首页',
      body:
        'Lists real published posts, keeps newest-first ordering, and excludes future scheduled entries from the public feed.',
      bodyZh:
        '渲染真实的已发布文章列表，按最新优先排序，并把未来定时文章排除在公开信息流之外。',
    },
    {
      icon: FileText,
      route: '/post/:slug',
      title: 'Public post detail',
      titleZh: '公开文章详情',
      body:
        'Resolves a stored slug, renders the stored HTML contract, and returns an explicit `404` for missing or non-public posts.',
      bodyZh:
        '根据已存储 slug 解析文章，渲染已存储 HTML 契约，并对缺失或未公开文章返回明确的 `404`。',
    },
    {
      icon: Gauge,
      route: '/health',
      title: 'Health route',
      titleZh: '健康检查路由',
      body:
        'Reports meaningful application and database status instead of a thin placeholder success flag.',
      bodyZh:
        '返回有意义的应用与数据库状态，而不是一个薄弱的占位成功标记。',
    },
    {
      icon: LockKeyhole,
      route: '/admin',
      title: 'Admin surface',
      titleZh: '后台表面',
      body:
        'Owns real login, session, post CRUD, taxonomy, media, and settings flows through the authenticated `vjblog` app stack.',
      bodyZh:
        '通过真实鉴权后的 `vjblog` 应用栈持有登录、会话、文章 CRUD、分类标签、媒体与设置流程。',
    },
  ]

  const informationArchitectureCards: InformationArchitectureCard[] = [
    {
      icon: Rss,
      route: '/',
      title: 'List page information architecture',
      titleZh: '列表页信息架构',
      body:
        'The real public home is a post index, not a magazine shell. It exposes the smallest truthful list surface already shipped by `vjblog`.',
      bodyZh:
        '真实公开首页是文章索引，而不是杂志式外壳。它应该只暴露 `vjblog` 已经交付的最小真实列表表面。',
      points: [
        'Each card is anchored by the persisted post title and links to `/post/:slug` through the stored slug.',
        'The list shows the persisted excerpt and published timestamp taken from the public query contract.',
        'Ordering is newest-first, and future scheduled posts stay out of the feed until they become public.',
      ],
      pointsZh: [
        '每张卡片都由已持久化的文章标题锚定，并通过已存储 slug 链到 `/post/:slug`。',
        '列表展示已持久化的 excerpt，以及来自公开查询契约的发布时间。',
        '排序规则是最新优先，未来 scheduled 文章在真正公开前不会进入信息流。',
      ],
    },
    {
      icon: FileText,
      route: '/post/:slug',
      title: 'Detail page information architecture',
      titleZh: '详情页信息架构',
      body:
        'The real detail page is a canonical post read surface. It should stay centered on one persisted post contract instead of layering on website-only article chrome.',
      bodyZh:
        '真实详情页是规范化的文章阅读表面。它应该围绕单篇已持久化文章契约展开，而不是叠加网站自造的文章包装层。',
      points: [
        'The page resolves one public slug and shows the persisted title, excerpt, and publish time for that post.',
        'The main body renders stored `body_html`, not raw markdown and not a second website-owned content transform.',
        'Missing or non-public slugs terminate in the explicit `404` contract instead of collapsing back into the list view.',
      ],
      pointsZh: [
        '页面解析单个公开 slug，并展示该文章已持久化的标题、excerpt 与发布时间。',
        '正文渲染的是已存储的 `body_html`，不是原始 markdown，也不是网站自己再做一次内容转换。',
        '缺失或未公开的 slug 会终止在明确的 `404` 契约，而不是偷偷退回列表页。',
      ],
    },
  ]

  const sourceLanes: SourceLane[] = [
    {
      icon: BookOpen,
      title: 'Seeded public baseline',
      titleZh: '公开种子基线',
      body:
        'The first public content source is already real inside schema bootstrap rather than living as a website mockup.',
      bodyZh:
        '第一批公开内容源已经真实存在于 schema bootstrap 里，而不是网站自己的假数据。',
      points: [
        '`Hello VJ Blog` is the seeded published baseline with slug `hello-vjblog`.',
        '`Scheduled Example` is seeded too, but it stays off the public feed until its publish time.',
        'Default category, foundation tag, site title, tagline, and description are part of the same baseline contract.',
      ],
      pointsZh: [
        '`Hello VJ Blog` 是已经种入的公开基线文章，slug 为 `hello-vjblog`。',
        '`Scheduled Example` 也已经种入，但会在发布时间前保持不进入公开信息流。',
        '默认分类、foundation 标签、站点标题、tagline 与 description 都属于同一条基线契约。',
      ],
    },
    {
      icon: PanelsTopLeft,
      title: 'Admin authoring source',
      titleZh: '后台写作源',
      body:
        'New content is authored through the real admin CMS and persisted as structured post data, not through a website-only markdown folder.',
      bodyZh:
        '新内容通过真实后台 CMS 写入并持久化为结构化文章数据，而不是经由网站自带的 markdown 文件夹。',
      points: [
        'Editors submit `title`, `slug`, `excerpt`, `body_source`, `status`, and SEO fields through `/admin/posts`.',
        '`body_source` stays as markdown input while rendered `body_html` is stored as the public output contract.',
        'Draft, scheduled, published, and archived states are normalized by the real `vjblog` post-state rules.',
      ],
      pointsZh: [
        '编辑者通过 `/admin/posts` 提交 `title`、`slug`、`excerpt`、`body_source`、`status` 与 SEO 字段。',
        '`body_source` 保留为 markdown 输入，而渲染后的 `body_html` 会作为公开输出契约被存储。',
        'draft、scheduled、published、archived 状态会走真实的 `vjblog` 文章状态规则归一化。',
      ],
    },
    {
      icon: LayoutTemplate,
      title: 'Public rendering source',
      titleZh: '公开渲染源',
      body:
        'The public website story should follow the same read path `vjblog` already ships instead of inventing a parallel article model.',
      bodyZh:
        '公开网站叙事应该跟随 `vjblog` 已经交付的读取路径，而不是再发明一套平行的文章模型。',
      points: [
        'Home reads published posts plus time-visible scheduled posts straight from SQLite.',
        'Detail pages resolve by slug and render the stored `body_html` contract through `default_theme.vj`.',
        'Missing or non-public slugs return explicit `404` instead of leaking private content into the public layer.',
      ],
      pointsZh: [
        '首页会直接从 SQLite 读取已发布文章，以及已经到时间的 scheduled 文章。',
        '详情页按 slug 解析，并通过 `default_theme.vj` 渲染已存储的 `body_html` 契约。',
        '缺失或未公开的 slug 会返回明确的 `404`，不会把私有内容泄漏到公开层。',
      ],
    },
  ]

  const publicStoryCards: PublicStoryCard[] = [
    {
      icon: LayoutTemplate,
      title: 'The public homepage story is already defined',
      titleZh: '公开首页故事已经被定义',
      body:
        'The website should describe the same homepage story that `vjblog` already renders today, not a broader editorial promise.',
      bodyZh:
        '网站应该描述 `vjblog` 今天已经真实渲染出来的首页故事，而不是擅自扩写成更大的编辑叙事。',
      points: [
        'The default seeded site title is `VJ Blog`, resolved from persisted site settings rather than from website copy.',
        'The current public home is a server-rendered post and release-notes feed, not a second website-owned magazine surface.',
        'Markdown-only publishing plus request-time scheduled visibility are explicit parts of the shipped public story.',
      ],
      pointsZh: [
        '默认种入的站点标题是 `VJ Blog`，它来自已持久化的站点设置，而不是网站自己的文案决定。',
        '当前公开首页是服务端渲染的文章与 release notes 信息流，而不是网站另造的一套杂志化前台。',
        '只接受 markdown 写作，加上请求时判断 scheduled 可见性，都是已经交付的公开故事组成部分。',
      ],
    },
    {
      icon: PanelsTopLeft,
      title: 'The shared theme already tells visitors what this product is',
      titleZh: '共享主题已经在告诉访客这个产品是什么',
      body:
        'The website should mirror the exact first-party public framing already centralized in `default_theme.vj`.',
      bodyZh:
        '网站应该镜像 `default_theme.vj` 里已经集中定义好的第一方公开 framing，而不是自己另写一套产品故事。',
      points: [
        'The shared public shell already owns the `Home`, `Health`, and `Admin` navigation contract.',
        'Post detail pages already read as one canonical post surface: publish time, excerpt, and stored `body_html` in the same shell.',
        'The shared footer already states the public rule: markdown source stays internal while stored HTML is rendered publicly.',
      ],
      pointsZh: [
        '共享公开页面壳已经持有 `Home`、`Health`、`Admin` 这组导航契约。',
        '文章详情页已经作为单一规范阅读表面存在：发布时间、excerpt 与已存储 `body_html` 都在同一套页面壳内。',
        '共享页脚已经明确公开规则：markdown 源文本留在内部，公开层输出的是已存储 HTML。',
      ],
    },
  ]

  const websiteStructure = isZh
    ? [
        '网站 `/blog` 应该先成为 `vjblog` 的公开前台与导航入口，而不是自建第二份文章仓库。',
        '只要站内列表/详情还没有直接接到真实 `vjblog` 数据，就必须明确把访客导回真实 source、route 与 owner 文档。',
        '当后续站内博客 IA 完成时，也必须继续沿用这条 source contract：admin 写入 -> SQLite 持久化 -> stored HTML 公开渲染。',
      ]
    : [
        'The website `/blog` route should first act as the public front desk and navigation entry for `vjblog`, not as a second article repository.',
        'Until in-site list/detail views are wired directly to real `vjblog` data, the page must route visitors back to the real source, routes, and owner docs.',
        'When the website grows fuller blog IA later, it still needs to preserve the same source contract: admin authoring -> SQLite persistence -> stored HTML public rendering.',
      ]

  const publicContract = isZh
    ? [
        '当前种子公开文章是 `Hello VJ Blog`，slug 为 `hello-vjblog`。',
        '数据库还种入了 `Scheduled Example`，但它会在发布时间前保持不可见。',
        '公开主题已经统一到 `default_theme.vj`，而不是把页面壳分散在多个处理器里。',
        '这个网站页现在应该承担 `vjblog` 的公开前台职责，而不是继续做“尚未接入”的占位卡片。',
      ]
    : [
        'The seeded public baseline post is `Hello VJ Blog` with slug `hello-vjblog`.',
        'The database also seeds `Scheduled Example`, but it stays hidden until its publish time.',
        'The public shell is centralized in `default_theme.vj` instead of being duplicated across handlers.',
        'This website route should now act as a public front desk for `vjblog`, not another “not integrated yet” placeholder card.',
      ]

  const informationArchitectureRules = isZh
    ? [
        '列表页负责公开可见文章的索引、顺序与进入详情页的入口，不承担后台写作或虚构栏目导航。',
        '详情页负责单篇文章阅读体验：标题、excerpt、发布时间、已存储 HTML 正文，以及缺失内容时的明确失败边界。',
        '网站只要还没有直接挂到真实 `vjblog` 运行时，就必须把这套 IA 说明为 owner-owned contract，而不是伪装成站内已上线博客系统。',
      ]
    : [
        'The list page owns public post discovery, ordering, and entry into detail pages; it does not also pretend to be an authoring surface or a fake editorial taxonomy hub.',
        'The detail page owns single-post reading: title, excerpt, publish time, stored HTML body, and the explicit failure boundary for missing content.',
        'Until the website is wired to the live `vjblog` runtime directly, it needs to present this IA as an owner-owned contract instead of pretending the in-site blog system is already fully shipped.',
      ]

  const evidenceLinks: EvidenceLink[] = [
    {
      icon: BookOpen,
      title: 'vjblog app entry',
      titleZh: 'vjblog 应用入口',
      body:
        'The canonical product app lives in `vjblog/app.vj` and owns the real routed stack.',
      bodyZh:
        '规范产品应用入口在 `vjblog/app.vj`，它持有真实路由应用栈。',
      href: VJBLOG_APP_URL,
    },
    {
      icon: PanelsTopLeft,
      title: 'Schema and seeded content',
      titleZh: 'Schema 与种子内容',
      body:
        'The schema bootstrap seeds the public baseline, site settings, admin user, taxonomy, and visibility rules.',
      bodyZh:
        'schema bootstrap 已经种入公开基线、站点设置、管理员、分类标签与可见性规则。',
      href: VJBLOG_SCHEMA_URL,
    },
    {
      icon: LayoutTemplate,
      title: 'Public theme owner',
      titleZh: '公开主题 owner',
      body:
        'The first-party public shell now lives in `src/public/views/default_theme.vj`.',
      bodyZh:
        '第一方公开页面壳现在收口在 `src/public/views/default_theme.vj`。',
      href: VJBLOG_THEME_URL,
    },
    {
      icon: Globe,
      title: 'Public route proof',
      titleZh: '公开路由验证',
      body:
        'The home-page and post-detail integration tests prove the public list and detail routes on the real app stack.',
      bodyZh:
        '首页与文章详情集成测试证明了真实应用栈上的公开列表与详情路由。',
      href: VJBLOG_POST_TEST_URL,
    },
    {
      icon: Sparkles,
      title: 'Shared public-story proof',
      titleZh: '共享公开故事验证',
      body:
        'The public rendering contract test proves that home and detail pages share the same navigation, theme copy, and stored-HTML story.',
      bodyZh:
        '公开渲染契约测试证明首页与详情页共享同一套导航、主题文案与已存储 HTML 故事。',
      href: VJBLOG_PUBLIC_STORY_TEST_URL,
    },
  ]

  const seoBaseline = isZh
    ? [
        '页面标题与描述应该先承认 `/blog` 是 `vjblog` 的公开入口，而不是网站自己维护的第二套文章系统。',
        '规范 URL 现在只锚定真实存在的公开入口 `/blog`；文章级规范路径仍应继续由 `vjblog` 的 `/post/:slug` 详情路由持有。',
        'Open Graph 与 Twitter 描述只陈述已存在的基线事实：`Hello VJ Blog`、已存储 `body_html`、明确的 404 边界，以及后台鉴权边界。',
        '文章级 `seo_title` / `seo_description` 字段已经存在于真实 CMS 写作契约里，后续更细的文章元数据应继续从这条 owner 路径展开。',
      ]
    : [
        'The page title and description need to admit that `/blog` is the public entry for `vjblog`, not a second website-owned article system.',
        'The canonical URL should anchor only the real public entrypoint `/blog`; article-level canonicals still belong to the `vjblog` `/post/:slug` detail routes.',
        'Open Graph and Twitter text should stay on facts that already exist: `Hello VJ Blog`, stored `body_html`, explicit `404` boundaries, and the admin auth boundary.',
        'Post-level `seo_title` / `seo_description` fields already exist in the real CMS authoring contract, so deeper article metadata needs to continue from that owner-owned path.',
      ]

  return (
    <div className="flex min-h-screen flex-col">
      <PageMetadata
        canonicalPath={SITE_PATHS.blog}
        description={pageDescription}
        title={pageTitle}
      />

      <section className="relative bg-gradient-to-br from-background via-background to-vj-blue-50/20 py-20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-5xl">
            <AnimatedSection animation="fade">
              <div className="mb-6 inline-flex items-center justify-center rounded-full bg-gradient-to-br from-vj-blue-500/10 to-vj-purple-500/10 p-3">
                <Rss className="h-8 w-8 text-vj-blue-500" />
              </div>
              <div className="mb-5 flex flex-wrap items-center gap-3">
                <Badge variant="vj">{isZh ? 'Stage 10 公开内容前台' : 'Stage 10 public content front desk'}</Badge>
                <div className="inline-flex items-center gap-2 rounded-full border border-border/70 px-3 py-1 text-xs text-muted-foreground">
                  <Globe className="h-3.5 w-3.5" />
                  <span>{isZh ? '对齐真实 vjblog 产品面' : 'Aligned to the real vjblog product surface'}</span>
                </div>
              </div>
              <h1 className="mb-6 max-w-4xl text-4xl font-bold md:text-5xl">
                <GradientText animate={true}>
                  {isZh ? 'VJ Blog 公开入口' : 'VJ Blog Public Entry'}
                </GradientText>
              </h1>
              <p className="max-w-3xl text-xl text-muted-foreground">
                {isZh
                  ? '这个 `/blog` 路由不再只是“暂未接入”的说明页。它现在应该把 `vjblog` 已经真实存在的公开首页、详情页、调度可见性、后台边界与内容契约清楚地交给访客。'
                  : 'This `/blog` route is no longer just a note about something not being integrated. It now acts as the public front desk for the real `vjblog` surface: public home, post detail, scheduled visibility, admin boundary, and content contract.'}
              </p>
              <div className="mt-8 flex flex-col gap-3 sm:flex-row">
                <ExternalEntry
                  href={VJBLOG_ROOT_URL}
                  target="_blank"
                  rel="noopener noreferrer"
                  className="inline-flex items-center justify-center gap-2 rounded-lg bg-primary px-4 py-3 text-sm font-medium text-primary-foreground transition hover:opacity-90"
                >
                  {isZh ? '打开 vjblog 产品源' : 'Open vjblog product source'}
                  <ExternalLink className="h-4 w-4" />
                </ExternalEntry>
                <Link
                  to={SITE_PATHS.roadmap}
                  className="inline-flex items-center justify-center gap-2 rounded-lg border border-border/70 px-4 py-3 text-sm font-medium transition hover:bg-accent/60"
                >
                  {isZh ? '查看 Stage 路线' : 'Open stage roadmap'}
                  <ArrowUpRight className="h-4 w-4" />
                </Link>
              </div>
            </AnimatedSection>
          </div>
        </div>
      </section>

      <AnimatedSection animation="slideUp" className="bg-muted/30 py-12">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-5xl">
            <Card className="border-border/70 bg-card/95">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {isZh ? '这个页面现在承认什么已经真实存在' : 'What this page now admits is already real'}
                </CardTitle>
                <CardDescription>
                  {isZh
                    ? '网站不需要等到完整站内博客列表与详情都接通以后，才把 `vjblog` 介绍成真实产品。当前已经存在的公开契约，应该先被准确呈现出来。'
                    : 'The website does not need to wait for full in-site list/detail integration before describing `vjblog` as a real product. It should first present the public contract that already exists.'}
                </CardDescription>
              </CardHeader>
              <CardContent>
                <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                  {publicContract.map((item) => (
                    <li key={item} className="flex gap-3">
                      <span className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]" aria-hidden="true" />
                      <span>{item}</span>
                    </li>
                  ))}
                </ul>
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto grid max-w-6xl gap-8 lg:grid-cols-3">
            {productSignals.map((signal) => {
              const Icon = signal.icon
              return (
                <Card key={signal.title} className="h-full border-border/70 bg-card/90">
                  <CardHeader>
                    <div className="mb-2 inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                      <Icon className="h-5 w-5" />
                    </div>
                    <CardTitle className="text-xl">{isZh ? signal.titleZh : signal.title}</CardTitle>
                  </CardHeader>
                  <CardContent>
                    <p className="text-sm leading-7 text-muted-foreground">
                      {isZh ? signal.bodyZh : signal.body}
                    </p>
                  </CardContent>
                </Card>
              )
            })}
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="bg-muted/30 py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl">
            <div className="mb-8 max-w-3xl">
              <Badge variant="outline">{isZh ? '公开内容故事' : 'Public content story'}</Badge>
              <h2 className="mt-4 text-3xl font-semibold tracking-tight">
                {isZh ? '网站必须复述同一条公开内容故事' : 'The website needs to repeat the same public content story'}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {isZh
                  ? '这个 checkbox 不是在发明新的营销层，而是要求网站对外讲的故事，和 `vjblog` 当前真实渲染给访客的故事保持同一条 owner-owned 叙事。'
                  : 'This checkbox is not about adding a new marketing layer. It is about making the website tell the same owner-owned story that `vjblog` already renders to visitors today.'}
              </p>
            </div>
            <div className="grid gap-6 lg:grid-cols-2">
              {publicStoryCards.map((card) => {
                const Icon = card.icon
                const points = isZh ? card.pointsZh : card.points
                return (
                  <Card key={card.title} className="h-full border-border/70 bg-card/95">
                    <CardHeader>
                      <div className="mb-2 inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                        <Icon className="h-5 w-5" />
                      </div>
                      <CardTitle className="text-xl">{isZh ? card.titleZh : card.title}</CardTitle>
                      <CardDescription>{isZh ? card.bodyZh : card.body}</CardDescription>
                    </CardHeader>
                    <CardContent>
                      <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                        {points.map((point) => (
                          <li key={point} className="flex gap-3">
                            <span
                              className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]"
                              aria-hidden="true"
                            />
                            <span>{point}</span>
                          </li>
                        ))}
                      </ul>
                    </CardContent>
                  </Card>
                )
              })}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="bg-muted/30 py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl">
            <div className="mb-8 max-w-3xl">
              <Badge variant="outline">{isZh ? '列表 / 详情 IA' : 'List / detail IA'}</Badge>
              <h2 className="mt-4 text-3xl font-semibold tracking-tight">
                {isZh ? '真实公开博客如何分成列表页与详情页' : 'How the real public blog splits into list and detail pages'}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {isZh
                  ? '这一层要回答的不是“博客有没有”，而是已经存在的公开博客在信息架构上怎样分工，避免网站把列表与详情的职责混成一页说明书。'
                  : 'This layer answers a different question than “does the blog exist.” It makes the real public blog responsibilities legible so the website does not blur list-page and detail-page jobs into one generic explainer.'}
              </p>
            </div>
            <div className="grid gap-6 lg:grid-cols-2">
              {informationArchitectureCards.map((card) => {
                const Icon = card.icon
                const points = isZh ? card.pointsZh : card.points
                return (
                  <Card key={card.route} className="h-full border-border/70 bg-card/95">
                    <CardHeader>
                      <div className="flex items-center justify-between gap-4">
                        <div className="inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                          <Icon className="h-5 w-5" />
                        </div>
                        <code className="rounded bg-muted px-2 py-1 text-xs text-foreground">{card.route}</code>
                      </div>
                      <CardTitle className="text-xl">{isZh ? card.titleZh : card.title}</CardTitle>
                      <CardDescription>{isZh ? card.bodyZh : card.body}</CardDescription>
                    </CardHeader>
                    <CardContent>
                      <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                        {points.map((point) => (
                          <li key={point} className="flex gap-3">
                            <span
                              className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]"
                              aria-hidden="true"
                            />
                            <span>{point}</span>
                          </li>
                        ))}
                      </ul>
                    </CardContent>
                  </Card>
                )
              })}
            </div>
            <Card className="mt-6 border-border/70 bg-card/95">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {isZh ? '这套 IA 的边界规则' : 'Boundary rules for that IA'}
                </CardTitle>
                <CardDescription>
                  {isZh
                    ? '这些规则让网站对 `vjblog` 的列表页/详情页分工保持清晰，而不是重新发明一套更花哨但不真实的博客结构。'
                    : 'These rules keep the website’s explanation of `vjblog` list/detail structure crisp instead of re-inventing a fancier but less truthful blog system.'}
                </CardDescription>
              </CardHeader>
              <CardContent>
                <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                  {informationArchitectureRules.map((rule) => (
                    <li key={rule} className="flex gap-3">
                      <span className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]" aria-hidden="true" />
                      <span>{rule}</span>
                    </li>
                  ))}
                </ul>
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl">
            <div className="mb-8 max-w-3xl">
              <Badge variant="outline">{isZh ? 'SEO / 元数据基线' : 'SEO / metadata baseline'}</Badge>
              <h2 className="mt-4 text-3xl font-semibold tracking-tight">
                {isZh ? '公开博客元数据现在至少应该说真话' : 'The public blog metadata should at least tell the truth now'}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {isZh
                  ? '这一步不是做完整 SEO 系统，而是先让 `/blog` 的标题、描述与分享元数据对齐真实 `vjblog` 产品面，不再沿用泛化网站文案。'
                  : 'This step is not a full SEO system. It gives `/blog` a truthful title, description, and sharing baseline aligned with the real `vjblog` surface instead of generic website copy.'}
              </p>
            </div>
            <Card className="border-border/70 bg-card/95">
              <CardHeader>
                <CardTitle className="text-2xl">
                  {isZh ? '当前元数据契约包含什么' : 'What the current metadata contract includes'}
                </CardTitle>
                <CardDescription>
                  {isZh
                    ? '这套基线只覆盖已经被真实路由、schema 与 CMS 字段证明过的内容，不提前虚构文章归档、作者页或标签页 SEO。'
                    : 'This baseline covers only facts already proven by the real routes, schema, and CMS fields. It does not invent archive, author-page, or taxonomy SEO that is not shipped yet.'}
                </CardDescription>
              </CardHeader>
              <CardContent>
                <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                  {seoBaseline.map((item) => (
                    <li key={item} className="flex gap-3">
                      <span className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]" aria-hidden="true" />
                      <span>{item}</span>
                    </li>
                  ))}
                </ul>
              </CardContent>
            </Card>
            <div className="mb-8 max-w-3xl">
              <Badge variant="outline">{isZh ? '内容源结构' : 'Content-source structure'}</Badge>
              <h2 className="mt-4 text-3xl font-semibold tracking-tight">
                {isZh ? '这个 `/blog` 真实跟随哪一条内容源' : 'Which content source this `/blog` route actually follows'}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {isZh
                  ? '这一步不是去假装网站已经有完整博客系统，而是把 `vjblog` 当前真实的内容来源、持久化边界与公开读取路径明确摆出来。'
                  : 'This step is not about pretending the website already has a full internal blog system. It is about making the real `vjblog` content source, persistence boundary, and public read path explicit.'}
              </p>
            </div>
            <div className="grid gap-6 lg:grid-cols-3">
              {sourceLanes.map((lane) => {
                const Icon = lane.icon
                const points = isZh ? lane.pointsZh : lane.points
                return (
                  <Card key={lane.title} className="h-full border-border/70 bg-card/95">
                    <CardHeader>
                      <div className="mb-2 inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                        <Icon className="h-5 w-5" />
                      </div>
                      <CardTitle className="text-xl">{isZh ? lane.titleZh : lane.title}</CardTitle>
                      <CardDescription>{isZh ? lane.bodyZh : lane.body}</CardDescription>
                    </CardHeader>
                    <CardContent>
                      <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                        {points.map((point) => (
                          <li key={point} className="flex gap-3">
                            <span
                              className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]"
                              aria-hidden="true"
                            />
                            <span>{point}</span>
                          </li>
                        ))}
                      </ul>
                    </CardContent>
                  </Card>
                )
              })}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="bg-muted/30 py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto max-w-6xl">
            <div className="mb-8 max-w-3xl">
              <Badge variant="outline">{isZh ? '公开路由契约' : 'Public route contract'}</Badge>
              <h2 className="mt-4 text-3xl font-semibold tracking-tight">
                {isZh ? '真实 `vjblog` 公开表面长什么样' : 'What the real `vjblog` public surface looks like'}
              </h2>
              <p className="mt-3 text-muted-foreground">
                {isZh
                  ? '这不是网站自己编出来的文章信息架构，而是已经被 `vjblog` 路由、主题与集成测试证明过的真实表面。'
                  : 'This is not a made-up website article architecture. It is the real surface already proven by `vjblog` routes, theme ownership, and integration tests.'}
              </p>
            </div>
            <div className="grid gap-6 md:grid-cols-2">
              {routeCards.map((card) => {
                const Icon = card.icon
                return (
                  <Card key={card.route} className="border-border/70 bg-card/95">
                    <CardHeader>
                      <div className="flex items-center justify-between gap-4">
                        <div className="inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                          <Icon className="h-5 w-5" />
                        </div>
                        <code className="rounded bg-muted px-2 py-1 text-xs text-foreground">{card.route}</code>
                      </div>
                      <CardTitle className="text-xl">{isZh ? card.titleZh : card.title}</CardTitle>
                    </CardHeader>
                    <CardContent>
                      <p className="text-sm leading-7 text-muted-foreground">
                        {isZh ? card.bodyZh : card.body}
                      </p>
                    </CardContent>
                  </Card>
                )
              })}
            </div>
          </div>
        </div>
      </AnimatedSection>

      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="mx-auto grid max-w-6xl gap-6 lg:grid-cols-[minmax(0,1.2fr)_minmax(0,0.8fr)]">
            <Card className="border-border/70 bg-card/95">
              <CardHeader>
                <div className="flex items-center gap-3">
                  <BookOpen className="h-5 w-5 text-[var(--vj-accent)]" />
                  <CardTitle className="text-2xl">
                    {isZh ? '证据与 owner 来源' : 'Evidence and owner sources'}
                  </CardTitle>
                </div>
                <CardDescription>
                  {isZh
                    ? '这个页面现在要把访客导向真实 owner，而不是让网站自己冒充内容系统 owner。'
                    : 'This page should route visitors back to the real owner sources instead of pretending the website owns a separate content system.'}
                </CardDescription>
              </CardHeader>
              <CardContent className="grid gap-4 sm:grid-cols-2">
                {evidenceLinks.map((item) => {
                  const Icon = item.icon
                  return (
                    <ExternalEntry
                      key={item.href}
                      href={item.href}
                      target="_blank"
                      rel="noopener noreferrer"
                      className="rounded-2xl border border-border/70 bg-background/80 p-5 transition hover:border-[var(--vj-accent)] hover:bg-background"
                    >
                      <div className="mb-3 inline-flex h-10 w-10 items-center justify-center rounded-full bg-muted text-[var(--vj-accent)]">
                        <Icon className="h-5 w-5" />
                      </div>
                      <h3 className="text-base font-semibold">{isZh ? item.titleZh : item.title}</h3>
                      <p className="mt-2 text-sm leading-7 text-muted-foreground">
                        {isZh ? item.bodyZh : item.body}
                      </p>
                    </ExternalEntry>
                  )
                })}
              </CardContent>
            </Card>

            <Card className="border-border/70 bg-card/90">
              <CardHeader>
                <div className="flex items-center gap-3">
                  <Rss className="h-5 w-5 text-[var(--vj-accent)]" />
                  <CardTitle className="text-2xl">
                    {isZh ? '网站对这条内容源的职责' : 'What the website must do with that source'}
                  </CardTitle>
                </div>
              </CardHeader>
              <CardContent>
                <ul className="space-y-3 text-sm leading-7 text-muted-foreground">
                  {websiteStructure.map((item) => (
                    <li key={item} className="flex gap-3">
                      <span className="mt-2 h-2 w-2 shrink-0 rounded-full bg-[var(--vj-accent)]" aria-hidden="true" />
                      <span>{item}</span>
                    </li>
                  ))}
                </ul>
              </CardContent>
            </Card>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}

export default Blog
