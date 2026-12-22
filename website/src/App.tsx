import { useEffect, type ComponentType } from 'react'
import { useTranslation } from 'react-i18next'
import { createBrowserRouter, Outlet, RouterProvider, useParams, type LoaderFunctionArgs } from 'react-router-dom'
import { EditorialDetail } from './components/Editorial'
import Layout from './components/Layout'
import ManagedPage, { ContentStatus, MissingPage } from './components/ManagedPage'
import Homepage from './pages/Homepage'
import Features from './pages/Features'
import GettingStarted from './pages/GettingStarted'
import Examples from './pages/Examples'
import Download from './pages/Download'
import ApiReference from './pages/ApiReference'
import Contributing from './pages/Contributing'
import Blog from './pages/Blog'
import Roadmap from './pages/Roadmap'
import Releases from './pages/Releases'
import AgentTools from './pages/AgentTools'
import VscodeVJ from './pages/VscodeVJ'
import { editorialCollections, editorialPath } from './lib/public-editorial'
import { toolchainDownloadsPath } from './lib/agent-downloads'
import { publicPagePath, publicSitePath, readResource } from './lib/public-resource'
import { ThemeProvider } from './lib/theme-provider'
import { SITE_PATHS } from './lib/site-map'
import { isCustomRouteId, type PublicPage, type BuiltinRouteId, type Locale } from '../content/contracts'
import CustomPage from './pages/CustomPage'
import i18n from './i18n'
import './index.css'

const routerBase = import.meta.env.BASE_URL.endsWith('/')
  ? import.meta.env.BASE_URL.slice(0, -1) || '/'
  : import.meta.env.BASE_URL

const pages = {
  home: Homepage,
  features: Features,
  'getting-started': GettingStarted,
  examples: Examples,
  download: Download,
  api: ApiReference,
  'vscode-vj': VscodeVJ,
  contributing: Contributing,
  blog: Blog,
  releases: Releases,
  roadmap: Roadmap,
  'agent-tools': AgentTools,
} satisfies Record<BuiltinRouteId, ComponentType<{ page: PublicPage }>>

function CustomPageRoute() {
  const { slug } = useParams()
  const id = `page-${slug ?? ''}`
  if (!isCustomRouteId(id)) return <MissingPage />
  return <ManagedPage id={id}>{page => <CustomPage page={page} />}</ManagedPage>
}

function loadPublicContent(paths: (args: LoaderFunctionArgs, locale: Locale) => string[]) {
  return async (args: LoaderFunctionArgs) => {
    const locale = i18n.resolvedLanguage === 'zh' ? 'zh' : 'en'
    const entries = await Promise.all(paths(args, locale).map(async path =>
      [path, await readResource(path, args.request.signal, () => true)] as const,
    ))
    return Object.fromEntries(entries)
  }
}

const router = createBrowserRouter([{
  element: <Layout><Outlet /></Layout>,
  loader: loadPublicContent((_args, locale) => [publicSitePath(locale)]),
  hydrateFallbackElement: <ContentStatus status="loading" retry={() => {}} />,
  children: [
    ...(Object.keys(pages) as BuiltinRouteId[]).map(id => {
      const Page = pages[id]
      return {
        path: SITE_PATHS[id],
        loader: loadPublicContent((_args, locale) => {
          const content = [publicPagePath(id, locale)]
          if (id === 'blog') content.push(editorialPath('posts', locale))
          if (id === 'releases') content.push(editorialPath('releases', locale))
          if (id === 'agent-tools') content.push(toolchainDownloadsPath(locale))
          return content
        }),
        element: <ManagedPage id={id}>{page => <Page page={page} />}</ManagedPage>,
      }
    }),
    ...(Object.keys(editorialCollections) as (keyof typeof editorialCollections)[]).map(collection => ({
      path: `${editorialCollections[collection].pagePath}/:slug`,
      loader: loadPublicContent(({ params }, locale) => [editorialPath(collection, locale, params.slug)]),
      element: <EditorialDetail collection={collection} />,
    })),
    {
      path: '/pages/:slug',
      loader: loadPublicContent(({ params }, locale) => {
        const id = `page-${params.slug ?? ''}`
        return isCustomRouteId(id) ? [publicPagePath(id, locale)] : []
      }),
      element: <CustomPageRoute />,
    },
    { path: '*', element: <MissingPage /> },
  ],
}], { basename: routerBase })

function App() {
  const { i18n } = useTranslation()

  useEffect(() => {
    document.documentElement.lang = i18n.resolvedLanguage === 'zh' ? 'zh-CN' : 'en'
  }, [i18n.resolvedLanguage])

  return (
    <ThemeProvider defaultTheme="dark">
      <RouterProvider router={router} />
    </ThemeProvider>
  )
}

export default App
