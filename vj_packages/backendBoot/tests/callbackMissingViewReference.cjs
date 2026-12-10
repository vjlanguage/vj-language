const path = require('node:path');
const fs = require('node:fs');
const { createRequire } = require('node:module');

const referenceRoot = path.resolve(process.argv[2]);
const requireFromReference = createRequire(path.join(referenceRoot, 'package.json'));
const express = requireFromReference('express');
const app = express();
const viewsRoot = path.resolve(process.argv[3]);
fs.mkdirSync(viewsRoot, { recursive: true });
app.set('views', viewsRoot).set('view engine', 'txt');
app.engine('txt', (_file, _options, callback) => callback(null, 'unused'));

const result = { callbackInvoked: false, caughtSynchronously: false, callbackAfterReturn: false };
let returned = false;
try {
  app.render('missing', (error, html) => {
    result.callbackInvoked = true;
    result.callbackErrorMessage = error && error.message;
    result.callbackHtmlType = typeof html;
    result.callbackAfterReturn = returned;
    throw 'missing-view-callback-sentinel';
  });
} catch (error) {
  result.caughtSynchronously = error === 'missing-view-callback-sentinel';
  result.caughtValue = typeof error === 'string' ? error : error.message;
}
returned = true;
setImmediate(() => process.stdout.write(JSON.stringify(result) + '\n'));
