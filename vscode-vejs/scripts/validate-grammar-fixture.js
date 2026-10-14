const fs = require('fs');
const path = require('path');

function fail(message) {
    console.error(`[FAIL] ${message}`);
    process.exit(1);
}

function ok(message) {
    console.log(`[PASS] ${message}`);
}

const root = path.resolve(__dirname, '..');
const grammar = JSON.parse(fs.readFileSync(path.join(root, 'syntaxes', 'vejs.tmLanguage.json'), 'utf8'));
const fixture = fs.readFileSync(path.join(root, 'test', 'fixtures', 'sample.vejs'), 'utf8');

if (grammar.scopeName !== 'text.vejs') {
    fail('grammar scopeName must stay text.vejs');
}
ok('grammar scopeName stays text.vejs');

const repository = grammar.repository || {};
for (const key of ['vejs-comment', 'vejs-output-escaped', 'vejs-output-raw', 'vejs-scriptlet']) {
    if (!repository[key]) {
        fail(`grammar repository is missing ${key}`);
    }
    ok(`grammar repository includes ${key}`);
}

for (const snippet of ['<% if page.showSubtitle %>', '<%= page.title %>', '<%- body %>', '<% include "partials/admin/nav" %>']) {
    if (!fixture.includes(snippet)) {
        fail(`fixture is missing required VEJS sample: ${snippet}`);
    }
    ok(`fixture contains VEJS sample: ${snippet}`);
}
