const assert = require('node:assert/strict');
const { createRequire } = require('node:module');
const http = require('node:http');
const path = require('node:path');

const load = createRequire(path.resolve(process.argv[2], 'package.json'));
assert.equal(process.version, 'v26.13.0');
assert.equal(load('express/package.json').version, '5.3.0');
const express = load('express');
const app = express();
app.get('/', (_req, res) => {
  res.setHeader('Content-Length', '2');
  res.end('ok');
});
const server = http.createServer(app);
server.keepAliveTimeout = Number(process.env.VJ_KEEPALIVE_TIMEOUT);
server.keepAliveTimeoutBuffer = Number(process.env.VJ_KEEPALIVE_BUFFER);
server.listen(Number(process.env.VJ_KEEPALIVE_PORT), '127.0.0.1', () => {
  process.stdout.write('ready\n');
});
