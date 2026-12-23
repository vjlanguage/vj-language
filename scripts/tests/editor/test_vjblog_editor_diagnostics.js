#!/usr/bin/env node
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { VJParser } = require('../../../vscode-vj/server/dist/parser');
const { VJDiagnostics } = require('../../../vscode-vj/server/dist/diagnostics');
const { VJSymbolTable } = require('../../../vscode-vj/server/dist/symbols');

const root = path.resolve(__dirname, '../../..');
for (const file of [
    'testDir.vj',
    'tests/integration/testAdminPublishWorker.vj',
    'tests/integration/testJwtConfig.vj',
    'tests/integration/testSchemaLifecycleContract.vj',
    'tests/integration/testPublicThemeHelpers.vj',
    'tests/integration/testRefreshTokens.vj',
    'tests/integration/testJwtAuth.vj',
    'tests/integration/singleInstanceFixture.vj',
    'tests/integration/testFoundation.vj',
]) {
    const source = fs.readFileSync(path.join(root, 'vjblog', file), 'utf8');
    const parsed = new VJParser().parse(source);
    assert.deepEqual(parsed.errors.filter(error => error.severity === 'error'), [], file);
    const symbols = new VJSymbolTable();
    symbols.buildFromAST(parsed.ast);
    const errors = new VJDiagnostics(1000).analyze(parsed, symbols)
        .filter(diagnostic => diagnostic.severity === 1);
    assert.deepEqual(errors, [], file);
}
console.log('VJBlog editor diagnostics: PASS');
