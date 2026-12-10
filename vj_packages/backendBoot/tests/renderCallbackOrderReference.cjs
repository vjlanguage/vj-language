const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');
const referenceRoot = path.resolve(process.argv[2]);
const viewsRoot = path.resolve(process.argv[3]);
const requireFromReference = createRequire(path.join(referenceRoot, 'package.json'));
const express = requireFromReference('express');
const app = express().set('views', viewsRoot).set('view engine', 'txt');
const order = [];
let renderReturned = false;
let callbackAfterReturn = false;

app.engine('txt', (file, _locals, callback) => {
  setTimeout(() => fs.readFile(file, 'utf8', (error, html) => {
    process.nextTick(() => order.push('marker'));
    callback(error, html);
  }), 80);
});

const renderStarted = process.hrtime.bigint();
app.render('hello', { cache: false }, (_error, _html) => {
  callbackAfterReturn = renderReturned;
  order.push('callback');
});
renderReturned = true;
const renderCallElapsedMs = Number(process.hrtime.bigint() - renderStarted) / 1e6;

setTimeout(() => console.log(JSON.stringify({
  node: process.version,
  express: requireFromReference('express/package.json').version,
  order,
  callbackAfterReturn,
  renderCallElapsedMs,
})), 120);
