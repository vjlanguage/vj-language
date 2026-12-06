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
  app.use('/child', child);
  result.push(await requestChild(app));
  result.push(await requestChild(app, '/child/default'));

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
  await typedSettings(result);
  console.log(JSON.stringify(result));
}
main().catch(error => { console.error(error); process.exitCode = 1; });
