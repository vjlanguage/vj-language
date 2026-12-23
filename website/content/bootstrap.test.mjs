import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import test from 'node:test'

const bootstrap = JSON.parse(await readFile(new URL('./bootstrap.json', import.meta.url), 'utf8'))
const destinations = new Map(bootstrap.destinations.map(destination => [destination.id, destination]))

test('packages links use the shared registry destination in both locales', () => {
  assert.deepEqual(destinations.get('packages'), {
    id: 'packages',
    url: 'https://packages.vjlang.com/',
    enabled: true,
    newTab: true,
  })

  for (const [locale, label] of [['en', 'Packages'], ['zh', '软件包']]) {
    const site = bootstrap.sites.find(entry => entry.locale === locale)
    const footer = site.footerGroups.find(group => group.id === 'tools')
    for (const links of [site.navigation, footer.links]) {
      const packages = links.filter(link => link.id === 'packages')
      assert.equal(packages.length, 1, locale)
      assert.equal(packages[0].label, label)
      assert.deepEqual(packages[0].target, { kind: 'external', destinationId: 'packages' })
    }
  }
})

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

test('contribution setup uses the public documentation repository', () => {
  for (const locale of ['en', 'zh']) {
    const page = bootstrap.pages.find(entry => entry.id === 'contributing' && entry.locale === locale)
    const setup = page.sections.find(section => section.id === 'setup')
    const code = setup.sections.find(section => section.id === 'setupCode').snippets[0].code
    assert.match(code, /github\.com\/YOUR_USERNAME\/vj-docs\.git/)
    assert.match(code, /npm run build/)
    assert.doesNotMatch(code, /vj_build\.sh|github\.com\/vjlanguage\/vj\.git/)
    const community = page.sections.find(section => section.id === 'community')
    assert.equal(community.sections[0].actions.some(action => action.id === 'discord'), false)
  }
})
