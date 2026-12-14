import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import test from 'node:test'

const bootstrap = JSON.parse(await readFile(new URL('./bootstrap.json', import.meta.url), 'utf8'))
const destinations = new Map(bootstrap.destinations.map(destination => [destination.id, destination]))

test('enabled destinations do not point to the private repository', () => {
  const privateRepo = /^https:\/\/github\.com\/vjlanguage\/vj(?:\/|$)/
  for (const destination of bootstrap.destinations) {
    if (destination.enabled) assert.doesNotMatch(destination.url, privateRepo, destination.id)
  }
})

test('documentation destinations use public localized sites', () => {
  const expected = {
    docsIndex: 'https://vjlanguage.github.io/vj-docs/',
    languageReference: 'https://vjlanguage.github.io/vj-docs/guide/',
    apiReference: 'https://vjlanguage.github.io/vj-docs/api/',
    zhDocsIndex: 'https://vjlanguage.github.io/vj-docs/zh/',
    zhLanguageGuide: 'https://vjlanguage.github.io/vj-docs/zh/guide/',
    zhApiIndex: 'https://vjlanguage.github.io/vj-docs/zh/api/',
    zhInstall: 'https://vjlanguage.github.io/vj-docs/zh/start/install/',
  }
  for (const [id, url] of Object.entries(expected)) {
    assert.equal(destinations.get(id)?.enabled, true, id)
    assert.equal(destinations.get(id)?.url, url, id)
  }
  const apiPage = bootstrap.pages.find(page => page.id === 'api' && page.locale === 'zh')
  assert.equal(apiPage.hero.actions[0].target.destinationId, 'zhDocsIndex')
})
