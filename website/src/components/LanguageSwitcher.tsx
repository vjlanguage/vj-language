import React from 'react'
import { Globe } from 'lucide-react'
import { useTranslation } from 'react-i18next'
import { Button } from './ui/button'

const LanguageSwitcher: React.FC<{ label: string }> = ({ label }) => {
  const { i18n } = useTranslation()

  const languages = [
    { code: 'en', flag: '🇺🇸' },
    { code: 'zh', flag: '🇨🇳' }
  ]

  const toggleLanguage = () => {
    const currentLang = i18n.resolvedLanguage
    const newLang = currentLang === 'en' ? 'zh' : 'en'
    i18n.changeLanguage(newLang)
  }

  const currentLang = languages.find(lang => lang.code === i18n.resolvedLanguage) || languages[0]

  return (
    <Button variant="ghost" size="sm" onClick={toggleLanguage} aria-label={label} className="h-9 px-3">
      <Globe className="w-4 h-4 mr-2" />
      <span className="font-medium">{currentLang.flag} {currentLang.code.toUpperCase()}</span>
    </Button>
  )
}

export default LanguageSwitcher