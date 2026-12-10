const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const net = require('node:net');
const path = require('node:path');
const { createRequire } = require('node:module');

const [dependencyRoot, output] = process.argv.slice(2);
if (!dependencyRoot || !output) throw new Error('usage: node routingReference.cjs DEPENDENCY_ROOT OUTPUT');
const load = createRequire(path.resolve(dependencyRoot, 'package.json'));
const express = load('express');
const pathToRegexp = load('path-to-regexp');

function routing() {
  const app = express();
  const done = (req, res) => res.send('ok');
  const bad = (req, res) => res.status(500).send('unexpected handler');
  const pass = (req, res, next) => next();
  const parameters = (req, res) => res.json(Object.fromEntries(Object.entries(req.params).map(([name, value]) => {
    if (typeof value === 'string' && !value.isWellFormed()) {
      return [name, { codeUnits: Array.from({ length: value.length }, (_, index) => value.charCodeAt(index)) }];
    }
    return [name, value];
  })));
  const location = (req, res) => res.json({
    url: req.url, baseUrl: req.baseUrl, originalUrl: req.originalUrl, params: req.params,
  });
  const append = (req, entry) => { req.trace = (req.trace || '') + entry; };
  const result = (req, res) => res.send(req.trace || '');
  const reportError = (error, req, res, next) => res.status(error.status).send(error.message);
  try { app.use('/partial-use', (req, res, next) => { append(req, 'first>'); next(); }, 42); }
  catch (error) { assert.ok(error instanceof TypeError); }
  app.get('/partial-use', result);
  const partialRoute = app.route('/partial-route');
  try {
    partialRoute.get((req, res, next) => { append(req, 'first>'); next(); }, 42);
  } catch (error) { assert.ok(error instanceof TypeError); }
  partialRoute.get(result);
  app.get('/', done);
  app.get('/wild/*parts', parameters).get('/rootwild/{*parts}', parameters);
  app.use('/catch-root', express.Router().get('/{*parts}', parameters));
  app.get('/w/left/*first-*last', parameters).get('/w/right/:first-*last', parameters);
  app.get('/w/multi/*first/at/*second', parameters).get('/w/segment/*first-:last', parameters);
  app.get('/braces{/:id{.:format}}', parameters).get('/serial{/:one}{/:two}', parameters);
  app.get('/combinations' + '{a}'.repeat(8), done);
  app.get('/duplicate/:id{/:id}', parameters).get('/multi/:one-:two-:three', parameters);
  app.get('/quoted/:"a-b"', parameters).get('/quoted-escape/:"a\\"b"', parameters);
  app.get('/quoted-wild/*"a-b"', parameters);
  app.get('/unicode/:π‌界', parameters).get('/astral/:𐐀', parameters);
  app.get('/escaped/\\(x\\)\\[y\\]\\+\\!', done);
  app.get('/trailing///', done).get('/CASE/:id', parameters).get('/UnicodeCase/ſ', done);
  app.use('/case-virtual', (req, res, next) => { req.url = '/Κ/É'; next(); }).get('/case-virtual/κ/é', done);
  app.get(['/alternative/:id', ['/alternative/{*splat}', '/other/:id']], parameters).get([], bad);
  const mounted = express.Router({ caseSensitive: true, strict: true, mergeParams: true });
  mounted.get('/', location).get('/Exact/:item', location).param('tenant', bad);
  app.use(['/patterns/:tenant', '/mounts/:tenant'], mounted);
  app.use('/isolated/:tenant', express.Router().get('/:item', parameters));
  app.use('/overrides/:item', mounted);
  const extension = express.Router().use(['/'], location).get('/x', done);
  app.use('/array-root', extension);
  const settings = express();
  settings.enable('strict routing').enable('case sensitive routing');
  const inheriting = express();
  const allocated = express().get('/Exact', done);
  settings.use('/new', inheriting).use('/allocated', allocated);
  inheriting.get('/Exact', done);
  app.use('/settings', settings);
  function failed(req, res, next) {
    append(req, 'fail>');
    next(Object.assign(new Error('route failure'), { status: 422 }));
  }
  function recover(error, req, res, next) {
    assert.equal(error.status, 422);
    append(req, 'recover>');
    next();
  }
  app.use('/group', [(req, res, next) => { append(req, 'first>'); next(); },
    [(req, res, next) => { append(req, 'second>'); next(); }]]);
  app.get('/group', [failed, [bad, recover, result]]);
  const groupChild = express();
  groupChild.get('/inside', (req, res, next) => {
    assert.equal(req.app, groupChild);
    assert.equal(req.app.parent, app);
    assert.deepEqual(req.app.mountpath, ['/handler-mount', '/handler-alt']);
    append(req, 'child>');
    next();
  });
  app.use(['/handler-mount', '/handler-alt'], [(req, res, next) => { append(req, 'first>'); next(); }, [
    groupChild, (req, res) => {
      assert.equal(req.app, app);
      res.send(`${req.trace}${req.baseUrl}|${req.path}`);
    },
  ]]);
  app.get('/route-callback', express.Router().get('/route-callback', done));
  app.use('/initial', (req, res, next) => { req.url = '/rewritten'; req.method = 'POST'; next(); });
  app.post('/initial/rewritten', done);
  app.use('/rewriter{/:id/}', (req, res, next) => { req.url = '/changed'; next(); });
  app.get('/rewriter/value/changed', done);
  app.route('/local-head').get((req, res) => res.set('x-handler', 'get').send('get'))
    .head((req, res) => res.set('x-handler', 'head').send('head'));
  app.get('/array-verb', [
    (req, res, next) => { append(req, 'first>'); next(); },
    (req, res, next) => { append(req, 'second>'); next(); },
    result,
  ]);
  app.get('/path-array-verb', [
    (req, res, next) => { append(req, 'first>'); next(); },
    (req, res, next) => { append(req, 'second>'); next(); },
    result,
  ]);
  app.get(['/path-alternative-one', '/path-alternative-two'], done);
  app.post(/^\/path-regex\/[0-9]+$/, done);
  app.use('/mixed-mount', (req, res, next) => { append(req, 'first>'); next(); },
    express.Router().get('/child', result));
  app.use('/mixed-long', (req, res, next) => { append(req, 'first>'); next(); },
    (req, res, next) => { append(req, 'second>'); next(); }, express.Router().get('/child', result));
  app.use('/mixed-array', [
    (req, res, next) => { append(req, 'first>'); next(); },
    (req, res, next) => { append(req, 'second>'); next(); },
  ], express.Router().get('/child', result));
  app.use('/mixed-at-long', (req, res, next) => { append(req, 'first>'); next(); },
    (req, res, next) => { append(req, 'second>'); next(); }, express.Router().get('/child', result));
  app.use('/mixed-variadic-array', (req, res, next) => { append(req, 'first>'); next(); }, [
    (req, res, next) => { append(req, 'second>'); next(); },
  ], result);
  app.use('/mixed-variadic-nested-array', (req, res, next) => { append(req, 'first>'); next(); }, [[
    (req, res, next) => { append(req, 'second>'); next(); },
  ]], result);
  const variadicArrayChild = express.Router().get('/child', (req, res, next) => next());
  app.use('/mixed-variadic-router-array', (req, res, next) => { append(req, 'first>'); next(); },
    [variadicArrayChild], result);
  const nestedVariadicChildValues = [[
    (req, res, next) => { append(req, 'first>'); next(); }, variadicArrayChild,
  ]];
  app.use('/mixed-variadic-router-array-first', nestedVariadicChildValues, result);
  app.use('/mixed-group-pair', (req, res, next) => { append(req, 'first>'); next(); }, [
    (req, res, next) => { append(req, 'second>'); next(); }, express.Router().get('/child', result),
  ]);
  app.get('/route-mixed', (req, res, next) => { append(req, 'first>'); next(); },
    express.Router().get('/route-mixed', result));
  app.get('/route-mixed-long', (req, res, next) => { append(req, 'first>'); next(); },
    (req, res, next) => { append(req, 'second>'); next(); },
    express.Router().get('/route-mixed-long', result));
  app.get('/route-variadic-array', (req, res, next) => { append(req, 'first>'); next(); }, [
    (req, res, next) => { append(req, 'second>'); next(); },
  ], result);
  app.get('/route-variadic-nested-array', (req, res, next) => { append(req, 'first>'); next(); }, [[
    (req, res, next) => { append(req, 'second>'); next(); },
  ]], result);
  const routeArrayChild = express.Router().get('/route-variadic-router-array', (req, res, next) => next());
  app.get('/route-variadic-router-array', (req, res, next) => { append(req, 'first>'); next(); },
    [routeArrayChild], result);
  app.route('/route-first-nested-array').get([[
    (req, res, next) => { append(req, 'first>'); next(); },
    (req, res, next) => { append(req, 'second>'); next(); },
  ], result]);
  app.get('/route-mixed-array', [
    (req, res, next) => { append(req, 'first>'); next(); },
    (req, res, next) => { append(req, 'second>'); next(); },
  ], express.Router().get('/route-mixed-array', result));
  app.get('/route-mixed-group-pair', (req, res, next) => { append(req, 'first>'); next(); }, [
    (req, res, next) => { append(req, 'second>'); next(); },
    express.Router().get('/route-mixed-group-pair', result),
  ]);
  app.get('/mixed-on-path-long', (req, res, next) => { append(req, 'first>'); next(); },
    (req, res, next) => { append(req, 'second>'); next(); },
    express.Router().get('/mixed-on-path-long', result));
  app.route('/route-object-mixed').get((req, res, next) => { append(req, 'first>'); next(); },
    (req, res, next) => { append(req, 'second>'); next(); },
    express.Router().get('/route-object-mixed', result));
  app.get('/variadic-error', (req, res, next) => {
    append(req, 'variadic-fail>');
    next(Object.assign(new Error('variadic failure'), { status: 422 }));
  });
  app.use('/variadic-error', [[(error, req, res, next) => {
    if (error.status !== 422 || error.message !== 'variadic failure') {
      return res.status(500).send('wrong variadic error');
    }
    append(req, 'variadic-recover>');
    next();
  }]], result);
  app.options('/explicit-options', done).get('/explicit-options', bad);
  app.query('/router-query', done);
  app.route('/route-query').get(done).query(parameters);
  app.get('/all-options', bad).all('/all-options', pass).put('/all-options', bad);
  app.use('/options-exit', express.Router().get('/thing', bad).use((req, res, next) => next('router')));
  app.put('/options-exit/thing', bad);
  app.get('/malformed/:id/exists', parameters).get('/malformed-wild/*parts', parameters);
  app.use('/malformed', reportError).use('/malformed-wild', reportError);
  app.use('/pending-decode', failed).get('/pending-decode/:id', bad).use('/pending-decode', reportError);
  const params = express.Router();
  const traceId = (req, res, next, value, name) => { append(req, `${name}:${value}>`); next(); };
  app.param(['aliasFirst', 'aliasSecond'], traceId);
  app.get('/param-alias/:aliasFirst/:aliasSecond', result);
  for (const key of ['0', '1', '2']) params.param(key, traceId);
  params.param('id', (req, res, next, value, name) => {
    if (value === 'skip') return next('route');
    if (value === 'error') return next(Object.assign(new Error('invalid id'), { status: 422 }));
    req.params[name] = value.toUpperCase();
    append(req, `prepare:${value}>`);
    next();
  });
  params.param('id', traceId);
  params.param('parts', (req, res, next, value, name) => { append(req, `${name}:${value.length}>`); next(); });
  const prepared = (req, res) => res.send(`${req.params.id}|${req.trace || ''}`);
  params.get('/repeat/:id', pass).get('/repeat/:id', prepared);
  params.get('/same/:id', bad).get('/same/:id', bad).get('/same/skip', done);
  params.get('/retry/:id/:rest', bad).get('/retry/:rest/:id', prepared);
  params.get('/error/:id', bad).use('/error', reportError);
  params.get('/cached/:id/old', bad).use('/cached', (error, req, res, next) => {
    assert.equal(error.message, 'invalid id');
    req.url = '/good/new';
    next();
  }).get('/cached/:id/new', bad).use('/cached', reportError);
  params.get('/wild/*parts', pass).get('/wild/*parts', result);
  params.get('/numeric/:"2"/:"0"/:"1"', result);
  app.use('/params', params);
  app.get(/^\/rx\/named\/(\d+)\/(?<name>[^/]+)(?:\/([a-z]+))?$/, parameters);
  app.get(/^\/rx\/empty\/()\/(foo)?$/, parameters);
  app.get(/^\/rx\/escaped\((?<name>\d+)\)$/, parameters);
  app.get(/^\/rx\/raw-name\/(?<\u0061>\d+)$/, parameters);
  app.get(/^\/rx\/duplicate\/(?:(?<value>a)|(?<value>b))$/, parameters);
  app.get(/^\/rx\/repeated\/(\w+)-\1$/, parameters);
  app.get(/((?<=\/rx\/behind\/)foo)/, parameters);
  app.get(/^\/rx\/unicode\/([\p{ASCII}&&\p{Letter}]+)$/v, parameters);
  app.get(/^\/rx\/flags\/([a-z]+)$/i, parameters);
  app.get(/^\/rx\/sticky\/([a-z]+)$/y, parameters);
  app.get(/^\/rx\/global\/([a-z]+)$/g, parameters);
  const shared = /^\/rx\/shared\/([^/]+)$/g;
  app.get(shared, pass).get(shared, bad);
  app.get(['/rx/alternative/:id', /^\/rx\/alternative\/([a-z]+)\/([a-z]+)$/], parameters);
  const numericChild = express.Router({ caseSensitive: true, strict: true, mergeParams: true });
  numericChild.get(/^\/(\d+)\/(?<slug>[a-z]+)(?:\/(\d+))?$/, location);
  app.use(/^\/regex-number\/(\d+)/, numericChild);
  app.use('/sparse/:"0"/:"1"', express.Router({ mergeParams: true }).get('/:"0"/:"2"', parameters));
  app.use(/\/inner\/(\d+)/, bad);
  app.use(/^\/rx\/prefix/, location);
  app.use('/virtual-utf16', (req, res, next) => { req.url = '/raw-utf16/😀%E2%82%AC'; next(); });
  app.get(/^\/virtual-utf16\/raw-utf16\/(.)(.%E2%82%AC)$/, parameters);
  app.use('/rx', reportError);
  return app;
}

function tcpRequest(port, pathname, method) {
  if (method === 'HEAD') {
    return new Promise((resolve, reject) => {
      const socket = net.createConnection({ host: '127.0.0.1', port });
      const chunks = [];
      socket.setTimeout(3000, () => socket.destroy(new Error('request timeout')));
      socket.on('error', reject);
      socket.on('connect', () => socket.write(`HEAD ${pathname} HTTP/1.1\r\nHost: 127.0.0.1:${port}\r\nConnection: close\r\n\r\n`));
      socket.on('data', chunk => chunks.push(chunk));
      socket.on('end', () => {
        const wire = Buffer.concat(chunks).toString('latin1');
        const separator = wire.indexOf('\r\n\r\n');
        assert.ok(separator >= 0);
        const [line, ...fields] = wire.slice(0, separator).split('\r\n');
        const headers = Object.fromEntries(fields.map(field => {
          const column = field.indexOf(':');
          return [field.slice(0, column).toLowerCase(), field.slice(column + 1).trim()];
        }));
        resolve({ status: Number(line.split(' ')[1]), headers, body: wire.slice(separator + 4) });
      });
    });
  }
  return new Promise((resolve, reject) => {
    const req = http.request({ hostname: '127.0.0.1', port, path: pathname, method, agent: false }, res => {
      let body = '';
      res.setEncoding('utf8');
      res.on('data', chunk => { body += chunk; });
      res.on('end', () => resolve({ status: res.statusCode, headers: res.headers, body }));
    });
    req.setTimeout(3000, () => req.destroy(new Error('request timeout')));
    req.on('error', reject);
    req.end();
  });
}

const requests = [
  ['partial middleware registration before invalid callback', '/partial-use'],
  ['partial route registration before invalid callback', '/partial-route'],
  ['root', '/'], ['root trailing delimiter', '//'],
  ['required wildcard', '/wild/a/b'], ['wildcard nonempty', '/wild/'], ['wildcard percent decoding', '/wild/a%2Fb/%2B/c/'],
  ['wildcard internal empty segment', '/wild/a//b'], ['root wildcard absent', '/rootwild/'],
  ['root wildcard non-root', '/rootwild/a/b'], ['wildcard before wildcard', '/w/left/a-b-c/d'],
  ['root wildcard captures absent at router root', '/catch-root'],
  ['root wildcard passes multiple segments', '/catch-root/a/b'],
  ['scalar before wildcard', '/w/right/a-b-c/d'], ['multiple multi-segment wildcards', '/w/multi/a/at/b/at/c'],
  ['wildcard followed by scalar', '/w/segment/a-b-c'],
  ['outer group absent', '/braces'], ['inner group absent', '/braces/file'], ['nested groups present', '/braces/file.tar.gz'],
  ['independent optional groups', '/serial/one'], ['both optional groups', '/serial/one/two'],
  ['256 combinations permit included branch', '/combinationsaaaaaaaa'],
  ['256 combinations permit empty branch', '/combinations'],
  ['duplicate parameter last wins', '/duplicate/old/new'], ['several parameters in one segment', '/multi/a-b-c-d'],
  ['quoted parameter name', '/quoted/a%2Bb'], ['quoted escaped name', '/quoted-escape/x'], ['quoted wildcard name', '/quoted-wild/a/b'],
  ['Unicode identifier and joiner', '/unicode/value'], ['astral identifier', '/astral/value'],
  ['escaped route literals', '/escaped/(x)[y]+!'], ['escaped route literal near miss', '/escaped/(x)[y]-!'],
  ['loosen registration trailing delimiters', '/trailing'], ['take one trailing delimiter', '/trailing/'],
  ['disallow two trailing delimiters', '/trailing//'], ['case-insensitive text preserves capture', '/case/MiXeD'],
  ['non-Unicode case matching excludes long s to ASCII', '/UnicodeCase/s'],
  ['non-ASCII case folding on rewritten path', '/case-virtual'],
  ['first matching alternative', '/alternative/a'], ['fallback alternative', '/alternative/a/b'], ['nested alternative', '/other/z'],
  ['merge mounted captures and URL scope', '/patterns/acme/Exact/item?q=1'],
  ['second mount alternative', '/mounts/acme/Exact/item'], ['strict leaf', '/mounts/acme/Exact/item/'],
  ['case-sensitive leaf', '/mounts/acme/exact/item'], ['prefix mount removes trailing slash from base', '/mounts/acme/?q=1'],
  ['merge params off', '/isolated/acme/item'], ['child capture overrides parent', '/overrides/old/Exact/new'],
  ['root in alternative array matches root', '/array-root/'], ['root array does not fast match all', '/array-root/x'],
  ['mounted application lazy options inherit', '/settings/new/exact'], ['inherited strict trailing', '/settings/new/Exact/'],
  ['subapp already initialized', '/settings/allocated/exact/'],
  ['nested normal and error arrays', '/group'], ['rewrite method and mounted location', '/initial'],
  ['middleware before a child router', '/mixed-mount/child'],
  ['method mismatch under a child router', '/mixed-mount/child', 'POST'],
  ['multiple middleware before a child router', '/mixed-long/child'],
  ['method mismatch under a variadic child router', '/mixed-long/child', 'POST'],
  ['middleware array before a child router', '/mixed-array/child'],
  ['method mismatch under a middleware array router', '/mixed-array/child', 'POST'],
  ['at alias with two callbacks before a child router', '/mixed-at-long/child'],
  ['method mismatch under the at alias child router', '/mixed-at-long/child', 'POST'],
  ['array within variadic middleware arguments', '/mixed-variadic-array'],
  ['first alternative in named method path', '/path-alternative-one'],
  ['second alternative in named method path', '/path-alternative-two'],
  ['named method regex path', '/path-regex/42', 'POST'],
  ['named method regex path method mismatch', '/path-regex/42', 'GET'],
  ['nested array within variadic middleware arguments', '/mixed-variadic-nested-array'],
  ['router within variadic middleware array', '/mixed-variadic-router-array/child'],
  ['router within first nested middleware array', '/mixed-variadic-router-array-first/child'],
  ['middleware and nested handler group before a child router', '/mixed-group-pair/child'],
  ['method mismatch under a nested handler group', '/mixed-group-pair/child', 'POST'],
  ['middleware before a child route callback', '/route-mixed'],
  ['method mismatch under a child route callback', '/route-mixed', 'POST'],
  ['multiple middleware before a child route callback', '/route-mixed-long'],
  ['method mismatch under a variadic child route callback', '/route-mixed-long', 'POST'],
  ['array within variadic route callback arguments', '/route-variadic-array'],
  ['nested array within variadic route callback arguments', '/route-variadic-nested-array'],
  ['method mismatch under a variadic array route', '/route-variadic-array', 'POST'],
  ['router within variadic route callback array', '/route-variadic-router-array'],
  ['first nested route callback array', '/route-first-nested-array'],
  ['middleware array before a child route callback', '/route-mixed-array'],
  ['method mismatch under a middleware array route callback', '/route-mixed-array', 'POST'],
  ['middleware and nested handler group before a child route callback', '/route-mixed-group-pair'],
  ['method mismatch under a nested route handler group', '/route-mixed-group-pair', 'POST'],
  ['onPath method and mixed child callback stack', '/mixed-on-path-long'],
  ['method mismatch under onPath mixed stack', '/mixed-on-path-long', 'POST'],
  ['Route.get mixed child callback stack', '/route-object-mixed'],
  ['method mismatch under Route.get mixed stack', '/route-object-mixed', 'POST'],
  ['nested variadic array error middleware recovers in order', '/variadic-error'],
  ['nested handler arrays with mounted application identity', '/handler-alt/inside'],
  ['router as endpoint callback', '/route-callback'],
  ['rewrite under consumed slash', '/rewriter/value/'], ['HEAD on same Route', '/local-head', 'HEAD'],
  ['explicit OPTIONS', '/explicit-options', 'OPTIONS'], ['OPTIONS skips all registration', '/all-options', 'OPTIONS'],
  ['QUERY on Router', '/router-query', 'QUERY'], ['QUERY on Route', '/route-query', 'QUERY'],
  ['OPTIONS advertises QUERY', '/route-query', 'OPTIONS'],
  ['OPTIONS after child router exit', '/options-exit/thing', 'OPTIONS'], ['OPTIONS unknown path', '/nowhere', 'OPTIONS'],
  ['decode error uses error chain', '/malformed/%ZZ/exists'], ['do not decode nonmatching capture', '/malformed/%ZZ/missing'],
  ['wildcard decode error uses error chain', '/malformed-wild/A/%E0%A4%A/B'],
  ['invalid UTF-8 capture reaches wire error middleware', '/malformed/%E0%A4/exists'],
  ['invalid UTF-8 on nonmatching route is not decoded', '/malformed/%E0%A4/missing'],
  ['invalid UTF-8 wildcard segment reaches wire error middleware', '/malformed-wild/A/%E0%A4/B'],
  ['capture error preserves earlier pending error', '/pending-decode/%E0%A4'],
  ['parameter callbacks reuse value across routes', '/params/repeat/a'], ['parameter callbacks reset per request', '/params/repeat/a'],
  ['application parameter callback array', '/param-alias/one/two'],
  ['parameter route skip cached for same value', '/params/same/skip'], ['parameter route skip rechecked on changed value', '/params/retry/skip/good'],
  ['parameter explicit error reaches error middleware', '/params/error/error'], ['wildcard array identity is fresh per layer', '/params/wild/a/b'],
  ['parameter failure persists after recovery and value change', '/params/cached/error/old'],
  ['numeric callback names use Javascript property order', '/params/numeric/c/a/b'],
  ['explicit regexp named and numbered groups', '/rx/named/42/alice/ext'],
  ['explicit regexp omitted capture', '/rx/named/42/alice'],
  ['explicit regexp preserves captured empty string', '/rx/empty//'],
  ['explicit regexp decodes numeric and named captures', '/rx/named/42/a%2Fb'],
  ['explicit regexp malformed capture decoding', '/rx/named/42/%E0%A4'],
  ['regexp source capture naming after escaped parenthesis', '/rx/escaped(42)'],
  ['regexp source retains escaped capture name', '/rx/raw-name/42'],
  ['regexp duplicate named alternatives preserve participating value', '/rx/duplicate/b'],
  ['regexp backreference', '/rx/repeated/foo-foo'], ['regexp backreference mismatch', '/rx/repeated/foo-bar'],
  ['regexp lookbehind and unanchored endpoint', '/rx/behind/foo'],
  ['regexp Unicode class intersection', '/rx/unicode/Ascii'], ['regexp Unicode class rejection', '/rx/unicode/Not123'],
  ['explicit regexp owns its flags', '/RX/FLAGS/X'], ['explicit regexp ignores Router case default', '/RX/NAMED/42/alice'],
  ['sticky regexp first match', '/rx/sticky/a'], ['sticky regexp honors lastIndex', '/rx/sticky/a'],
  ['sticky regexp resets on failed match', '/rx/sticky/a'],
  ['global regexp first match', '/rx/global/a'], ['global regexp honors lastIndex', '/rx/global/a'],
  ['global regexp resets on failed match', '/rx/global/a'], ['regexp identity shared between registrations', '/rx/shared/a'],
  ['regexp mixed with string alternatives', '/rx/alternative/a/b'],
  ['regexp mounts merge and offset numeric captures', '/regex-number/12/34/slug/56?q=1'],
  ['sparse numeric capture merge follows overwrite order', '/sparse/a/b/c/d'],
  ['nonprefix regexp middleware does not trim', '/before/inner/12'],
  ['regexp middleware mount scope', '/rx/prefix/item'], ['regexp middleware slash boundary', '/rx/prefixmore'],
  ['lossless UTF-16 captures from rewritten path', '/virtual-utf16'],
];

const outsideStandardTransport = new Set([
  '/escaped/(x)[y]+!', '/escaped/(x)[y]-!', '/malformed/%ZZ/exists',
  '/malformed/%ZZ/missing', '/malformed-wild/A/%E0%A4%A/B',
]);

function validationResults() {
  const invalid = [
    '*', '/old/:id?', '/old/:id(\\d+)', '/old/[page|section]', '/old/:id+', '/old/:id*',
    '/old/:', '/old/:1', '/old/:😀', '/old/:‌x', '/old/:""', '/old/:"unfinished', '/old/{ignored', '/old/}',
    '/old/end\\', '/old/:a:"b"', '/old/:a{:"b"}', '/old/' + '{a}'.repeat(9),
    'empty-route-handlers', 'empty-route-static-handlers', 'empty-middleware',
    'empty-middleware-static-handlers', 'invalid-route-handler', 'invalid-use-handler',
    'invalid-alternative', 'invalid-regexp',
  ];
  return invalid.map(input => {
    const app = express();
    const handler = (req, res) => res.end();
    let error;
    try {
      if (input === 'empty-route-handlers') app.get('/x', [[]]);
      else if (input === 'empty-route-static-handlers') app.get('/x', []);
      else if (input === 'empty-middleware') app.use('/x', [[]]);
      else if (input === 'empty-middleware-static-handlers') app.use('/x', []);
      else if (input === 'invalid-route-handler') app.get('/x', 42);
      else if (input === 'invalid-use-handler') app.use('/x', 42);
      else if (input === 'invalid-alternative') app.get(['/x', '/bad/:id?'], handler);
      else if (input === 'invalid-regexp') app.get(new RegExp('('), handler);
      else app.get(input, handler);
    } catch (failure) {
      error = failure;
    }
    assert.ok(error instanceof TypeError || error instanceof SyntaxError, input);
    return { input, name: error.name, error: error.message };
  });
}

async function main() {
  const server = http.createServer(routing());
  await new Promise((resolve, reject) => { server.once('error', reject); server.listen(0, '127.0.0.1', resolve); });
  const cases = [];
  try {
    for (const [name, pathname, method = 'GET'] of requests) {
      const { status, headers, body } = await tcpRequest(server.address().port, pathname, method);
      const selection = {};
      for (const header of ['allow', 'x-handler']) {
        if (headers[header] !== undefined) selection[header] = headers[header];
      }
      cases.push({ name, method, path: pathname, status, body: status === 404 ? null : body,
        json: Boolean(headers['content-type'] && headers['content-type'].startsWith('application/json')),
        headers: selection, direct: outsideStandardTransport.has(pathname) });
    }
  } finally {
    await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()));
  }
  const validation = validationResults();
  fs.writeFileSync(output, JSON.stringify({ node: process.version, unicode: process.versions.unicode,
    express: load('express/package.json').version, router: load('router/package.json').version,
    pathToRegexp: JSON.parse(fs.readFileSync(path.join(dependencyRoot, 'node_modules/path-to-regexp/package.json'))).version,
    cases, validation,
  }, null, 2) + '\n');
  console.log(`${cases.length} Express routing TCP observations and ${validation.length} registration rejections`);
}
main().catch(error => { console.error(error); process.exitCode = 1; });
