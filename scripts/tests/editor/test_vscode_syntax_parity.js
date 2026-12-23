#!/usr/bin/env node
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { VJParser } = require('../../../vscode-vj/server/dist/parser');
const { VJSymbolTable } = require('../../../vscode-vj/server/dist/symbols');

const root = path.resolve(__dirname, '../../..');
const parser = new VJParser();
const errors = source => parser.parse(source).errors.filter(error => error.severity === 'error');
const fixture = name => fs.readFileSync(path.join(root, name), 'utf8');
const nativeLexer = fixture('src/lexer/lexer.cpp');
const keywordTable = nativeLexer.match(/constexpr std::array kKeywords[\s\S]*?\}\);/)[0];
const keywords = [...keywordTable.matchAll(/\{"([A-Za-z]+)", TokenType::KW_[A-Z_]+\}/g)]
    .map(match => match[1]);
assert.equal(keywords.length, 53);
const acceptedTypes = new Set(['type', 'null', 'new', 'delete', 'get', 'set']);
for (const keyword of keywords) {
    const source = `func f(value: ${keyword}) {}`;
    assert.equal(errors(source).length === 0, acceptedTypes.has(keyword), source);
}
for (const keyword of ['get', 'set']) {
    assert.ok(errors(`func f() { let ${keyword} = 1; }`).length, keyword);
    assert.ok(errors(`struct ${keyword} {}`).length, keyword);
}
for (const keyword of ['from', 'as']) {
    assert.deepEqual(errors(`import { ${keyword} } from "./module";`), []);
}

for (const name of [
    'tests/integration/nominalOwnership/scopeCallableEntry.vj',
    'tests/integration/nominalOwnership/scopedDeclarationEntry.vj',
]) {
    const parsed = parser.parse(fixture(name));
    assert.deepEqual(parsed.errors.filter(error => error.severity === 'error'), [], name);
    const symbols = new VJSymbolTable();
    symbols.buildFromAST(parsed.ast);
    const utilities = symbols.getAllSymbols().find(symbol => symbol.name === 'utilities');
    assert.ok(utilities?.children?.length, `${name}: nested declarations`);
}

for (const [open, closed] of [
    ['func main() { let x = 1;', 'func main() { let x = 1; }'],
    ['struct Point { x: int', 'struct Point { x: int }'],
    ['enum State { Ready', 'enum State { Ready }'],
]) {
    assert.ok(errors(open).some(error => /\}/.test(error.message)), open);
    assert.deepEqual(errors(closed), [], closed);
}

for (const name of [
    'examples/advanced/apiVersioning.vj',
    'tests/misc/testFormatterGrammarCompositionAudit.vj',
    'tests/workflow/workflowReliabilityControls.vj',
    'tests/workflow/workflowChoiceSnapshot.vj',
    'tests/workflow/workflowRetryExponentialJitter.vj',
    'tests/workflow/workflowFanoutInput.vj',
]) {
    assert.deepEqual(errors(fixture(name)), [], name);
}
const conditional = parser.parse([
    '#define ENABLE 0',
    '#if ENABLE',
    'func inactive() { @ }',
    '#elif defined(OTHER)',
    'func alsoInactive() { @ }',
    '#else',
    'func selected() {}',
    '#endif',
].join('\n'));
assert.deepEqual(conditional.errors.filter(error => error.severity === 'error'), []);
assert.deepEqual(conditional.ast.children.map(child => child.name), ['selected']);
const activeSource = '#define ENABLE 1\n#if ENABLE\nfunc active() {}\n#else\nfunc inactive() {}\n#endif';
const inactiveSource = activeSource.replace('ENABLE 1', 'ENABLE 0');
const first = parser.parse(activeSource);
const changed = parser.parseIncremental(inactiveSource, { text: activeSource, result: first });
assert.deepEqual(changed.ast.children.map(child => child.name), ['inactive']);
console.log('VS Code syntax parity: PASS');
