import { useEffect, type ComponentType } from 'react'
import { useTranslation } from 'react-i18next'
import { BrowserRouter as Router, Routes, Route, useParams } from 'react-router-dom'
import { EditorialDetail } from './components/Editorial'
import Layout from './components/Layout'
import ManagedPage, { MissingPage } from './components/ManagedPage'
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
import { ThemeProvider } from './lib/theme-provider'
import { SITE_PATHS } from './lib/site-map'
import { isCustomRouteId, type PublicPage, type BuiltinRouteId } from '../content/contracts'
import CustomPage from './pages/CustomPage'
import './i18n'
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

function App() {
  const { i18n } = useTranslation()

  useEffect(() => {
    document.documentElement.lang = i18n.resolvedLanguage === 'zh' ? 'zh-CN' : 'en'
  }, [i18n.resolvedLanguage])

  return (
    <ThemeProvider defaultTheme="dark">
      <Router basename={routerBase}>
        <Layout>
          <Routes>
            {(Object.keys(pages) as (keyof typeof pages)[]).map(id => {
              const Page = pages[id]
              return <Route key={id} path={SITE_PATHS[id]} element={<ManagedPage id={id}>{page => <Page page={page} />}</ManagedPage>} />
            })}
            <Route path={`${SITE_PATHS.blog}/:slug`} element={<EditorialDetail collection="posts" />} />
            <Route path={`${SITE_PATHS.releases}/:slug`} element={<EditorialDetail collection="releases" />} />
            <Route path="/pages/:slug" element={<CustomPageRoute />} />
            <Route path="*" element={<MissingPage />} />
          </Routes>
        </Layout>
      </Router>
    </ThemeProvider>
  )
}

export default App
