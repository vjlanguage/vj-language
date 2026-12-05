const express = require('express')
const app = express()
const hops = express()
const trustedPeer = express()

hops.set('trust proxy', 2)
trustedPeer.set('trust proxy', address => address === '127.0.0.1')

function probe(req, res) {
  res.set({
    ETag: '"cached"',
    'Last-Modified': 'Wed, 21 Oct 2015 07:28:00 GMT',
  })
  const ranges = req.range(100, { combine: true })
  const result = {
    path: req.path,
    query: Object.entries(req.query).flatMap(([name, values]) => [values].flat().map(value => [name, value])),
    referrer: req.get('ReFeReR') ?? null,
    host: req.host ?? null,
    hostname: req.hostname ?? null,
    protocol: req.protocol,
    secure: req.secure,
    ip: req.ip,
    ips: req.ips,
    subdomains: req.subdomains,
    xhr: req.xhr,
    type: req.is('json', 'text/*', '+json'),
    accept: req.accepts('html', 'json', 'text/plain') || null,
    acceptedTypes: req.accepts(),
    encoding: req.acceptsEncodings('br', 'gzip', 'identity') || null,
    acceptedEncodings: req.acceptsEncodings(),
    charset: req.acceptsCharsets('utf-8', 'iso-8859-1') || null,
    acceptedCharsets: req.acceptsCharsets(),
    language: req.acceptsLanguages('en-US', 'fr', 'en') || null,
    acceptedLanguages: req.acceptsLanguages(),
    range: Array.isArray(ranges) ? [ranges.type, ranges.map(({start, end}) => [start, end])] : (ranges ?? null),
    fresh: req.fresh,
    stale: req.stale,
  }
  res.removeHeader('ETag')
  res.removeHeader('Last-Modified')
  res.end(JSON.stringify(result))
}

app.all('/hops', (req, res) => hops(req, res))
app.all('/trustedPeer', (req, res) => trustedPeer(req, res))
hops.all('/hops', probe)
trustedPeer.all('/trustedPeer', probe)
app.use(probe)
app.listen(Number(process.env.BOOT_REQUEST_PORT), '127.0.0.1')
