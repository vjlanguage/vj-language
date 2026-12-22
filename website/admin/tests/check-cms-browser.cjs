const assert = require('node:assert/strict')
const bootstrap = require('../../content/bootstrap.json')
const { readFile, writeFile, mkdir, mkdtemp, rm } = require('node:fs/promises')
const { tmpdir } = require('node:os')
const { join } = require('node:path')
const { chromium } = require(process.env.PLAYWRIGHT_PATH || 'playwright')

const origin = process.env.ADMIN_ORIGIN
const password = process.env.ADMIN_PASSWORD
const evidence = process.env.ADMIN_EVIDENCE_DIRECTORY
const ossOrigin = process.env.OSS_ORIGIN
assert.ok(origin && password && ossOrigin, 'Provide isolated website and OSS origins and an editor password.')

const heading = (page, name) => page.getByRole('heading', { name, exact: true })
const button = (root, name) => root.getByRole('button', { name, exact: true })
const field = (root, name) => root.getByLabel(name, { exact: true })
async function choose(page, label, value) {
  const control = field(page, label)
  if (await control.getAttribute('aria-expanded') !== 'true') await control.click()
  const labels = {
    media: 'Website media', bundle: 'Toolchain bundle', 'checksum-manifest': 'Checksum manifest',
    vsix: 'VS Code extension', vscode: 'VS Code extension', toolchain: 'VJ toolchain',
    candidate: 'Candidate', production: 'Production',
  }
  const option = typeof value === 'object'
    ? page.getByRole('option', { name: value.label, exact: true })
    : labels[value] ? page.getByRole('option', { name: labels[value], exact: true })
      : page.getByRole('option').filter({ hasText: value.slice(0, 8) }).first()
  await option.click()
}
const link = (root, name) => root.getByRole('link', { name, exact: true })
const adminUrl = (path) => origin + '/admin' + path
const apiUrl = (path) => origin + '/api' + path
const assetUpload = (request) => request.method() === 'POST' && request.url() === apiUrl('/admin/assets')

function deferred() {
  let resolve
  const promise = new Promise((done) => { resolve = done })
  return { promise, resolve }
}

async function screenshot(page, name) {
  if (!evidence) return
  await mkdir(evidence, { recursive: true })
  await page.screenshot({ path: join(evidence, name), fullPage: true })
}

async function signIn(page) {
  await heading(page, 'Sign in').waitFor()
  await field(page, 'Username').fill(process.env.ADMIN_USERNAME || 'editor')
  await field(page, 'Password').fill(password)
  await button(page, 'Sign in').click()
}

async function publishedHome(page, reader) {
  await page.goto(adminUrl('/pages'))
  await signIn(page)
  await heading(page, 'Pages').waitFor()
  await page.reload()
  await heading(page, 'Pages').waitFor()
  console.log('PASS reloading a nested admin route serves the CMS entry point')
  await link(page, 'Edit / in English').waitFor()
  assert.equal(await page.getByRole('link', { name: /^Edit .* in English$/ }).count(), bootstrap.pages.filter(page => page.locale === 'en').length)
  assert.equal(await page.getByRole('link', { name: /^Edit .* in 简体中文$/ }).count(), bootstrap.pages.filter(page => page.locale === 'zh').length)
  const variants = await page.locator('main a[href^="/admin/pages/"]').evaluateAll((links) => links.map((link) => link.href))
  assert.equal(variants.length, bootstrap.pages.length)
  await screenshot(page, 'admin-pages-desktop.png')
  for (const variant of variants) {
    await page.goto(variant)
    await heading(page, 'Hero').waitFor()
    assert.equal(await page.getByRole('alert').count(), 0)
  }
  await page.goto(adminUrl('/pages'))
  await link(page, 'Edit / in English').click()
  const hero = page.locator('section').filter({ has: heading(page, 'Hero') }).last()
  const title = field(hero, 'Title')
  await title.fill('Managed homepage title')
  await page.getByText('Priorities', { exact: true }).click()
  const priorities = page.getByRole('region', { name: 'Priorities' })
  const initialCards = await priorities.getByRole('listitem').count()
  assert.ok(initialCards > 0)
  await button(priorities, 'Add card').click()
  assert.equal(await priorities.getByRole('listitem').count(), initialCards + 1)
  const added = priorities.getByRole('listitem').last()
  await field(added, 'Title').fill('Browser managed priority card')
  await field(added, 'Description').fill('Published from the Pages console.')
  await button(priorities, `Move card ${initialCards + 1} up`).click()
  await button(page, 'Preview changes').click()
  await heading(page, 'Managed homepage title').waitFor()
  await heading(page, 'Browser managed priority card').waitFor()
  const existing = await reader.request.get(apiUrl('/public/pages/home/en'))
  assert.notEqual((await existing.json()).hero.title, 'Managed homepage title')
  await button(page, 'Publish page').click()
  await page.getByText('Page published.', { exact: true }).waitFor()

  await reader.goto(origin + '/')
  await heading(reader, 'Managed homepage title').waitFor()
  const priorityCards = await reader.locator('article h2').allTextContents()
  assert.equal(priorityCards[initialCards - 1], 'Browser managed priority card')

  await button(page, 'Back to editor').click()
  await link(page, '简体中文').click()
  const homeZh = apiUrl('/admin/pages/home/zh')
  const staleReadCaptured = deferred()
  const releaseRead = deferred()
  await field(hero, 'Title').fill('网站后台发布的中文标题')
  await page.route(homeZh, async (route) => {
    if (route.request().method() !== 'GET') return route.continue()
    const oldResponse = await route.fetch()
    staleReadCaptured.resolve()
    await releaseRead.promise
    await route.fulfill({ response: oldResponse }).catch(() => {})
  })
  await page.evaluate(() => window.dispatchEvent(new Event('visibilitychange')))
  await staleReadCaptured.promise
  const save = page.waitForResponse((response) => response.url() === homeZh && response.request().method() === 'PUT')
  await button(page, 'Publish page').click()
  assert.equal((await save).status(), 200)
  await page.getByText('Unpublished changes', { exact: true }).waitFor({ state: 'hidden' })
  releaseRead.resolve()
  await page.unroute(homeZh)
  assert.equal(await field(hero, 'Title').inputValue(), '网站后台发布的中文标题')
  await reader.evaluate(() => localStorage.setItem('i18nextLng', 'zh'))
  await reader.reload()
  await heading(reader, '网站后台发布的中文标题').waitFor()
  await reader.evaluate(() => localStorage.setItem('i18nextLng', 'en'))
  console.log('PASS localized page editors, card order, preview isolation, and late GET after publish')
}

async function siteAndDestinations(page, reader, work) {
  await link(page, 'Site settings').click()
  const siteName = field(page, 'Site name')
  await siteName.fill('Managed VJ site title')
  const siteEn = apiUrl('/admin/site/en')
  await page.route(siteEn, (route) => route.abort('failed'))
  await page.evaluate(() => window.dispatchEvent(new Event('visibilitychange')))
  await page.getByRole('alert').getByText('Could not reach the website API.').waitFor()
  assert.equal(await siteName.inputValue(), 'Managed VJ site title')
  await page.unroute(siteEn)
  await button(page, 'Try again').click()
  await page.getByRole('alert').waitFor({ state: 'hidden' })
  assert.equal(await siteName.inputValue(), 'Managed VJ site title')
  await button(page, 'Footer').click()
  await field(page, 'Security declaration HTML').fill('<strong>Security declaration marker</strong>')
  const iconPath = join(work, 'security-declaration.png')
  await writeFile(iconPath, Buffer.from('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR4nGNQLrr+HwAElAJsc3ny4QAAAABJRU5ErkJggg==', 'base64'))
  await field(page, 'Security declaration icon').setInputFiles(iconPath)
  const iconUpload = page.waitForResponse((response) => assetUpload(response.request()))
  await button(page, 'Upload icon').click()
  const iconResponse = await iconUpload
  assert.equal(iconResponse.status(), 201)
  const icon = await iconResponse.json()
  await page.locator(`img[src="/api/admin/assets/${icon.id}/download"]`).waitFor()
  await button(page, 'Save settings').click()
  await page.getByText('Site settings saved.', { exact: true }).waitFor()
  await reader.reload()
  await reader.locator('header').getByText('Managed VJ site title', { exact: true }).waitFor()
  const publishedSite = await (await reader.request.get(apiUrl('/public/site/en'))).json()
  assert.equal(publishedSite.securityDeclarationIconAssetId, icon.id)
  const footer = reader.locator('footer')
  const publishedIcon = footer.locator(`img[src="/api/public/assets/${icon.id}"]`)
  await publishedIcon.evaluate((image) => image.decode())
  const declaration = footer.getByText('Security declaration marker', { exact: true })
  const footerText = await footer.innerText()
  assert.ok(footerText.indexOf('©') < footerText.indexOf('京ICP备15053742号-7'))
  assert.ok(footerText.indexOf('京ICP备15053742号-7') < footerText.indexOf('Security declaration marker'))
  const iconLeft = await publishedIcon.evaluate((image) => image.getBoundingClientRect().left)
  const declarationLeft = await declaration.evaluate((element) => element.getBoundingClientRect().left)
  assert.ok(iconLeft < declarationLeft, { iconLeft, declarationLeft })
  for (const locale of ['zh', 'en']) {
    await reader.evaluate(lang => localStorage.setItem('i18nextLng', lang), locale)
    await reader.reload()
    await declaration.waitFor()
    await publishedIcon.evaluate(image => image.decode())
    const text = await footer.innerText()
    assert.ok(text.includes('京ICP备15053742号-7'))
    assert.ok(text.indexOf('京ICP备15053742号-7') < text.indexOf('Security declaration marker'))
  }

  await link(page, 'Destinations').click()
  const repositoryTrigger = page.getByRole('button', { name: /^repository (?:Visible|Hidden)/ }).first()
  const repository = page.locator('[data-slot=accordion-item]').filter({ has: repositoryTrigger })
  await repositoryTrigger.click()
  const previous = await field(repository, 'Destination URL').inputValue()
  const managed = 'https://example.com/vj-cms-repository'
  await field(repository, 'Destination URL').fill(managed)
  await button(repository, 'Save destination').click()
  await page.getByText('Destination saved.', { exact: true }).last().waitFor()
  await reader.reload()
  await reader.locator(`header a[href="${managed}"]`).first().waitFor()
  assert.ok(await reader.locator(`main a[href="${managed}"]`).count())
  assert.ok(await reader.locator(`footer a[href="${managed}"]`).count())

  const settings = await (await reader.request.get(apiUrl('/public/site/en'))).json()
  await reader.setViewportSize({ width: 390, height: 844 })
  await button(reader, settings.menuLabels.open).click()
  await reader.locator(`header a[href="${managed}"]`).filter({ visible: true }).waitFor()
  await reader.setViewportSize({ width: 1365, height: 900 })

  await field(repository, 'Visible on the website').click()
  const hide = page.waitForResponse((response) => response.url() === apiUrl('/admin/destinations/repository') && response.request().method() === 'PUT')
  await button(repository, 'Save destination').click()
  assert.equal((await hide).status(), 200)
  await reader.reload()
  await reader.locator('header').getByText('Managed VJ site title', { exact: true }).waitFor()
  assert.equal(await reader.locator(`a[href="${managed}"]`).count(), 0)
  await field(repository, 'Destination URL').fill(previous)
  await field(repository, 'Visible on the website').click()
  const restore = page.waitForResponse((response) => response.url() === apiUrl('/admin/destinations/repository') && response.request().method() === 'PUT')
  await button(repository, 'Save destination').click()
  assert.equal((await restore).status(), 200)
  console.log('PASS site edit survives API retry; shared destination updates desktop, mobile, Home, and footer')
}

async function upload(page, path, kind) {
  await choose(page, 'Resource type', kind)
  await field(page, 'File').setInputFiles(path)
  const completed = page.waitForResponse((response) => assetUpload(response.request()))
  await button(page, 'Upload file').click()
  const response = await completed
  assert.equal(response.status(), 201)
  await button(page, 'Upload file').waitFor()
  return response.json()
}

async function uploadWhileFirstListIsPending(page, work) {
  const filename = 'asset-before-first-list.txt'
  const path = join(work, filename)
  await writeFile(path, 'Upload while the resource list is loading.')
  const assetsUrl = apiUrl('/admin/assets')
  const firstRead = deferred()
  const deliverRead = deferred()
  let held = false
  const holdFirstRead = async (route) => {
    if (route.request().method() !== 'GET' || held) return route.continue()
    held = true
    const stale = await route.fetch()
    assert.equal(stale.status(), 200)
    firstRead.resolve()
    await deliverRead.promise
    await route.fulfill({ response: stale }).catch(() => {})
  }
  await page.route(assetsUrl, holdFirstRead)
  try {
    await page.goto(adminUrl('/resources'))
    await firstRead.promise
    await page.getByText('Loading resources…', { exact: true }).waitFor()
    await upload(page, path, 'media')
    const asset = page.getByRole('listitem').filter({ has: heading(page, filename) })
    await asset.getByText('Ready', { exact: true }).waitFor()
    await page.getByText('Loading resources…', { exact: true }).waitFor({ state: 'hidden' })
  } finally {
    deliverRead.resolve()
    await page.unroute(assetsUrl, holdFirstRead)
  }
  console.log('PASS completing an upload while the first list read is held refreshes the resource list')
}

async function resourcesAndRelease(page, reader, work) {
  const filename = 'vj-v9.8.7-rc.1-macos-aarch64.tar.gz'
  const binaryPath = join(work, filename)
  const bytes = Buffer.alloc(256 * 1024, 'VJ website browser TLS fixture\n')
  await writeFile(binaryPath, bytes)
  await link(page, 'Resource library').click()
  await page.reload()
  await heading(page, 'Resource library').waitFor()
  console.log('PASS reloading the nested resource library route restores the CMS screen')
  let failed = false
  const failFirstUpload = (route) => {
    if (!failed && assetUpload(route.request())) { failed = true; return route.abort('failed') }
    return route.continue()
  }
  await page.route(apiUrl('/admin/assets'), failFirstUpload)
  await choose(page, 'Resource type', 'bundle')
  await field(page, 'File').setInputFiles(binaryPath)
  await button(page, 'Upload file').click()
  await page.getByRole('alert').getByText('Could not reach the website API.').waitFor()
  await page.unroute(apiUrl('/admin/assets'), failFirstUpload)
  const bundleResponse = page.waitForResponse((response) => assetUpload(response.request()) && response.ok())
  await button(page, 'Retry upload').click()
  const bundle = await (await bundleResponse).json()
  await page.getByText(filename + ' is ready.', { exact: true }).waitFor()
  const firstManifestPath = join(work, 'first', 'SHA256SUMS')
  const secondManifestPath = join(work, 'second', 'SHA256SUMS')
  await mkdir(join(work, 'first'))
  await mkdir(join(work, 'second'))
  await writeFile(firstManifestPath, 'Build one checksum fixture.')
  await writeFile(secondManifestPath, 'Build two checksum fixture.')
  const firstManifest = await upload(page, firstManifestPath, 'checksum-manifest')
  const secondManifest = await upload(page, secondManifestPath, 'checksum-manifest')

  await link(page, 'Releases').click()
  await link(page, 'New release').click()
  await field(page, 'Version').fill('v9.8.7-rc.1')
  const slug = 'browser-release-rc-1'
  await field(page, 'Release slug').fill(slug)
  const en = page.getByRole('region', { name: 'English release notes' })
  const zh = page.getByRole('region', { name: '简体中文 release notes' })
  await field(en, 'Title').fill('Browser candidate release')
  await field(en, 'Notes (Markdown)').fill('Fixture **candidate** notes.')
  await field(zh, 'Title').fill('浏览器验证候选版本')
  await field(zh, 'Notes (Markdown)').fill('浏览器验证说明。')
  await choose(page, 'Attach a verified file', { label: `${filename} · ${bundle.id.slice(0, 8)}` })
  await field(page, 'Version').fill('v9.8.8-rc.1')
  await page.getByRole('alert').getByText(/Attached files do not match/).waitFor()
  assert.equal(await button(page, 'Save draft').isDisabled(), true)
  await field(page, 'Version').fill('v9.8.7-rc.1')
  await button(page, 'Save draft').click()
  await heading(page, 'Edit release').waitFor()
  assert.equal((await reader.request.get(apiUrl('/public/releases/' + slug))).status(), 404)
  await button(page, 'Publish release').click()
  await button(page, 'Withdraw release').waitFor()
  await screenshot(page, 'admin-release-desktop.png')

  await reader.goto(origin + '/download')
  const publicFile = reader.getByRole('link', { name: new RegExp(filename) })
  await publicFile.waitFor()
  const artifactRoute = await publicFile.getAttribute('href')
  const downloadEvent = reader.waitForEvent('download')
  await publicFile.click()
  const downloaded = await downloadEvent
  assert.equal(downloaded.suggestedFilename(), filename)
  assert.deepEqual(await readFile(await downloaded.path()), bytes)

  await reader.goto(origin + '/releases/' + slug)
  await heading(reader, 'Browser candidate release').waitFor()
  assert.equal(await publicFile.getAttribute('href'), artifactRoute)
  await reader.evaluate(() => localStorage.setItem('i18nextLng', 'zh'))
  await reader.reload()
  await heading(reader, '浏览器验证候选版本').waitFor()
  await reader.evaluate(() => localStorage.setItem('i18nextLng', 'en'))

  await link(page, 'Resource library').first().click()
  const ready = page.getByRole('listitem').filter({ has: heading(page, filename) })
    .filter({ has: page.getByText('Ready', { exact: true }) })
  await button(ready, 'Delete ' + filename).click()
  const dialog = page.getByRole('alertdialog')
  await button(dialog, 'Delete resource').click()
  await dialog.getByRole('alert').getByText('Remove this asset from its releases, pages, posts and templates before deleting it.').waitFor()
  await button(dialog, 'Cancel').click()

  await link(page, 'Releases').click()
  await link(page, 'Edit v9.8.7-rc.1').click()
  await button(page, 'Withdraw release').click()
  await button(page, 'Publish release').waitFor()
  assert.equal((await reader.request.get(origin + artifactRoute)).status(), 404)
  const downloads = reader.waitForResponse((response) => response.url().includes('/api/public/downloads/toolchain'))
  await reader.goto(origin + '/download')
  assert.deepEqual((await (await downloads).json()).items, [])
  assert.equal(await publicFile.count(), 0)
  console.log('PASS upload failure and retry, localized release, byte-exact download, referenced deletion and withdrawal')

  for (const label of ['Product', 'Channel', 'Version', 'Release slug']) {
    assert.equal(await field(page, label).isDisabled(), true)
  }
  await button(page, 'Detach macos-aarch64').click()
  const picker = field(page, 'Attach a verified file')
  await choose(page, 'Attach a verified file', bundle.id)
  await picker.click()
  const manifestOptions = page.getByRole('option').filter({ hasText: 'SHA256SUMS' })
  assert.deepEqual((await manifestOptions.allTextContents()).sort(), [firstManifest, secondManifest]
    .map((asset) => `SHA256SUMS · ${asset.id.slice(0, 8)}`).sort())
  await choose(page, 'Attach a verified file', firstManifest.id)
  const releaseUrl = apiUrl('/admin/releases/' + page.url().split('/').at(-1))
  const saved = page.waitForResponse((response) => response.url() === releaseUrl && response.request().method() === 'PUT')
  await button(page, 'Save changes').click()
  const withdrawnUpdate = await saved
  assert.equal(withdrawnUpdate.status(), 200)
  const updated = await withdrawnUpdate.json()
  assert.equal(updated.status, 'withdrawn')
  assert.equal(updated.version, 'v9.8.7-rc.1')
  assert.ok(updated.assets.some(({ assetId }) => assetId === firstManifest.id))

  await link(page, 'Releases').last().click()
  await link(page, 'New release').click()
  await field(page, 'Version').fill('v9.8.8-rc.1')
  await field(page, 'Release slug').fill('browser-next-release-rc-1')
  await field(en, 'Title').fill('Next browser candidate release')
  await field(en, 'Notes (Markdown)').fill('Second release with a separate manifest.')
  await picker.click()
  assert.deepEqual((await page.getByRole('option').allTextContents()).filter((text) => text.startsWith('SHA256SUMS ·')),
    [`SHA256SUMS · ${secondManifest.id.slice(0, 8)}`])
  await choose(page, 'Attach a verified file', secondManifest.id)
  const created = page.waitForResponse((response) => response.url() === apiUrl('/admin/releases') && response.request().method() === 'POST')
  await button(page, 'Save draft').click()
  const nextRelease = await created
  assert.equal(nextRelease.status(), 201)
  const savedDraft = await nextRelease.json()
  assert.deepEqual(savedDraft.assets.map(({ assetId }) => assetId), [secondManifest.id])
  await heading(page, 'Edit release').waitFor()
  assert.equal(await button(page, 'Publish release').isDisabled(), true)
  await button(page, 'Delete draft').click()
  await button(page.getByRole('alertdialog'), 'Delete draft').click()
  await heading(page, 'Releases').waitFor()
  assert.equal((await page.request.get(apiUrl('/admin/releases/' + savedDraft.id))).status(), 404)
  const library = await (await page.request.get(apiUrl('/admin/assets'))).json()
  assert.ok(library.items.some(({ id, status }) => id === secondManifest.id && status === 'ready'))
  console.log('PASS withdrawn identity stays locked, its attachments remain editable, and each release gets its own SHA256SUMS')
}

async function extensionVersion(page, reader, work) {
  const filename = 'vj-language-9.8.7.vsix'
  const path = join(work, filename)
  const duplicateDirectory = join(work, 'replacement')
  const duplicatePath = join(duplicateDirectory, filename)
  await mkdir(duplicateDirectory)
  await writeFile(path, 'VSIX byte fixture')
  await writeFile(duplicatePath, 'Replacement VSIX byte fixture')
  await link(page, 'Resource library').first().click()
  const original = await upload(page, path, 'vsix')
  const replacement = await upload(page, duplicatePath, 'vsix')
  await link(page, 'Releases').click()
  await link(page, 'New release').click()
  await choose(page, 'Product', 'vscode')
  await choose(page, 'Channel', 'production')
  await field(page, 'Version').fill('9.8.7')
  await field(page, 'Release slug').fill('browser-extension')
  const notes = page.getByRole('region', { name: 'English release notes' })
  await field(notes, 'Title').fill('Browser VSIX version')
  await field(notes, 'Notes (Markdown)').fill('Fixture extension version notes.')
  const picker = field(page, 'Attach a verified file')
  const replacementLabel = `${filename} · ${replacement.id.slice(0, 8)}`
  await picker.click()
  const options = page.getByRole('option').filter({ hasText: filename })
  assert.deepEqual((await options.allTextContents()).sort(), [
    `${filename} · ${original.id.slice(0, 8)}`, replacementLabel,
  ].sort())
  await choose(page, 'Attach a verified file', { label: replacementLabel })
  await button(page, 'Save draft').click()
  await heading(page, 'Edit release').waitFor()
  await button(page, 'Publish release').click()
  await button(page, 'Withdraw release').waitFor()
  await reader.goto(origin + '/vscode-vj')
  const file = reader.getByRole('link', { name: filename, exact: true })
  await file.waitFor()
  assert.equal(await file.getAttribute('href'), `/api/public/releases/browser-extension/assets/${replacement.id}`)
  console.log('PASS duplicate VSIX filenames show distinct IDs and the release serves the selected replacement')
}

async function sessionOwnedUpload(page, work) {
  const path = join(work, 'session-ownership.txt')
  await writeFile(path, 'The old session owns this asset reservation.')
  await page.goto(adminUrl('/resources'))
  const stored = deferred()
  const release = deferred()
  const delivered = deferred()
  let uploads = 0
  const track = (request) => {
    if (assetUpload(request)) uploads += 1
  }
  page.on('request', track)
  await page.route(apiUrl('/admin/assets'), async (route) => {
    if (!assetUpload(route.request())) return route.continue()
    try {
      const response = await page.request.post(apiUrl('/admin/assets'), {
        multipart: {
          kind: 'media',
          file: { name: 'session-ownership.txt', mimeType: 'text/plain', buffer: await readFile(path) },
        },
      })
      assert.equal(response.status(), 201)
      stored.resolve()
      await release.promise
      await route.fulfill({ status: response.status(), headers: response.headers(), body: await response.body() }).catch(() => {})
    } finally {
      delivered.resolve()
    }
  })
  await field(page, 'File').setInputFiles(path)
  await button(page, 'Upload file').click()
  await stored.promise
  await button(page, 'Sign out').click()
  await signIn(page)
  await heading(page, 'Resource library').waitFor()
  release.resolve()
  await delivered.promise
  await page.unroute(apiUrl('/admin/assets'))
  await page.reload()
  const row = page.getByRole('listitem').filter({ has: heading(page, 'session-ownership.txt') })
  await row.getByText('Ready', { exact: true }).waitFor()
  assert.equal(uploads, 1)
  assert.equal(await page.getByText('session-ownership.txt is ready.', { exact: true }).count(), 0)
  page.off('request', track)
  await page.setViewportSize({ width: 390, height: 844 })
  await screenshot(page, 'admin-library-mobile.png')
  console.log('PASS logout during upload does not publish stale session state; stored asset remains readable after sign-in')
}

async function main() {
  const work = await mkdtemp(join(tmpdir(), 'website-admin-browser-'))
  const browser = await chromium.launch({ executablePath: process.env.CHROME_PATH, headless: true, args: ['--no-sandbox', '--host-resolver-rules=MAP host.docker.internal 127.0.0.1'] })
  const context = await browser.newContext({ viewport: { width: 1365, height: 900 }, ignoreHTTPSErrors: true })
  const page = await context.newPage()
  const reader = await context.newPage()
  page.setDefaultTimeout(12000)
  reader.setDefaultTimeout(12000)
  const errors = []
  const unexpectedOssRequests = new Set()
  const expectedOssOrigin = new URL(ossOrigin).origin
  for (const tab of [page, reader]) {
    tab.on('pageerror', (error) => errors.push(error.message))
    tab.on('request', (request) => {
      const requestOrigin = new URL(request.url()).origin
      if (requestOrigin === expectedOssOrigin) unexpectedOssRequests.add(request.url())
    })
  }

  try {
    await publishedHome(page, reader)
    await siteAndDestinations(page, reader, work)
    await uploadWhileFirstListIsPending(page, work)
    await resourcesAndRelease(page, reader, work)
    await extensionVersion(page, reader, work)
    await sessionOwnedUpload(page, work)
    assert.deepEqual(errors, [])
    assert.deepEqual([...unexpectedOssRequests], [])
  } catch (error) {
    console.error('Admin UI:', page.url(), await page.locator('body').innerText())
    console.error('Public UI:', reader.url(), await reader.locator('body').innerText())
    throw error
  } finally {
    await browser.close()
    await rm(work, { recursive: true, force: true })
  }
}

main().catch((error) => {
  console.error(error)
  process.exitCode = 1
})
