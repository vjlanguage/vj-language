const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const { createRequire } = require('node:module');

const [dependencyRoot, output] = process.argv.slice(2);
assert(dependencyRoot && output, 'usage: node responseReference.cjs DEPENDENCY_ROOT OUTPUT');
const load = createRequire(path.resolve(dependencyRoot, 'package.json'));
const express = load('express');
const version = load('express/package.json').version;
assert.equal(version, '5.3.0');

const options = {
  domain: 'example.test', path: '/account', expires: new Date(1900000000 * 1000),
  httpOnly: true, secure: true, sameSite: 'lax', priority: 'high', partitioned: true,
};
const app = express().disable('x-powered-by').disable('etag').set('json escape', true);
app.use('/staged', (req, res, next) => {
  res.status(202).set('X-Custom', 'upstream').cookie('a', '1');
  next();
}, (req, res, next) => {
  res.append('x-custom', 'middle').cookie('b', '2');
  next();
});
app.get('/staged', (req, res) => res.cookie('c', '3').send('staged'));
const replacedPayload={id:1,secret:'hidden',nested:{id:2,secret:'hidden'},items:[{id:3,secret:true}]};
const replaced=express().disable('etag').set('json replacer',(key,value)=>key==='secret'?undefined:key==='id'&&typeof value==='number'?value+1:value);
replaced.get('/',(req,res)=>res.json(replacedPayload));const replacedChild=express().disable('etag');replacedChild.get('/',(req,res)=>res.json(replacedPayload));replaced.use('/child',replacedChild);app.use('/replacer',replaced);
const selected=express().disable('etag').set('json replacer',['nested','id','id']);selected.get('/',(req,res)=>res.json(replacedPayload));app.use('/fields',selected);
const omitted=express().disable('etag').set('json replacer',()=>undefined);omitted.get('/',(req,res)=>res.json(replacedPayload));app.use('/omitted',omitted);
const noCallback=express().disable('etag').disable('query parser');noCallback.get('/',(req,res)=>res.jsonp({value:'snow'}));app.use('/jsonp-disabled',noCallback);
const namedCallback=express().disable('etag').set('jsonp callback name','cb');namedCallback.get('/',(req,res)=>res.jsonp({value:'snow'}));app.use('/jsonp-named',namedCallback);
const tagged = express();
tagged.get('/text', (req,res)=>res.send('hello 雪'));
tagged.get('/json', (req,res)=>res.json({value:1}));
tagged.get('/empty', (req,res)=>res.send(null));
app.use('/tagged',tagged);
const strong=express().set('etag','strong');strong.get('/text',(req,res)=>res.send('hello 雪'));app.use('/strong',strong);
const custom=express().set('etag',body=>`W/\"custom-${body.length}\"`);custom.get('/text',(req,res)=>res.send('custom'));app.use('/custom',custom);
app.get('/status600',(req,res)=>res.status(600).send('nonstandard'));
app.get('/status999',(req,res)=>res.status(999).send('nonstandard'));
const pretty = express().disable('etag').set('json spaces', 2);
pretty.get('/', (req, res) => res.json({ nest: [[], { 'a:b': '[,]', empty: {} }] }));
app.use('/pretty', pretty);
const digitIndent = express().disable('etag').set('json spaces', '2');
digitIndent.get('/', (req, res) => res.json({ nest: [[], { 'a:b': '[,]', empty: {} }] }));
app.use('/pretty-digit', digitIndent);
app.get('/html', (req, res) => res.send('<b>雪</b>'));
app.get('/text', (req, res) => res.status(201).set('Content-Type', 'text/plain; charset=iso-8859-1').send('snow 雪'));
app.get('/type', (req, res) => res.type('txt').send('typed'));
const customEncoding=express().set('etag',(body,encoding)=>`W/"custom-encoding-${encoding || 'none'}-${body.length}"`);customEncoding.get('/text',(req,res)=>res.send('custom'));app.use('/custom-encoding',customEncoding);
app.get('/json', (req, res) => res.json({ value: '<snow>&' }));
app.get('/null', (req, res) => res.send(null));
app.get('/number', (req, res) => res.send(42));
app.get('/boolean', (req, res) => res.send(true));
app.get('/send-object', (req, res) => res.send({ value: '<snow>&' }));
app.get('/jsonp', (req, res) => res.jsonp({ value: 'snow' }));
app.get('/redirect', (req, res) => res.redirect('/snow 雪?a=1&b=%20'));
app.get('/redirect-permanent', (req, res) => res.redirect(308, '../snow'));
app.get('/location', (req, res) => res.location('/a%zz /雪').end());
app.get('/status', (req, res) => res.sendStatus(418));
app.get('/empty', (req, res) => res.sendStatus(204));
app.get('/reset', (req, res) => res.sendStatus(205));
app.all('/fresh', (req, res) => res.set('ETag', 'W/"manual"').type('txt').send('cached'));
app.get('/headers', (req, res) => {
  res.set('X-Custom', 'old').header('X-Response-Alias', 'alias');
  const previous = res.get('x-custom');
  res.set({ 'x-custom': 'a', 'X-Remove': 'drop' }).append('X-Custom', ['b', 'c'])
    .set('X-Array', ['first', 'second']).header('X-Header-Array', ['one', 'two'])
    .set('Set-Cookie', ['direct=one', 'direct=two']).append('Set-Cookie', ['direct=three'])
    .removeHeader('x-remove');
  res.type('txt').send(previous + '|' + res.get('x-custom').join(', ') + '|' + res.get('x-response-alias'));
});
const headerValueText = value => value === undefined ? 'missing'
  : Array.isArray(value) ? `array(${value.join(',')})` : `string(${value})`;
app.get('/header-lookups', (req, res) => {
  res.set('X-Lookup-Empty-Only', []);
  const emptyOnly = headerValueText(res.get('x-lookup-empty-only'));
  const emptyPresent = res.hasHeader('x-lookup-empty-only');
  res.set('X-Lookup-Empty', []);
  const emptyArray = headerValueText(res.get('x-lookup-empty'));
  res.set('X-Lookup-Single', ['one']);
  const singleArray = headerValueText(res.get('x-lookup-single'));
  res.append('X-Lookup-Single', 'two');
  const appendedArray = headerValueText(res.get('x-lookup-single'));
  res.set('X-Lookup-Scalar', 'one');
  const scalar = headerValueText(res.get('x-lookup-scalar'));
  res.append('X-Lookup-Scalar', ['two']);
  const scalarThenArray = headerValueText(res.get('x-lookup-scalar'));
  res.append('X-Lookup-New', ['only']);
  const newArray = headerValueText(res.get('x-lookup-new'));
  res.append('X-Lookup-Scalar-New', 'only');
  const newScalar = headerValueText(res.get('x-lookup-scalar-new'));
  const missing = headerValueText(res.get('x-lookup-missing'));
  const missingPresent = res.hasHeader('x-lookup-missing');
  res.set('X-Lookup-Empty', []).append('X-Lookup-Empty', 'after');
  const emptyThenAppend = headerValueText(res.get('x-lookup-empty'));
  res.set('Set-Cookie', ['lookup=one']);
  const cookieArray = headerValueText(res.get('set-cookie'));
  res.append('Set-Cookie', 'lookup=two');
  const appendedCookieArray = headerValueText(res.get('set-cookie'));
  return res.type('txt').send([
    `emptyOnly=${emptyOnly}`, `emptyPresent=${emptyPresent}`, `empty=${emptyArray}`,
    `single=${singleArray}`, `appended=${appendedArray}`,
    `scalar=${scalar}`, `scalarThenArray=${scalarThenArray}`, `newArray=${newArray}`,
    `newScalar=${newScalar}`, `missing=${missing}`, `missingPresent=${missingPresent}`,
    `emptyThenAppend=${emptyThenAppend}`,
    `cookie=${cookieArray}`, `appendedCookie=${appendedCookieArray}`,
  ].join('|'));
});
app.get('/links', (req, res) => res.links({ next: '/next' }).links({ page: ['/page1', '/page2'] })
  .vary('Accept').vary('accept, X-View').send('links'));
app.get('/vary-all', (req, res) => res.vary('Accept').vary('*').vary('Cookie').send('all'));
app.get('/attachment', (req, res) => res.attachment('/folder/report.pdf').end());
app.get('/attachment-empty', (req, res) => res.attachment().end());
app.get('/attachment-unicode', (req, res) => res.attachment('雪.txt').end());
app.get('/signed-cookie', (req, res) => {
  req.secret = 'secret';
  res.cookie('session', 'snow 雪', { signed: true }).send('signed');
});
app.get('/cookies', (req, res) => res.cookie('session', 'snow 雪', options).cookie('prefs', { dark: true })
  .clearCookie('session', options).send('cookies'));
app.get('/clear-cookie-default', (req, res) => res.clearCookie('session').send('cleared'));
app.get('/format', (req, res) => res.format({ txt: () => res.send('plain'), json: () => res.json({ chosen: 'json' }) }));
app.get('/format-default', (req, res) => res.format({ txt: () => res.send('plain'),
  default: () => res.status(202).send('default') }));
app.get('/numeric-keys',(req,res)=>res.json(JSON.parse('{"3":"old","1":"one","2":"two","3":"three"}')));
app.get('/invalid-code', (req, res) => res.status(99).end());
app.get('/invalid-header', (req, res) => res.set('X-Test', 'a\nb').end());
app.get('/content-type-array', (req, res) => res.set('Content-Type', ['text/plain']).send('unreachable'));
app.use((error, req, res, next) => res.status(error.status || 500).type('txt').send('rejected'));

const fields = ['content-type', 'content-length', 'location', 'content-disposition', 'vary', 'set-cookie',
  'link', 'x-custom', 'x-array', 'x-header-array', 'x-remove', 'x-response-alias', 'x-content-type-options',
  'x-lookup-empty-only', 'x-lookup-empty', 'x-lookup-single', 'x-lookup-scalar', 'x-lookup-new', 'x-lookup-scalar-new', 'etag'];
const wireFields = ['set-cookie', 'x-custom', 'x-array', 'x-header-array', 'x-lookup-empty-only', 'x-lookup-empty',
  'x-lookup-single', 'x-lookup-scalar', 'x-lookup-new', 'x-lookup-scalar-new'];
const textTag='"9-'+require('node:crypto').createHash('sha1').update('hello 雪').digest('base64').slice(0,27)+'"';
const cases = [
  ['/numeric-keys'], ['/send-object'],
  ['/jsonp-disabled?callback=run'], ['/jsonp-named?cb=run'], ['/jsonp-named?callback=run'],
  ['/replacer'], ['/replacer/child'], ['/fields'], ['/omitted'],
  ['/tagged/text'], ['/tagged/text',{},'HEAD'], ['/tagged/text',{'if-none-match':'W/'+textTag}],
  ['/tagged/text',{'if-none-match':textTag},'HEAD'], ['/tagged/text',{'if-none-match':'W/'+textTag,'cache-control':'no-cache'}],
  ['/tagged/json'], ['/tagged/empty'], ['/strong/text'], ['/custom/text'], ['/custom-encoding/text'], ['/status600'], ['/status999'],
  ['/staged'], ['/html'], ['/html', {}, 'HEAD'], ['/text'], ['/type'], ['/json'], ['/pretty'], ['/pretty-digit'], ['/null'], ['/number'], ['/boolean'], ['/jsonp'], ['/jsonp?callback=lib%5B0%5D%21'],
  ['/jsonp?callback=first&callback=second'], ['/redirect'], ['/redirect', { accept: 'text/html' }],
  ['/redirect', { accept: 'text/html' }, 'HEAD'], ['/redirect', { accept: 'image/png' }],
  ['/redirect-permanent'], ['/location'], ['/status'], ['/empty'], ['/reset'],
  ['/fresh'], ['/fresh', { 'if-none-match': '"manual"' }], ['/fresh', { 'if-none-match': 'W/"manual"' }, 'HEAD'],
  ['/fresh', { 'if-none-match': 'W/"manual"', 'cache-control': 'no-cache' }],
  ['/fresh', { 'if-none-match': 'W/"manual"' }, 'POST'],
  ['/headers'], ['/header-lookups'], ['/links'], ['/vary-all'], ['/attachment'], ['/attachment-empty'], ['/attachment-unicode'], ['/cookies'], ['/clear-cookie-default'], ['/signed-cookie'],
  ['/format'], ['/format', { accept: 'application/json' }], ['/format', { accept: 'application/json;q=0.9, text/plain;q=0.1' }],
  ['/format', { accept: 'image/png' }], ['/format-default', { accept: 'image/png' }],
  ['/invalid-code'], ['/invalid-header'], ['/content-type-array'],
];

function request(port, pathname, headers, method) {
  return new Promise((resolve, reject) => {
    const outgoing = http.request({ host: '127.0.0.1', port, path: pathname, headers, method }, res => {
      let body = '';
      res.setEncoding('utf8').on('data', chunk => { body += chunk; });
      res.on('end', () => {
        const wireHeaderValues = Object.fromEntries(wireFields.map(field => [field, []]));
        for (let index = 0; index < res.rawHeaders.length; index += 2) {
          const field = res.rawHeaders[index].toLowerCase();
          if (wireHeaderValues[field]) wireHeaderValues[field].push(res.rawHeaders[index + 1]);
        }
        resolve({ path: pathname, requestHeaders: headers, method, status: res.statusCode, body,
          headers: Object.fromEntries(fields.map(field => [field, res.headers[field] ?? null])), wireHeaderValues });
      });
      res.on('error', reject);
    });
    outgoing.on('error', reject).end();
  });
}

const server = app.listen(0, '127.0.0.1', async () => {
  try {
    const results = [];
    for (const [pathname, headers = {}, method = 'GET'] of cases) {
      results.push(await request(server.address().port, pathname, headers, method));
    }
    fs.writeFileSync(output, JSON.stringify({ versions: { express: version }, fields, cases: results }, null, 2) + '\n');
  } finally {
    server.close();
  }
});
