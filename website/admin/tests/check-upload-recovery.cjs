const assert = require('node:assert/strict')
const { createServer } = require('node:http')
const { once } = require('node:events')
const { chromium } = require(process.env.PLAYWRIGHT_PATH || 'playwright')

const preview = process.env.ADMIN_ORIGIN
assert.ok(preview, 'Set ADMIN_ORIGIN to the built admin preview.')
const payload = Buffer.from('website API multipart upload')
const filename = 'private-media.txt'

async function exercise(browser, scenario) {
  let active = scenario
  let attempts = 0
  const assets = []
  const admin = createServer(async (request, response) => {
    const path = request.url
    if (!path.startsWith('/api/admin/')) {
      const result = await fetch(preview + path)
      response.writeHead(result.status, { 'Content-Type': result.headers.get('content-type') || 'text/html' })
      response.end(Buffer.from(await result.arrayBuffer()))
      return
    }
    const json = (body, status = 200) => response.writeHead(status, { 'Content-Type': 'application/json' }).end(JSON.stringify(body))
    if (path.endsWith('/session')) return json({ id: 'admin', username: 'editor' })
    if (path === '/api/admin/assets/policy' && request.method === 'GET') return json({ maxUploadMiB: 128 })
    if (path.endsWith('/assets') && request.method === 'GET') return json({ items: assets, maxUploadMiB: 128 })
    if (path === '/api/admin/assets' && request.method === 'POST') {
      attempts++
      const chunks = []
      for await (const chunk of request) chunks.push(chunk)
      const body = Buffer.concat(chunks)
      assert.ok(body.includes(payload), 'The same-origin API request contains the selected file bytes.')
      if (active === 'stalled' && attempts === 1) return
      if (active !== 'healthy' && attempts === 1) return json({ message: 'Website API is unavailable.' }, 503)
      assert.match(request.headers['content-type'], /^multipart\/form-data; boundary=/)
      const asset = { id: String(attempts), filename, contentType: 'text/plain', size: payload.length, kind: 'media', status: 'ready' }
      assets.unshift(asset)
      return json(asset, 201)
    }
    return json({ message: 'Not found.' }, 404)
  })
  admin.listen(0, '127.0.0.1')
  await once(admin, 'listening')
  const origin = 'http://127.0.0.1:' + admin.address().port
  const page = await browser.newPage()
  page.setDefaultTimeout(5000)
  const errors = []
  const external = []
  page.on('pageerror', error => errors.push(error.message))
  page.on('request', (request) => {
    if (new URL(request.url()).origin !== origin) external.push(request.url())
  })
  try {
    await page.clock.install()
    await page.goto(origin + '/admin/resources')
    const input = page.getByLabel('File', { exact: true })
    const submit = page.getByRole('button', { name: 'Upload file', exact: true })
    await input.setInputFiles({ name: filename, mimeType: 'text/plain', buffer: Buffer.alloc(0) })
    assert.equal(await submit.isDisabled(), true)
    await input.evaluate((element) => {
      const files = new DataTransfer()
      const file = new File(['x'], 'oversize.txt')
      Object.defineProperty(file, 'size', { value: 128 * 1024 ** 2 + 1 })
      files.items.add(file)
      element.files = files.files
      element.dispatchEvent(new Event('change', { bubbles: true }))
    })
    assert.equal(await submit.isDisabled(), true)
    await input.setInputFiles({ name: filename, mimeType: 'text/plain', buffer: payload })
    const responsePromise = scenario === 'stalled' ? null : page.waitForResponse((response) => response.url() === origin + '/api/admin/assets'
      && response.request().method() === 'POST')
    await submit.click()
    if (scenario === 'stalled') {
      await page.getByLabel('Upload progress 100%', { exact: true }).waitFor()
      await page.clock.fastForward(90_000)
      await page.getByRole('alert').getByText('The website API stopped responding.').waitFor()
    } else {
      const firstResponse = await responsePromise
      assert.equal(firstResponse.status(), 503)
      await page.getByRole('alert').getByText('Website API is unavailable.').waitFor()
    }
    const retry = page.getByRole('button', { name: 'Retry upload', exact: true })
    await retry.waitFor()
    active = 'healthy'
    const nextResponse = page.waitForResponse((response) => response.url() === origin + '/api/admin/assets'
      && response.request().method() === 'POST' && response.status() === 201)
    await retry.click()
    await nextResponse
    await page.getByText(`${filename} is ready.`, { exact: true }).waitFor()
    assert.equal(attempts, 2)
    assert.deepEqual(external, [])
    assert.deepEqual(errors, [])
    console.log('PASS', scenario, 'retry used the same-origin multipart API and preserved exact file bytes')
  } catch (error) {
    console.error('FAIL', scenario, { attempts, assets, external }, await page.locator('form').innerText())
    throw error
  } finally {
    await page.close()
    admin.closeAllConnections()
    admin.close()
  }
}

async function main() {
  const browser = await chromium.launch({ executablePath: process.env.CHROME_PATH })
  try {
    for (const scenario of ['failed', 'stalled', 'unavailable']) await exercise(browser, scenario)
  } finally {
    await browser.close()
  }
}

main().catch(error => { console.error(error); process.exitCode = 1 })
