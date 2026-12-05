import { useEffect } from 'react'
import { useTranslation } from 'react-i18next'
import { BrowserRouter as Router, Routes, Route } from 'react-router-dom'
import { EditorialDetail } from './components/Editorial'
import Layout from './components/Layout'
import ManagedPage from './components/ManagedPage'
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
import VscodeVJ from './pages/VscodeVJ'
import { ThemeProvider } from './lib/theme-provider'
import { SITE_PATHS } from './lib/site-map'
import './i18n'
import './index.css'

const routerBase = import.meta.env.BASE_URL.endsWith('/')
  ? import.meta.env.BASE_URL.slice(0, -1) || '/'
  : import.meta.env.BASE_URL

function App() {
  const { i18n } = useTranslation()

  useEffect(() => {
    document.documentElement.lang = i18n.resolvedLanguage === 'zh' ? 'zh-CN' : 'en'
  }, [i18n.resolvedLanguage])

  return (
    <ThemeProvider defaultTheme="system">
      <Router basename={routerBase}>
        <Layout>
          <Routes>
            <Route path={SITE_PATHS.home} element={<ManagedPage id="home">{page => <Homepage page={page} />}</ManagedPage>} />
            <Route path={SITE_PATHS.features} element={<ManagedPage id="features">{page => <Features page={page} />}</ManagedPage>} />
            <Route path={SITE_PATHS['getting-started']} element={<ManagedPage id="getting-started">{page => <GettingStarted page={page} />}</ManagedPage>} />
            <Route path={SITE_PATHS.examples} element={<Examples />} />
            <Route path={SITE_PATHS.download} element={<ManagedPage id="download">{page => <Download page={page} />}</ManagedPage>} />
            <Route path={SITE_PATHS.api} element={<ManagedPage id="api">{page => <ApiReference page={page} />}</ManagedPage>} />
            <Route path={SITE_PATHS['vscode-vj']} element={<ManagedPage id="vscode-vj">{page => <VscodeVJ page={page} />}</ManagedPage>} />
            <Route path={SITE_PATHS.contributing} element={<ManagedPage id="contributing">{page => <Contributing page={page} />}</ManagedPage>} />
            <Route path={SITE_PATHS.blog} element={<ManagedPage id="blog">{page => <Blog page={page} />}</ManagedPage>} />
            <Route path={`${SITE_PATHS.blog}/:slug`} element={<ManagedPage id="blog" detail>{() => <EditorialDetail collection="posts" />}</ManagedPage>} />
            <Route path={SITE_PATHS.roadmap} element={<ManagedPage id="roadmap">{page => <Roadmap page={page} />}</ManagedPage>} />
            <Route path={SITE_PATHS.releases} element={<ManagedPage id="releases">{page => <Releases page={page} />}</ManagedPage>} />
            <Route path={`${SITE_PATHS.releases}/:slug`} element={<ManagedPage id="releases" detail>{() => <EditorialDetail collection="releases" />}</ManagedPage>} />
          </Routes>
        </Layout>
      </Router>
    </ThemeProvider>
  )
}

export default App
