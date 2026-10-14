export interface SiteLink {
  description: string
  href: string
  label: string
}

export interface HomepageStory extends SiteLink {
  badge: string
}

export interface FooterGroup {
  links: SiteLink[]
  title: string
}

interface RouteDefinition {
  description: string
  descriptionZh: string
  href: string
  id: SiteRouteId
  label: string
  labelZh: string
}

export type SiteRouteId =
  | 'home'
  | 'getting-started'
  | 'download'
  | 'releases'
  | 'vscode-vj'
  | 'api'
  | 'blog'
  | 'roadmap'
  | 'contributing'
  | 'features'
  | 'examples'

export const SITE_PATHS: Record<SiteRouteId, string> = {
  home: '/',
  'getting-started': '/getting-started',
  download: '/download',
  releases: '/releases',
  'vscode-vj': '/vscode-vj',
  api: '/api',
  blog: '/blog',
  roadmap: '/roadmap',
  contributing: '/contributing',
  features: '/features',
  examples: '/examples',
}

const isChinese = (language: string) => language.startsWith('zh')

const routeDefinitions: Record<SiteRouteId, RouteDefinition> = {
  home: {
    id: 'home',
    href: SITE_PATHS.home,
    label: 'Home',
    labelZh: '首页',
    description: 'Return to the public VJ entrypoint.',
    descriptionZh: '返回 VJ 的公开入口。',
  },
  'getting-started': {
    id: 'getting-started',
    href: SITE_PATHS['getting-started'],
    label: 'Getting Started',
    labelZh: '快速开始',
    description: 'Start from the real source-build and first-program path.',
    descriptionZh: '从真实源码构建和首个程序入口开始。',
  },
  download: {
    id: 'download',
    href: SITE_PATHS.download,
    label: 'Download',
    labelZh: '下载',
    description: 'See the current public install and distribution entrypoint.',
    descriptionZh: '查看当前公开发行线的安装与分发入口。',
  },
  releases: {
    id: 'releases',
    href: SITE_PATHS.releases,
    label: 'Releases',
    labelZh: '版本',
    description: 'Track prerelease identity and shipped release notes.',
    descriptionZh: '跟踪预发布身份与版本说明。',
  },
  'vscode-vj': {
    id: 'vscode-vj',
    href: SITE_PATHS['vscode-vj'],
    label: 'VS Code Extension',
    labelZh: 'VS Code 扩展',
    description: 'Open the public product page for the real vscode-vj extension.',
    descriptionZh: '打开真实 vscode-vj 扩展的公开产品页。',
  },
  api: {
    id: 'api',
    href: SITE_PATHS.api,
    label: 'Docs & API',
    labelZh: '文档与 API',
    description: 'Enter the language docs and API structure.',
    descriptionZh: '进入语言文档与 API 结构入口。',
  },
  blog: {
    id: 'blog',
    href: SITE_PATHS.blog,
    label: 'Blog',
    labelZh: '博客',
    description: 'See the public content entrypoint for vjblog.',
    descriptionZh: '查看 vjblog 公开内容入口。',
  },
  roadmap: {
    id: 'roadmap',
    href: SITE_PATHS.roadmap,
    label: 'Roadmap',
    labelZh: '路线图',
    description: 'Review roadmap and stage status.',
    descriptionZh: '查看项目路线图与阶段信息。',
  },
  contributing: {
    id: 'contributing',
    href: SITE_PATHS.contributing,
    label: 'Contributing',
    labelZh: '贡献',
    description: 'See how to contribute to the project.',
    descriptionZh: '查看如何参与项目贡献。',
  },
  features: {
    id: 'features',
    href: SITE_PATHS.features,
    label: 'Features',
    labelZh: '特性',
    description: 'Explore the current language feature surface.',
    descriptionZh: '查看当前语言特性表面。',
  },
  examples: {
    id: 'examples',
    href: SITE_PATHS.examples,
    label: 'Examples',
    labelZh: '示例',
    description: 'Browse sample VJ programs and patterns.',
    descriptionZh: '浏览示例 VJ 程序与模式。',
  },
}

const primaryNavigationRouteIds: SiteRouteId[] = [
  'home',
  'roadmap',
  'getting-started',
  'releases',
  'api',
]

const footerGroupRouteIds: { title: string; titleZh: string; routeIds: SiteRouteId[] }[] = [
  {
    title: 'Product Entry',
    titleZh: '产品入口',
    routeIds: ['getting-started', 'download', 'releases'],
  },
  {
    title: 'Docs Entry',
    titleZh: '文档入口',
    routeIds: ['api', 'roadmap', 'contributing'],
  },
]

function getRouteLink(routeId: SiteRouteId, language: string): SiteLink {
  const route = routeDefinitions[routeId]
  return {
    label: routeId === 'home' ? 'Direction' : routeId === 'roadmap' ? 'Priorities' : `Historical: ${isChinese(language) ? route.labelZh : route.label}`,
    href: route.href,
    description: routeId === 'home' || routeId === 'roadmap'
      ? 'Accepted agent-first direction and foundation-first priorities.'
      : 'Historical product content; version-specific claims require requalification.',
  }
}

export function getPrimaryNavigation(language: string): SiteLink[] {
  return primaryNavigationRouteIds.map((routeId) => getRouteLink(routeId, language))
}

export function getHomepageStories(language: string): HomepageStory[] {
  if (isChinese(language)) {
    return [
      {
        label: '核心语言与工具链',
        href: SITE_PATHS['getting-started'],
        badge: '核心产品',
        description: '聚焦真实的 VJ 语言、CLI、源码构建路径与当前公开成熟度。',
      },
      {
        label: '下载与分发',
        href: SITE_PATHS.download,
        badge: '安装入口',
        description: '汇总当前公开版本的安装方式、分发故事与平台入口。',
      },
      {
        label: '版本与发布线',
        href: SITE_PATHS.releases,
        badge: '发布真相',
        description: '把版本身份、预发布状态与变更记录放在单独入口，而不是混进营销文案。',
      },
      {
        label: 'VS Code 扩展',
        href: SITE_PATHS['vscode-vj'],
        badge: '产品面',
        description: '现在已经有独立的 `vscode-vj` 产品页，用来承接扩展的公开入口而不是把信息散落在其他页面里。',
      },
      {
        label: 'VJ Blog',
        href: SITE_PATHS.blog,
        badge: '内容面',
        description: '网站上的博客入口需要对齐 `vjblog` 的真实公开内容故事，而不是虚构文章库。',
      },
    ]
  }

  return [
    {
      label: 'Core Language & Toolchain',
      href: SITE_PATHS['getting-started'],
      badge: 'Core Product',
      description: 'Anchor the site on the real VJ language, CLI, source-build path, and current public maturity.',
    },
    {
      label: 'Download & Distribution',
      href: SITE_PATHS.download,
      badge: 'Install Path',
      description: 'Collect the public install, packaging, and distribution story in one entrypoint.',
    },
    {
      label: 'Releases & Version Story',
      href: SITE_PATHS.releases,
      badge: 'Release Truth',
      description: 'Keep prerelease identity, shipped artifacts, and release notes separate from marketing copy.',
    },
    {
      label: 'VS Code Extension',
      href: SITE_PATHS['vscode-vj'],
      badge: 'Product Surface',
      description: 'A dedicated `vscode-vj` page now exists as the public product entry instead of scattering the extension story across unrelated pages.',
    },
    {
      label: 'VJ Blog',
      href: SITE_PATHS.blog,
      badge: 'Content Surface',
      description: 'Keep the website blog entry aligned with the real `vjblog` public-content story.',
    },
  ]
}

export function getFooterGroups(language: string): FooterGroup[] {
  const localizedGroups = footerGroupRouteIds.map((group) => ({
    title: isChinese(language) ? group.titleZh : group.title,
    links: group.routeIds.map((routeId) => getRouteLink(routeId, language)),
  }))

  return [
    ...localizedGroups,
    {
      title: isChinese(language) ? '产品面' : 'Product Surfaces',
      links: [
        getRouteLink('vscode-vj', language),
        getRouteLink('blog', language),
        {
          label: 'GitHub',
          href: 'https://github.com/vjlanguage/vj',
          description: isChinese(language) ? '仓库主页。' : 'Repository homepage.',
        },
        {
          label: isChinese(language) ? '问题反馈' : 'Report Issues',
          href: 'https://github.com/vjlanguage/vj/issues',
          description: isChinese(language) ? '提交问题与反馈。' : 'Issue tracker.',
        },
      ],
    },
  ]
}
