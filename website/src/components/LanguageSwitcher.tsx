import React from 'react'
import { Globe } from 'lucide-react'
import { useTranslation } from 'react-i18next'
import { Button } from './ui/button'

const LanguageSwitcher: React.FC = () => {
  const { i18n } = useTranslation()

  const languages = [
    { code: 'en', name: 'English', flag: '🇺🇸' },
    { code: 'zh', name: '中文', flag: '🇨🇳' }
  ]

  const toggleLanguage = () => {
    const currentLang = i18n.resolvedLanguage
    const newLang = currentLang === 'en' ? 'zh' : 'en'
    i18n.changeLanguage(newLang)
  }

  const currentLang = languages.find(lang => lang.code === i18n.resolvedLanguage) || languages[0]

  return (
    <Button variant="ghost" size="sm" onClick={toggleLanguage} className="h-9 px-3">
      <Globe className="w-4 h-4 mr-2" />
      <span className="font-medium">{currentLang.flag} {currentLang.code.toUpperCase()}</span>
    </Button>
  )
}

export default LanguageSwitcher