const assert = require('node:assert/strict');
const { createRequire } = require('node:module');
const path = require('node:path');

const load = createRequire(path.resolve(process.argv[2], 'package.json'));
const express = load('express');
assert.equal(load('express/package.json').version, '5.3.0');
const app = express();
app.set('env', 'production');
app.use('/mounted', express());
app.get('/health', (_req, res) => res.send('ok'));
app.get('/file', (_req, res) => res.sendFile(process.env.VJ_FINAL_TEST_FILE));
app.get(['/failure', '/fallback', '/default', '/unknown', '/original'], async (req, res, next) => {
  res.status(503).set({
    'Content-Type': 'application/json',
    'Content-Language': 'en',
    'Content-Encoding': 'gzip',
    'Content-Range': 'bytes */2',
    'Content-Security-Policy': 'default-src *',
    'X-Content-Type-Options': 'other',
    'X-State': 'retained',
  }).cookie('first', 'one').cookie('second', 'two');
  if (req.path === '/fallback') return next(Object.assign(new Error('invalid status'), { status: 200 }));
  if (req.path === '/default') {
    res.status(200);
    return next(Object.assign(new Error('private detail'), { status: 600 }));
  }
  if (req.path === '/unknown') return next(Object.assign(new Error('private detail'), { status: 499 }));
  if (req.path === '/original') throw "<detail>  &\n'quoted'";
  return next(Object.assign(new Error("<detail>  &\n'quoted'"), { status: 422 }));
});
app.listen(Number(process.env.VJ_ROUTE_TEST_PORT), '127.0.0.1');
