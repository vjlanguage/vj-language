const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const { createRequire } = require('node:module');

const [dependencyRoot, output] = process.argv.slice(2);
if (!dependencyRoot || !output) throw new Error('usage: node expressReference.cjs DEPENDENCY_ROOT OUTPUT');
const load = createRequire(path.resolve(dependencyRoot, 'package.json'));
const express = load('express');
const results = [];

async function request(app, pathname, method = 'GET') {
  const server = http.createServer(app);
  await new Promise((resolve, reject) => {
    server.once('error', reject);
    server.listen(0, '127.0.0.1', resolve);
  });
  try {
    return await new Promise((resolve, reject) => {
      const req = http.request({ hostname: '127.0.0.1', port: server.address().port,
        path: pathname, method, agent: false }, res => {
        let body = '';
        res.setEncoding('utf8');
        res.on('data', chunk => { body += chunk; });
        res.on('end', () => resolve({ status: res.statusCode, headers: res.headers, body }));
      });
      req.setTimeout(3000, () => req.destroy(new Error('request timeout')));
      req.on('error', reject);
      req.end();
    });
  } finally {
    await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()));
  }
}

async function record(name, app, pathname, expected, method) {
  const response = await request(app, pathname, method);
  assert.equal(response.status, expected.status, name);
  if (expected.body !== undefined) assert.equal(response.body, expected.body, name);
  if (expected.allow !== undefined) assert.equal(response.headers.allow, expected.allow, name);
  if (expected.handler !== undefined) assert.equal(response.headers['x-handler'], expected.handler, name);
  results.push({ name, method: method || 'GET', path: pathname, status: response.status,
    body: response.body, allow: response.headers.allow || null,
    handler: response.headers['x-handler'] || null });
}

async function main() {
  let app = express();
  app.get('/:id', (req, res) => res.send(`parameter:${req.params.id}`));
  app.get('/fixed', (req, res) => res.send('literal'));
  await record('registration order before specificity', app, '/fixed', { status: 200, body: 'parameter:fixed' });

  app = express();
  const seen = [];
  app.use((req, res, next) => { seen.push('before'); next(); });
  app.get('/x', (req, res, next) => { seen.push('first'); next(); });
  app.use((req, res, next) => { seen.push('between'); next(); });
  app.get('/x', (req, res) => res.json(seen));
  await record('interleaved continuation', app, '/x', { status: 200, body: '["before","first","between"]' });

  app = express();
  const child = express.Router({ mergeParams: true });
  const nested = express.Router({ mergeParams: true });
  const contexts = [];
  nested.get('/items/:item', (req, res, next) => {
    contexts.push({ url: req.url, baseUrl: req.baseUrl, originalUrl: req.originalUrl, params: req.params });
    next('router');
  });
  child.use('/v1', nested);
  child.use((req, res, next) => {
    contexts.push({ url: req.url, baseUrl: req.baseUrl, originalUrl: req.originalUrl, params: req.params });
    next();
  });
  app.use('/api/:tenant', child);
  app.use((req, res) => res.json({ contexts, parent: { url: req.url, baseUrl: req.baseUrl, params: req.params } }));
  await record('nested mount restoration', app, '/api/acme/v1/items/42?q=1', { status: 200,
    body: JSON.stringify({ contexts: [
      { url: '/items/42?q=1', baseUrl: '/api/acme/v1', originalUrl: '/api/acme/v1/items/42?q=1', params: { tenant: 'acme', item: '42' } },
      { url: '/v1/items/42?q=1', baseUrl: '/api/acme', originalUrl: '/api/acme/v1/items/42?q=1', params: { tenant: 'acme' } }
    ], parent: { url: '/api/acme/v1/items/42?q=1', baseUrl: '', params: {} } }) });

  app = express();
  app.get('/x', (req, res, next) => next('route'), (req, res) => res.send('unreachable'));
  app.get('/x', (req, res) => res.send('next-route'));
  await record('route skip', app, '/x', { status: 200, body: 'next-route' });

  app = express();
  const subapp = express();
  subapp.set('childSetting', 'child');
  app.set('parentSetting', 'parent');
  subapp.get('/x', (req, res, next) => {
    assert.equal(req.app, subapp);
    assert.equal(req.app.get('parentSetting'), 'parent');
    next();
  });
  app.use('/sub', subapp);
  app.get('/sub/x', (req, res) => res.send(req.app === app ? 'parent-restored' : 'wrong-app'));
  await record('subapp identity and setting inheritance', app, '/sub/x', { status: 200, body: 'parent-restored' });

  app = express();
  const late = express.Router();
  app.use('/late', late);
  late.get('/x', (req, res) => res.send('registered-after-mount'));
  await record('router identity after mount', app, '/late/x', { status: 200, body: 'registered-after-mount' });

  app = express();
  const route = app.route('/x');
  app.get('/x', (req, res) => res.send('later-layer'));
  route.get((req, res) => res.send('original-position'));
  await record('route creation fixes layer position', app, '/x', { status: 200, body: 'original-position' });

  app = express();
  app.get('/x', (req, res) => res.set('x-handler', 'get').send('get'));
  app.head('/x', (req, res) => res.set('x-handler', 'head').end());
  await record('head fallback preserves registration order', app, '/x', { status: 200, body: '', handler: 'get' }, 'HEAD');
  app.put('/x', (req, res) => res.send('put'));
  await record('automatic options', app, '/x', { status: 200, body: 'GET, HEAD, PUT', allow: 'GET, HEAD, PUT' }, 'OPTIONS');
  await record('method mismatch final 404', app, '/x', { status: 404 }, 'POST');
  await record('prefix boundary', express().use('/foo', (req, res) => res.send('foo')), '/foobar', { status: 404 });

  app = express();
  app.get('/{*splat}', (req, res) => res.json(req.params));
  await record('wildcard array', app, '/a/b', { status: 200, body: '{"splat":["a","b"]}' });
  await record('optional root wildcard', app, '/', { status: 200, body: '{}' });

  app = express();
  app.get('/x', async () => { await Promise.resolve(); throw new Error('async-failure'); });
  app.use((error, req, res, next) => res.status(503).send(error.message));
  await record('returned promise rejection enters error pipeline', app, '/x', { status: 503, body: 'async-failure' });

  app = express();
  const isolated = express.Router();
  isolated.get('/items/:item', (req, res) => res.json(req.params));
  app.use('/tenants/:tenant', isolated);
  await record('parent params excluded by default', app, '/tenants/acme/items/42',
    { status: 200, body: '{"item":"42"}' });

  app = express();
  const overriding = express.Router({ mergeParams: true });
  overriding.get('/:id', (req, res) => res.json(req.params));
  app.use('/:id', overriding);
  await record('child param overrides parent', app, '/parent/child', { status: 200, body: '{"id":"child"}' });

  app = express();
  const strict = express.Router({ caseSensitive: true, strict: true });
  strict.get('/Exact', (req, res) => res.send('exact'));
  app.use('/prefix', strict);
  await record('strict endpoint trailing slash', app, '/prefix/Exact/', { status: 404 });
  await record('case sensitive endpoint', app, '/prefix/exact', { status: 404 });
  await record('strict router prefix still mountable', app, '/prefix/Exact', { status: 200, body: 'exact' });

  app = express();
  app.use((req, res, next) => { req.url = '/rewritten'; req.method = 'POST'; next(); });
  app.post('/rewritten', [(req, res, next) => next(), [(req, res) => res.send('rewritten')]]);
  await record('rewrite and nested callback arrays', app, '/initial', { status: 200, body: 'rewritten' });

  app = express();
  app.get(['/users{/:id}', '/people{/:id}'], (req, res) => res.send(req.params.id || 'list'));
  await record('optional path group', app, '/users', { status: 200, body: 'list' });
  await record('alternative paths', app, '/people/42', { status: 200, body: '42' });

  app = express();
  app.use((error, req, res, next) => { throw new Error('earlier-error-handler-must-not-run'); });
  app.get('/x', (req, res, next) => next(new Error('recoverable')));
  app.use((req, res, next) => { throw new Error('normal-handler-must-be-skipped'); });
  app.use((error, req, res, next) => next());
  app.get('/x', (req, res) => res.send('recovered'));
  await record('error dispatch position and recovery', app, '/x', { status: 200, body: 'recovered' });

  fs.writeFileSync(output, JSON.stringify({ node: process.version,
    express: load('express/package.json').version, router: load('router/package.json').version,
    pathToRegexp: JSON.parse(fs.readFileSync(path.join(dependencyRoot, 'node_modules/path-to-regexp/package.json'))).version,
    results }, null, 2) + '\n');
  console.log(`${results.length} Express TCP reference cases passed`);
}
main().catch(error => { console.error(error); process.exitCode = 1; });
