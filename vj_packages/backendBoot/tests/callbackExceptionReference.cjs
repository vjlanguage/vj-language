const fs = require('node:fs');
const http = require('node:http');
const net = require('node:net');
const path = require('node:path');
const { createRequire } = require('node:module');

const referenceRoot = path.resolve(process.argv[2]);
const viewsRoot = path.resolve(process.argv[3]);
const requireFromReference = createRequire(path.join(referenceRoot, 'package.json'));
const express = requireFromReference('express');
const app = express();
const events = [];
const tickOrder = [];
const callbackListenerOrder = [];
const asyncEngineOrder = [];
const asyncEngineErrorOrder = [];
const asyncCachedEngineOrder = [];
let requestErrorCount = 0;
let engineErrorCallbackCount = 0;
let engineErrorValue = '';
let engineErrorHtmlType = '';

process.on('uncaughtException', (error, origin) => {
  events.push({ message: error.message, origin });
  if (error.message === 'nextTick ordering failure') tickOrder.push('first');
  if (error.message === 'response render callback failure') callbackListenerOrder.push('first');
});
let callbackSecondOrigin = '';
process.on('uncaughtException', (error, origin) => {
  if (error.message === 'nextTick ordering failure') tickOrder.push('second');
  if (error.message === 'response render callback failure') {
    callbackListenerOrder.push('second');
    callbackSecondOrigin = origin;
  }
});

app.set('views', viewsRoot).set('view engine', 'txt');
app.engine('txt', (file, _options, callback) => {
  if (file.endsWith('reject.txt')) {
    setImmediate(() => {
      process.nextTick(() => asyncEngineErrorOrder.push('marker'));
      callback('engine failed');
    });
    return;
  }
  setTimeout(() => fs.readFile(file, 'utf8', (error, html) => {
    setImmediate(() => {
      const order = _options.cache ? asyncCachedEngineOrder : asyncEngineOrder;
      process.nextTick(() => order.push('marker'));
      callback(error, html);
    });
  }), 10);
});
app.get('/callback-throws-after-send', (_req, res) => {
  res.render('hello', { cache: false }, (_error, _html) => {
    asyncEngineOrder.push('callback');
    res.status(425).send('callback-sent');
    throw new Error('response render callback failure');
  });
});
app.get('/callback-cached-order', (_req, res) => {
  res.render('hello', { cache: true }, (_error, _html) => {
    asyncCachedEngineOrder.push('callback');
    res.status(200).send('cached-callback');
  });
});
app.get('/callback-engine-error', (_req, res) => {
  res.render('reject', (error, html) => {
    asyncEngineErrorOrder.push('callback');
    engineErrorCallbackCount += 1;
    engineErrorValue = error;
    engineErrorHtmlType = typeof html;
    res.status(424).send(`engine-error:${String(error)}:${String(html)}`);
  });
});
app.get('/callback-missing-view', (_req, res) => {
  res.render('missing', (_error, html) => {
    res.status(422).send(`missing-html:${typeof html}`);
  });
});
app.get('/callback-state', (_req, res) => res.json({
  events, requestErrorCount, asyncEngineOrder, asyncCachedEngineOrder,
}));
app.use((error, _req, res, next) => {
  requestErrorCount += 1;
  if (res.headersSent) return next(error);
  res.status(500).end();
});

function rawRequest(port, pathname) {
  return new Promise((resolve, reject) => {
    const socket = net.createConnection({ host: '127.0.0.1', port });
    const chunks = [];
    const timeout = setTimeout(() => socket.destroy(new Error('raw request timed out')), 5000);
    socket.on('connect', () => socket.write(
      `GET ${pathname} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n`));
    socket.on('data', chunk => chunks.push(chunk));
    socket.on('end', () => {
      clearTimeout(timeout);
      resolve(Buffer.concat(chunks));
    });
    socket.on('error', error => {
      clearTimeout(timeout);
      reject(error);
    });
  });
}

function getJson(port, pathname) {
  return new Promise((resolve, reject) => {
    http.get({ host: '127.0.0.1', port, path: pathname, agent: false }, response => {
      const chunks = [];
      response.on('data', chunk => chunks.push(chunk));
      response.on('end', () => {
        try {
          resolve(JSON.parse(Buffer.concat(chunks).toString('utf8')));
        } catch (error) {
          reject(error);
        }
      });
    }).on('error', reject);
  });
}

async function runTickOrderingProbe() {
  process.nextTick(() => {
    tickOrder.push('A');
    throw new Error('nextTick ordering failure');
  });
  process.nextTick(() => tickOrder.push('B'));
  process.nextTick(() => tickOrder.push('wait'));
  await new Promise(resolve => setImmediate(resolve));
  return tickOrder.join(',');
}

function startServer() {
  const server = app.listen(0, '127.0.0.1', async () => {
  try {
    const nodeTickOrder = await runTickOrderingProbe();
    const response = await rawRequest(server.address().port, '/callback-throws-after-send');
    const cachedResponse = await rawRequest(server.address().port, '/callback-cached-order');
    const missingViewResponse = await rawRequest(server.address().port, '/callback-missing-view');
    const engineErrorResponse = await rawRequest(server.address().port, '/callback-engine-error');
    const state = await getJson(server.address().port, '/callback-state');
    state.tickOrder = nodeTickOrder;
    state.callbackListenerOrder = callbackListenerOrder.join(',');
    state.callbackSecondOrigin = callbackSecondOrigin;
    state.engineErrorCallbackCount = engineErrorCallbackCount;
    state.engineErrorValue = engineErrorValue;
    state.engineErrorHtmlType = engineErrorHtmlType;
    state.asyncEngineErrorOrder = asyncEngineErrorOrder;
    process.stdout.write(JSON.stringify({
      node: process.version,
      express: requireFromReference('express/package.json').version,
      responseHex: response.toString('hex'),
      cachedResponseHex: cachedResponse.toString('hex'),
      missingViewResponseHex: missingViewResponse.toString('hex'),
      engineErrorResponseHex: engineErrorResponse.toString('hex'),
      nodeTickOrder,
      state,
    }) + '\n');
  } catch (error) {
    process.stderr.write(`${error.stack || error}\n`);
    process.exitCode = 1;
  } finally {
    server.close();
  }
  });
}

app.render('hello', { cache: true }, error => {
  if (error) {
    process.stderr.write(`${error.stack || error}\n`);
    process.exitCode = 1;
    return;
  }
  setImmediate(() => {
    asyncCachedEngineOrder.length = 0;
    startServer();
  });
});
