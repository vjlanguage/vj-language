import React, { useEffect, useRef } from 'react'
import { useTranslation } from 'react-i18next'
import { Copy, Check } from 'lucide-react'
import { Card, CardContent, CardHeader, CardTitle } from './ui/card'
import { Button } from './ui/button'
import { Badge } from './ui/badge'
import { cn } from '@/lib/utils'
import { vjLanguage } from '@/lib/vj-syntax'

// Import Prism for highlighting
import Prism from 'prismjs'

// Import default theme
import 'prismjs/themes/prism-tomorrow.css'

interface CodeBlockProps {
  code: string
  language?: string
  title?: string
  filename?: string
  showCopy?: boolean
  showHeader?: boolean
  className?: string
}

const CodeBlock: React.FC<CodeBlockProps> = ({
  code,
  language = 'vj',
  title,
  filename,
  showCopy = true,
  showHeader = true,
  className
}) => {
  const { t } = useTranslation()
  const codeRef = useRef<HTMLElement>(null)
  const [copyStatus, setCopyStatus] = React.useState<'copied' | 'copyFailed' | null>(null)
  const copied = copyStatus === 'copied'
  const copyLabel = t(copyStatus ? `code.${copyStatus}` : 'code.copy')

  // Register VJ language with Prism
  useEffect(() => {
    if (language === 'vj' && !Prism.languages.vj) {
      Prism.languages.vj = vjLanguage
    }
  }, [language])

  // Highlight code when component mounts or code changes
  useEffect(() => {
    if (codeRef.current) {
      // Ensure the language is available
      if (language === 'vj' && !Prism.languages.vj) {
        Prism.languages.vj = vjLanguage
      }
      
      // Apply highlighting
      Prism.highlightElement(codeRef.current)
    }
  }, [code, language])

  const handleCopy = async () => {
    try {
      await navigator.clipboard.writeText(code)
      setCopyStatus('copied')
    } catch {
      setCopyStatus('copyFailed')
    }
  }

  useEffect(() => {
    if (!copyStatus) return
    const timeout = window.setTimeout(() => setCopyStatus(null), 2000)
    return () => window.clearTimeout(timeout)
  }, [copyStatus])

  const languageBadge = language === 'vj' ? 'VJ' : language

  return (
    <Card className={cn("overflow-hidden", className)}>
      {showHeader && (
        <CardHeader className="pb-3">
          <div className="flex items-center justify-between">
            <CardTitle className="text-base font-medium flex items-center gap-2">
              {filename && (
                <span className="font-mono text-sm text-muted-foreground">
                  {filename}
                </span>
              )}
              {title && !filename && title}
            </CardTitle>
            <div className="flex items-center gap-2">
              <Badge variant="secondary" className="text-xs">
                {languageBadge}
              </Badge>
              {showCopy && (
                <Button
                  variant="ghost"
                  size="sm"
                  onClick={handleCopy}
                  className="h-8 w-8 p-0"
                  title={copyLabel}
                  aria-label={copyLabel}
                >
                  {copied ? (
                    <Check className="h-4 w-4 text-green-500" />
                  ) : (
                    <Copy className="h-4 w-4" />
                  )}
                </Button>
              )}
            </div>
          </div>
        </CardHeader>
      )}
      <CardContent className={cn("p-0", showHeader && "pt-0")}>
        <div className="relative">
          <pre className="overflow-x-auto bg-muted/30 p-4 text-sm leading-relaxed">
            <code 
              ref={codeRef}
              className={`language-${language}`}
            >
              {code}
            </code>
          </pre>
          {!showHeader && showCopy && (
            <Button
              variant="ghost"
              size="sm"
              onClick={handleCopy}
              className="absolute top-2 right-2 h-8 w-8 p-0 opacity-80 hover:opacity-100"
              title={copyLabel}
                  aria-label={copyLabel}
            >
              {copied ? (
                <Check className="h-4 w-4 text-green-500" />
              ) : (
                <Copy className="h-4 w-4" />
              )}
            </Button>
          )}
        </div>
      </CardContent>
    </Card>
  )
}

export default CodeBlock
