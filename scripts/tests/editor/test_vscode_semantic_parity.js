#!/usr/bin/env node
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { VJParser } = require('../../../vscode-vj/server/dist/parser');
const { VJDiagnostics } = require('../../../vscode-vj/server/dist/diagnostics');
const { VJSymbolTable } = require('../../../vscode-vj/server/dist/symbols');

const root = path.resolve(__dirname, '../../..');
function codes(source) {
    const parsed = new VJParser().parse(source);
    assert.deepEqual(parsed.errors.filter(error => error.severity === 'error'), []);
    const symbols = new VJSymbolTable();
    symbols.buildFromAST(parsed.ast);
    return new VJDiagnostics().analyze(parsed, symbols).map(diagnostic => diagnostic.code);
}
function has(source, code) { assert.ok(codes(source).includes(code), `${code}: ${source}`); }
function lacks(source, code) { assert.ok(!codes(source).includes(code), `${code}: ${source}`); }

function diagnostics(source) {
    const parsed = new VJParser().parse(source);
    assert.deepEqual(parsed.errors.filter(error => error.severity === 'error'), []);
    const symbols = new VJSymbolTable();
    symbols.buildFromAST(parsed.ast);
    return new VJDiagnostics(1000).analyze(parsed, symbols);
}

for (const source of [
    'func noOp<T>() -> void {}',
    'func noOp<T>() {}',
    'func fail() -> int { throw "failure"; }',
]) lacks(source, 'missing-return');
has('func value(flag: bool) -> int { if flag { return 1; } }', 'missing-return');
has('func main() -> int { func nested() -> int { return 1; } }', 'missing-return');
lacks('func value() -> int { try { return 1; } finally { let done = true; } }',
    'missing-return');

lacks('func greet(value: int = 1) {} func main() { greet(); }', 'wrong-arg-count');
const overloads = fs.readFileSync(path.join(root, 'tests/misc/testNamedOverloads.vj'), 'utf8');
lacks(overloads, 'duplicate-function');
lacks(overloads, 'wrong-arg-count');
has('func f(value: int) {} func main() { f(); }', 'wrong-arg-count');
has('struct Router { func route(self: Router, value: int) {} }\n' +
    'func main() { let router = Router {}; router.route(); }', 'wrong-arg-count');
lacks('struct Router { func route(self: Router, value: int) {} }\n' +
    'func main() { let router = Router {}; router.route(1); }', 'wrong-arg-count');

has('func main() { const x = 1; x = 2; }', 'assign-to-const');
lacks('func main() { mut x = 1; x = 2; }', 'assign-to-const');
lacks('const value = 1; func main() { let mut value = 2; value = 3; }', 'assign-to-const');
has('func main() { let a: any = 1; let mut x: int = 0; x = a; }', 'hard-any-assign');
has('func consume(value: int) {} func first() { let local = 1; }\n' +
    'func second() { consume(local); }', 'undefined-variable');
lacks('func outer() { let local = 1; func inner() { assert(local == 1, "ok"); } }',
    'undefined-variable');

for (const name of ['print', 'println', 'eprint', 'eprintln', 'flush', 'clear', 'readln', 'len', 'str']) {
    has(`func main() { ${name}(); }`, 'undefined-variable');
}
has('func main() { assert(true); }', 'wrong-arg-count');
lacks('func main() { assert(true, "ok"); }', 'wrong-arg-count');
lacks('import { println } from "std.io"; func main() { println("ok"); }',
    'undefined-variable');

for (const name of ['application', 'response', 'dispatch', 'files', 'server', 'views']) {
    const source = fs.readFileSync(
        path.join(root, `vj_packages/backendBoot/src/${name}.vj`), 'utf8');
    const errors = diagnostics(source).filter(diagnostic => diagnostic.severity === 1);
    assert.deepEqual(errors, [], `backendBoot ${name} must have no editor errors`);
}
console.log('VS Code semantic parity: PASS');
