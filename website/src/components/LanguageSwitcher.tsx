import React from 'react'
import { useLocation, useNavigate } from 'react-router-dom'
import { Globe } from 'lucide-react'
import { useTranslation } from 'react-i18next'
import { Button } from './ui/button'

const LanguageSwitcher: React.FC<{ label: string }> = ({ label }) => {
  const { i18n } = useTranslation()
  const location = useLocation()
  const navigate = useNavigate()

  const currentLang = i18n.resolvedLanguage === 'zh' ? 'zh' : 'en'

  const toggleLanguage = () => {
    const newLang = currentLang === 'en' ? 'zh' : 'en'
    const search = new URLSearchParams(location.search)
    if (search.has('locale')) {
      search.set('locale', newLang)
      void navigate({ ...location, search: search.toString() }, { replace: true })
    }
    void i18n.changeLanguage(newLang)
  }

  return (
    <Button variant="ghost" size="sm" onClick={toggleLanguage} aria-label={label} className="h-9 px-3">
      <Globe className="w-4 h-4 mr-2" />
      <span className="font-medium">{currentLang.toUpperCase()}</span>
    </Button>
  )
}

export default LanguageSwitcher