import assert from 'node:assert/strict'
import test from 'node:test'
import { candidateAssociation, incompatibleFiles } from '../src/lib/release-files.ts'

const version = 'v9.8.7-rc.1'
const bundle = { id: 'one', kind: 'bundle', status: 'ready', filename: 'vj-v9.8.7-rc.1-linux-x86_64.tar.gz' }
const checksum = { id: 'two', kind: 'checksum-manifest', status: 'ready', filename: 'SHA256SUMS' }
const extension = { id: 'three', kind: 'vsix', status: 'ready', filename: 'vj-language-0.2.156.vsix' }
const toolchain = file => candidateAssociation(file, 'toolchain', version)

test('all supported bundle targets require an exact filename', () => {
  for (const target of ['linux-x86_64', 'linux-aarch64', 'linux-musl-x86_64', 'linux-musl-aarch64', 'macos-aarch64', 'macos-x86_64']) {
    assert.deepEqual(toolchain({ ...bundle, filename: `vj-${version}-${target}.tar.gz` }), {
      assetId: bundle.id, kind: bundle.kind, target,
    })
  }
  for (const filename of ['vj-v9.8.7-linux-x86_64.tar.gz', bundle.filename + '.bak', 'vj-v9.8.7-rc.1-linux-arm.tar.gz']) {
    assert.equal(toolchain({ ...bundle, filename }), undefined)
  }
})

test('only ready artifacts from the selected product are eligible', () => {
  assert.equal(toolchain({ ...bundle, status: 'pending' }), undefined)
  assert.equal(toolchain({ ...bundle, kind: 'media' }), undefined)
  assert.equal(toolchain(extension), undefined)
  assert.equal(candidateAssociation(checksum, 'vscode', '0.2.156'), undefined)
  assert.equal(candidateAssociation(extension, 'vscode', '0.2.156').assetId, extension.id)
  assert.equal(candidateAssociation(extension, 'vscode', '0.2.157'), undefined)
})

test('version changes and missing resources block stale attachment submission', () => {
  const catalog = [bundle, checksum]
  const release = { product: 'toolchain', version, assets: catalog.map(toolchain) }
  assert.deepEqual(incompatibleFiles(release, catalog), [])
  assert.deepEqual(incompatibleFiles({ ...release, version: 'v9.8.8-rc.1' }, catalog), [toolchain(bundle)])
  assert.deepEqual(incompatibleFiles(release, [bundle]), [toolchain(checksum)])
})
