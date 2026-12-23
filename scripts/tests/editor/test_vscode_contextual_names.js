#!/usr/bin/env node
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { VJParser } = require('../../../vscode-vj/server/dist/parser');
const { VJSymbolTable } = require('../../../vscode-vj/server/dist/symbols');
const { collectCallableDeclarations } = require('../../../vscode-vj/server/dist/callHierarchy');
const { fieldsFromLocalStruct } = require('../../../vscode-vj/server/dist/memberCompletion');
const {
    collectSemanticTokenSpans,
    collectLexicalSemanticTokenSpans,
    SEMANTIC_TOKEN_TYPES,
    flattenNestedSemanticSymbols,
} = require('../../../vscode-vj/server/dist/semanticTokens');

const root = path.resolve(__dirname, '../../..');
const parser = new VJParser();
const source = fs.readFileSync(path.join(root, 'vj_packages/backendBoot/src/application.vj'), 'utf8');
const application = parser.parse(source);
assert.deepEqual(application.errors, [], 'backendBoot application must parse without errors');

function nodes(node) {
    return [node, ...(node.children || []).flatMap(nodes)];
}
const useDeclarations = [...source.matchAll(/\bfunc use\(/g)].length;
assert.ok(useDeclarations > 0);
assert.equal(nodes(application.ast).filter(node =>
    node.type === 'FunctionDeclaration' && node.name === 'use').length, useDeclarations);

for (const name of ['new', 'get', 'set', 'delete', 'type', 'use']) {
    const source = [
        `interface Handler { func ${name}(value: int) -> int; }`,
        `struct Router { func ${name}(self: Router, value: int) -> int { return value; } }`,
        `impl Router { func ${name}(value: int) -> int { return value; } }`,
        `func call(router: Router) -> int { return router.${name}(1); }`,
        `func optional(router: Router?) { router?.${name}(1); }`,
        `func scoped() { Router::${name}(1); }`,
    ].join('\n');
    const parsed = parser.parse(source);
    assert.deepEqual(parsed.errors, [], `contextual API name ${name}`);
    const tree = nodes(parsed.ast);
    for (const kind of ['MemberExpression', 'OptionalMemberExpression', 'ScopeResolutionExpression']) {
        assert.ok(tree.some(node => node.type === kind && node.name === name), `${kind} ${name}`);
    }
}
assert.deepEqual(parser.parse('func call(task: Task) { task.try(); task?.try(); }').errors, []);
for (const name of ['new', 'get', 'set', 'delete', 'type']) {
    const parsed = parser.parse([
        `func handle(${name}: int) {}`,
        `func qualified(value: pkg.${name}) {}`,
        `func callback(value: func(${name}: int) -> int) {}`,
    ].join('\n'));
    assert.deepEqual(parsed.errors, [], `contextual parameter and type name ${name}`);
    assert.ok(nodes(parsed.ast).some(node => node.type === 'Parameter' && node.name === name));
    assert.ok(nodes(parsed.ast).some(node => node.dataType === `pkg.${name}`));
}
for (const source of [
    'func handle(use: int) {}',
    'func handle(try: int) {}',
    'func qualified(value: pkg.use) {}',
    'func qualified(value: pkg.if) {}',
]) {
    assert.ok(parser.parse(source).errors.length > 0, `reserved name must stay rejected: ${source}`);
}

const highlighted = parser.parse('struct Router { label: string; func use() {} func route() {} }');
const symbols = new VJSymbolTable();
symbols.buildFromAST(highlighted.ast);
const spans = collectSemanticTokenSpans(flattenNestedSemanticSymbols(symbols.getAllSymbols()), name => symbols.findReferences(name),
    collectLexicalSemanticTokenSpans(highlighted.tokens));
const useToken = highlighted.tokens.find(token => token.value === 'use');
const useSpans = spans.filter(span => span.line === useToken.line - 1 && span.character === useToken.column - 1);
assert.equal(useSpans.length, 1, 'contextual method must have exactly one semantic token');
assert.equal(SEMANTIC_TOKEN_TYPES[useSpans[0].typeIndex], 'method');
assert.ok(spans.some(span => SEMANTIC_TOKEN_TYPES[span.typeIndex] === 'keyword'), 'declaration keywords stay highlighted');
const router = symbols.getAllSymbols().find(symbol => symbol.name === 'Router');
assert.deepEqual(router.children.filter(symbol => symbol.kind === 'method').map(symbol => symbol.name), ['use', 'route']);
assert.equal(symbols.lookup('use'), undefined, 'inline methods must stay scoped to their owner');
assert.equal(router.children.find(symbol => symbol.name === 'route').location.column,
    highlighted.tokens.find(token => token.value === 'route').column - 1);
assert.deepEqual(fieldsFromLocalStruct(symbols, 'Router'), [{ name: 'label', type: 'string' }]);
for (const header of ['func use', 'fn use', 'func   use', 'fn\nuse']) {
    const source = `interface Handler { ${header}(); }`;
    const parsed = parser.parse(source);
    assert.deepEqual(parsed.errors, []);
    const table = new VJSymbolTable();
    table.buildFromAST(parsed.ast);
    const token = parsed.tokens.find(token => token.value === 'use');
    const method = table.getAllSymbols().find(symbol => symbol.name === 'Handler').children[0];
    const callable = collectCallableDeclarations(parsed.ast).find(decl => decl.name === 'use');
    assert.equal(method.location.line, token.line - 1);
    assert.equal(method.location.column, token.column - 1);
    assert.equal(callable.selectionRange.startLine, token.line - 1);
    assert.equal(callable.selectionRange.startCharacter, token.column - 1);
}
for (const source of ['use value from "./module";', 'func if() {}', 'func call(router: Router) { router.if(); }']) {
    assert.ok(parser.parse(source).errors.length > 0, `reserved syntax must stay rejected: ${source}`);
}
console.log('PASS backendBoot application and contextual API name regression');
