import type { Locale, PublicAsset, PublicRelease } from '../../content/contracts'

export const toolchainDownloadsPath = (locale: Locale) => `/api/public/downloads/toolchain?locale=${locale}`

export function isAgentDownload(asset: PublicAsset) {
  return asset.target === 'docs-mcp' || asset.target === 'agent-skills'
}

export function validReleaseDownloads(data: { items: PublicRelease[] }) {
  return Array.isArray(data?.items) && data.items.every(item => Array.isArray(item?.assets))
}
