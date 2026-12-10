const assert = require('node:assert/strict');
const { createRequire } = require('node:module');
const http = require('node:http');
const path = require('node:path');

const load = createRequire(path.resolve(process.argv[2], 'package.json'));
assert.equal(process.version, 'v26.13.0');
assert.equal(load('express/package.json').version, '5.3.0');

const app = load('express')();
app.use(load('express').json());
app.post('/upload', (req, res) => res.status(200).json(req.body));

const server = http.createServer(app);
server.timeout = 0;
server.listen(Number(process.env.VJ_INCOMING_BODY_PARSER_PORT), '127.0.0.1', () => {
  process.stdout.write('ready\n');
});
