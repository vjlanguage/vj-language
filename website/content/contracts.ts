export const locales = ['en', 'zh'] as const
export type Locale = typeof locales[number]

export const routePaths = {
  home: '/',
  'getting-started': '/getting-started',
  download: '/download',
  releases: '/releases',
  'vscode-vj': '/vscode-vj',
  api: '/api',
  blog: '/blog',
  roadmap: '/roadmap',
  'agent-tools': '/agent-tools',
  contributing: '/contributing',
  features: '/features',
  examples: '/examples',
} as const
export type BuiltinRouteId = keyof typeof routePaths
export type CustomRouteId = `page-${string}`
export type RouteId = BuiltinRouteId | CustomRouteId

export function isCustomRouteId(id: string): id is CustomRouteId {
  return /^page-[a-z0-9][a-z0-9-]{0,63}$/.test(id)
}

export function routePath(id: RouteId): string {
  return isCustomRouteId(id) ? `/pages/${id.slice(5)}` : routePaths[id as BuiltinRouteId]
}

export const pageAnchors = ['install-lanes', 'shipped-surface', 'owner-links'] as const
export const iconIds = [
  'AlertCircle', 'AlertTriangle', 'ArrowRight', 'ArrowUpRight', 'BadgeCheck', 'BookOpen', 'Box', 'Boxes',
  'Bug', 'Calendar', 'CheckCircle', 'CheckCircle2', 'CircleCheck', 'Code', 'Code2', 'Cog', 'Cpu', 'Database',
  'Download', 'ExternalLink', 'FileCode', 'FileCode2', 'FileSearch', 'FileText', 'Flag', 'FlaskConical',
  'FolderTree', 'Gauge', 'GitBranch', 'GitCommitHorizontal', 'GitPullRequest', 'Github', 'Globe', 'Heart',
  'Keyboard', 'Layers', 'LayoutTemplate', 'Library', 'ListChecks', 'Lock', 'LockKeyhole', 'Map', 'MessageCircle',
  'MessageSquare', 'Network', 'Package', 'PackageCheck',
  'PanelsTopLeft', 'PlayCircle', 'Rocket', 'Route', 'Rss', 'Scale', 'Settings', 'Shield', 'ShieldAlert', 'ShieldCheck', 'Sparkles', 'Tag',
  'Terminal', 'TriangleAlert', 'Users', 'Wrench', 'Zap',
] as const
export type IconId = typeof iconIds[number]

export type Target =
  | { kind: 'route'; routeId: RouteId }
  | { kind: 'anchor'; anchorId: string }
  | { kind: 'external'; destinationId: string }
  | { kind: 'asset'; assetId: string }

export type Action = { id: string; label: string; target: Target; openInNewTab?: boolean }
export type ResolvedAction = Action & { href?: string; newTab?: boolean }
export type Destination = { id: string; url: string; enabled: boolean; newTab: boolean }
export type Snippet = { id?: string; filename?: string; language: 'bash' | 'vj' | 'text'; code: string }
export type Intro<A extends Action = Action> = {
  eyebrow?: string
  title: string
  body?: string
  badges?: string[]
  actions?: A[]
}
export type Card<A extends Action = Action> = {
  id: string
  title: string
  body?: string
  label?: string
  badges?: string[]
  items?: string[]
  icon?: IconId
  snippets?: Snippet[]
  actions?: A[]
  fields?: Record<string, string>
}
export type Example = { id: string; title: string; description: string; category: string; icon: IconId; snippet: Snippet }
export type Section<A extends Action = Action> = {
  id: string
  intro?: Intro<A>
  fields?: Record<string, string>
} & (
  | { kind: 'prose'; paragraphs: string[] }
  | { kind: 'list'; ordered: boolean; items: string[] }
  | { kind: 'cards' | 'facts' | 'steps'; cards: Card<A>[] }
  | { kind: 'code'; snippets: Snippet[] }
  | { kind: 'examples'; items: Example[] }
  | { kind: 'actions'; actions: A[] }
  | { kind: 'group'; sections: Section<A>[] }
  | { kind: 'feed'; collection: 'posts' | 'releases'; emptyLabel: string }
  | { kind: 'downloads'; product: 'toolchain' | 'vscode'; emptyLabel: string }
)

export type PageDocument<A extends Action = Action> = {
  id: RouteId
  locale: Locale
  seo: { title: string; description: string }
  hero: Intro<A>
  sections: Section<A>[]
  archiveNotice?: string
}

export type SiteDocument<A extends Action = Action> = {
  locale: Locale
  siteName: string
  languageLabel: string
  tagline: string
  description: string
  navigation: A[]
  primaryAction: A
  headerLinks: A[]
  footerGroups: { id: string; title: string; links: A[] }[]
  copyright: string
  securityDeclaration: string
  securityDeclarationIconAssetId: string
  legalLinks: A[]
  notices: Partial<Record<RouteId, string>>
  menuLabels: { open: string; close: string; language: string; theme: string }
  editorial: Record<'posts' | 'releases', { title: string; description: string; back: string; missing: string }>
}

export type PublicPage = PageDocument<ResolvedAction>
export type PublicSite = SiteDocument<ResolvedAction>

export type PublicAsset = {
  id: string
  kind: 'bundle' | 'checksum-manifest' | 'vsix'
  target?: string
  filename: string
  contentType: string
  size: number
  href: string
}

export type PublicRelease = {
  id: string
  slug: string
  title: string
  summary: string
  publishedAt: string
  version?: string
  product: 'toolchain' | 'vscode'
  channel: 'candidate' | 'production'
  assets: PublicAsset[]
}
