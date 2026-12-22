#!/usr/bin/env node

const fs = require('fs');
const path = require('path');

const repoRoot = path.resolve(__dirname, '../../..');
const serverRoot = path.join(repoRoot, 'vscode-vj', 'server', 'dist');
const { VJParser } = require(path.join(serverRoot, 'parser.js'));
const { VJDiagnostics } = require(path.join(serverRoot, 'diagnostics.js'));
const { VJSymbolTable } = require(path.join(serverRoot, 'symbols.js'));

function collectWorkflowNodes(node, result = []) {
    if (!node || typeof node !== 'object') return result;
    if (node.type === 'WorkflowBlock') result.push(node);
    for (const child of node.children || []) collectWorkflowNodes(child, result);
    return result;
}

const fixturePath = path.join(repoRoot, 'tests', 'workflow', 'workflowMapReduceInput.vj');
const source = fs.readFileSync(fixturePath, 'utf8');
const parsed = new VJParser().parse(source);
if (parsed.errors.length !== 0) {
    throw new Error(`fixture parse errors: ${JSON.stringify(parsed.errors)}`);
}

const workflows = collectWorkflowNodes(parsed.ast);
const map = workflows.find(node => node.name === 'map');
const reduce = workflows.find(node => node.name === 'reduce');
if (!map || map.workflowItemName !== 'item' || map.workflowCollectionName !== 'records' ||
    map.workflowResultName !== 'normalized') {
    throw new Error(`map metadata mismatch: ${JSON.stringify(map)}`);
}
if (!reduce || reduce.workflowCollectionName !== 'normalized' ||
    reduce.workflowReducerName !== 'mergeValues' || reduce.workflowResultName !== 'merged') {
    throw new Error(`reduce metadata mismatch: ${JSON.stringify(reduce)}`);
}

const diagnostics = new VJDiagnostics().analyze(
    parsed,
    new VJSymbolTable(),
    ['normalize', 'mergeValues', 'records']
);
const bindingErrors = diagnostics.filter(d => /item|normalized|merged/.test(d.message));
if (bindingErrors.length !== 0) {
    throw new Error(`workflow binding diagnostics: ${JSON.stringify(bindingErrors)}`);
}

const malformed = [
    'func release() {\n  parallelFor item in records:\n    process(item)\n}',
    'func release() {\n  map item in records as normalized extra:\n    normalize(item)\n}',
    'func release() {\n  map item in records as normalized limit 0:\n    normalize(item)\n}'
];
for (const candidate of malformed) {
    if (new VJParser().parse(candidate).errors.length === 0) {
        throw new Error(`malformed workflow header accepted: ${candidate}`);
    }
}

console.log('typescript workflow fanout: PASS');
