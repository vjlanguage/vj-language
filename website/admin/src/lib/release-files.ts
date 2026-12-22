import type { AdminAsset, ReleaseValues } from './cms-api'

const targets = ['linux-x86_64', 'linux-aarch64', 'linux-musl-x86_64', 'linux-musl-aarch64', 'macos-aarch64', 'macos-x86_64'] as const

export function candidateAssociation(asset: AdminAsset, product: ReleaseValues['product'], version: string): ReleaseValues['assets'][number] | undefined {
  if (asset.status !== 'ready' || !version) return
  if (product === 'vscode') {
    if (asset.kind === 'vsix' && asset.filename === `vj-language-${version}.vsix`) return { assetId: asset.id, kind: asset.kind }
    return
  }
  if (asset.kind === 'checksum-manifest' && asset.filename === 'SHA256SUMS') return { assetId: asset.id, kind: asset.kind }
  if (asset.kind === 'bundle') {
    if (asset.filename === `vjlanguage-docs-mcp-${version.replace(/^v/, '')}.tgz`) return { assetId: asset.id, kind: asset.kind, target: 'docs-mcp' }
    if (asset.filename === `vj-skills-${version}.tar.gz`) return { assetId: asset.id, kind: asset.kind, target: 'agent-skills' }
    const target = targets.find((target) => asset.filename === `vj-${version}-${target}.tar.gz`)
    if (target) return { assetId: asset.id, kind: asset.kind, target }
  }
}

export function incompatibleFiles(value: ReleaseValues, catalog: AdminAsset[]) {
  return value.assets.filter((association) => {
    const file = catalog.find(({ id }) => id === association.assetId)
    if (!file) return true
    const match = candidateAssociation(file, value.product, value.version.trim())
    return match?.kind !== association.kind || match.target !== association.target
  })
}
