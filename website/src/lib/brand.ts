export function getBrandContent(language: string) {
  return language.startsWith('zh')
    ? {
        siteTitle: '问剑 VJ',
        languageLabel: '问剑编程语言',
        heroPrimaryCta: '查看示例',
        footerTagline: '面向 AI 智能体的编程语言，聚焦后端服务与自动化工具。',
      }
    : {
        siteTitle: 'VJ Language',
        languageLabel: 'Agent-first development',
        heroPrimaryCta: 'Explore examples',
        footerTagline: 'A programming language for AI agents building backend services and automation tools.',
      }
}
