const assert = require('node:assert/strict');
const { once } = require('node:events');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const { createRequire } = require('node:module');
const { DatabaseSync } = require('node:sqlite');
const { setTimeout: delay } = require('node:timers/promises');

const [dependencyRoot, output] = process.argv.slice(2);
if (!dependencyRoot || !output) throw new Error('usage: node errorReference.cjs DEPENDENCY_ROOT OUTPUT');
const load = createRequire(path.resolve(dependencyRoot, 'package.json'));
const express = load('express');
const database = new DatabaseSync(':memory:');
const effects = new Map();
const app = express();
const mark = (req, event) => effects.get(req.originalUrl).push(event);
const forbidden = (req, res) => { mark(req, 'unexpected'); res.status(598).send('unexpected handler'); };
const fail = (status, message) => Object.assign(new Error(message), { status });
const initial = (req, res, next) => next(fail(422, 'initial'));
const original = (reason, label, status) => (err, req, res, next) => {
  assert.equal(err, reason);
  mark(req, label);
  res.status(status).send(reason);
};

app.use((req, res, next) => { effects.set(req.originalUrl, []); next(); });
app.get('/health', (req, res) => res.send('ok'));

function throwPlain() { throw 'plain'; }
app.get('/sync', throwPlain).get('/sync', forbidden).use('/sync', original('plain', 'sync error', 418));

const typed = fail(429, 'retry later');
app.get('/typed', async () => { await delay(5); throw typed; });
app.use('/typed', (err, req, res, next) => {
  assert.equal(err, typed);
  mark(req, 'forward');
  next(err);
});
app.use('/typed', (err, req, res, next) => {
  assert.equal(err, typed);
  mark(req, 'typed');
  res.status(err.status).send(err.message);
});

const item = { code: 17, detail: 'bad item' };
app.route('/record')
  .get(async req => {
    try { await delay(5); throw item; }
    finally { mark(req, 'finally'); await delay(1); mark(req, 'defer'); }
  }, forbidden)
  .get((err, req, res, next) => {
    assert.equal(err, item);
    assert.deepEqual(effects.get(req.originalUrl), ['finally', 'defer']);
    mark(req, 'recover');
    next();
  })
  .get((req, res) => { mark(req, 'route resumed'); res.send('recovered record'); });

database.exec('CREATE TABLE writes (id INTEGER PRIMARY KEY)');
app.post('/native', async req => {
  try { await delay(5); database.exec('INSERT INTO deliberately_missing_table VALUES (1)'); }
  finally { await delay(1); mark(req, 'cleanup'); }
});
app.use('/native', (err, req, res, next) => {
  assert.match(err.message, /deliberately_missing_table/);
  assert.deepEqual(effects.get(req.originalUrl), ['cleanup']);
  mark(req, 'native');
  res.status(503).send('native failure handled');
});
app.post('/write', (req, res) => { database.exec('INSERT INTO writes DEFAULT VALUES'); res.status(201).send('saved'); });

app.use('/replace', initial).get('/replace', forbidden);
app.use('/replace', async (err, req, res, next) => {
  assert.equal(err.status, 422);
  assert.equal(err.message, 'initial');
  mark(req, 'initial');
  await delay(5);
  throw 'replacement';
});
app.use('/replace', original('replacement', 'replacement error', 424));

app.param('fragile', async (req, res, next, value, name) => {
  assert.equal(value, 'x');
  assert.equal(name, 'fragile');
  mark(req, 'param');
  await delay(5);
  throw 'param failure';
});
app.get('/param/:fragile', forbidden);
app.use('/param', (err, req, res, next) => {
  assert.equal(err, 'param failure');
  mark(req, 'first error');
  next();
});
app.get('/param/:fragile', forbidden).use('/param', original('param failure', 'cached error', 400));

app.param('advanced', async (req, res, next, value) => {
  assert.equal(value, 'one');
  mark(req, 'first parameter');
  next();
  await delay(5);
  mark(req, 'parameter rejection');
  throw 'late parameter';
});
app.param('pending', (req, res, next, value) => {
  assert.equal(value, 'two');
  mark(req, 'second parameter');
  next();
});
app.get('/param-late/:advanced/:pending', req => mark(req, 'first route'));
app.use('/param-late', (err, req, res, next) => {
  assert.equal(err, 'late parameter');
  mark(req, 'recover parameter error');
  next();
});
app.get('/param-late/:advanced/two', (req, res, next) => {
  mark(req, 'first parameter reused');
  next();
});
app.get('/param-late/:advanced/:pending', forbidden)
  .use('/param-late', original('late parameter', 'second parameter error reused', 409));

const optionsRouter = express.Router();
optionsRouter.use(async (req, res, next) => {
  mark(req, 'before options');
  res.status(202);
  const finished = once(res, 'finish');
  next();
  await finished;
  assert.equal(res.headersSent, true);
  mark(req, 'options rejection');
  throw 'late options';
});
optionsRouter.get('/item', forbidden).post('/item', forbidden);
app.use('/options-late', optionsRouter);
app.use('/options-late', (err, req, res, next) => {
  assert.equal(err, 'late options');
  assert.equal(res.headersSent, true);
  mark(req, 'options error after send');
});

const child = express();
// The sub-app scope belongs to Express; mergeParams applies to its lazily created Router.
child.router.mergeParams = true;
const nested = express.Router({ mergeParams: true });
nested.get('/items/:item', async req => {
  assert.equal(req.path, '/items/42');
  assert.equal(req.baseUrl, '/mount/acme/v1');
  assert.equal(req.app, child);
  assert.deepEqual({ ...req.params }, { tenant: 'acme', item: '42' });
  mark(req, 'child route');
  await delay(5);
  throw 'mounted';
});
nested.use('/items/:item', (err, req, res, next) => {
  assert.equal(req.path, '/');
  assert.equal(req.baseUrl, '/mount/acme/v1/items/42');
  assert.equal(req.app, child);
  assert.deepEqual({ ...req.params }, { tenant: 'acme', item: '42' });
  assert.equal(err, 'mounted');
  mark(req, 'nested error');
  next(err);
});
child.use('/v1', nested);
child.use((err, req, res, next) => {
  assert.equal(req.path, '/v1/items/42');
  assert.equal(req.baseUrl, '/mount/acme');
  assert.equal(req.app, child);
  assert.deepEqual({ ...req.params }, { tenant: 'acme' });
  assert.equal(err, 'mounted');
  mark(req, 'child error');
  next(err);
});
app.use('/mount/:tenant', child);
app.use('/mount', (err, req, res, next) => {
  assert.equal(req.path, '/acme/v1/items/42');
  assert.equal(req.baseUrl, '/mount');
  assert.equal(req.app, app);
  assert.equal(req.originalUrl, '/mount/acme/v1/items/42?q=1');
  assert.deepEqual({ ...req.params }, {});
  assert.equal(err, 'mounted');
  mark(req, 'parent error');
  res.status(409).send('parent restored');
});

// Leave Express's response open at the points that produce tentative VJ outcomes.
// The late rejection reaches the next handler before either app commits a response.
const late = async (req, res, next) => {
  if (req.query.cross !== undefined) next();
  else next(fail(422, 'initial'));
  await delay(5);
  mark(req, 'late rejection');
  throw 'late';
};
app.route('/late').get(late)
  .get((err, req, res, next) => { assert.equal(err.status, 422); mark(req, 'first error'); })
  .get(original('late', 'next error', 409));

app.use('/late-recovery', initial);
app.use('/late-recovery', async (err, req, res, next) => {
  assert.equal(err.status, 422);
  mark(req, 'recover');
  next();
  await delay(5);
  mark(req, 'recovery rejection');
  throw 'late recovery';
});
app.get('/late-recovery', req => mark(req, 'normal after recovery'));
app.use('/late-recovery', original('late recovery', 'next recovery error', 409));

const lateChild = express().get('/x', late);
app.use('/late-child', lateChild);
app.get('/late-child/x', req => { assert.equal(req.app, app); mark(req, 'parent normal'); });
app.use('/late-child', original('late', 'parent late error', 409));
app.route('/late-rewrite').get(late, (req, res, next) => {
  mark(req, 'rewrite');
  req.url = '/rewritten?cross';
  next();
});
app.get('/rewritten', req => mark(req, 'rewritten normal'));
app.use('/rewritten', (err, req, res, next) => {
  assert.equal(req.path, '/');
  assert.equal(req.baseUrl, '/rewritten');
  assert.equal(req.originalUrl, '/late-rewrite?cross');
  original('late', 'rewritten error', 409)(err, req, res, next);
});

const rejectAfterExit = signal => async (req, res, next) => {
  const resumed = new Promise(resolve => { req.resumeExit = resolve; });
  next(signal);
  await resumed;
  mark(req, 'exit rejection');
  throw 'after exit';
};
app.route('/route-skip/:id').get(rejectAfterExit('route'))
  .get((err, req, res, next) => {
    assert.equal(req.path, '/route-skip/one');
    assert.equal(req.baseUrl, '');
    assert.deepEqual({ ...req.params }, { other: 'one' });
    original('after exit', 'skipped route error', 409)(err, req, res, next);
  });
app.get('/route-skip/:other', req => { mark(req, 'next route'); req.resumeExit(); });

const exiting = express().get('/x', rejectAfterExit('router'));
exiting.use('/exit-route-target', (err, req, res, next) => {
  assert.equal(err, 'after exit');
  assert.equal(req.app, app);
  assert.equal(req.path, '/');
    assert.equal(req.baseUrl, '/left-router/one/exit-route-target');
  assert.equal(req.originalUrl, '/left-router/one/x');
  mark(req, 'exited app error');
  next(err);
});
app.use('/left-router/:inside', exiting);
app.get('/left-router/:outside/x', (req, res, next) => {
  mark(req, 'rewrite');
  req.url = '/exit-route-target';
  next();
});
app.get('/exit-route-target', req => { mark(req, 'parent after exit'); req.resumeExit(); });
app.use('/exit-route-target', original('after exit', 'parent exit error', 409));

const forbiddenError = (err, req, res, next) => {
  mark(req, 'unexpected error');
  res.status(598).send('unexpected error handler');
};
const failDirective = async (req, directive) => {
  mark(req, 'directive');
  await delay(5);
  throw directive;
};
const routeSkipped = (req, res) => { mark(req, 'next route'); res.send('route skipped'); };
const routerExited = (req, res) => { mark(req, 'parent route'); res.send('router exited'); };
app.route('/reject-route').get(req => failDirective(req, 'route'), forbidden, forbiddenError);
app.get('/reject-route', routeSkipped);
app.route('/reject-route-error').get(initial, (err, req, res, next) => failDirective(req, 'route'), forbidden, forbiddenError);
app.get('/reject-route-error', routeSkipped);
const rejectingRouter = express.Router().get('/x', req => failDirective(req, 'router')).get('/x', forbidden).use(forbiddenError);
const rejectingErrorRouter = express.Router().get('/x', initial)
  .use((err, req, res, next) => failDirective(req, 'router')).get('/x', forbidden).use(forbiddenError);
app.use('/reject-router', rejectingRouter).get('/reject-router/x', routerExited);
app.use('/reject-router-error', rejectingErrorRouter).get('/reject-router-error/x', routerExited);
app.param('directive', req => failDirective(req, 'route'));
app.get('/reject-param/:directive', forbidden);
app.get('/reject-param/route', (req, res) => { mark(req, 'literal route'); res.send('parameter skipped route'); });

const primitives = new Map([['false', false], ['zero', 0], ['float', 0.0], ['nan', NaN], ['empty', ''], ['null', null], ['text', 'null']]);
const rejectPrimitive = async value => { await delay(5); throw value; };
function reportPrimitive(err, req, res, kind) {
  let message;
  if (kind === 'text') {
    assert.equal(err, 'null');
    message = err;
  } else {
    assert.ok(err instanceof Error);
    assert.equal(err.message, 'Rejected promise');
    message = err.message;
  }
  mark(req, 'primitive error');
  res.status(409).send(message);
}
app.get('/reject-primitive/:primitive', req => rejectPrimitive(primitives.get(req.params.primitive)));
app.use('/reject-primitive/:primitive', (err, req, res, next) => reportPrimitive(err, req, res, req.params.primitive));
app.use('/reject-primitive-error', initial)
  .use('/reject-primitive-error', (err, req, res, next) => rejectPrimitive(false))
  .use('/reject-primitive-error', (err, req, res, next) => reportPrimitive(err, req, res, 'false'));

const metadataError = (status, statusCode, headerValue, stack) => Object.assign(new Error('typed error message'), {
  status, statusCode, headers: { 'X-Error-Metadata': headerValue }, stack,
});
app.get('/error-object-status-priority', () => {
  throw metadataError(409, 422, 'primary', 'typed error stack: primary');
});
app.get('/error-object-status-code', () => {
  throw metadataError(0, 422, 'fallback', 'typed error stack: fallback');
});
app.get('/error-object-function-field', () => {
  const error = metadataError(409, 422, 'function-field', 'typed error stack: function field');
  error.unrelated = () => 1;
  error.functionArray = [() => 1];
  error.unrelatedVariant = { tag: 'Callback', payload: () => 1 };
  throw error;
});
const functionVariant = { tag: 'Callback', payload: () => 1 };
app.get('/json-function-variant', (req, res) => res.send(JSON.stringify(functionVariant)));
app.get('/json-nested-function-variant', (req, res) => res.send(JSON.stringify({ variant: functionVariant })));
app.get('/error-object-string-status', () => {
  throw metadataError('invalid', 422, 'string-status', 'typed error stack: string status');
});
app.get('/error-object-invalid-status', (req, res) => {
  res.status(418);
  throw metadataError(200, 302, 'must-not-leak', 'typed error stack: invalid status');
});

const cases = [
  ['normal synchronous throw', 'GET', '/sync', 418, 'plain', ['sync error']],
  ['typed rejection forwarded', 'GET', '/typed', 429, 'retry later', ['forward', 'typed']],
  ['record rejection, cleanup and route recovery', 'GET', '/record', 200, 'recovered record', ['finally', 'defer', 'recover', 'route resumed']],
  ['native SQLite rejection', 'POST', '/native', 503, 'native failure handled', ['cleanup', 'native']],
  ['following write', 'POST', '/write', 201, 'saved', []],
  ['error handler rejection replaces explicit failure', 'GET', '/replace', 424, 'replacement', ['initial', 'replacement error']],
  ['parameter rejection memo after recovery', 'GET', '/param/x', 400, 'param failure', ['param', 'first error', 'cached error']],
  ['late parameter rejection memo follows the active parameter', 'GET', '/param-late/one/two', 409, 'late parameter',
    ['first parameter', 'second parameter', 'first route', 'parameter rejection', 'recover parameter error',
      'first parameter reused', 'second parameter error reused']],
  ['late middleware rejection follows automatic OPTIONS send', 'OPTIONS', '/options-late/item', 202, 'GET, HEAD, POST',
    ['before options', 'options rejection', 'options error after send'], 'GET, HEAD, POST'],
  ['nested router and application restoration', 'GET', '/mount/acme/v1/items/42?q=1', 409, 'parent restored', ['child route', 'nested error', 'child error', 'parent error']],
  ['route rejection after next(error)', 'GET', '/late', 409, 'late', ['first error', 'late rejection', 'next error']],
  ['error handler rejection after next()', 'GET', '/late-recovery', 409, 'late recovery', ['recover', 'normal after recovery', 'recovery rejection', 'next recovery error']],
  ['mounted rejection after parent continuation', 'GET', '/late-child/x?cross', 409, 'late', ['parent normal', 'late rejection', 'parent late error']],
  ['late rejection follows downstream URL rewrite', 'GET', '/late-rewrite?cross', 409, 'late', ['rewrite', 'rewritten normal', 'late rejection', 'rewritten error']],
  ['late rejection after route skip uses current captures', 'GET', '/route-skip/one', 409, 'after exit', ['next route', 'exit rejection', 'skipped route error']],
  ['late rejection after app exit uses latest parent URL and app', 'GET', '/left-router/one/x', 409, 'after exit', ['rewrite', 'parent after exit', 'exit rejection', 'exited app error', 'parent exit error']],
  ['route token rejected by normal callback', 'GET', '/reject-route', 200, 'route skipped', ['directive', 'next route']],
  ['route token rejected by error callback', 'GET', '/reject-route-error', 200, 'route skipped', ['directive', 'next route']],
  ['router token rejected by normal callback', 'GET', '/reject-router/x', 200, 'router exited', ['directive', 'parent route']],
  ['router token rejected by error callback', 'GET', '/reject-router-error/x', 200, 'router exited', ['directive', 'parent route']],
  ['route token rejected by parameter callback', 'GET', '/reject-param/route', 200, 'parameter skipped route', ['directive', 'literal route']],
  ...Array.from(primitives.keys(), kind => [`primitive Task rejection (${kind})`, 'GET', `/reject-primitive/${kind}`, 409,
    kind === 'text' ? 'null' : 'Rejected promise', ['primitive error']]),
  ['falsy rejection replaces error in error middleware', 'GET', '/reject-primitive-error', 409, 'Rejected promise', ['primitive error']],
  ['error status takes precedence over statusCode and carries headers and stack', 'GET', '/error-object-status-priority', 409,
    '<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>Error</title>\n</head>\n<body>\n<pre>typed error stack: primary</pre>\n</body>\n</html>\n', [], null, 'primary'],
  ['error statusCode supplies the response status', 'GET', '/error-object-status-code', 422,
    '<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>Error</title>\n</head>\n<body>\n<pre>typed error stack: fallback</pre>\n</body>\n</html>\n', [], null, 'fallback'],
  ['unrelated function-valued error field is omitted', 'GET', '/error-object-function-field', 409,
    '<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>Error</title>\n</head>\n<body>\n<pre>typed error stack: function field</pre>\n</body>\n</html>\n', [], null, 'function-field'],
  ['function-valued enum payload is omitted', 'GET', '/json-function-variant', 200, '{"tag":"Callback"}', []],
  ['nested function-valued enum payload is omitted', 'GET', '/json-nested-function-variant', 200, '{"variant":{"tag":"Callback"}}', []],
  ['wrong-typed status does not hide numeric statusCode', 'GET', '/error-object-string-status', 422,
    '<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>Error</title>\n</head>\n<body>\n<pre>typed error stack: string status</pre>\n</body>\n</html>\n', [], null, 'string-status'],
  ['invalid error status uses staged status and omits error headers', 'GET', '/error-object-invalid-status', 418,
    '<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>Error</title>\n</head>\n<body>\n<pre>typed error stack: invalid status</pre>\n</body>\n</html>\n', []],
  ['following healthy request', 'GET', '/health', 200, 'ok', []],
];

function request(server, method, pathname) {
  return new Promise((resolve, reject) => {
    const req = http.request({ host: '127.0.0.1', port: server.address().port, method, path: pathname, agent: false }, res => {
      let body = '';
      res.setEncoding('utf8');
      res.on('data', chunk => { body += chunk; });
      res.on('end', () => {
        const result = { status: res.statusCode, body, allow: res.headers.allow ?? null };
        if (res.headers['x-error-metadata'] !== undefined) result.errorMetadata = res.headers['x-error-metadata'];
        resolve(result);
      });
    });
    req.on('error', reject);
    req.setTimeout(3000, () => req.destroy(new Error(`timed out: ${method} ${pathname}`)));
    req.end();
  });
}

async function main() {
  const server = http.createServer(app);
  await new Promise((resolve, reject) => { server.once('error', reject); server.listen(0, '127.0.0.1', resolve); });
  try {
    const observations = [];
    for (const [name, method, pathname, status, body, events, allow = null, errorMetadata = null] of cases) {
      const actual = await request(server, method, pathname);
      const expected = { status, body, allow };
      if (errorMetadata !== null) expected.errorMetadata = errorMetadata;
      assert.deepEqual(actual, expected, name);
      const deadline = performance.now() + 3000;
      while (allow !== null && effects.get(pathname).length < events.length && performance.now() < deadline) await delay(2);
      assert.deepEqual(effects.get(pathname), events, name);
      observations.push({ name, method, path: pathname, ...actual, events: effects.get(pathname),
        writes: database.prepare('SELECT count(*) AS total FROM writes').get().total });
    }
    const versions = { express: load('express/package.json').version, router: load('router/package.json').version,
      'path-to-regexp': JSON.parse(fs.readFileSync(path.join(dependencyRoot, 'node_modules/path-to-regexp/package.json'))).version };
    fs.writeFileSync(output, `${JSON.stringify({ node: process.versions.node, versions, cases: observations }, null, 2)}\n`);
    console.log(`${observations.length} Express error observations`);
  } finally {
    await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()));
    database.close();
  }
}

main().catch(error => { console.error(error); process.exitCode = 1; });
