const express = require('express');
const app = express();

function query(req, res) { res.json(req.query); }
function parseQuery(raw) {
  if (raw === 'boolean') return false;
  if (raw === 'string') return 'value';
  if (raw === 'number') return 17;
  if (raw === 'null') return null;
  if (raw === 'array') return [null, 3, { active: true }];
  return { nested: [raw ?? '', true] };
}

const extended = express().set('query parser', 'extended').get('/', query);
const custom = express().set('query parser', parseQuery).get('/', query);
custom.get('/pairs', (req, res) => {
  const pairs = Array.from(new URL(req.originalUrl, 'http://localhost').searchParams);
  res.json({ query: req.query, pairs });
});
custom.use('/child', express().get('/', query));
const reset = express().set('query parser', parseQuery).set('query parser', 'extended').get('/', query);
app.get('/', query);
app.use('/extended', extended);
app.use('/custom', custom);
app.use('/reset', reset);
app.post('/form', express.urlencoded({ extended: true }), (req, res) => res.json(req.body));
app.listen(Number(process.env.BOOT_REQUEST_PORT), '127.0.0.1');
