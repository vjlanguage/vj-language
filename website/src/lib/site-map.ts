const routes = {
  home: { href: '/', en: 'Home', zh: '首页' },
  'getting-started': { href: '/getting-started', en: 'Getting started', zh: '快速开始' },
  download: { href: '/download', en: 'Availability', zh: '获取 VJ' },
  releases: { href: '/releases', en: 'Releases', zh: '版本' },
  'vscode-vj': { href: '/vscode-vj', en: 'VS Code extension', zh: 'VS Code 扩展' },
  api: { href: '/api', en: 'Language & API', zh: '语言与 API' },
  blog: { href: '/blog', en: 'VJ Blog', zh: 'VJ Blog' },
  roadmap: { href: '/roadmap', en: 'Roadmap', zh: '路线图' },
  contributing: { href: '/contributing', en: 'Project status', zh: '项目状态' },
  features: { href: '/features', en: 'Features', zh: '语言特性' },
  examples: { href: '/examples', en: 'Examples', zh: '示例' },
}

export type SiteRouteId = keyof typeof routes

export const SITE_PATHS = Object.fromEntries(
  Object.entries(routes).map(([id, route]) => [id, route.href]),
) as Record<SiteRouteId, string>

export function getSiteLink(id: SiteRouteId, language: string) {
  const route = routes[id]
  return { href: route.href, label: language.startsWith('zh') ? route.zh : route.en }
}

const primaryRoutes: SiteRouteId[] = ['getting-started', 'api', 'releases', 'roadmap']

export function getPrimaryNavigation(language: string) {
  return primaryRoutes.map((id) => getSiteLink(id, language))
}

const footerGroups: { en: string; zh: string; routes: SiteRouteId[] }[] = [
  { en: 'Language', zh: '语言', routes: ['features', 'examples', 'api'] },
  { en: 'Project', zh: '项目', routes: ['releases', 'roadmap', 'contributing'] },
  { en: 'Tools & Applications', zh: '工具与应用', routes: ['download', 'vscode-vj', 'blog'] },
]

export function getFooterGroups(language: string) {
  return footerGroups.map((group) => ({
    title: language.startsWith('zh') ? group.zh : group.en,
    links: group.routes.map((id) => getSiteLink(id, language)),
  }))
}
