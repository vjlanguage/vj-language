const fs = require('node:fs')
const http = require('node:http')
const path = require('node:path')

const moduleRoot = process.env.EXPRESS_REFERENCE_NODE_MODULES
const express = require(path.join(moduleRoot, 'express'))
const root = process.env.VJ_FILES_TEST_ROOT
const app = express()
app.disable('etag')
app.disable('x-powered-by')

const common = { extensions: ['html'] }
app.use('/static', express.static(root, { ...common, maxAge: 62000, immutable: true, setHeaders(res, path, info) {
  if (path.endsWith('/data.bin')) {
    res.set('X-File', String(info.size)).set('Cache-Control', 'private, max-age=62, immutable')
  }
} }))
app.use('/default-static', express.static(root))
app.use('/strict', express.static(root, { ...common, dotfiles: 'deny', fallthrough: false, redirect: false }))
app.use('/allow', express.static(root, { ...common, dotfiles: 'allow' }))
app.get('/send', (_, res) => res.set('X-Custom', 'file').sendFile('data.bin', { root }))
app.get('/download', (_, res) => res.download('data.bin', '世界.txt', { root, headers: { 'content-disposition': 'inline', 'X-File': 'download' } }))
app.get('/download-default', (_, res) => res.download(path.join(root, 'data.bin')))
app.get('/download-options', (_, res) => res.download('data.bin', { root }))
app.get('/download-named', (_, res) => res.download(path.join(root, 'data.bin'), 'named.txt'))
app.get('/missing', (_, res) => res.sendFile('missing.bin', { root }))
app.get('/directory', (_, res) => res.sendFile('dir', { root }))
app.get('/absolute', (_, res) => res.sendFile(path.join(root, 'data.bin')))
app.use((_, res) => res.status(404).type('txt').send('fallback'))
app.use((err, _, res, next) => {
  for (const name of ['Accept-Ranges', 'Cache-Control', 'ETag', 'Last-Modified', 'X-Custom', 'X-File', 'Content-Disposition']) {
    res.removeHeader(name)
  }
  res.status(err.status || 500).type('txt').send('error')
})

const fields = ['content-type', 'content-length', 'content-disposition', 'cache-control', 'accept-ranges',
  'etag', 'last-modified', 'allow', 'location', 'x-custom', 'x-file', 'x-content-type-options', 'content-security-policy', 'content-range']

const cases = [
  ['GET', '/static/data.bin'], ['HEAD', '/static/data.bin'], ['GET', '/static'],
  ['GET', '/default-static/data.bin'], ['HEAD', '/default-static/data.bin'],
  ['GET', '/static/dir?q=a&b=c'], ['HEAD', '/static/dir'], ['GET', '/static/dir/'],
  ['GET', '/static/'], ['GET', '/static/landing'], ['GET', '/static/a+b.txt'],
  ['GET', '/static/%E7%95%8C.txt'], ['GET', '/static/a%2Fb.txt'],
  ['GET', '/static/data.bin/'], ['GET', '/static/missing'], ['POST', '/static/data.bin'],
  ['GET', '/strict/missing'], ['GET', '/strict/external.txt'], ['POST', '/strict/data.bin'], ['GET', '/strict/dir'],
  ['GET', '/strict/%2Ehidden'], ['GET', '/allow/.hidden'], ['GET', '/static/.hidden'],
  ['GET', '/strict/%2e%2e/private.txt'], ['GET', '/static/%2e%2e/private.txt'],
  ['GET', '/strict/data.bin%00'], ['GET', '/missing'],
  ['GET', '/send'], ['HEAD', '/send'], ['GET', '/download'], ['HEAD', '/download'],
  ['GET', '/download-default'], ['HEAD', '/download-default'],
  ['GET', '/download-options'], ['HEAD', '/download-options'],
  ['GET', '/download-named'], ['HEAD', '/download-named'],
  ['GET', '/directory'], ['GET', '/absolute']
]

function get(port, method, path, requestHeaders = {}) {
  return new Promise((resolve, reject) => {
    const request = http.request({ host: '127.0.0.1', port, method, path, headers: requestHeaders }, response => {
      const chunks = []
      response.on('data', chunk => chunks.push(chunk))
      response.on('end', () => resolve({ method, path, requestHeaders, status: response.statusCode,
        headers: Object.fromEntries(fields.map(name => [name, response.headers[name] ?? null])),
        body: Buffer.concat(chunks).toString('base64') }))
      response.on('error', reject)
    })
    request.on('error', reject)
    request.end()
  })
}

const server = app.listen(0, '127.0.0.1', async () => {
  try {
    const port = server.address().port
    const actual = []
    for (const args of cases) actual.push(await get(port, ...args))
    const { etag, 'last-modified': modified } = actual[0].headers
    for (const headers of [
      { 'If-None-Match': etag }, { 'If-Modified-Since': modified },
      { 'If-None-Match': etag, 'Cache-Control': 'no-cache' },
      { 'If-Match': '"different"' }, { 'If-Unmodified-Since': 'Mon, 01 Jan 2001 00:00:00 GMT' }
    ]) actual.push(await get(port, 'GET', '/static/data.bin', headers))
    const rangeStart = fs.statSync(path.join(root, 'data.bin')).size - 70002
    for (const [method, headers] of [
      ['GET', { Range: 'bytes=1-3' }], ['HEAD', { Range: 'bytes=1-3' }],
      ['GET', { Range: 'bytes=-3' }], ['GET', { Range: 'bytes=1-2,3-4' }],
      ['GET', { Range: 'bytes=1-2,6-7' }], ['GET', { Range: 'bytes=999999-1000000' }],
      ['GET', { Range: 'bytes=nonsense' }], ['GET', { Range: 'items=1-3' }],
      ['GET', { Range: 'bytes=1-3', 'If-Range': etag }],
      ['GET', { Range: 'bytes=1-3', 'If-Range': '"different"' }],
      ['GET', { Range: 'bytes=1-3', 'If-Range': modified }],
      ['GET', { Range: `bytes=${rangeStart}-${rangeStart + 69999}` }]
    ]) actual.push({ range: true, ...await get(port, method, '/static/data.bin', headers) })
    process.stdout.write(JSON.stringify({ versions: Object.fromEntries(['express', 'serve-static', 'send']
      .map(name => [name, require(path.join(moduleRoot, name, 'package.json')).version])),
    fields, cases: actual }, null, 2) + '\n')
  } catch (error) {
    console.error(error)
    process.exitCode = 1
  } finally {
    server.close()
  }
})
