const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const load = require('node:module').createRequire(path.resolve(process.argv[2], 'package.json'));
const express = load('express');
require('node:assert/strict').equal(load('express/package.json').version, '5.3.0');
const root = process.argv[3];

function engine(file, options, done) {
  const locals = {};
  for (const key of ['common', 'appOnly', 'requestOnly', 'explicitOnly']) {
    if (options[key] !== undefined) locals[key] = options[key];
  }
  done(null, fs.readFileSync(file, 'utf8') + ':' + JSON.stringify(locals));
}
function replacement(file, _options, done) {
  done(null, 'replacement:' + fs.readFileSync(file, 'utf8'));
}
function render(app, name, options = {}) {
  return new Promise((resolve, reject) => {
    app.render(name, options, (error, text) => error ? reject(error) : resolve(text));
  });
}
async function errorKind(app, name) {
  try {
    await render(app, name);
  } catch (error) {
    if (error.message.startsWith('Failed to lookup view')) return 'missing-view';
    if (error.message.startsWith('No default engine')) return 'no-default-engine';
    if (error.code === 'MODULE_NOT_FOUND') return 'no-registered-engine';
    throw error;
  }
  throw Error('Unexpected successful view render');
}
function requestChild(app, path = '/child') {
  return new Promise((resolve, reject) => {
    const server = app.listen(0, '127.0.0.1', () => {
      http.get({ host: '127.0.0.1', port: server.address().port, path }, res => {
        let text = '';
        res.on('data', part => { text += part; });
        res.on('end', () => server.close(() => resolve(text)));
      }).on('error', error => server.close(() => reject(error)));
    }).on('error', reject);
  });
}
function requestChildResult(app, path) {
  return new Promise((resolve, reject) => {
    const server = app.listen(0, '127.0.0.1', () => {
      http.get({ host: '127.0.0.1', port: server.address().port, path }, res => {
        let text = '';
        res.on('data', part => { text += part; });
        res.on('end', () => server.close(() => resolve(JSON.stringify([res.statusCode, text]))));
      }).on('error', error => server.close(() => reject(error)));
    }).on('error', reject);
  });
}

function callbackRenderTiming(app, name) {
  const order = ['before'];
  try {
    app.render(name, (_error, _html) => order.push('callback'));
    order.push('return');
  } catch (_error) {
    order.push('throw');
  }
  order.push('after');
  return order.join(',');
}
function callbackRenderTimingWithOptions(app, name) {
  const order = ['before'];
  try {
    app.render(name, {}, (_error, _html) => order.push('callback'));
    order.push('return');
  } catch (_error) {
    order.push('throw');
  }
  order.push('after');
  return order.join(',');
}

function optionsEngine(_file, options, done) {
  const { flag, count, label, config, views } = options.settings;
  done(null, JSON.stringify([options.cache, flag, count, label, config, views]));
}

async function typedSettings(result) {
  const app = express().set('views', [root, root + '/second']).set('view engine', 'txt').engine('txt', optionsEngine)
    .enable('flag').set('count', 7).set('label', 'false').set('config', { active: true }).set('trust proxy', 2);
  app.set('explicitNull', null);
  result.push(JSON.stringify([app.get('absent') === undefined, app.get('explicitNull') === null]));
  result.push(JSON.stringify([app.get('x-powered-by'), app.get('subdomain offset'),
    app.get('label'), app.enabled('label'), app.get('config')]));
  result.push(await render(app, 'hello'));
  app.locals.common = 'application';
  app.set('count', 8);
  result.push(await render(app, 'hello', { cache: false }));
  result.push(await render(app, 'hello', { cache: null }));
  app.disable('view cache');
  result.push(await render(app, 'hello'));
  result.push(await render(app, 'hello', { cache: true }));
  const child = express();
  const explicitChild = express().disable('trust proxy');
  app.use('/child', child).use('/explicit', explicitChild);
  result.push(JSON.stringify([child.get('count'), child.get('subdomain offset'), child.get('trust proxy'),
    Object.hasOwn(child.locals.settings, 'count') ? child.locals.settings.count : null,
    Object.hasOwn(child.locals.settings, 'trust proxy') ? child.locals.settings['trust proxy'] : null,
    explicitChild.get('trust proxy')]));
  app.locals.settings = { label: 'override' };
  app.set('label', 'updated');
  result.push(await render(app, 'hello'));
}

async function main() {
  const result = [];
  const app = express();
  app.set('views', root).set('view engine', 'txt').engine('txt', engine);
  Object.assign(app.locals, { common: 'application', appOnly: 1 });
  result.push(await render(app, 'hello', { common: 'explicit' }));
  result.push(await render(app, 'hello'));
  result.push(await new Promise((resolve, reject) => {
    app.render('hello', (error, html) => error ? reject(error) : resolve(html));
  }));
  result.push(await new Promise(resolve => {
    app.render('hello', error => resolve(error ? 'error' : 'success'));
  }));
  result.push(await new Promise(resolve => {
    app.render('missing', error => resolve(error ? 'error' : 'success'));
  }));
  result.push(await new Promise(resolve => {
    app.render('hello', { common: 'explicit' }, error => resolve(error ? 'error' : 'success'));
  }));
  const callbackOrder = ['before'];
  app.render('hello', (error, _html) => {
    if (error) throw error;
    callbackOrder.push('callback');
  });
  callbackOrder.push('after');
  await new Promise(resolve => setImmediate(resolve));
  result.push(callbackOrder.join(','));
  const errorCallbackOrder = ['before'];
  app.render('missing', error => {
    if (!error) throw Error('expected a missing-view callback error');
    errorCallbackOrder.push('callback');
  });
  errorCallbackOrder.push('after');
  result.push(errorCallbackOrder.join(','));
  result.push(await new Promise((resolve, reject) => {
    app.render('hello', { common: 'explicit' }, (error, html) => error ? reject(error) : resolve(html));
  }));
  result.push(await new Promise(resolve => {
    app.render('missing', (error, html) => resolve(JSON.stringify([Boolean(error), typeof html])));
  }));
  result.push(await new Promise(resolve => {
    process.once('uncaughtException', error => resolve(`uncaught:${error.message}`));
    app.render('hello', () => { throw Error('render callback failure'); });
  }));
  for (const name of ['hello.txt', 'nested', root + '/hello.txt']) {
    result.push(await render(app, name, { common: 'explicit' }));
  }
  const child = express().set('views', root);
  child.get('/', (_req, res) => {
    Object.assign(res.locals, { common: 'request', requestOnly: true });
    res.render('hello', { common: 'explicit', explicitOnly: 2 });
  });
  child.get('/default', (_req, res) => {
    Object.assign(res.locals, { common: 'request', requestOnly: true });
    res.render('hello');
  });
  child.get('/callback', (_req, res) => {
    Object.assign(res.locals, { common: 'request', requestOnly: true });
    res.render('hello', { common: 'explicit', explicitOnly: 2 }, (error, html) => {
      if (error) throw error;
      res.status(201).send('callback:' + html);
    });
  });
  child.get('/callback-default', (_req, res) => {
    Object.assign(res.locals, { common: 'request', requestOnly: true });
    res.render('hello', (error, html) => {
      if (error) throw error;
      res.status(202).send('callback:' + html);
    });
  });
  child.get('/callback-error', (_req, res) => {
    res.render('missing', (error, html) => {
      res.status(422).send(JSON.stringify([Boolean(error), typeof html]));
    });
  });
  child.get('/callback-error-single', (_req, res) => {
    res.render('missing', error => {
      res.status(423).send(JSON.stringify(Boolean(error)));
    });
  });
  child.get('/callback-error-single-locals', (_req, res) => {
    res.render('missing', {}, error => {
      res.status(424).send(JSON.stringify(Boolean(error)));
    });
  });
  child.get('/callback-config-error', (_req, res) => {
    const order = ['before'];
    try {
      res.render('missing', (_error, _html) => order.push('callback'));
      order.push('return');
    } catch (_error) {
      order.push('throw');
    }
    order.push('after');
    res.send(order.join(','));
  });
  child.get('/callback-config-error-options', (_req, res) => {
    const order = ['before'];
    try {
      res.render('missing', {}, (_error, _html) => order.push('callback'));
      order.push('return');
    } catch (_error) {
      order.push('throw');
    }
    order.push('after');
    res.send(order.join(','));
  });
  child.get('/callback-throws-after-send', (_req, res) => {
    res.render('hello', (_error, _html) => {
      res.status(425).send('callback-sent');
      throw Error('response render callback failure');
    });
  });
  app.use('/child', child);
  result.push(await requestChild(app));
  result.push(await requestChild(app, '/child/default'));
  result.push(await requestChildResult(app, '/child/callback'));
  result.push(await requestChildResult(app, '/child/callback-default'));
  result.push(await requestChildResult(app, '/child/callback-error'));
  result.push(await requestChildResult(app, '/child/callback-error-single'));
  result.push(await requestChildResult(app, '/child/callback-error-single-locals'));
  result.push(await requestChildResult(app, '/child/callback-config-error'));
  result.push(await requestChildResult(app, '/child/callback-config-error-options'));
  const callbackThrow = new Promise(resolve => {
    process.once('uncaughtException', error => resolve(error.message));
  });
  const callbackThrowResponse = await requestChildResult(app, '/child/callback-throws-after-send');
  const callbackThrowError = await callbackThrow;

  const cached = express().set('views', root).set('view engine', 'txt').enable('view cache').engine('txt', engine);
  result.push(await render(cached, 'hello'));
  cached.engine('txt', replacement);
  result.push(await render(cached, 'hello'));
  cached.cache = {};
  result.push(await render(cached, 'hello'));

  const rootApp = express().set('identity', 'root').set('custom', 'root-value').set('views', root).set('query parser', 'extended');
  const branch = express().set('identity', 'branch');
  const leaf = express().set('identity', 'leaf');
  const parentName = item => item.parent?.get('identity') ?? '';
  result.push(`root:${rootApp.path()}:${parentName(rootApp)}`);
  leaf.on('mount', parent => result.push(`mount-leaf:${parent.get('identity')}:${leaf.path()}:${parentName(leaf)}`));
  branch.on('mount', parent => result.push(`mount-branch:${parent.get('identity')}:${branch.path()}:${parentName(branch)}`));
  branch.use('/leaf', leaf);
  rootApp.use('/branch', branch);
  result.push(`nested:${leaf.path()}:${leaf.get('custom')}`);
  result.push(`defaults:${leaf.get('query parser')}:${leaf.get('views') === rootApp.get('views')}`);
  const other = express().set('identity', 'other').set('custom', 'other-value');
  other.use('/moved', branch);
  result.push(`remount:${leaf.path()}:${leaf.get('custom')}`);
  other.use(['/a', '/b'], leaf);
  result.push(`alternatives:${leaf.path()}`);

  const multi = express().set('views', [root + '/first', root + '/second']).set('view engine', '.txt').engine('txt', engine);
  result.push(await render(multi, 'shared'));
  result.push(await render(multi, 'nested/card.txt'));
  result.push(await render(multi, root + '/second/nested/card.txt'));
  multi.set('views', root + '/second');
  result.push(await render(multi, 'shared'));

  const production = express().set('views', root).set('view engine', 'txt').engine('txt', engine);
  result.push(`production:${production.enabled('view cache')}`);
  result.push(await render(production, 'hello'));
  production.engine('txt', replacement);
  result.push(await render(production, 'hello', { cache: false }));
  result.push(await render(production, 'hello'));
  result.push(await errorKind(production, 'missing'));
  result.push(await errorKind(express(), 'hello'));
  result.push(await errorKind(express(), 'hello.definitely-missing-view-engine'));
  result.push(callbackRenderTiming(express(), 'missing'));
  result.push(callbackRenderTiming(express(), 'missing.definitely-missing-view-engine'));
  result.push(callbackRenderTimingWithOptions(express(), 'missing'));
  await typedSettings(result);
  console.log(JSON.stringify({
    cases: result,
    liveResponseCallbackThrow: {
      response: callbackThrowResponse,
      uncaughtException: callbackThrowError,
    },
  }));
}
main().catch(error => { console.error(error); process.exitCode = 1; });
