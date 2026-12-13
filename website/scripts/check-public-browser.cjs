const assert = require('node:assert/strict')
const { chromium } = require(process.env.PLAYWRIGHT_PATH || 'playwright')
const { pages } = require('../content/bootstrap.json')

const origin = process.env.WEBSITE_ORIGIN
assert.ok(origin, 'Provide an isolated WEBSITE_ORIGIN')
const url = path => origin + path
const button = (page, name) => page.getByRole('button', { name, exact: true })

async function ingress(request) {
  const admin = await (await request.get(url('/admin/index.html'))).text()
  const site = await (await request.get(url('/index.html'))).text()
  assert.notEqual(admin, site)
  for (const path of ['/admin/', '/admin/pages/home/en/', '/admin/media', '/admin/resources?q=x', '/admin/posts/new', '/', '/api', '/api/', '/releases/v1.2.3']) {
    const response = await request.get(url(path), { maxRedirects: 0 })
    assert.equal(response.status(), 200, path)
    assert.equal(await response.text(), path.startsWith('/admin/') ? admin : site, path)
    const head = await request.head(url(path), { maxRedirects: 0 })
    assert.equal(head.status(), 200, path)
    assert.equal((await head.body()).length, 0)
  }
  const redirect = await request.get(url('/admin?foo=1&bar=2'), { maxRedirects: 0 })
  assert.equal(redirect.status(), 308)
  assert.equal(redirect.headers().location, '/admin/?foo=1&bar=2')
  for (const path of ['/admin/assets/missing.js', '/assets/missing.css', '/admin/missing.js', '/api/not-found', '/api/public/pages/invalid/en']) {
    const response = await request.get(url(path))
    assert.equal(response.status(), 404, path)
    if (path.startsWith('/api/')) assert.match(response.headers()['content-type'], /application\/json/)
  }
  assert.equal((await request.post(url('/admin/posts'))).ok(), false)
  console.log('PASS ingress: 9 GET, 9 HEAD, query redirect, 5 missing resources, POST')
}

async function localizedPages(page) {
  assert.equal(pages.length, 22)
  for (const locale of ['en', 'zh']) {
    const settings = await (await page.request.get(url('/api/public/site/' + locale))).json()
    for (const { id, hero, seo } of pages.filter(entry => entry.locale === locale)) {
      const path = id === 'home' ? '/' : '/' + id
      const document = await (await page.request.get(url('/api/public/pages/' + id + '/' + locale))).json()
      const response = await page.goto(url(path), { waitUntil: 'domcontentloaded' })
      assert.equal(response.status(), 200)
      assert.equal(document.hero.title, hero.title)
      assert.deepEqual(document.seo, seo)
      await page.getByRole('heading', { name: hero.title, exact: true }).first().waitFor()
      await page.locator('main h1').first().waitFor()
      await page.locator('footer').waitFor()
      await page.waitForFunction(title => window.document.title === title, document.seo.title)
      assert.equal(await page.locator('meta[name="description"]').getAttribute('content'), seo.description)
      assert.equal(await page.locator('link[rel="canonical"]').getAttribute('href'), url(path))
      assert.equal(await page.locator('html').getAttribute('lang'), locale === 'en' ? 'en' : 'zh-CN')
      assert.equal(await page.locator('[role="alert"]').count(), 0)
      assert.ok((await page.locator('main h1').first().textContent()).trim(), path)
      console.log('PASS localized page', path, locale)
    }
    for (const [path, collection] of [['/blog/unknown-post', 'posts'], ['/releases/missing-v1.2', 'releases']]) {
      await page.goto(url(path))
      await page.getByRole('heading', { name: settings.editorial[collection].missing, exact: true }).waitFor()
      await page.getByRole('link', { name: settings.editorial[collection].back, exact: true }).click()
      await page.locator('#editorial-title').waitFor()
    }
    await page.goto(url('/unknown-page'))
    await page.getByRole('heading', { name: locale === 'en' ? 'Page not found' : '找不到此页面' }).waitFor()
    await page.locator('main a[href="/"]').click()
    await page.locator('main h1').waitFor()
    await button(page, settings.menuLabels.language).click()
    await page.locator(locale === 'en' ? 'html[lang="zh-CN"] footer' : 'html[lang="en"] footer').waitFor()
    console.log('PASS missing publication, release, page, return home and switch locale', locale)
  }
}

async function navigation(page) {
  const site = await (await page.request.get(url('/api/public/site/en'))).json()
  await page.setViewportSize({ width: 390, height: 844 })
  await page.goto(url('/download'))
  await button(page, site.menuLabels.open).click()
  await page.locator('header a[href="/"]').first().click()
  await button(page, site.menuLabels.open).waitFor()
  await page.locator('main h1').waitFor()
  await page.evaluate(() => window.scrollTo({ top: document.body.scrollHeight, behavior: 'instant' }))
  await button(page, site.menuLabels.open).click()
  await page.locator('header a[href="/api"]:visible').first().click()
  await page.locator('link[rel="canonical"][href$="/api"]').waitFor({ state: 'attached' })
  assert.equal(await page.evaluate(() => window.scrollY), 0)
  for (const id of ['install-lanes', 'shipped-surface', 'owner-links']) {
    await page.goto(url('/vscode-vj#' + id))
    await page.waitForFunction(id => {
      const target = document.getElementById(id)
      const header = document.querySelector('.vj-site-header')
      if (!target || !header) return false
      const top = target.getBoundingClientRect().top
      return top >= header.getBoundingClientRect().bottom - 1 && top < innerHeight
    }, id)
  }
  console.log('PASS mobile menu, navigation reset and 3 asynchronous anchors')
}

async function recovery(page) {
  const endpoint = url('/api/public/pages/features/en')
  let resume
  const held = new Promise(resolve => { resume = resolve })
  await page.route(endpoint, async route => {
    await held
    await route.fulfill({ status: 503 })
  }, { times: 1 })
  await page.goto(url('/features'))
  await page.locator('main [role="status"]').waitFor()
  resume()
  await page.locator('main [role="alert"]').waitFor()
  await button(page, 'Try again').click()
  await page.locator('main h1').waitFor()
  await page.route(endpoint, route => route.fulfill({ status: 404 }), { times: 1 })
  await page.reload()
  await page.getByRole('heading', { name: 'Page not found' }).waitFor()
  await page.route(url('/api/public/site/en'), route => route.abort(), { times: 1 })
  await page.goto(url('/blog'))
  await page.getByRole('alert').waitFor()
  await button(page, 'Try again').click()
  await page.locator('#editorial-title').waitFor()
  await page.route(endpoint, route => route.fulfill({ json: {} }), { times: 1 })
  await page.goto(url('/features'))
  await page.locator('main [role="alert"]').waitFor()
  await button(page, 'Try again').click()
  await page.locator('main h1').waitFor()
  console.log('PASS loading, 503, retry, missing CMS document, site offline, malformed response and retry')
}

async function main() {
  const browser = await chromium.launch({ executablePath: process.env.CHROMIUM_EXECUTABLE_PATH })
  const page = await browser.newPage({ locale: 'en-US' })
  page.setDefaultTimeout(8000)
  const errors = []
  page.on('pageerror', error => errors.push(error.message))
  try {
    await ingress(page.request)
    await localizedPages(page)
    await navigation(page)
    await recovery(page)
    assert.deepEqual(errors, [])
  } catch (error) {
    console.error(page.url(), errors, (await page.locator('body').innerText()).slice(0, 200))
    throw error
  } finally {
    await browser.close()
  }
}
main().catch(error => { console.error(error); process.exitCode = 1 })
