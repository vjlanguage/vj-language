const fs = require('fs');
const os = require('os');
const path = require('path');
const cp = require('child_process');

const extensionRoot = path.resolve(__dirname, '..');
const repoRoot = path.resolve(extensionRoot, '..');
const syntaxPath = path.join(extensionRoot, 'syntaxes', 'vj.tmLanguage.json');
const snippetsPath = path.join(extensionRoot, 'snippets', 'vj.code-snippets');
const fixturePath = path.join(repoRoot, 'tests', 'grammar', 'vscodeVjCanonical.vj');
const matrixPath = path.join(repoRoot, 'tests', 'grammar', 'vscode_vj_grammar_matrix.json');
const auditPath = path.join(repoRoot, 'docs', 'plan', 'vj-language-grammar-contract-audit.md');

const syntaxText = fs.readFileSync(syntaxPath, 'utf8');
const snippetsText = fs.readFileSync(snippetsPath, 'utf8');
const readmeText = fs.readFileSync(path.join(extensionRoot, 'README.md'), 'utf8');
const limitationsText = fs.readFileSync(
    path.join(extensionRoot, 'docs', 'KNOWN_LIMITATIONS.md'),
    'utf8'
);
const fixtureText = fs.readFileSync(fixturePath, 'utf8');
const matrix = JSON.parse(fs.readFileSync(matrixPath, 'utf8'));
const auditText = fs.readFileSync(auditPath, 'utf8');

function fail(message) {
    throw new Error(message);
}

const expectedAuditTaskIds = Array.from({ length: 45 }, (_, index) =>
    `VJLANG-GRAMMAR-${String(index + 1).padStart(3, '0')}`
);
const auditTaskIds = [...auditText.matchAll(/^- \[[ xX]\] \*\*(VJLANG-GRAMMAR-\d{3}):/gm)]
    .map(match => match[1]);
if (auditTaskIds.join(',') !== expectedAuditTaskIds.join(',')) {
    fail('authoritative grammar audit must list VJLANG-GRAMMAR-001..045 in order');
}
if (matrix.auditAuthority !== 'docs/plan/vj-language-grammar-contract-audit.md') {
    fail('grammar matrix must name the authoritative grammar audit');
}
if (matrix.auditTasks.map(task => task.id).join(',') !== expectedAuditTaskIds.join(',')) {
    fail('grammar matrix does not map every authoritative grammar task in order');
}
if (matrix.surfaces.join(',') !== 'parser,diagnostics,symbols,formatter,snippets') {
    fail('grammar matrix must cover parser, diagnostics, symbols, formatter, and snippets');
}
if (matrix.rows.length < 19) fail('grammar matrix is missing feature-family rows');
for (const row of matrix.rows) {
    for (const anchor of row.anchors) {
        if (!fs.readFileSync(path.join(repoRoot, matrix.fixture), 'utf8').includes(anchor)) {
            fail(`grammar matrix anchor missing for ${row.id}: ${anchor}`);
        }
    }
}

const syntaxGrammar = JSON.parse(syntaxText);
const grammarPatterns = JSON.stringify(syntaxGrammar);
for (const marker of ['object', 'unknown', 'any', 'async', 'await']) {
    if (!grammarPatterns.includes(marker)) fail(`tmLanguage is missing ${marker}`);
}
if (!syntaxText.includes('keyword.operator.nullish.vj')) {
    fail('tmLanguage is missing ??');
}
for (const marker of ['async func', 'await ${', 'std.promise', 'std.task', 'typedMapNew', 'import {']) {
    if (!snippetsText.includes(marker)) fail(`snippets are missing ${marker}`);
}
for (const marker of ['import std.math', 'import {', '[1, 2, 3]', 'Point {', 'identity<int>']) {
    if (!fixtureText.includes(marker)) fail(`shared grammar fixture is missing ${marker}`);
}
if (!limitationsText.includes('**Supported** product keywords') ||
    !readmeText.includes('shipped product keywords')) {
    fail('extension documentation is missing the shipped keyword contract');
}

const artifactBin = process.argv[2] ? path.resolve(process.argv[2], 'bin') : path.join(repoRoot, 'zig-out', 'bin');
const { VJParser } = require('../server/dist/parser.js');
for (const sourcePath of [fixturePath, path.join(repoRoot, matrix.fixture)]) {
    const result = new VJParser().parse(fs.readFileSync(sourcePath, 'utf8'));
    if (result.errors.length) fail(`TypeScript grammar rejected ${sourcePath}: ${JSON.stringify(result.errors)}`);
}
const formatter = process.env.VJFMT || path.join(artifactBin, 'vjfmt');
if (!fs.existsSync(formatter)) fail(`vjfmt not found at ${formatter}`);
const vjls = path.join(artifactBin, 'vjls');
if (!fs.existsSync(vjls)) fail(`vjls not found at ${vjls}`);

const tempDir = fs.mkdtempSync(path.join(os.tmpdir(), 'vj-native-grammar-'));
for (const sourcePath of [fixturePath, path.join(repoRoot, matrix.fixture)]) {
    const formattedPath = path.join(tempDir, path.basename(sourcePath));
    fs.copyFileSync(sourcePath, formattedPath);
    cp.execFileSync(formatter, [formattedPath], { cwd: repoRoot, stdio: 'pipe' });
    const formatted = fs.readFileSync(formattedPath, 'utf8');
    if (formatted.includes('import * as') || formatted.includes('import name from')) {
        fail(`formatter emitted a retired import form for ${sourcePath}`);
    }
}

cp.execFileSync('python3', [
    'scripts/tests/editor/test_vjls_lsp_corpus.py',
    vjls,
    '--allow-diagnostics',
    fixturePath,
    path.join(repoRoot, matrix.fixture),
], { cwd: repoRoot, stdio: 'inherit' });
cp.execFileSync('python3', [
    'scripts/checks/editor/check_vjls_native_diagnostic_parity.py',
    vjls,
    path.join(artifactBin, 'vj'),
], { cwd: repoRoot, stdio: 'inherit' });

const coveredTasks = matrix.auditTasks.filter(task => task.status === 'covered').length;
const naTasks = matrix.auditTasks.filter(task => task.status === 'not-applicable').length;
const partialTasks = matrix.auditTasks.filter(task => task.status === 'partial').length;
console.log(`Native VJ grammar contract: ${matrix.auditTasks.length}/45 audit tasks mapped (${coveredTasks} covered, ${naTasks} N/A, ${partialTasks} partial), ${matrix.rows.length} feature rows`);
