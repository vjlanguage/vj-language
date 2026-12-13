const assert = require('node:assert/strict')
const { chromium } = require(process.env.PLAYWRIGHT_PATH || 'playwright')

const origin = process.env.ADMIN_ORIGIN
const password = process.env.ADMIN_PASSWORD
assert.ok(origin && password, 'Provide an isolated ADMIN_ORIGIN and ADMIN_PASSWORD.')
const link = (page, name) => page.getByRole('link', { name, exact: true })
const button = (page, name) => page.getByRole('button', { name, exact: true })
const field = (page, name) => page.getByLabel(name, { exact: true })

async function cancelSwitch(page, input, replacement) {
  await input.fill(replacement)
  const dialog = page.waitForEvent('dialog')
  const clicked = link(page, '简体中文').click()
  const prompt = await dialog
  assert.equal(prompt.type(), 'confirm')
  await prompt.dismiss()
  await clicked
  assert.equal(await input.inputValue(), replacement)
  await button(page, 'Discard changes').click()
  assert.notEqual(await input.inputValue(), replacement)
  await link(page, '简体中文').click()
}

async function run(page) {
  await page.goto(origin + '/admin/pages/home/en')
  await field(page, 'Username').fill(process.env.ADMIN_USERNAME || 'editor')
  await field(page, 'Password').fill(password)
  await button(page, 'Sign in').click()
  const title = field(page, 'Page title')
  await cancelSwitch(page, title, 'Unpublished page draft')
  await page.waitForURL(origin + '/admin/pages/home/zh')
  const zh = await (await page.request.get(origin + '/api/public/pages/home/zh')).json()
  await page.waitForFunction(value => [...document.querySelectorAll('input')].some(input => input.value === value), zh.seo.title)
  assert.equal(await title.inputValue(), zh.seo.title)
  const opened = page.waitForEvent('popup')
  await link(page, 'View published page').click()
  const reader = await opened
  await reader.locator('html[lang="zh-CN"] main h1').waitFor()
  assert.equal(await reader.locator('main h1').first().textContent(), zh.hero.title)
  const site = await (await reader.request.get(origin + '/api/public/site/zh')).json()
  await button(reader, site.menuLabels.language).click()
  await reader.waitForURL(origin + '/?locale=en')
  await reader.reload()
  await reader.locator('html[lang="en"] main h1').waitFor()
  await reader.close()
  console.log('PASS page draft, discard, locale-specific published page and language reload')

  await link(page, 'Site settings').click()
  await cancelSwitch(page, field(page, 'Site name'), 'Unpublished site draft')
  await page.waitForURL(origin + '/admin/settings?locale=zh')
  await page.reload()
  assert.equal(await field(page, 'Site name').inputValue(), site.siteName)
  assert.equal(await link(page, '简体中文').getAttribute('aria-current'), 'page')
  console.log('PASS site draft, discard and settings language after reload')

  await link(page, 'Destinations').click()
  const repositoryTrigger = page.getByRole('button', { name: /^repository (?:Visible|Hidden)/ }).first()
  const repository = page.locator('[data-slot=accordion-item]').filter({ has: repositoryTrigger })
  await repositoryTrigger.click()
  const input = field(repository, 'Destination URL')
  const original = await input.inputValue()
  await input.fill('https://example.test/unsaved')
  const search = field(page, 'Search destinations')
  await search.fill('no-matching-destination-1234')
  await page.getByText('No matching destinations.').waitFor()
  await search.clear()
  await input.waitFor()
  assert.equal(await input.inputValue(), 'https://example.test/unsaved')
  await button(repository, 'Discard changes').click()
  assert.equal(await input.inputValue(), original)
  console.log('PASS destination search retains edits and discard restores saved URL')
}

async function main() {
  const browser = await chromium.launch({ executablePath: process.env.CHROMIUM_EXECUTABLE_PATH })
  const page = await browser.newPage({ locale: 'en-US' })
  page.setDefaultTimeout(8000)
  const errors = []
  page.on('pageerror', error => errors.push(error.message))
  try {
    await run(page)
    assert.deepEqual(errors, [])
  } catch (error) {
    console.error(page.url(), errors)
    throw error
  } finally {
    await browser.close()
  }
}
main().catch(error => { console.error(error); process.exitCode = 1 })
