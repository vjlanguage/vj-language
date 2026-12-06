const assert = require('node:assert/strict');
const { setTimeout: delay } = require('node:timers/promises');
const { createRequire } = require('node:module');
const path = require('node:path');

const load = createRequire(path.resolve(process.argv[2], 'package.json'));
const express = load('express');
assert.equal(load('express/package.json').version, '5.3.0');
const app = express();
const child = express();
child.get('/chunks', async (req, res) => {
  res.status(202).set('X-Staged', 'ready');
  assert.equal(res.headersSent, false);
  req.res.writeHead(201, { 'X-Mode': 'chunks' }).flushHeaders();
  await delay(30);
  assert.equal(res.headersSent, true);
  assert.throws(() => res.set('X-Too-Late', 'rejected'), { code: 'ERR_HTTP_HEADERS_SENT' });
  assert.equal(res.req.baseUrl, '/mounted');
  res.write('first');
  await delay(30);
  res.write('second');
  res.end('last');
});
app.use('/mounted', child);
app.get('/late', async (_req, res, next) => {
  res.write('partial');
  await delay(30);
  next(new Error('late'));
});
app.get('/sent', (_req, res, next) => {
  res.send('already sent');
  next(new Error('late'));
});
app.get('/unfinished', (_req, res) => { res.write('unfinished'); });
app.get('/headers-only', (_req, res) => { res.set('X-Mode', 'headers-only').flushHeaders(); });
app.get('/information', (_req, res) => {
  res.writeEarlyHints({ link: '</app.css>; rel=preload; as=style' });
  res.writeProcessing();
  res.writeContinue();
  res.writeInformation(110, { 'x-progress': '50%' });
  res.end('done');
});
app.get('/trailers', (_req, res) => {
  res.addTrailers({ 'X-Stale': 'before' });
  res.write('first');
  res.addTrailers([['X-Checksum', 'done'], ['X-Repeat', 'one'], ['X-Repeat', 'two']]);
  res.end('last');
});
app.get('/trailers-direct', (_req, res) => {
  res.addTrailers({ 'X-Trailer': 'direct' });
  res.end('body');
});
app.get('/trailers-declared-direct', (_req, res) => {
  res.writeHead(200, { Trailer: 'X-Trailer' });
  res.addTrailers({ 'X-Trailer': 'declared' });
  res.end('body');
});
app.get('/trailers-205', (_req, res) => {
  res.writeHead(205, { Trailer: 'X-Trailer' });
  res.addTrailers({ 'X-Trailer': 'reset' });
  res.end('body');
});
app.get('/trailers-no-content', (_req, res) => {
  try {
    res.writeHead(204, { Trailer: 'X-Trailer' });
  } catch (_error) {
    res.removeHeader('Trailer');
    res.status(500).send('invalid trailer framing');
    return;
  }
  res.end();
});
app.get('/trailers-head', (_req, res) => {
  try {
    res.writeHead(200, { Trailer: 'X-Trailer' });
  } catch (_error) {
    res.removeHeader('Trailer');
    res.status(500).send('invalid trailer framing');
    return;
  }
  res.end('body');
});
app.get('/trailers-declared-fixed', (_req, res) => {
  try {
    res.writeHead(200, { Trailer: 'X-Trailer', 'Content-Length': '4' });
  } catch (_error) {
    res.removeHeader('Trailer');
    res.removeHeader('Content-Length');
    res.status(500).send('invalid trailer framing');
    return;
  }
  res.addTrailers({ 'X-Trailer': 'declared' });
  res.end('body');
});
app.get('/trailers-content-length', (_req, res) => {
  res.writeHead(200, { 'Content-Length': '10' });
  res.addTrailers({ 'X-Discard': 'fixed-length' });
  res.end('fixed-body');
});
app.get('/early-hints-without-link', (_req, res) => {
  res.writeEarlyHints({ 'x-trace-id': 'trace-1' });
  res.end('done');
});
app.get('/early-hints-uppercase-link', (_req, res) => {
  res.writeEarlyHints({ Link: '</upper.css>; rel=preload; as=style' });
  res.end('done');
});
app.get('/fixed', (_req, res) => {
  res.writeHead(200, { 'Content-Length': '10' });
  res.write('first');
  res.end('last!');
});
app.get('/failed', () => { throw Object.assign(new Error('early'), { status: 422 }); });
app.post('/binary', express.raw(), (req, res) => { res.set('Content-Length', '1').send(req.body); });
app.post('/binary-chunk', express.raw(), (req, res) => {
  res.write(req.body);
  res.end(req.body);
});

let callbacks = '';
for (const route of ['/file', '/abort-file', '/small', '/download', '/missing']) {
  app.get(route, (req, res, next) => {
    const files = {
      '/file': process.env.VJ_LIVE_TEST_FILE,
      '/abort-file': process.env.VJ_LIVE_TEST_LARGE_FILE,
      '/small': process.env.VJ_LIVE_TEST_SMALL_FILE,
      '/download': process.env.VJ_LIVE_TEST_SMALL_FILE,
      '/missing': process.env.VJ_LIVE_TEST_SMALL_FILE + '.absent',
    };
    const done = (error) => {
      const event = error ? (['ECONNABORTED', 'ECONNRESET', 'EPIPE'].includes(error.code) ? 'aborted' : 'failed') : 'completed';
      assert.equal(res.headersSent, req.path !== '/missing');
      callbacks += req.path + '=' + event + '\n';
      if (error && event !== 'aborted') next(error);
    };
    if (route === '/download') res.download(files[route], 'data.bin', done);
    else res.sendFile(files[route], done);
  });
}
app.get('/callbacks', (_req, res) => { res.send(callbacks); });
app.use((error, req, res, next) => {
  if (res.headersSent) return next(error);
  res.status(error.status).send(req.path === '/missing' ? 'Not Found' : error.message);
});
app.get('/shutdown', (_req, res) => {
  res.send('closing');
  server.close();
  setTimeout(() => server.closeAllConnections(), 120).unref();
});
const server = app.listen(Number(process.env.VJ_ROUTE_TEST_PORT), '127.0.0.1');
