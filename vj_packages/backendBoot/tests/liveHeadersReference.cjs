const assert = require('node:assert/strict');
const { createRequire } = require('node:module');
const path = require('node:path');

const load = createRequire(path.resolve(process.argv[2], 'package.json'));
const express = load('express');
assert.equal(load('express/package.json').version, '5.3.0');
const app = express();
app.get('/headers', (_req, res) => res.set('Date', 'Sat, 01 Jan 2000 00:00:00 GMT').set('X-Text', 'café').end(Buffer.from('headers')));
app.get('/chunked', (_req, res) => res.set('Transfer-Encoding', 'Chunked').end('chunks'));
app.get('/length', (_req, res) => res.set('Content-Length', '1').send('correct length'));
app.get('/invalid', (_req, res) => res.set('X-Text', 'original').set('X-Text', '雪').send('unreachable'));
app.use((_error, _req, res, _next) => res.status(500).send('invalid header'));
app.listen(Number(process.env.VJ_ROUTE_TEST_PORT), '127.0.0.1');
