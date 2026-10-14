export interface BrandContent {
  codeSectionSubtitle: string
  ctaBody: string
  ctaTitle: string
  footerTagline: string
  heroBadge: string
  heroBody: string
  heroPrimaryCta: string
  heroSecondaryCta: string
  languageLabel: string
  positioningTitle: string
  positioningBody: string
  siteTitle: string
}

const brandContent: BrandContent = {
  siteTitle: 'VJ Language',
  languageLabel: 'Agent-first development',
  heroBadge: 'Foundations before expansion',
  heroBody: 'VJ prioritizes AI agents building backend services and automation tools.',
  heroPrimaryCta: 'Browse historical setup',
  heroSecondaryCta: 'Browse historical releases',
  positioningTitle: 'Backend services and automation tools',
  positioningBody: 'Reliable understanding, modification, verification, and delivery guide the language direction.',
  codeSectionSubtitle: 'Historical syntax examples require version-specific verification.',
  footerTagline: 'An agent-first language in development for backend services and automation tools.',
  ctaTitle: 'Read the accepted direction',
  ctaBody: 'Establish core contracts and validate real tasks before expanding the ecosystem.',
}

export function getBrandContent(language: string): BrandContent {
  return { ...brandContent, languageLabel: language.startsWith('zh') ? 'VJ Language' : brandContent.languageLabel }
}
