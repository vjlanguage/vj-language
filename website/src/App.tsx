import { useEffect } from 'react'
import { useTranslation } from 'react-i18next'
import { BrowserRouter as Router, Routes, Route } from 'react-router-dom'
import Layout from './components/Layout'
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
            <Route path={SITE_PATHS.home} element={<Homepage />} />
            <Route path={SITE_PATHS.features} element={<Features />} />
            <Route path={SITE_PATHS['getting-started']} element={<GettingStarted />} />
            <Route path={SITE_PATHS.examples} element={<Examples />} />
            <Route path={SITE_PATHS.download} element={<Download />} />
            <Route path={SITE_PATHS.api} element={<ApiReference />} />
            <Route path={SITE_PATHS['vscode-vj']} element={<VscodeVJ />} />
            <Route path={SITE_PATHS.contributing} element={<Contributing />} />
            <Route path={SITE_PATHS.blog} element={<Blog />} />
            <Route path={SITE_PATHS.roadmap} element={<Roadmap />} />
            <Route path={SITE_PATHS.releases} element={<Releases />} />
          </Routes>
        </Layout>
      </Router>
    </ThemeProvider>
  )
}

export default App
