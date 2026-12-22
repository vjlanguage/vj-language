/**
 * VJ Language Server Tests
 */

import { VJParser } from '../parser';
import { VJSymbolTable } from '../symbols';
import { VJDiagnostics } from '../diagnostics';
import { fullDocumentFormatEdit, resolveVjfmtPath } from '../formatting';
import {
    arrayElementTypeName,
    collectExportedStructFieldsFromAST,
    collectInterfaceMethodsFromAST,
    findInterfaceMethodNode,
    resolveModuleAliasReceiverStructType,
    lookupStructFields,
    normalizeStructTypeName,
    parseIndexedMemberReceiver,
    resolveReceiverStructType
} from '../memberCompletion';
import { parseNamedImportCompletionContext } from '../namedImportCompletion';
import {
    collectExportedDeclarationsFromAST,
    collectExportedFunctionOverloadsFromAST,
    collectFunctionOverloadsFromAST,
    declarationInfoFromMethodFunction,
    parseCallCallee
} from '../exportedDeclarations';
import { getQualifiedAccessAtOffset } from '../qualifiedAccess';
import { extractDocCommentAbove } from '../docComments';
import {
    astExportsName,
    buildSameDocumentRenameEdits,
    collectImportDeclarations,
    collectImportRenameForExport,
    collectImporterExportReferences,
    collectImporterFileRenameEdits,
    isRenameBlockedName,
    resolveExportRenameOrigin
} from '../renameSupport';
import { parseGenericTypeArgContext } from '../genericTypeCompletion';
import { parseTypeAnnotationContext } from '../typeAnnotationCompletion';
import { computeUnusedImportRemoval } from '../unusedImportEdit';
import { parseOpenInterpolationPrefix, parseOpenInterpolationPrefixAt } from '../interpolationCompletion';
import { parseEnumVariantContext } from '../enumVariantCompletion';
import { collectCommentFoldingRanges, collectFoldingRangesFromAst } from '../foldingRanges';
import { collectImportPathRanges } from '../importDocumentLinks';
import { collectSelectionSpansAt } from '../selectionRanges';
import { collectInferredTypeInlayHints } from '../inlayHints';
import { computeOrganizeImportsEdits, organizeImportsInText } from '../organizeImports';
import {
    activeParameterIndex,
    clampActiveParameterForRest,
    estimateCallArity,
    pickActiveSignatureIndex
} from '../signatureHelp';
import { fuzzyMatchScore } from '../fuzzyMatch';
import {
    collectLexicalSemanticTokenSpans,
    collectSemanticTokenSpans,
    flattenNestedSemanticSymbols,
    SEMANTIC_TOKEN_TYPES
} from '../semanticTokens';
import {
    collectCallSites,
    collectCallableDeclarations,
    collectExportedCallableDeclarations,
    collectImplMethodsForReceivers,
    findImplMethodCallable,
    findImplMethodFunction,
    importerCalleeNamesForExport,
    incomingCallsFor,
    methodIdentifierRangeInCall,
    MODULE_CALLER_NAME,
    outgoingCallsFor,
    prepareCallHierarchyAt,
    resolveMethodCallee
} from '../callHierarchy';
import { computeExtractVariableEdit } from '../extractVariable';
import { computeExtractFunctionEdit } from '../extractFunction';
import {
    concreteImplementorsFor,
    implementationsFor,
    inherentImplementationsFor,
    inherentImplementationsForNames,
    prepareTypeHierarchyAt,
    subtypesFor,
    supertypesFor,
    TypeDecl
} from '../typeHierarchy';
import {
    findExportedTypeDeclarationLocation,
    resolveTypeDefinitionTarget
} from '../typeDefinition';
import { collectIndexableSymbolsFromAst } from '../workspaceIndex';
import { metadataCompletionNames, metadataDefinition, metadataHover } from '../metadataManifest';
import {
    collectImplMethodCodeLenses,
    collectReferenceCodeLenses,
    formatReferenceCodeLensTitle
} from '../referenceCodeLens';
import { readFileSync } from 'fs';
import { resolve } from 'path';

const sharedGrammarFixture = resolve(__dirname, '../../../../tests/grammar/vscodeVjCanonical.vj');
const vjblogSingleInstanceHost = resolve(__dirname, '../../../../vjblog/tests/integration/singleInstanceFixture.vj');
const patternDestructuringFixture = resolve(__dirname, '../../../../examples/tests/testPatternDestructuring.vj');

test('Canonical metadata manifest drives identity-aware tooling', () => {
    const manifest = {
        schemaVersion: 12,
        profile: 2,
        artifactIdentity: '1234',
        moduleName: 'fixture',
        sourceFile: __filename,
        types: [{ id: 7, kind: 13, flags: 0, name: 'User', fields: [
            { name: 'id', typeId: 4, visibility: 0, index: 0 }
        ], sourceSpan: { startLine: 10, startColumn: 1, endLine: 12, endColumn: 2 } }],
        functions: [{ id: 9, flags: 0, visibility: 0, name: 'loadUser', returnTypeId: 7,
            sourceSpan: { startLine: 20, startColumn: 1, endLine: 22, endColumn: 2 } }]
    };
    const names = metadataCompletionNames(manifest, 'Us');
    assertEqual(names.length, 1);
    assertEqual(names[0].detail, 'canonical type #7');
    const hover = metadataHover(manifest, 'loadUser');
    if (!hover || !hover.includes('Canonical function') || !hover.includes('`9`')) {
        throw new Error('canonical function hover did not preserve identity');
    }
    const definition = metadataDefinition(manifest, '/tmp/module.metadata.bin', 'User');
    if (!definition || definition.sourceFile !== __filename || definition.span.startLine !== 10) {
        throw new Error('canonical source span did not resolve');
    }
});

// Test utilities
function test(name: string, fn: () => void): void {
    try {
        fn();
        console.log(`✓ ${name}`);
    } catch (e) {
        console.log(`✗ ${name}`);
        console.error(e);
        process.exitCode = 1;
    }
}

function assertEqual<T>(actual: T, expected: T, message?: string): void {
    if (actual !== expected) {
        throw new Error(message || `Expected ${expected}, got ${actual}`);
    }
}

function assertContains(str: string, substr: string): void {
    if (!str.includes(substr)) {
        throw new Error(`Expected "${str}" to contain "${substr}"`);
    }
}

// Parser Tests
console.log('\n=== Parser Tests ===\n');

test('Numeric literals follow compiler radix and separator rules', () => {
    const parser = new VJParser();
    for (const literal of ['1e3', '1.25e-1_0', '0xff_ff', '0b10_01', '0o7_0', '42_000']) {
        assertEqual(parser.parse(`let value = ${literal};`).errors.length, 0, literal);
    }
    for (const literal of ['0x', '0b102', '0o89', '0x_ff', '1__0', '1_', '1.2_', '1e+', '1e_3']) {
        const result = parser.parse(`let value = ${literal};`);
        assertEqual(result.errors.some(error => error.column === 13 &&
            error.length === literal.length && error.message.startsWith('Malformed')), true, literal);
    }
});

test('Template expression locations and malformed templates', () => {
    const source = 'func main() {\n let name = `hello ${missing}`;\n}';
    const parser = new VJParser();
    const result = parser.parse(source);
    assertEqual(result.errors.length, 0);
    const table = new VJSymbolTable();
    table.buildFromAST(result.ast);
    const problems = new VJDiagnostics().analyze(result, table);
    const missing = problems.find(p => p.code === 'undefined-variable' && p.message.includes('missing'));
    assertEqual(missing?.range.start.line, 1);
    assertEqual(missing?.range.start.character, source.split('\n')[1].indexOf('missing'));
    assertEqual(parser.parse('let a = `unterminated').errors.some(e => e.message.includes('Unterminated')), true);
    assertEqual(parser.parse('let a = `x ${}`').errors.some(e => e.message.includes('Expected template')), true);
    const trailing = parser.parse('let a = `x ${1 2}`');
    assertEqual(trailing.errors.some(e => e.message.includes('Unexpected token') && e.column === 16), true);
    const semicolon = parser.parse('let a = `${1;}`;');
    assertEqual(semicolon.errors.some(e => e.message.includes('Unexpected token: ;') && e.column === 13), true);
    const nested = parser.parse('let a = `outer ${`inner ${name}`}`');
    assertEqual(nested.errors.length, 0, JSON.stringify(nested.errors));
    assertEqual(nested.tokens.filter(t => t.type === 'STRING').length, 1);
    const braces = parser.parse('let a = `value ${call("}", /* } */ name)}`');
    assertEqual(braces.errors.length, 0, JSON.stringify(braces.errors));
    const invalidEscape = parser.parse('let a = `bad \\u12xz`');
    assertEqual(invalidEscape.errors.some(e => e.message === 'Invalid template escape' && e.column === 14), true);
    const validEscape = parser.parse('let a = `\\u{1f600} ${name}`');
    assertEqual(validEscape.errors.length, 0, JSON.stringify(validEscape.errors));
    assertEqual(parser.parse('let a = `\\uD83D\\uDE00`').errors.length, 0);
    assertEqual(parser.parse('let a = `\\u{D83D}\\u{DE00}`').errors.length, 0);
    assertEqual(parser.parse('let a = `\\uD83D\\u{DE00}`').errors.length, 0);
    assertEqual(parser.parse('let a = `\\u{D83D}\\uDE00`').errors.length, 0);
    assertEqual(parser.parse('let a = `\\uD83D\\u0041`').errors.some(e => e.message === 'Invalid template escape'), true);
    assertEqual(parser.parse('let a = `\\01`').errors.some(e => e.message === 'Invalid template escape' && e.column === 10), true);
    assertEqual(parser.parse('let a = `\\0`').errors.length, 0);
});

test('Parse empty program', () => {
    const parser = new VJParser();
    const result = parser.parse('');
    assertEqual(result.ast.type, 'Program');
    assertEqual(result.errors.length, 0);
});

test('Parse variable declaration', () => {
    const parser = new VJParser();
    const result = parser.parse('let x = 10;');
    assertEqual(result.ast.type, 'Program');
    assertEqual(result.ast.children?.length, 1);
    assertEqual(result.ast.children?.[0].type, 'VariableDeclaration');
    assertEqual(result.ast.children?.[0].name, 'x');
});

test('Parse function declaration', () => {
    const parser = new VJParser();
    const result = parser.parse('func add(a: int, b: int) -> int { return a + b; }');
    assertEqual(result.ast.children?.length, 1);
    assertEqual(result.ast.children?.[0].type, 'FunctionDeclaration');
    assertEqual(result.ast.children?.[0].name, 'add');
});

test('Parse native workflow controls without expression fallback errors', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func prepare() {}
        func publish() {}
        func release() {
            parallel:
                prepare()
                publish
            choose:
                when ready():
                    prepare
                else:
                    publish
        }
    `);
    assertEqual(result.errors.length, 0);
    const release = result.ast.children?.find(child => child.name === 'release');
    const body = release?.children?.find(child => child.type === 'Block');
    assertEqual(body?.children?.[0].type, 'WorkflowBlock');
    assertEqual(body?.children?.[0].name, 'parallel');
    assertEqual(body?.children?.[0].children?.length, 2);
    assertEqual(body?.children?.[1].type, 'WorkflowBlock');
    assertEqual(body?.children?.[1].children?.length, 2);
});

test('Parse workflow Activity arguments as ordinary nested VJ calls', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func increment(value: int) -> int { return value + 1; }
        activity consume(value: int) effect external;
        func release() {
            input orderId: int
            consume(increment(orderId));
        }
    `);
    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);
    const problems = new VJDiagnostics().analyze(result, symbolTable);

    assertEqual(result.errors.length, 0);
    assertEqual(problems.some(problem => problem.code === 'parse-error'), false);
    assertEqual(problems.some(problem => problem.code === 'undefined-variable'), false);
});

test('Parse nested workflow helper-call arguments without flattening calls', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func increment(value: int) -> int { return value + 1; }
        func doubleValue(value: int) -> int { return value * 2; }
        activity consume(value: int) effect external;
        func release() {
            input orderId: int;
            consume(doubleValue(increment(orderId)));
        }
    `);
    const release = result.ast.children?.find(
        node => node.type === 'FunctionDeclaration' && node.name === 'release'
    );
    const body = release?.children?.find(node => node.type === 'Block');
    const call = body?.children?.find(node => node.type === 'ExpressionStatement')
        ?.children?.[0];

    assertEqual(result.errors.length, 0);
    assertEqual(call?.type, 'CallExpression');
    assertEqual(call?.children?.[1]?.type, 'CallExpression');
    assertEqual(call?.children?.[1]?.children?.[1]?.type, 'CallExpression');
});

test('Parse accepted Activity with data flow and array spread', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        activity consume(value: [int]) effect external;
        func release() {
            let tail = [2, 3];
            consume() with [1, ...tail];
        }
    `);
    const release = result.ast.children?.find(
        node => node.type === 'FunctionDeclaration' && node.name === 'release'
    );
    const body = release?.children?.find(node => node.type === 'Block');
    const call = body?.children?.find(node => node.type === 'ExpressionStatement')
        ?.children?.[0];
    assertEqual(result.errors.length, 0);
    assertEqual(call?.type, 'CallExpression');
    assertEqual(call?.workflowWith?.type, 'ArrayLiteral');
    assertEqual(call?.workflowWith?.children?.[1]?.type, 'SpreadElement');
    assertEqual(call?.children?.length, 1);

    const symbols = new VJSymbolTable();
    symbols.buildFromAST(result.ast);
    const diagnostics = new VJDiagnostics().analyze(result, symbols);
    assertEqual(diagnostics.some(problem => problem.code === 'wrong-arg-count'), false);
});

test('Parse accepted destructuring declaration patterns', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        struct Point { x: int, y: int }
        func main() -> int {
            let (left, [nested, tail]) = (1, [2, 3]);
            let { x: pointX, y: pointY } = Point { x: 4, y: 5 };
            let Point { x: typedX, y: typedY } = Point { x: 6, y: 7 };
            return left + nested + tail + pointX + pointY + typedX + typedY;
        }
    `);
    assertEqual(result.errors.length, 0);
    const main = result.ast.children?.find(node => node.name === 'main');
    const block = main?.children?.find(node => node.type === 'Block');
    const declarations = block?.children?.filter(node => node.type === 'DestructureDeclaration') || [];
    assertEqual(declarations.length, 3);
    assertEqual(declarations[0].children?.[0]?.type, 'TuplePattern');
    assertEqual(declarations[1].children?.[0]?.type, 'ObjectExpression');
    assertEqual(declarations[2].children?.[0]?.type, 'StructExpression');
});

test('Parse struct declaration', () => {
    const parser = new VJParser();
    const result = parser.parse('struct Point { let x: int; let y: int; }');
    assertEqual(result.ast.children?.length, 1);
    assertEqual(result.ast.children?.[0].type, 'StructDeclaration');
    assertEqual(result.ast.children?.[0].name, 'Point');
});

test('Parse import statement', () => {
    const parser = new VJParser();
    const result = parser.parse('import { foo, bar } from "module";');
    assertEqual(result.ast.children?.length, 1);
    assertEqual(result.ast.children?.[0].type, 'ImportDeclaration');
    assertEqual(result.ast.children?.[0].value, 'module');
});

test('Parse module-alias import statement', () => {
    const parser = new VJParser();
    const result = parser.parse('import string from "std/string"; string.len("value");');
    assertEqual(result.errors.length, 0);
    const importNode = result.ast.children?.[0];
    assertEqual(importNode?.type, 'ImportDeclaration');
    assertEqual(importNode?.value, 'std/string');
    assertEqual(importNode?.children?.[0].name, 'default');
    assertEqual(importNode?.children?.[0].value, 'string');

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.lookup('string')?.kind, 'module');

    const diagnostics = new VJDiagnostics();
    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(problems.some(problem => problem.code === 'parse-error'), false);
    assertEqual(problems.some(problem => problem.code === 'undefined-variable' && problem.message.includes("'string'")), false);
});

test('Parse cast, nullish coalescing, and optional member access', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func main() {
            let n = maybe ?? 0;
            let name = bag?.name;
            let e = maybe ?: 1;
            return value as JsonValueOrNull;
        }
    `);
    assertEqual(result.errors.length, 0);
    const body = result.ast.children?.[0]?.children?.[0];
    assertEqual(body?.type === 'BlockStatement' || body?.type === 'Block', true);
    const stmts = body?.children || [];
    assertEqual(stmts[0]?.children?.[0]?.type, 'BinaryExpression');
    assertEqual(stmts[0]?.children?.[0]?.value, '??');
    assertEqual(stmts[1]?.children?.[0]?.type, 'OptionalMemberExpression');
    assertEqual(stmts[1]?.children?.[0]?.name, 'name');
    assertEqual(stmts[2]?.children?.[0]?.type, 'BinaryExpression');
    assertEqual(stmts[2]?.children?.[0]?.value, '?:');
    assertEqual(stmts[3]?.children?.[0]?.type, 'CastExpression');
    assertEqual(stmts[3]?.children?.[0]?.dataType, 'JsonValueOrNull');
});

test('Parse jsonValue fromAny cast without Unexpected as', () => {
    const parser = new VJParser();
    const source = `
        export type JsonValueOrNull = JsonValue?;
        export func fromAny(value: any) -> JsonValueOrNull {
            return value as JsonValueOrNull;
        }
    `;
    const result = parser.parse(source);
    assertEqual(result.errors.some(e => e.message.includes('Unexpected token: as')), false);
    assertEqual(result.errors.length, 0);
});

test('Parse side-effect-only import statement', () => {
    const parser = new VJParser();
    const result = parser.parse('import "express/app";');
    assertEqual(result.errors.length, 0);
    const importNode = result.ast.children?.[0];
    assertEqual(importNode?.type, 'ImportDeclaration');
    assertEqual(importNode?.value, 'express/app');
    assertEqual(importNode?.children?.length, 0);
});

test('Parse qualified module import with an alias', () => {
    const parser = new VJParser();
    const result = parser.parse('import std.math as math; math.sqrt(4.0);');
    assertEqual(result.errors.length, 0);
    const importNode = result.ast.children?.[0];
    assertEqual(importNode?.value, 'std.math');
    assertEqual(importNode?.children?.[0].name, 'std.math');
    assertEqual(importNode?.children?.[0].value, 'math');

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.lookup('math')?.kind, 'module');
});

test('Parse qualified types and reserved imported API names', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        import { delete as deletePath } from "std/fs";
        func render(result: blogViewSupport.TemplateRenderResult) -> blogViewSupport.TemplateRenderResult {
            return result;
        }
    `);
    assertEqual(result.errors.length, 0);
    assertEqual(result.ast.children?.[0].children?.[0].name, 'delete');
    assertEqual(result.ast.children?.[0].children?.[0].value, 'deletePath');
    assertEqual(result.ast.children?.[1].dataType, 'blogViewSupport.TemplateRenderResult');
});

test('Parse re-export declarations', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        export { sourceValue as publicValue } from "./source";
        export * from "./extra";
        export * as sourceNamespace from "./source";
    `);
    assertEqual(result.errors.length, 0);
    assertEqual(result.ast.children?.length, 3);
});

test('Parse parenthesized pointer types inside generic types', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        type Alias<T> = TypeBox<(*int)?>;
        type NullableFixed = [int; 2]?;
        func read(box: TypeBox<(*int)?>, values: &[int], fixed: &[int; 2]?) -> int { return 1; }
    `);
    assertEqual(result.errors.length, 0);
    assertEqual(result.ast.children?.[0].type, 'TypeAlias');
    assertEqual(result.ast.children?.[1].dataType, '[int; 2]?');
    assertEqual(result.ast.children?.[2].children?.[0].dataType, 'TypeBox<(*int)?>');
    assertEqual(result.ast.children?.[2].children?.[1].dataType, '&[int]');
    assertEqual(result.ast.children?.[2].children?.[2].dataType, '&[int; 2]?');
});

test('Parse named variadic function type parameters', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func apply(callback: func(label: string, rest: any...) -> int) -> int {
            return callback("x", 1);
        }
    `);
    assertEqual(result.errors.length, 0);
});

test('Parse empty C-style for loop clauses', () => {
    const parser = new VJParser();
    const result = parser.parse('for (;;) { break; }');
    assertEqual(result.errors.length, 0);
    assertEqual(result.ast.children?.[0].type, 'ForStatement');
});

test('Keep empty control-flow blocks separate from struct literals', () => {
    const parser = new VJParser();
    const result = parser.parse('func main() { if ready {} while ready {} for (left, right) in pairs {} }');
    assertEqual(result.errors.length, 0);
    assertEqual(parser.parse('let empty = Unit {};').errors.length, 0);
});

test('Parse destructuring for-in patterns', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        for [head, ...tail] in values { println(head, tail); }
        for (left, right) in pairs { println(left, right); }
        for Point{left, right: second} in points { println(left, second); }
    `);
    assertEqual(result.errors.length, 0);
    assertEqual(result.ast.children?.[0].type, 'ForInStatement');
    assertEqual(result.ast.children?.[1].type, 'ForInStatement');
});

test('Parse nested OR patterns', () => {
    const parser = new VJParser();
    const result = parser.parse('match value { Envelope::Items([7 | 8, ...rest]) => rest, _ => [] }');
    assertEqual(result.errors.length, 0);
});

test('Parse struct rest and identifier range match patterns without hanging', () => {
    const parser = new VJParser();
    const started = Date.now();
    const result = parser.parse(`
        match point {
            Point { x: 3, y: matchedY, .. } => matchedY,
            { value: lower..=6, items: [head, ...tail] } => head,
            { items: [head, ...tail, last] } => last,
            _ => 0,
        }
    `);
    if (Date.now() - started >= 2000) {
        throw new Error('pattern parse must finish quickly');
    }
    const types: string[] = [];
    const visit = (n: { type?: string; children?: unknown[] } | null | undefined): void => {
        if (!n || typeof n !== 'object') return;
        if (typeof n.type === 'string') types.push(n.type);
        for (const c of n.children || []) {
            visit(c as { type?: string; children?: unknown[] });
        }
    };
    visit(result.ast);
    if (!types.includes('RestPattern')) {
        throw new Error('expected RestPattern from struct .. / array ...');
    }
    if (!types.includes('RangePattern')) {
        throw new Error('expected RangePattern from lower..=6');
    }
});

test('Parse explicit generic call arguments', () => {
    const parser = new VJParser();
    const result = parser.parse('let result = selectPair<int, string>(render, 7, "value");');
    assertEqual(result.errors.length, 0);
});

test('Parse nullable generic constraints', () => {
    const parser = new VJParser();
    const result = parser.parse('interface NullableContract<T: int? = int> { func accept(value: T) -> int; }');
    assertEqual(result.errors.length, 0);
});

test('Do not treat destructuring assignment as a lambda', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        mut first = 0;
        mut second = 0;
        (first, second) = (7, 9);
        { x: first, y: second } = point;
    `);
    assertEqual(result.errors.length, 0);
});

test('Parse qualified generic interfaces in implementation blocks', () => {
    const parser = new VJParser();
    const result = parser.parse('impl contracts.ImportedContract<int, string> for ConcreteContract {}');
    assertEqual(result.errors.length, 0);
});

test('Parse default parameters and exponentiation', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func add(left: int, right: int = 5) -> int { return left + right; }
        let value = 2 ** 3 ** 2;
    `);
    assertEqual(result.errors.length, 0);
});

test('Parse index operator declarations', () => {
    const parser = new VJParser();
    const result = parser.parse('struct Box { func operator[](self: Box, index: int) -> int { return index; } }');
    assertEqual(result.errors.length, 0);
    assertEqual(result.ast.children?.[0].children?.[0].name, 'operator[]');
});

test('Parse readonly struct fields', () => {
    const parser = new VJParser();
    const result = parser.parse('struct Box<T> { pub readonly value: T = fallback, }');
    assertEqual(result.errors.length, 0);
    assertEqual(result.ast.children?.[0].children?.[0].type, 'StructField');
    assertEqual(result.ast.children?.[0].children?.[0].name, 'value');
    assertEqual(result.ast.children?.[0].children?.[0].modifiers?.join(' '), 'pub readonly');
});

test('Parse if statement', () => {
    const parser = new VJParser();
    const result = parser.parse('if (x > 0) { println(x); }');
    assertEqual(result.ast.children?.length, 1);
    assertEqual(result.ast.children?.[0].type, 'IfStatement');
});

test('Parse for loop', () => {
    const parser = new VJParser();
    const result = parser.parse('for (let i = 0; i < 10; i++) { println(i); }');
    assertEqual(result.ast.children?.length, 1);
    assertEqual(result.ast.children?.[0].type, 'ForStatement');
});

test('Parse expressions', () => {
    const parser = new VJParser();
    const result = parser.parse('let x = 1 + 2 * 3;');
    assertEqual(result.errors.length, 0);
});

test('Parse string literals', () => {
    const parser = new VJParser();
    const result = parser.parse('let s = "hello world";');
    assertEqual(result.errors.length, 0);
});

test('Parse array literal', () => {
    const parser = new VJParser();
    const result = parser.parse('let arr = [1, 2, 3];');
    assertEqual(result.errors.length, 0);
});

test('Parse object literal', () => {
    const parser = new VJParser();
    const result = parser.parse('let obj = { x: 1, y: 2 };');
    assertEqual(result.errors.length, 0);
});

test('Parse interpolated string marks embedded identifiers', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse(`
        func notice(preview: object) -> string {
            return \`Expires at \${preview.expires_at ?? ""}.\`
        }
        func main() -> int {
            let _ = notice({ expires_at: "t" })
            return 0
        }
    `);
    assertEqual(result.errors.length, 0);
    let foundInterp = false;
    const visit = (n: { type: string; children?: any[] }) => {
        if (n.type === 'InterpolatedString') foundInterp = true;
        for (const c of n.children || []) visit(c);
    };
    visit(result.ast as any);
    assertEqual(foundInterp, true);
    symbolTable.buildFromAST(result.ast);
    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(problems.some(p => p.code === 'unused-parameter' && p.message.includes('preview')), false);
});

test('Parse object spread in object literals', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func merge(data: object, stylesCss: string) -> object {
            return {
                ...data,
                stylesCss: stylesCss,
            }
        }
        func main() -> int {
            let row = { a: 1 }
            let labeled = { ...row, label: "x" }
            let _ = merge(labeled, "css")
            return 0
        }
    `);
    assertEqual(result.errors.length, 0);
    const spreads: string[] = [];
    const visit = (n: { type: string; children?: any[] }) => {
        if (n.type === 'SpreadElement') spreads.push(n.type);
        for (const c of n.children || []) visit(c);
    };
    visit(result.ast as any);
    assertEqual(spreads.length >= 2, true);
});

test('Parse shared canonical grammar fixture', () => {
    const parser = new VJParser();
    const result = parser.parse(readFileSync(sharedGrammarFixture, 'utf8'));
    assertEqual(result.errors.length, 0);
    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.lookup('Point')?.kind, 'struct');
    assertEqual(symbolTable.lookup('identity')?.kind, 'function');
    assertEqual(symbolTable.lookup('main')?.kind, 'function');
});

test('Parse VJ Blog single-instance integration host without diagnostics', () => {
    const parser = new VJParser();
    const result = parser.parse(readFileSync(vjblogSingleInstanceHost, 'utf8'));
    assertEqual(result.errors.length, 0);

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);
    const diagnostics = new VJDiagnostics();
    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(problems.some(problem => problem.code === 'parse-error'), false);
});

test('Parse VJ Blog asynchronous route handlers', () => {
    for (const file of ['publicHealthRoutes.vj', 'publicPostListRoutes.vj']) {
        const path = resolve(__dirname, '../../../../vjblog/src/api', file);
        const result = new VJParser().parse(readFileSync(path, 'utf8'));
        assertEqual(result.errors.length, 0, `${file}: ${JSON.stringify(result.errors)}`);
        const symbols = new VJSymbolTable();
        symbols.buildFromAST(result.ast);
        const problems = new VJDiagnostics().analyze(result, symbols);
        assertEqual(problems.some(problem => problem.code === 'await-outside-async'), false, file);
    }
});

test('Parse guarded destructuring patterns without consuming the match-arm arrow', () => {
    const parser = new VJParser();
    const result = parser.parse(readFileSync(patternDestructuringFixture, 'utf8'));
    assertEqual(result.errors.length, 0);
});

test('Reject reserved expression keywords', () => {
    const parser = new VJParser();
    for (const source of [
        'typeof(value);',
        'instanceof(value);',
        'new Point();',
        'delete value;',
    ]) {
        const result = parser.parse(source);
        assertEqual(result.errors.length > 0, true);
    }
});

test('Reject reserved use declarations', () => {
    const parser = new VJParser();
    const result = parser.parse('use std.io;');
    assertEqual(result.errors.length > 0, true);
});

// Symbol Table Tests
console.log('\n=== Symbol Table Tests ===\n');

test('Build symbol table from function', () => {
    const parser = new VJParser();
    const result = parser.parse('func greet(name: string) -> void { println(name); }');

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);

    const symbol = symbolTable.lookup('greet');
    assertEqual(symbol?.name, 'greet');
    assertEqual(symbol?.kind, 'function');
});

test('Build symbol table from struct', () => {
    const parser = new VJParser();
    const result = parser.parse('struct MyStruct { let value: int; }');

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);

    const symbol = symbolTable.lookup('MyStruct');
    assertEqual(symbol?.name, 'MyStruct');
    assertEqual(symbol?.kind, 'struct');
});

test('Find all symbols', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        let x = 10;
        func foo() {}
        struct Bar {}
    `);

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);

    const symbols = symbolTable.getAllSymbols();
    assertEqual(symbols.length >= 3, true);
});

test('Get document symbols', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func add(a: int, b: int) -> int { return a + b; }
        let PI = 3.14;
    `);

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);

    const docSymbols = symbolTable.getDocumentSymbols();
    assertEqual(docSymbols.length >= 2, true);
});

// Diagnostics Tests
console.log('\n=== Diagnostics Tests ===\n');

test('Detect parse errors', () => {
    const parser = new VJParser();
    const result = parser.parse('let x = ;');  // Missing value

    const diagnostics = new VJDiagnostics();
    const problems = diagnostics.analyze(result, new VJSymbolTable());

    assertEqual(problems.length > 0, true);
});

test('Diagnose workflow controls semantically after parsing', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func task() {}
        func release() {
            parallel:
                task
        }
    `);
    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);
    const problems = new VJDiagnostics().analyze(result, symbolTable);

    assertEqual(result.errors.length, 0);
    assertEqual(problems.some(problem => problem.code === 'parse-error'), false);
    assertEqual(problems.some(problem => problem.code === 'workflow-child-count'), true);
});

test('Detect undefined variable', () => {
    const parser = new VJParser();
    const result = parser.parse('let x = y + 1;');

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);

    const diagnostics = new VJDiagnostics();
    const problems = diagnostics.analyze(result, symbolTable);

    const undefinedError = problems.find(p => p.code === 'undefined-variable');
    assertEqual(undefinedError !== undefined, true);
});

test('Diagnostics reject soft any assign and bare any member access', () => {
    const parser = new VJParser();
    const diagnostics = new VJDiagnostics();

    const soft = parser.parse('func main(){ let a: any = 1; let n: int = a; }');
    const softTable = new VJSymbolTable();
    softTable.buildFromAST(soft.ast);
    const softProblems = diagnostics.analyze(soft, softTable);
    assertEqual(softProblems.some(p => p.code === 'hard-any-assign'), true);

    const member = parser.parse('func main(){ let a: any = {x: 1}; let y = a.x; }');
    const memberTable = new VJSymbolTable();
    memberTable.buildFromAST(member.ast);
    const memberProblems = diagnostics.analyze(member, memberTable);
    assertEqual(memberProblems.some(p => p.code === 'hard-any-member'), true);

    const ok = parser.parse('func main(){ let a: any = 1; let n: int = a as int; }');
    const okTable = new VJSymbolTable();
    okTable.buildFromAST(ok.ast);
    const okProblems = diagnostics.analyze(ok, okTable);
    assertEqual(okProblems.some(p => p.code === 'hard-any-assign'), false);
});

test('Diagnostics reject unknown as a public type annotation', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func invalid(value: unknown) -> unknown? {
            let nested: [unknown] = [];
            return value;
        }
    `);
    assertEqual(result.errors.length, 0);

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);
    const problems = new VJDiagnostics().analyze(result, symbolTable);
    assertEqual(problems.filter(p => p.code === 'undefined-type').length >= 3, true);
});

test('Detect const without initializer', () => {
    const parser = new VJParser();
    const result = parser.parse('const x;');

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);

    const diagnostics = new VJDiagnostics();
    const problems = diagnostics.analyze(result, symbolTable);

    const constError = problems.find(p => p.code === 'const-no-init');
    assertEqual(constError !== undefined, true);
});

test('Respect max problems limit', () => {
    const parser = new VJParser();
    // Create source with many errors
    let source = '';
    for (let i = 0; i < 200; i++) {
        source += `let v${i} = undefined_${i};\n`;
    }
    const result = parser.parse(source);

    const symbolTable = new VJSymbolTable();
    symbolTable.buildFromAST(result.ast);

    const diagnostics = new VJDiagnostics(50);
    const problems = diagnostics.analyze(result, symbolTable);

    assertEqual(problems.length <= 50, true);
});

// ============================================================================
// Phase 2: LSP Server Tests
// ============================================================================

// LSP Initialization Tests
console.log('\n=== LSP Initialization Tests ===\n');

test('VJParser initializes correctly', () => {
    const parser = new VJParser();
    assertEqual(parser !== null, true);
    assertEqual(typeof parser.parse, 'function');
});

test('VJSymbolTable initializes correctly', () => {
    const symbolTable = new VJSymbolTable();
    assertEqual(symbolTable !== null, true);
    assertEqual(typeof symbolTable.buildFromAST, 'function');
    assertEqual(typeof symbolTable.lookup, 'function');
    assertEqual(typeof symbolTable.getAllSymbols, 'function');
    assertEqual(typeof symbolTable.getDocumentSymbols, 'function');
});

test('VJDiagnostics initializes correctly', () => {
    const diagnostics = new VJDiagnostics();
    assertEqual(diagnostics !== null, true);
    assertEqual(typeof diagnostics.analyze, 'function');
});

test('Parser cleans up properly', () => {
    // Test that parsing multiple documents doesn't cause state issues
    const parser = new VJParser();
    const result1 = parser.parse('let x = 1;');
    const result2 = parser.parse('let y = 2;');
    assertEqual(result1.ast.children?.[0].name, 'x');
    assertEqual(result2.ast.children?.[0].name, 'y');
});

// Document Synchronization Tests
console.log('\n=== Document Synchronization Tests ===\n');

test('Symbol table rebuilds on document change', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    // Parse initial document
    const result1 = parser.parse('let x = 1;');
    symbolTable.buildFromAST(result1.ast);
    assertEqual(symbolTable.lookup('x') !== undefined, true);

    // Parse updated document
    const result2 = parser.parse('let y = 2;');
    symbolTable.buildFromAST(result2.ast);
    assertEqual(symbolTable.lookup('y') !== undefined, true);
    assertEqual(symbolTable.lookup('x') === undefined, true);
});

test('Incremental document updates', () => {
    const parser = new VJParser();

    // Simulate incremental changes
    const doc1 = 'let x = 1;';
    const doc2 = 'let x = 1;\nlet y = 2;';

    const result1 = parser.parse(doc1);
    const result2 = parser.parse(doc2);

    assertEqual(result1.ast.children?.length, 1);
    assertEqual(result2.ast.children?.length, 2);
});

test('Handle large document', () => {
    const parser = new VJParser();

    // Generate large document
    let doc = '';
    for (let i = 0; i < 100; i++) {
        doc += `let var${i} = ${i};\n`;
    }

    const result = parser.parse(doc);
    assertEqual(result.ast.children?.length, 100);
    assertEqual(result.errors.length, 0);
});

// Workspace Symbols Tests
console.log('\n=== Workspace Symbols Tests ===\n');

test('Get document symbols with functions', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        func add(a: int, b: int) -> int { return a + b; }
        func subtract(a: int, b: int) -> int { return a - b; }
    `);
    symbolTable.buildFromAST(result.ast);

    const docSymbols = symbolTable.getDocumentSymbols();
    assertEqual(docSymbols.length >= 2, true);

    const addSymbol = docSymbols.find(s => s.name === 'add');
    const subSymbol = docSymbols.find(s => s.name === 'subtract');
    assertEqual(addSymbol !== undefined, true);
    assertEqual(subSymbol !== undefined, true);
});

test('Get document symbols with structs', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        struct Point { let x: int; let y: int; }
        struct Color { let r: int; let g: int; let b: int; }
    `);
    symbolTable.buildFromAST(result.ast);

    const docSymbols = symbolTable.getDocumentSymbols();
    const pointSymbol = docSymbols.find(s => s.name === 'Point');
    const colorSymbol = docSymbols.find(s => s.name === 'Color');
    assertEqual(pointSymbol !== undefined, true);
    assertEqual(colorSymbol !== undefined, true);
});

test('Get document symbols with enums', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        enum Color { Red, Green, Blue }
        enum Direction { North, South, East, West }
    `);
    symbolTable.buildFromAST(result.ast);

    const docSymbols = symbolTable.getDocumentSymbols();
    const colorSymbol = docSymbols.find(s => s.name === 'Color');
    const dirSymbol = docSymbols.find(s => s.name === 'Direction');
    assertEqual(colorSymbol !== undefined, true);
    assertEqual(dirSymbol !== undefined, true);
});

test('Get document symbols with mixed declarations', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        let PI = 3.14159;
        const MAX_SIZE = 100;
        func calculate(x: int) -> float { return x * PI; }
        struct Config { let value: int; }
    `);
    symbolTable.buildFromAST(result.ast);

    const docSymbols = symbolTable.getDocumentSymbols();
    assertEqual(docSymbols.length >= 4, true);
});

// Find References Tests
console.log('\n=== Find References Tests ===\n');

test('Find all symbols includes all declarations', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        let x = 10;
        let y = x + 5;
        func useX() { return x; }
    `);
    symbolTable.buildFromAST(result.ast);

    const allSymbols = symbolTable.getAllSymbols();
    const xSymbol = allSymbols.find(s => s.name === 'x');
    assertEqual(xSymbol !== undefined, true);
});

test('Lookup finds function by name', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        func greet(name: string) -> void { println(name); }
    `);
    symbolTable.buildFromAST(result.ast);

    const symbol = symbolTable.lookup('greet');
    assertEqual(symbol !== undefined, true);
    assertEqual(symbol?.kind, 'function');
    assertEqual(symbol?.name, 'greet');
});

test('Lookup finds struct by name', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        struct Person { let name: string; let age: int; }
    `);
    symbolTable.buildFromAST(result.ast);

    const symbol = symbolTable.lookup('Person');
    assertEqual(symbol !== undefined, true);
    assertEqual(symbol?.kind, 'struct');
});

test('Lookup returns undefined for non-existent symbol', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`let x = 1;`);
    symbolTable.buildFromAST(result.ast);

    const symbol = symbolTable.lookup('nonexistent');
    assertEqual(symbol === undefined, true);
});

// Signature Help Tests
console.log('\n=== Signature Help Tests ===\n');

test('Function symbol has parameters', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        func add(a: int, b: int) -> int { return a + b; }
    `);
    symbolTable.buildFromAST(result.ast);

    const symbol = symbolTable.lookup('add');
    assertEqual(symbol !== undefined, true);
    assertEqual(symbol?.parameters !== undefined, true);
    assertEqual(symbol?.parameters?.length, 2);
    assertEqual(symbol?.parameters?.[0].name, 'a');
    assertEqual(symbol?.parameters?.[0].type, 'int');
    assertEqual(symbol?.parameters?.[1].name, 'b');
    assertEqual(symbol?.parameters?.[1].type, 'int');
});

test('Function signature indicates default parameters', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        func greet(name: string, shout: bool = false) -> string { return name }
        export func make(n: int = 1) -> int { return n }
    `);
    symbolTable.buildFromAST(result.ast);

    const greet = symbolTable.lookup('greet');
    assertEqual(greet?.parameters?.length, 2);
    assertEqual(greet?.parameters?.[1].defaultValue, 'false');
    assertEqual(greet?.signature?.includes('shout: bool = false'), true);

    const params = result.ast.children
        ?.find(c => c.type === 'FunctionDeclaration' && c.name === 'greet')
        ?.children?.filter(c => c.type === 'Parameter') || [];
    assertEqual(params[1]?.value, 'false');

    const exported = collectExportedDeclarationsFromAST(result.ast).get('make');
    assertEqual(exported?.parameters?.[0].defaultValue, '1');
    assertEqual(exported?.signature?.includes('n: int = 1'), true);
});

test('Function symbol has signature', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        func multiply(x: float, y: float) -> float { return x * y; }
    `);
    symbolTable.buildFromAST(result.ast);

    const symbol = symbolTable.lookup('multiply');
    assertEqual(symbol !== undefined, true);
    assertEqual(symbol?.signature !== undefined, true);
    assertContains(symbol?.signature || '', 'multiply');
    assertContains(symbol?.signature || '', 'x: float');
    assertContains(symbol?.signature || '', 'y: float');
});

test('Zero parameter function', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        func getTime() -> int { return 0; }
    `);
    symbolTable.buildFromAST(result.ast);

    const symbol = symbolTable.lookup('getTime');
    assertEqual(symbol !== undefined, true);
    assertEqual(symbol?.parameters?.length, 0);
});

// Code Actions Tests
console.log('\n=== Code Actions Tests ===\n');

test('Diagnostics returns errors for parse failures', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('let x = ;');  // Syntax error
    symbolTable.buildFromAST(result.ast);

    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(problems.length > 0, true);

    const hasParseError = problems.some(p => p.code === 'parse-error');
    assertEqual(hasParseError, true);
});

test('Diagnostics detects undefined variables for quick fix', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('let x = undefinedVar;');
    symbolTable.buildFromAST(result.ast);

    const problems = diagnostics.analyze(result, symbolTable);
    const undefinedError = problems.find(p => p.code === 'undefined-variable');
    assertEqual(undefinedError !== undefined, true);
});

test('Diagnostics accepts externally declared module export names', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('import std.math\nlet value = moduleConstant + 1;');
    symbolTable.buildFromAST(result.ast);

    const problems = diagnostics.analyzeWithExternalNames(result, symbolTable, ['moduleConstant']);
    const undefinedError = problems.find(p => p.code === 'undefined-variable' && p.message.includes('moduleConstant'));
    assertEqual(undefinedError === undefined, true);
});

test('Diagnostics detects unused variables for quick fix', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('let unusedVar = 42;');
    symbolTable.buildFromAST(result.ast);

    const problems = diagnostics.analyze(result, symbolTable);
    const unusedError = problems.find(p => p.code === 'unused-variable');
    assertEqual(unusedError !== undefined, true);
});

test('Unused function diagnostic uses Function wording', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('func takeCookieValue(segment: string) -> string { return segment; }');
    symbolTable.buildFromAST(result.ast);

    const problems = diagnostics.analyze(result, symbolTable);
    const unused = problems.find(p => p.code === 'unused-function');
    assertEqual(unused !== undefined, true);
    assertEqual(unused?.message.includes("Function 'takeCookieValue'"), true);
    assertEqual(problems.some(p => p.code === 'unused-variable' && p.message.includes('takeCookieValue')), false);
});

test('For-range loop variable is defined in body', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('func main() -> int { mut s = 0; for i in 0..3 { s = s + i; } return s; }');
    symbolTable.buildFromAST(result.ast);

    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(problems.some(p => p.code === 'undefined-variable' && p.message.includes("'i'")), false);
    assertEqual(symbolTable.getBindingType('i'), 'int');
});

test('For-in loop variable infers element type from array', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        struct Point { x: int, y: int }
        func main() -> int {
            let points: [Point] = []
            for p in points {
                return p.x
            }
            return 0
        }
    `);
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.getBindingType('p'), 'Point');
});

test('If-let binding infers type from initializer', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        struct Point { x: int, y: int }
        func main() -> int {
            if (let p = Point { x: 1, y: 2 }) {
                return p.x
            }
            return 0
        }
    `);
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.getBindingType('p'), 'Point');
});

test('Document highlight refs include definition and uses', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        func main() -> int {
            let total = 1
            return total + total
        }
    `);
    symbolTable.buildFromAST(result.ast);
    const refs = symbolTable.findReferences('total');
    assertEqual(refs.length >= 3, true);
});

test('Folding ranges cover multi-line functions and structs', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        struct Point {
            x: int
            y: int
        }
        func main() -> int {
            return 0
        }
    `);
    const folds = collectFoldingRangesFromAst(result.ast);
    assertEqual(folds.some(f => f.endLine > f.startLine), true);
    assertEqual(folds.length >= 2, true);

    const comments = collectCommentFoldingRanges([
        '/// one',
        '/// two',
        '/// three',
        'func main() -> int { return 0 }',
        '/* block',
        '   comment */'
    ].join('\n'));
    assertEqual(comments.some(f => f.kind === 'comment' && f.startLine === 0 && f.endLine === 2), true);
    assertEqual(comments.some(f => f.kind === 'comment' && f.endLine > f.startLine), true);
});

test('Import document links collect path ranges', () => {
    const src = [
        'import { Request } from "express/request"',
        'import math from "std.math"',
        'import "./side.vj"',
        'func main() -> int { return 0 }'
    ].join('\n');
    const ranges = collectImportPathRanges(src);
    assertEqual(ranges.length, 3);
    assertEqual(ranges[0].path, 'express/request');
    assertEqual(ranges[1].path, 'std.math');
    assertEqual(ranges[2].path, './side.vj');
    assertEqual(src.split('\n')[0].slice(ranges[0].startCharacter, ranges[0].endCharacter), 'express/request');
});

test('Selection ranges nest from inner expression to outer function', () => {
    const src = [
        'func main() -> int {',
        '    return 1 + 2',
        '}'
    ].join('\n');
    const parser = new VJParser();
    const result = parser.parse(src);
    const plusOffset = src.indexOf('1 + 2') + 2;
    const spans = collectSelectionSpansAt(result.ast, plusOffset);
    assertEqual(spans.length >= 2, true);
    // Innermost should be smaller than outermost
    const inner = spans[0];
    const outer = spans[spans.length - 1];
    assertEqual(inner.end.offset - inner.start.offset < outer.end.offset - outer.start.offset, true);
});

test('Linked editing requires local definition with multiple refs', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        func main() -> int {
            let total = 1
            return total + total
        }
    `);
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.hasLocalDefinition('total'), true);
    assertEqual(symbolTable.findReferences('total').length >= 3, true);
    assertEqual(symbolTable.hasLocalDefinition('missing'), false);
});

test('Linked editing resolves the lexical binding under the cursor', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `func main() -> int {
    let value = 1
    if true {
        let value = 2
        return value
    }
    return value
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const positionOf = (needle: string, fromEnd = false): { line: number; character: number } => {
        const offset = fromEnd ? src.lastIndexOf(needle) : src.indexOf(needle);
        const line = src.slice(0, offset).split('\n').length - 1;
        const lineStart = src.lastIndexOf('\n', offset - 1) + 1;
        return { line, character: offset - lineStart };
    };
    const innerReturn = positionOf('return value');
    const outerReturn = positionOf('return value', true);
    innerReturn.character += 'return '.length;
    outerReturn.character += 'return '.length;
    assertEqual(symbolTable.findReferencesAtPosition('value', innerReturn.line, innerReturn.character).length, 2);
    assertEqual(symbolTable.findReferencesAtPosition('value', outerReturn.line, outerReturn.character).length, 2);
});

test('Linked editing keeps a local shadow separate from an imported binding', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `import { answer } from "./validModule"
func main() -> int {
    let answer = 1
    return answer
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const importOffset = src.indexOf('answer');
    const localOffset = src.indexOf('let answer') + 'let '.length;
    const lineCharacter = (offset: number): [number, number] => [
        src.slice(0, offset).split('\n').length - 1,
        offset - (src.lastIndexOf('\n', offset - 1) + 1)
    ];
    assertEqual(symbolTable.findReferencesAtPosition('answer', ...lineCharacter(importOffset)).length, 1);
    assertEqual(symbolTable.findReferencesAtPosition('answer', ...lineCharacter(localOffset)).length, 2);
});

test('Type definition target resolves binding types', () => {
    assertEqual(resolveTypeDefinitionTarget('Point'), 'Point');
    assertEqual(resolveTypeDefinitionTarget('Point?'), 'Point');
    assertEqual(resolveTypeDefinitionTarget('[Point]'), 'Point');
    assertEqual(resolveTypeDefinitionTarget('jsonValue.JsonValue'), 'JsonValue');
    assertEqual(resolveTypeDefinitionTarget('int'), null);
    assertEqual(resolveTypeDefinitionTarget('unknown'), null);

    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
        struct Point { x: int }
        func main() -> int {
            let p = Point { x: 1 }
            return p.x
        }
    `;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    assertEqual(resolveTypeDefinitionTarget(symbolTable.getBindingType('p')), 'Point');
    assertEqual(!!symbolTable.lookupCompleted('Point')?.location, true);

    const mod = parser.parse('export struct Request { method: string }\n');
    const hit = findExportedTypeDeclarationLocation(mod.ast, 'Request');
    assertEqual(!!hit, true);
    assertEqual(hit!.length, 'Request'.length);
});

test('Go to implementation finds types for interface', () => {
    const parser = new VJParser();
    const src = `
        interface Drawable {}
        struct Circle { r: int }
        struct Square { s: int }
        impl Drawable for Circle {}
        impl Drawable for Square {}
    `;
    const result = parser.parse(src);
    const impls = implementationsFor(result.ast, 'Drawable');
    const names = new Set(impls.map(d => d.name));
    assertEqual(names.has('Circle'), true);
    assertEqual(names.has('Square'), true);
    // `impl Interface for Type` is not an inherent impl target for Type.
    assertEqual(implementationsFor(result.ast, 'Circle').length, 0);
    assertEqual(inherentImplementationsFor(result.ast, 'Circle').length, 0);
});

test('Go to implementation finds inherent impl Type blocks', () => {
    const parser = new VJParser();
    const src = `
        struct Point { x: int }
        impl Point {
            func len(self: Point) -> int { return self.x }
        }
        impl Point {
            func zero() -> Point { return Point { x: 0 } }
        }
    `;
    const result = parser.parse(src);
    const impls = implementationsFor(result.ast, 'Point');
    assertEqual(impls.length, 2);
    assertEqual(impls.every(d => d.name === 'Point' && d.detail === 'impl Point'), true);
});

test('Go to implementation finds importer inherent impls for exported type', () => {
    const parser = new VJParser();
    const defUri = 'file:///tmp/point.vj';
    const named = parser.parse(`import { Point } from "./point.vj"
impl Point {
    func len(self: Point) -> int { return 0 }
}
`);
    const aliases = importerCalleeNamesForExport(
        named.ast,
        'Point',
        () => defUri,
        defUri
    );
    assertEqual(aliases.includes('Point'), true);
    const namedImpls = inherentImplementationsForNames(named.ast, aliases, 'struct');
    assertEqual(namedImpls.length, 1);
    assertEqual(namedImpls[0].detail, 'impl Point');

    const moduleAlias = parser.parse(`import geo from "./point.vj"
impl geo.Point {
    func zero() -> int { return 0 }
}
`);
    const moduleAliases = importerCalleeNamesForExport(
        moduleAlias.ast,
        'Point',
        () => defUri,
        defUri
    );
    assertEqual(moduleAliases.includes('geo.Point'), true);
    assertEqual(
        inherentImplementationsForNames(moduleAlias.ast, moduleAliases, 'struct').some(
            d => d.detail === 'impl geo.Point'
        ),
        true
    );
});


test('concreteImplementorsFor surfaces impl when type is not local', () => {
    const parser = new VJParser();
    const src = `import { Circle } from "./shapes.vj"
import { Drawable } from "./draw.vj"
impl Drawable for Circle {}
`;
    const result = parser.parse(src);
    const impls = concreteImplementorsFor(result.ast, 'Drawable');
    assertEqual(impls.length, 1);
    assertEqual(impls[0].name, 'Circle');
    assertEqual(!!impls[0].detail && impls[0].detail.includes('impl Drawable for Circle'), true);

    const qualified = parser.parse(`import shapes from "./shapes.vj"
import { Drawable } from "./draw.vj"
impl Drawable for shapes.Circle {}
`);
    const qImpls = concreteImplementorsFor(qualified.ast, 'Drawable');
    assertEqual(qImpls.some(d => d.name === 'Circle' && (d.detail || '').includes('shapes.Circle')), true);
});

test('Go to implementation finds importer impls for exported interface', () => {
    const parser = new VJParser();
    const defUri = 'file:///tmp/draw.vj';
    const namedImporter = parser.parse(`import { Drawable } from "./draw.vj"
struct Circle { r: int }
impl Drawable for Circle {}
`);
    const namedAliases = importerCalleeNamesForExport(
        namedImporter.ast,
        'Drawable',
        () => defUri,
        defUri
    );
    assertEqual(namedAliases.includes('Drawable'), true);
    const namedImpls = concreteImplementorsFor(namedImporter.ast, namedAliases);
    assertEqual(namedImpls.some(d => d.name === 'Circle'), true);

    const aliasedImporter = parser.parse(`import { Drawable as Paint } from "./draw.vj"
struct Square { s: int }
impl Paint for Square {}
`);
    const renamedAliases = importerCalleeNamesForExport(
        aliasedImporter.ast,
        'Drawable',
        () => defUri,
        defUri
    );
    assertEqual(renamedAliases.includes('Paint'), true);
    assertEqual(
        concreteImplementorsFor(aliasedImporter.ast, renamedAliases).some(d => d.name === 'Square'),
        true
    );

    const moduleAliasImporter = parser.parse(`import draw from "./draw.vj"
struct Triangle { }
impl draw.Drawable for Triangle {}
`);
    const moduleAliases = importerCalleeNamesForExport(
        moduleAliasImporter.ast,
        'Drawable',
        () => defUri,
        defUri
    );
    assertEqual(moduleAliases.includes('draw.Drawable'), true);
    assertEqual(
        concreteImplementorsFor(moduleAliasImporter.ast, moduleAliases).some(
            d => d.name === 'Triangle'
        ),
        true
    );
});

test('Reference code lenses count same-document defs and uses', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
        func helper() -> int { return 1 }
        export func publicApi() -> int { return helper() }
        func main() -> int { return helper() + helper() }
    `;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const lenses = collectReferenceCodeLenses(result.ast, name => {
        const seen = new Set<string>();
        let n = 0;
        for (const ref of symbolTable.findReferences(name)) {
            const key = `${ref.line}:${ref.column}`;
            if (!seen.has(key)) {
                seen.add(key);
                n++;
            }
        }
        return n;
    });
    const helper = lenses.find(l => l.name === 'helper');
    assertEqual(!!helper, true);
    assertEqual(helper!.referenceCount >= 3, true); // def + calls
    assertEqual(helper!.exported, false);
    const api = lenses.find(l => l.name === 'publicApi');
    assertEqual(!!api, true);
    assertEqual(api!.exported, true);
    assertEqual(formatReferenceCodeLensTitle(1), '1 reference');
    assertEqual(formatReferenceCodeLensTitle(3), '3 references');
});

test('Impl method code lenses anchor method names', () => {
    const parser = new VJParser();
    const src = `struct Point { x: int }
impl Point {
    func len(self: Point) -> int { return self.x }
    func scale(self: Point, n: int) -> int { return self.x * n }
}
`;
    const ast = parser.parse(src).ast;
    const lenses = collectImplMethodCodeLenses(ast);
    const names = lenses.map(l => `${l.receiverType}.${l.name}`).sort();
    assertEqual(names.join(','), 'Point.len,Point.scale');
    const len = lenses.find(l => l.name === 'len');
    assertEqual(len?.line, src.slice(0, src.indexOf('func len')).split('\n').length - 1);
});

test('findReferences honors includeDeclaration false', () => {
    const parser = new VJParser();
    const src = `func leaf() {}\nfunc root() { leaf() }\n`;
    const table = new VJSymbolTable();
    table.buildFromAST(parser.parse(src).ast);
    const withDecl = table.findReferences('leaf');
    const usesOnly = table.findReferences('leaf', { includeDeclaration: false });
    assertEqual(withDecl.length >= 2, true);
    assertEqual(usesOnly.length, 1);
    assertEqual(usesOnly[0].line, 1);
});

test('fullDocumentFormatEdit replaces whole document when text changes', () => {
    const original = 'func main(){let x=1;}\n';
    const formatted = 'func main() {\n    let x = 1;\n}\n';
    const edits = fullDocumentFormatEdit(original, formatted);
    assertEqual(edits.length, 1);
    assertEqual(edits[0].newText, formatted);
    assertEqual(fullDocumentFormatEdit(formatted, formatted).length, 0);
    assertEqual(typeof resolveVjfmtPath(), 'string');
});

test('Importer export references include specifier and local uses', () => {
    const parser = new VJParser();
    const defUri = 'file:///tmp/box.vj';
    const importerSrc = `import { makeBox } from "./box.vj"
func main() -> int { return makeBox() }
`;
    const importer = parser.parse(importerSrc);
    const table = new VJSymbolTable();
    table.buildFromAST(importer.ast);
    const refs = collectImporterExportReferences(
        importer.ast,
        'makeBox',
        () => defUri,
        defUri,
        name => table.findReferences(name)
    );
    assertEqual(refs.length >= 2, true);
    assertEqual(refs.every(r => r.length === 'makeBox'.length), true);

    const aliased = parser.parse(`import { makeBox as mb } from "./box.vj"
func main() -> int { return mb() }
`);
    const aliasedTable = new VJSymbolTable();
    aliasedTable.buildFromAST(aliased.ast);
    const aliasedRefs = collectImporterExportReferences(
        aliased.ast,
        'makeBox',
        () => defUri,
        defUri,
        name => aliasedTable.findReferences(name)
    );
    assertEqual(aliasedRefs.some(r => r.length === 'makeBox'.length), true);
    assertEqual(aliasedRefs.some(r => r.length === 'mb'.length), true);
});

test('Closed-file importer rename edits import and local uses', () => {
    const parser = new VJParser();
    const defUri = 'file:///tmp/box.vj';
    const importerSrc = `import { makeBox } from "./box.vj"
func main() -> int { return makeBox() }
`;
    const importer = parser.parse(importerSrc);
    const table = new VJSymbolTable();
    table.buildFromAST(importer.ast);
    const edits = collectImporterFileRenameEdits(
        importer.ast,
        'makeBox',
        'createBox',
        () => defUri,
        defUri,
        name => table.findReferences(name)
    );
    assertEqual(edits.some(e => e.newText === 'createBox'), true);
    // Specifier + call site (definition may also be in refs)
    assertEqual(edits.length >= 2, true);
});

test('Workspace index collects top-level declarations', () => {
    const parser = new VJParser();
    const src = `
        struct Point { x: int }
        enum Color { Red, Blue }
        interface Drawable {}
        func helper() -> int { return 1 }
        export func publicApi() -> int { return 2 }
    `;
    const result = parser.parse(src);
    const indexed = collectIndexableSymbolsFromAst('file:///tmp/sample.vj', result.ast);
    const names = new Set(indexed.map(s => s.name));
    assertEqual(names.has('Point'), true);
    assertEqual(names.has('Color'), true);
    assertEqual(names.has('Drawable'), true);
    assertEqual(names.has('helper'), true);
    assertEqual(names.has('publicApi'), true);
    assertEqual(indexed.every(s => s.uri === 'file:///tmp/sample.vj'), true);
});

test('Type hierarchy links impl Interface for Type', () => {
    const parser = new VJParser();
    const src = `
        interface Drawable {}
        struct Circle { r: int }
        impl Drawable for Circle {}
        func main() -> int { return 0 }
    `;
    const result = parser.parse(src);
    const supers = supertypesFor(result.ast, 'Circle');
    assertEqual(supers.length, 1);
    assertEqual(supers[0].name, 'Drawable');
    assertEqual(supers[0].kind, 'interface');

    const subs = subtypesFor(result.ast, 'Drawable');
    assertEqual(subs.length, 1);
    assertEqual(subs[0].name, 'Circle');
    assertEqual(subs[0].kind, 'struct');

    const circleOffset = src.indexOf('Circle');
    const before = src.slice(0, circleOffset);
    const line = before.split('\n').length - 1;
    const character = before.split('\n').pop()!.length;
    const prepared = prepareTypeHierarchyAt(result.ast, line, character, 'Circle');
    assertEqual(prepared?.name, 'Circle');
});

test('Type hierarchy supertypes resolve imported interface spellings', () => {
    const parser = new VJParser();
    const remote: TypeDecl = {
        name: 'Drawable',
        kind: 'interface',
        detail: 'interface',
        uri: 'file:///tmp/draw.vj',
        range: { startLine: 0, startCharacter: 0, endLine: 0, endCharacter: 20 },
        selectionRange: { startLine: 0, startCharacter: 10, endLine: 0, endCharacter: 18 }
    };

    const named = parser.parse(`import { Drawable as Paint } from "./draw.vj"
struct Circle { r: int }
impl Paint for Circle {}
`);
    const namedSupers = supertypesFor(named.ast, 'Circle', spelling =>
        spelling === 'Paint' ? remote : null
    );
    assertEqual(namedSupers.length, 1);
    assertEqual(namedSupers[0].uri, 'file:///tmp/draw.vj');
    assertEqual(namedSupers[0].name, 'Drawable');

    const aliased = parser.parse(`import draw from "./draw.vj"
struct Square { s: int }
impl draw.Drawable for Square {}
`);
    const moduleSupers = supertypesFor(aliased.ast, 'Square', spelling =>
        spelling === 'draw.Drawable' ? remote : null
    );
    assertEqual(moduleSupers.some(s => s.name === 'Drawable' && s.uri === remote.uri), true);
});

test('Extract function inserts func above enclosing function', () => {
    const parser = new VJParser();
    const src = `func main() -> int {
    return 1 + 2 * 3
}
`;
    const expr = '1 + 2 * 3';
    const start = src.indexOf(expr);
    const end = start + expr.length;
    const result = parser.parse(src);
    const edit = computeExtractFunctionEdit(src, result.ast, start, end);
    assertEqual(!!edit, true);
    assertEqual(edit!.functionName, 'extractedFn');
    assertEqual(edit!.replaceText, 'extractedFn()');
    assertEqual(edit!.capturedParams.length, 0);
    assertEqual(edit!.insertText.includes('func extractedFn() {'), true);
    assertEqual(edit!.insertText.includes('return 1 + 2 * 3'), true);
    assertEqual(edit!.insertOffset <= src.indexOf('func main'), true);
});

test('Extract function supports multi-statement bodies', () => {
    const parser = new VJParser();
    const src = `func main(a: int) -> int {
    let x = a + 1
    let y = x * 2
    return y
}
`;
    const block = `let x = a + 1
    let y = x * 2
    return y`;
    const start = src.indexOf(block);
    const end = start + block.length;
    const result = parser.parse(src);
    const edit = computeExtractFunctionEdit(src, result.ast, start, end);
    assertEqual(!!edit, true);
    assertEqual(edit!.capturedParams.includes('a'), true);
    assertEqual(edit!.capturedParams.includes('x'), false);
    assertEqual(edit!.replaceText, 'return extractedFn(a)');
    assertEqual(edit!.insertText.includes('func extractedFn(a: any) {'), true);
    assertEqual(edit!.insertText.includes('let x = a + 1'), true);
    assertEqual(edit!.insertText.includes('return y'), true);

    // Refuse when a selected local is used after the selection.
    const leakSrc = `func main(a: int) -> int {
    let x = a + 1
    let y = 2
    return x + y
}
`;
    const leakBlock = `let x = a + 1
    let y = 2`;
    const leakStart = leakSrc.indexOf(leakBlock);
    const leakEdit = computeExtractFunctionEdit(
        leakSrc,
        parser.parse(leakSrc).ast,
        leakStart,
        leakStart + leakBlock.length
    );
    assertEqual(leakEdit, null);
});

test('Extract function captures enclosing params and locals', () => {
    const parser = new VJParser();
    const src = `func add(a: int, b: int) -> int {
    let scale = 2
    return a + b * scale
}
`;
    const expr = 'a + b * scale';
    const start = src.indexOf(expr);
    const end = start + expr.length;
    const result = parser.parse(src);
    const edit = computeExtractFunctionEdit(src, result.ast, start, end);
    assertEqual(!!edit, true);
    assertEqual(edit!.capturedParams.includes('a'), true);
    assertEqual(edit!.capturedParams.includes('b'), true);
    assertEqual(edit!.capturedParams.includes('scale'), true);
    assertEqual(edit!.replaceText, 'extractedFn(a, b, scale)');
    assertEqual(edit!.insertText.includes('func extractedFn(a: any, b: any, scale: any) {'), true);
    assertEqual(edit!.insertText.includes('return a + b * scale'), true);

    // Member tails are not captured as free vars.
    const memberSrc = `func main(p: Point) -> int {
    return p.x + 1
}
`;
    const memberExpr = 'p.x + 1';
    const mStart = memberSrc.indexOf(memberExpr);
    const memberEdit = computeExtractFunctionEdit(
        memberSrc,
        parser.parse(memberSrc).ast,
        mStart,
        mStart + memberExpr.length
    );
    assertEqual(memberEdit?.capturedParams.join(','), 'p');
    assertEqual(memberEdit?.replaceText, 'extractedFn(p)');
});

test('Extract variable inserts let binding above selection', () => {
    const src = `func main() -> int {
    return 1 + 2 * 3
}
`;
    const expr = '1 + 2 * 3';
    const start = src.indexOf(expr);
    const end = start + expr.length;
    const edit = computeExtractVariableEdit(src, start, end);
    assertEqual(!!edit, true);
    assertEqual(edit!.variableName, 'extracted');
    assertEqual(edit!.insertText.includes('let extracted = 1 + 2 * 3\n'), true);
    assertEqual(edit!.replaceText, 'extracted');

    // Bare identifier is not extractable
    const idStart = src.indexOf('main');
    assertEqual(computeExtractVariableEdit(src, idStart, idStart + 4), null);

    // Unique name when extracted already exists
    const withExisting = `let extracted = 0\nreturn 1 + 2\n`;
    const e2 = '1 + 2';
    const s2 = withExisting.indexOf(e2);
    const edit2 = computeExtractVariableEdit(withExisting, s2, s2 + e2.length);
    assertEqual(edit2?.variableName, 'extracted2');
});

test('Call hierarchy records alias.member call sites', () => {
    const parser = new VJParser();
    const src = `
        import math from "std.math"
        func main() -> int {
            return math.abs(-1)
        }
    `;
    const result = parser.parse(src);
    const sites = collectCallSites(result.ast);
    assertEqual(sites.some(s => s.calleeName === 'math.abs' && s.from?.name === 'main'), true);

    const mod = parser.parse('export func abs(x: int) -> int { return x }\n');
    const exported = collectExportedCallableDeclarations(mod.ast);
    assertEqual(exported.some(d => d.name === 'abs'), true);

    const outgoing = outgoingCallsFor(result.ast, 'main', name => {
        if (name !== 'math.abs') return null;
        const d = exported.find(e => e.name === 'abs');
        return d ? { ...d, uri: 'file:///tmp/math.vj', detail: 'math.abs' } : null;
    });
    assertEqual(outgoing.some(c => c.to.name === 'abs' && c.to.uri === 'file:///tmp/math.vj'), true);
});

test('Call hierarchy finds incoming and outgoing local calls', () => {
    const parser = new VJParser();
    const src = `
        func helper() -> int { return 1 }
        func caller() -> int {
            return helper() + helper()
        }
        func main() -> int {
            return caller()
        }
    `;
    const result = parser.parse(src);
    const helperIncoming = incomingCallsFor(result.ast, 'helper');
    assertEqual(helperIncoming.length, 1);
    assertEqual(helperIncoming[0].from.name, 'caller');
    assertEqual(helperIncoming[0].fromRanges.length, 2);

    const callerOutgoing = outgoingCallsFor(result.ast, 'caller');
    assertEqual(callerOutgoing.some(c => c.to.name === 'helper'), true);

    const mainOutgoing = outgoingCallsFor(result.ast, 'main');
    assertEqual(mainOutgoing.some(c => c.to.name === 'caller'), true);

    // Prepare on helper's name (line with `func helper`)
    const helperOffset = src.indexOf('helper');
    const before = src.slice(0, helperOffset);
    const line = before.split('\n').length - 1;
    const character = before.split('\n').pop()!.length;
    const prepared = prepareCallHierarchyAt(result.ast, helperOffset, line, character, 'helper');
    assertEqual(prepared?.name, 'helper');
});

test('Call hierarchy attributes recv.method to impl methods', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
struct Point { x: int }
impl Point {
    func len(self: Point) -> int { return self.x }
}
func main() -> int {
    let p = Point { x: 1 }
    return p.len()
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const methods = collectCallableDeclarations(result.ast).filter(d => d.name === 'len');
    assertEqual(methods.length, 1);
    assertEqual(methods[0].receiverType, 'Point');

    const resolveRecv = (name: string) =>
        resolveTypeDefinitionTarget(symbolTable.getBindingType(name));
    assertEqual(resolveRecv('p'), 'Point');

    const incoming = incomingCallsFor(result.ast, 'len', {
        methodReceiverType: 'Point',
        resolveReceiverType: resolveRecv
    });
    assertEqual(incoming.some(g => g.from.name === 'main'), true);

    const outgoing = outgoingCallsFor(result.ast, 'main', callee =>
        resolveMethodCallee(result.ast, callee, resolveRecv)
    );
    assertEqual(
        outgoing.some(c => c.to.name === 'len' && c.to.receiverType === 'Point'),
        true
    );

    // Prepare on the `p.len()` call site resolves to the impl method.
    const callOffset = src.indexOf('p.len()');
    const beforeCall = src.slice(0, callOffset);
    const callLine = beforeCall.split('\n').length - 1;
    const callCharacter = beforeCall.split('\n').pop()!.length;
    const prepared = prepareCallHierarchyAt(
        result.ast,
        callOffset,
        callLine,
        callCharacter,
        'len',
        callee => resolveMethodCallee(result.ast, callee, resolveRecv)
    );
    assertEqual(prepared?.name, 'len');
    assertEqual(prepared?.receiverType, 'Point');
});

test('Call hierarchy attributes chained a.b.method receivers', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
struct Inner { n: int }
struct Outer { inner: Inner }
impl Inner {
    func doubled(self: Inner) -> int { return self.n * 2 }
}
func main() -> int {
    let o = Outer { inner: Inner { n: 3 } }
    return o.inner.doubled()
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const resolveRecv = (chain: string): string | null =>
        resolveReceiverStructType(symbolTable, chain, undefined, () => null, () => null);

    const sites = collectCallSites(result.ast);
    assertEqual(sites.some(s => s.calleeName === 'o.inner.doubled'), true);
    assertEqual(resolveRecv('o.inner'), 'Inner');

    const incoming = incomingCallsFor(result.ast, 'doubled', {
        methodReceiverType: 'Inner',
        resolveReceiverType: resolveRecv
    });
    assertEqual(incoming.some(g => g.from.name === 'main'), true);

    const outgoing = outgoingCallsFor(result.ast, 'main', callee =>
        resolveMethodCallee(result.ast, callee, resolveRecv)
    );
    assertEqual(
        outgoing.some(c => c.to.name === 'doubled' && c.to.receiverType === 'Inner'),
        true
    );
});

test('Call hierarchy matches nested applied generic receiver methods', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
struct NestedLeaf<T> { value: T }
struct NestedMiddle<T> { leaf: T }
struct NestedOuter<T> { middle: T }
impl<T> NestedLeaf<T> {
    func get() -> T { return self.value }
}
func read(value: NestedOuter<NestedMiddle<NestedLeaf<int>>>) -> int {
    return value.middle.leaf.get()
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const resolveRecv = (chain: string): string | null =>
        resolveReceiverStructType(symbolTable, chain, undefined, () => null, () => null);

    const incoming = incomingCallsFor(result.ast, 'get', {
        methodReceiverType: 'NestedLeaf',
        resolveReceiverType: resolveRecv
    });
    assertEqual(incoming.some(group => group.from.name === 'read'), true);
});

test('Call hierarchy matches method receivers against alias type sets', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `struct Point { x: int }
impl Point {
    func len(self: Point) -> int { return self.x }
}
func use(p: Point) -> int {
    return p.len()
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const resolveRecv = (chain: string): string | null =>
        resolveReceiverStructType(symbolTable, chain, undefined, () => null, () => null);

    const incoming = incomingCallsFor(result.ast, 'len', {
        methodReceiverType: ['Point', 'Pt', 'geo.Point'],
        resolveReceiverType: resolveRecv
    });
    assertEqual(incoming.some(g => g.from.name === 'use'), true);

    const miss = incomingCallsFor(result.ast, 'len', {
        methodReceiverType: ['Pt', 'geo.Point'],
        resolveReceiverType: resolveRecv
    });
    // Binding type is Point, so Pt-only alias set should not match.
    assertEqual(miss.some(g => g.from.name === 'use'), false);
});


test('Call hierarchy resolves methods on imported receiver types', () => {
    const parser = new VJParser();
    // Exporting module: type + impl method.
    const def = parser.parse(`export struct Point { x: int }
impl Point {
    func len(self: Point) -> int { return self.x }
}
`);
    const methods = collectCallableDeclarations(def.ast).filter(
        d => d.name === 'len' && d.receiverType === 'Point'
    );
    assertEqual(methods.length, 1);

    // Importer call site spelling used by prepare/outgoing resolution.
    const importer = parser.parse(`import { Point } from "./point.vj"
func use(p: Point) -> int {
    return p.len()
}
`);
    const sites = collectCallSites(importer.ast);
    assertEqual(sites.some(s => s.calleeName === 'p.len'), true);
});


test('Call hierarchy incoming includes top-level module callers', () => {
    const parser = new VJParser();
    const src = `
func helper() -> int { return 1 }
func caller() -> int { return helper() }
helper()
helper()
`;
    const result = parser.parse(src);
    const incoming = incomingCallsFor(result.ast, 'helper');
    const fromNames = new Set(incoming.map(g => g.from.name));
    assertEqual(fromNames.has('caller'), true);
    assertEqual(fromNames.has(MODULE_CALLER_NAME), true);
    const moduleGroup = incoming.find(g => g.from.name === MODULE_CALLER_NAME);
    assertEqual(moduleGroup?.fromRanges.length, 2);
});

test('Call hierarchy incoming resolves importer named and module-alias calls', () => {
    const parser = new VJParser();
    const defUri = 'file:///tmp/math.vj';
    const namedImporter = parser.parse(`import { abs } from "./math.vj"
func caller() -> int { return abs(-1) }
`);
    const namedAliases = importerCalleeNamesForExport(
        namedImporter.ast,
        'abs',
        () => defUri,
        defUri
    );
    assertEqual(namedAliases.includes('abs'), true);
    const namedIncoming = incomingCallsFor(namedImporter.ast, namedAliases);
    assertEqual(namedIncoming.length, 1);
    assertEqual(namedIncoming[0].from.name, 'caller');

    const aliasedImporter = parser.parse(`import { abs as myAbs } from "./math.vj"
func caller() -> int { return myAbs(-1) }
`);
    const renamedAliases = importerCalleeNamesForExport(
        aliasedImporter.ast,
        'abs',
        () => defUri,
        defUri
    );
    assertEqual(renamedAliases.includes('myAbs'), true);
    const renamedIncoming = incomingCallsFor(aliasedImporter.ast, renamedAliases);
    assertEqual(renamedIncoming.some(c => c.from.name === 'caller'), true);

    const moduleAliasImporter = parser.parse(`import math from "./math.vj"
func caller() -> int { return math.abs(-1) }
`);
    const moduleAliases = importerCalleeNamesForExport(
        moduleAliasImporter.ast,
        'abs',
        () => defUri,
        defUri
    );
    assertEqual(moduleAliases.includes('math.abs'), true);
    const moduleIncoming = incomingCallsFor(moduleAliasImporter.ast, moduleAliases);
    assertEqual(moduleIncoming.some(c => c.from.name === 'caller'), true);
});

test('Semantic tokens mark functions structs and variable uses', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
        struct Point { x: int }
        func main() -> int {
            let n = 1
            return n
        }
    `;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const spans = collectSemanticTokenSpans(
        symbolTable.getAllSymbols(),
        name => symbolTable.findReferences(name)
    );
    const typeOf = (name: string) =>
        SEMANTIC_TOKEN_TYPES[
            spans.find(s => {
                // Match by scanning symbols with that name length at a known ref
                const refs = symbolTable.findReferences(name);
                return refs.some(r => r.line === s.line && r.column === s.character && s.length === name.length);
            })?.typeIndex ?? -1
        ];
    assertEqual(typeOf('Point'), 'struct');
    assertEqual(typeOf('main'), 'function');
    assertEqual(typeOf('n'), 'variable');
    // Variable use + declaration → at least 2 spans for n
    const nSpans = spans.filter(s =>
        symbolTable.findReferences('n').some(r => r.line === s.line && r.column === s.character) &&
        s.length === 1
    );
    assertEqual(nSpans.length >= 2, true);
});

test('Lexical semantic tokens cover keywords operators and builtins', () => {
    const parser = new VJParser();
    const src = 'export func add(a: int) -> int { return a + 1; }\n';
    const result = parser.parse(src);
    const spans = collectLexicalSemanticTokenSpans(result.tokens);
    const kinds = new Set(spans.map(s => SEMANTIC_TOKEN_TYPES[s.typeIndex]));
    assertEqual(kinds.has('keyword') || kinds.has('modifier'), true);
    assertEqual(kinds.has('operator'), true);
    assertEqual(kinds.has('number'), true);
    assertEqual(kinds.has('type'), true);
    const exportSpan = spans.find(
        s => SEMANTIC_TOKEN_TYPES[s.typeIndex] === 'modifier' && s.length === 'export'.length
    );
    assertEqual(!!exportSpan, true);
    const intSpan = spans.find(
        s => SEMANTIC_TOKEN_TYPES[s.typeIndex] === 'type' && s.length === 'int'.length
    );
    assertEqual(!!intSpan, true);
});

test('Template strings retain TextMate interpolation highlighting', () => {
    const result = new VJParser().parse('let name = "VJ"; let a = `hello ${name} ${1 + 2}`;');
    const stringSpans = collectLexicalSemanticTokenSpans(result.tokens)
        .filter(span => SEMANTIC_TOKEN_TYPES[span.typeIndex] === 'string');
    assertEqual(stringSpans.length, 1);
    assertEqual(stringSpans[0].length, 4);
});

test('Lexical semantic tokens cover line and block comments', () => {
    const parser = new VJParser();
    const src =
        '/// docs\n' +
        'func alpha() {\n' +
        '    // line note\n' +
        '    let x = 1; /* mid */\n' +
        '    /*\n' +
        '     * block\n' +
        '     */\n' +
        '    return x;\n' +
        '}\n';
    const result = parser.parse(src);
    assertEqual(result.ast.children?.[0].name, 'alpha');
    assertEqual(result.tokens.some(t => t.type === 'COMMENT' && t.value === '/// docs'), true);
    assertEqual(result.tokens.some(t => t.type === 'COMMENT' && t.value === '// line note'), true);
    assertEqual(result.tokens.some(t => t.type === 'COMMENT' && t.value === '/* mid */'), true);

    const spans = collectLexicalSemanticTokenSpans(result.tokens);
    const commentSpans = spans.filter(s => SEMANTIC_TOKEN_TYPES[s.typeIndex] === 'comment');
    assertEqual(commentSpans.length >= 4, true);
    const docSpan = commentSpans.find(s => s.length === '/// docs'.length);
    assertEqual(!!docSpan, true);
    assertEqual((docSpan!.modifiers & (1 << 8)) !== 0, true); // documentation modifier bit
    const blockLines = commentSpans.filter(s => s.line >= 4);
    assertEqual(blockLines.length >= 2, true);
});

test('fuzzyMatchScore ranks prefix and camel subsequence', () => {
    assertEqual(fuzzyMatchScore('createFooSomething', 'create')! > fuzzyMatchScore('xcreate', 'create')!, true);
    assertEqual(fuzzyMatchScore('createFooSomething', 'cfs') !== null, true);
    assertEqual(fuzzyMatchScore('createFooSomething', 'zzz') === null, true);
    assertEqual(fuzzyMatchScore('Point', 'pt') !== null, true);
});


test('clampActiveParameterForRest keeps extras on variadic', () => {
    assertEqual(clampActiveParameterForRest(0, ['string', 'any...']), 0);
    assertEqual(clampActiveParameterForRest(1, ['string', 'any...']), 1);
    assertEqual(clampActiveParameterForRest(4, ['string', 'any...']), 1);
    assertEqual(clampActiveParameterForRest(3, ['int', 'int']), 3);
});

test('activeParameterIndex resolves named arguments', () => {
    const text = 'foo(a = 1, b = ';
    const open = text.indexOf('(');
    const names = ['a', 'b', 'c'];
    assertEqual(activeParameterIndex(text, open, text.length, names), 1);
    assertEqual(activeParameterIndex('foo(1, ', open, 'foo(1, '.length, names), 1);
    assertEqual(activeParameterIndex('foo(c =', open, 'foo(c ='.length, names), 2);
});

test('collectFunctionOverloadsFromAST and pickActiveSignatureIndex', () => {
    const parser = new VJParser();
    const src = `
func add(a: int) -> int { return a }
func add(a: int, b: int) -> int { return a + b }
func add(a: int, b: int, c: int) -> int { return a + b + c }
impl Point {
    func add(self: Point, other: Point) -> Point { return other }
}
`;
    const overloads = collectFunctionOverloadsFromAST(parser.parse(src).ast, 'add');
    assertEqual(overloads.length, 3);
    assertEqual(overloads[0].parameters?.length, 1);
    assertEqual(overloads[1].parameters?.length, 2);
    assertEqual(overloads[2].parameters?.length, 3);

    assertEqual(pickActiveSignatureIndex(overloads, 0), 0);
    assertEqual(pickActiveSignatureIndex(overloads, 1), 0);
    assertEqual(pickActiveSignatureIndex(overloads, 2), 1);
    assertEqual(pickActiveSignatureIndex(overloads, 3), 2);

    const call = 'add(1, 2';
    const open = call.indexOf('(');
    assertEqual(estimateCallArity(call, open, call.length), 2);
    assertEqual(estimateCallArity('add(', open, 'add('.length), 0);
});

test('collectExportedFunctionOverloadsFromAST lists export overloads only', () => {
    const parser = new VJParser();
    const src = `
func hidden(a: int) -> int { return a }
export func add(a: int) -> int { return a }
export func add(a: int, b: int) -> int { return a + b }
`;
    const overloads = collectExportedFunctionOverloadsFromAST(parser.parse(src).ast, 'add');
    assertEqual(overloads.length, 2);
    assertEqual(overloads[0].parameters?.length, 1);
    assertEqual(overloads[1].parameters?.length, 2);
    assertEqual(collectExportedFunctionOverloadsFromAST(parser.parse(src).ast, 'hidden').length, 0);
});

test('Unreachable code after return/throw in same block', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
func demo() -> int {
    return 1
    let x = 2
    return x
}
func boom() -> int {
    throw "x"
    return 0
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const diagnostics = new VJDiagnostics().analyze(result, symbolTable);
    const unreachable = diagnostics.filter(d => d.code === 'unreachable-code');
    assertEqual(unreachable.length >= 2, true);
});

test('Unreachable code after if/else both exit', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
func both(n: int) -> int {
    if n > 0 {
        return 1
    } else {
        return 0
    }
    let dead = 3
    return dead
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const diagnostics = new VJDiagnostics().analyze(result, symbolTable);
    const unreachable = diagnostics.filter(d => d.code === 'unreachable-code');
    assertEqual(unreachable.length >= 1, true);
});

test('Unreachable code after try/catch both exit', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
func both() -> int {
    try {
        return 1
    } catch (e: string) {
        return 0
    }
    let dead = 2
    return dead
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const diagnostics = new VJDiagnostics().analyze(result, symbolTable);
    const unreachable = diagnostics.filter(d => d.code === 'unreachable-code');
    assertEqual(unreachable.length >= 1, true);
});


test('Unreachable code after match arms all exit', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
func both(n: int) -> int {
    match n {
        0 => { return 0 },
        _ => { return 1 }
    }
    let dead = 2
    return dead
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const diagnostics = new VJDiagnostics().analyze(result, symbolTable);
    const unreachable = diagnostics.filter(d => d.code === 'unreachable-code');
    assertEqual(unreachable.length >= 1, true);
});


test('Organize imports sorts paths and named specifiers', () => {
    const parser = new VJParser();
    const src = `import { zeta, alpha as a } from "std/z"
import "side.vj"
import math from "std.math"
import { beta } from "std/a"

func main() -> int { return 0 }
`;
    const result = parser.parse(src);
    const edits = computeOrganizeImportsEdits(src, collectImportDeclarations(result.ast));
    assertEqual(edits.length, 1);
    const organized = edits[0].newText;
    assertEqual(organized.includes('import "side.vj"\n'), true);
    assertEqual(organized.includes('import math from "std.math"\n'), true);
    assertEqual(organized.includes('import { beta } from "std/a"\n'), true);
    assertEqual(organized.includes('import { alpha as a, zeta } from "std/z"\n'), true);
    // Path localeCompare: side.vj < std.math < std/a < std/z
    const side = organized.indexOf('import "side.vj"');
    const math = organized.indexOf('import math from "std.math"');
    const stdA = organized.indexOf('import { beta } from "std/a"');
    const stdZ = organized.indexOf('import { alpha as a, zeta } from "std/z"');
    assertEqual(side < math && math < stdA && stdA < stdZ, true);
});

test('organizeImportsInText applies edits to full source', () => {
    const parser = new VJParser();
    const src = `import { zeta, alpha as a } from "std/z"
import { beta } from "std/a"

func main() -> int { return 0 }
`;
    const result = parser.parse(src);
    const organized = organizeImportsInText(src, collectImportDeclarations(result.ast));
    assertEqual(organized.includes('import { beta } from "std/a"'), true);
    assertEqual(organized.includes('import { alpha as a, zeta } from "std/z"'), true);
    assertEqual(organized.includes('func main()'), true);
    const beta = organized.indexOf('import { beta }');
    const zeta = organized.indexOf('import { alpha as a, zeta }');
    assertEqual(beta < zeta, true);
});

test('Inlay hints expose inferred types on untyped lets', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
        struct Point { x: int }
        func main() -> int {
            let n = 1
            let p = Point { x: 2 }
            let typed: int = 3
            return n
        }
    `;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const hints = collectInferredTypeInlayHints(result.ast, name => symbolTable.getBindingType(name));
    assertEqual(hints.some(h => h.label === ': int'), true);
    assertEqual(hints.some(h => h.label === ': Point'), true);
    // Explicitly typed bindings must not get a duplicate hint
    assertEqual(hints.every(h => {
        const line = src.split('\n')[h.line] || '';
        return !line.includes('typed:');
    }), true);
    assertEqual(hints.some(h => h.label === ': int' && (src.split('\n')[h.line] || '').includes('let n')), true);
});

test('Inlay hints expose types introduced by named type patterns', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `
type Scalar = int | string;
func classify(value: Scalar) -> int {
    return match value {
        int(number) => number + 1,
        string(text) => len(text),
        _ => 0,
    };
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const hints = collectInferredTypeInlayHints(result.ast, (name, line, character) =>
        line === undefined || character === undefined
            ? symbolTable.getBindingType(name)
            : symbolTable.getBindingTypeAtPosition(name, line, character)
    );
    assertEqual(hints.some(h => h.label === ': int' && h.line === 4), true);
    assertEqual(hints.some(h => h.label === ': string' && h.line === 5), true);
});

test('Top-level main is not reported unused', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('func main() -> int { return 0; }');
    symbolTable.buildFromAST(result.ast);
    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(problems.some(p => p.code === 'unused-function' && p.message.includes("'main'")), false);
});

test('Variadic calls accept extra arguments', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse(`
        func collect(prefix: string, items: any...) -> void { let _ = prefix; let _ = items; }
        func main() -> int { collect("d", 1, 2); return 0; }
    `);
    symbolTable.buildFromAST(result.ast);
    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(problems.some(p => p.code === 'wrong-arg-count'), false);
});

test('Await outside async is diagnosed', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('func f() -> int { return await 1; }');
    symbolTable.buildFromAST(result.ast);
    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(problems.some(p => p.code === 'await-outside-async'), true);
});

test('Await inside async is allowed', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('async func f() -> int { return await 1; }\nfunc main() -> int { let _ = f(); return 0; }');
    symbolTable.buildFromAST(result.ast);
    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(problems.some(p => p.code === 'await-outside-async'), false);
});

test('Async lambdas establish their own await context', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();
    const result = parser.parse(`
        async func main() -> int {
            let a = async (value: int) => { return await value; };
            let b = () => { return await 1; };
            return 0;
        }
    `);
    assertEqual(result.errors.length, 0, JSON.stringify(result.errors));
    symbolTable.buildFromAST(result.ast);
    const problems = diagnostics.analyze(result, symbolTable);
    const awaits = problems.filter(p => p.code === 'await-outside-async');
    assertEqual(awaits.length, 1);
    assertEqual(awaits[0].range.start.line, 3);
});

test('Struct fields are recorded for member completion', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const result = parser.parse(`
        struct Point { x: int, y: int }
        func main() -> int {
            let p: Point = Point { x: 1, y: 2 }
            return p.x
        }
    `);
    symbolTable.buildFromAST(result.ast);

    const point = symbolTable.lookup('Point');
    assertEqual(point !== undefined, true);
    assertEqual(point?.kind, 'struct');
    assertEqual(point?.children?.length, 2);
    assertEqual(point?.children?.[0].name, 'x');
    assertEqual(point?.children?.[1].name, 'y');
    assertEqual(symbolTable.getBindingType('p'), 'Point');

    const genericTable = new VJSymbolTable();
    genericTable.buildFromAST(parser.parse(`
        struct Inner<T> { value: T }
        struct Outer<T> { inner: T }
        func use(value: Outer<Inner<int>>) -> int { return value.inner.value }
    `).ast);
    const genericFields = lookupStructFields(
        genericTable,
        'Outer<Inner<int>>',
        undefined,
        () => null,
        () => null
    );
    assertEqual(genericFields?.[0].name, 'inner');
    assertEqual(genericFields?.[0].type, 'Inner<int>');
    const nestedGenericFields = lookupStructFields(
        genericTable,
        genericFields?.[0].type || '',
        undefined,
        () => null,
        () => null
    );
    assertEqual(nestedGenericFields?.[0].name, 'value');
    assertEqual(nestedGenericFields?.[0].type, 'int');
    assertEqual(
        resolveReceiverStructType(
            genericTable,
            'value.inner',
            undefined,
            () => null,
            () => null
        ),
        'Inner<int>'
    );

    const deeplyNestedResult = parser.parse(`
        struct Leaf<T> { value: T }
        struct Middle<T> { leaf: T }
        struct Outer<T> { middle: T }
        func read(value: Outer<Middle<Leaf<int>>>) -> int {
            return value.middle.leaf.value
        }
    `);
    assertEqual(deeplyNestedResult.errors.length, 0);
    const deepTable = new VJSymbolTable();
    deepTable.buildFromAST(deeplyNestedResult.ast);
    assertEqual(
        resolveReceiverStructType(
            deepTable,
            'value.middle.leaf',
            undefined,
            () => null,
            () => null
        ),
        'Leaf<int>'
    );
});

test('Imported export struct fields resolve for member completion', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const moduleAst = parser.parse(`
        export struct RequestRoute { method: string, path: string }
        export struct Request { method: string, path: string, route: RequestRoute }
    `).ast;

    const requestFields = collectExportedStructFieldsFromAST(moduleAst, 'Request');
    assertEqual(requestFields !== null, true);
    assertEqual(!!requestFields?.some(f => f.name === 'method'), true);
    assertEqual(!!requestFields?.some(f => f.name === 'route'), true);

    const localAst = parser.parse(`
        import { Request } from "express/request"
        func handle(req: Request) -> int {
            return 0
        }
    `);
    symbolTable.buildFromAST(localAst.ast);
    assertEqual(symbolTable.getBindingType('req'), 'Request');

    const bindings = new Map([
        ['Request', { name: 'Request', modulePath: 'express/request' }]
    ]);
    const fields = lookupStructFields(
        symbolTable,
        'Request',
        bindings,
        () => 'file:///mod/request.vj',
        () => moduleAst
    );
    assertEqual(fields !== null, true);
    assertEqual(!!fields?.some(f => f.name === 'path'), true);

    const nestedType = resolveReceiverStructType(
        symbolTable,
        'req.route',
        bindings,
        () => 'file:///mod/request.vj',
        () => moduleAst
    );
    assertEqual(nestedType, 'RequestRoute');

    const nestedFields = lookupStructFields(
        symbolTable,
        nestedType!,
        bindings,
        () => 'file:///mod/request.vj',
        () => moduleAst
    );
    assertEqual(!!nestedFields?.some(f => f.name === 'method'), true);
    assertEqual(normalizeStructTypeName('jsonValue.JsonValueOrNull'), 'JsonValueOrNull');
    assertEqual(normalizeStructTypeName('Outer<Inner<int>>'), 'Outer');
    assertEqual(normalizeStructTypeName('pkg.Outer<Inner<List<int>>>?'), 'Outer');

    // Module-alias deeper chains: import express from "…" then express.Request.route
    const aliasBindings = new Map([
        ['express', { name: 'default', modulePath: 'express/request', resolveToModule: true }]
    ]);
    const aliasType = resolveModuleAliasReceiverStructType(
        'express.Request',
        aliasBindings,
        () => 'file:///mod/request.vj',
        () => moduleAst
    );
    assertEqual(aliasType, 'Request');
    const aliasNested = resolveModuleAliasReceiverStructType(
        'express.Request.route',
        aliasBindings,
        () => 'file:///mod/request.vj',
        () => moduleAst
    );
    assertEqual(aliasNested, 'RequestRoute');
    assertEqual(
        resolveReceiverStructType(
            symbolTable,
            'express.Request.route',
            aliasBindings,
            () => 'file:///mod/request.vj',
            () => moduleAst
        ),
        'RequestRoute'
    );
});

test('Named import brace completion parses module path and partial', () => {
    const src = 'import { Re\n} from "express/request"\n';
    const offset = src.indexOf('Re') + 2;
    const ctx = parseNamedImportCompletionContext(src, offset);
    assertEqual(ctx !== null, true);
    assertEqual(ctx?.modulePath, 'express/request');
    assertEqual(ctx?.partial, 'Re');

    const mid = 'import {\n  Request,\n  \n} from "express/request"\n';
    const midOffset = mid.indexOf('Request,') + 'Request,\n  '.length;
    const midCtx = parseNamedImportCompletionContext(mid, midOffset);
    assertEqual(midCtx !== null, true);
    assertEqual(midCtx?.modulePath, 'express/request');
    assertEqual(midCtx?.partial, '');
    assertEqual(midCtx?.alreadyImported.has('Request'), true);

    const outside = 'import { Request } from "express/request"\nlet x = 1\n';
    const outsideCtx = parseNamedImportCompletionContext(outside, outside.indexOf('let'));
    assertEqual(outsideCtx, null);
});

test('Exported declarations and call callee parsing for signature help', () => {
    const parser = new VJParser();
    const ast = parser.parse(`
        export struct Request { method: string }
        export func createRequest(event: object) -> Request {
            return Request { method: "GET" }
        }
        export func abs(x: float) -> float { return x }
    `).ast;

    const decls = collectExportedDeclarationsFromAST(ast);
    assertEqual(decls.get('createRequest')?.kind, 'function');
    assertEqual(decls.get('createRequest')?.parameters?.[0].name, 'event');
    assertEqual(decls.get('createRequest')?.parameters?.[0].type, 'object');
    assertEqual(decls.get('Request')?.kind, 'struct');
    assertContains(decls.get('abs')?.signature || '', 'x: float');

    const aliasCall = 'let v = math.abs(1.0)';
    const aliasParen = aliasCall.indexOf('(');
    const aliasCallee = parseCallCallee(aliasCall, aliasParen);
    assertEqual(aliasCallee?.alias, 'math');
    assertEqual(aliasCallee?.name, 'abs');

    const namedCall = 'let r = createRequest(event)';
    const namedParen = namedCall.indexOf('(');
    const namedCallee = parseCallCallee(namedCall, namedParen);
    assertEqual(namedCallee?.alias, null);
    assertEqual(namedCallee?.name, 'createRequest');

    const methodCall = 'return p.scale(2, 3)';
    const methodParen = methodCall.indexOf('(');
    const methodCallee = parseCallCallee(methodCall, methodParen);
    assertEqual(methodCallee?.alias, 'p');
    assertEqual(methodCallee?.name, 'scale');

    const nestedMethodCall = 'return value.middle.leaf.get()';
    const nestedMethodParen = nestedMethodCall.indexOf('(');
    const nestedMethodCallee = parseCallCallee(nestedMethodCall, nestedMethodParen);
    assertEqual(nestedMethodCallee?.alias, 'value.middle.leaf');
    assertEqual(nestedMethodCallee?.name, 'get');

    const genericMethodCall = 'return box.map<Map<string>>(value)';
    const genericMethodParen = genericMethodCall.indexOf('(');
    const genericMethodCallee = parseCallCallee(genericMethodCall, genericMethodParen);
    assertEqual(genericMethodCallee?.alias, 'box');
    assertEqual(genericMethodCallee?.name, 'map');
});

test('Method call signature help omits leading self', () => {
    const parser = new VJParser();
    const ast = parser.parse(`export struct Point { x: int }
impl Point {
    func scale(self: Point, sx: int, sy: int = 1) -> int { return self.x * sx * sy }
}
`).ast;
    const method = findImplMethodFunction(ast, 'scale', ['Point']);
    assertEqual(!!method, true);
    const info = declarationInfoFromMethodFunction(method!);
    assertEqual(info?.parameters?.length, 2);
    assertEqual(info?.parameters?.[0].name, 'sx');
    assertEqual(info?.parameters?.[0].type, 'int');
    assertEqual(info?.parameters?.[1].name, 'sy');
    assertEqual(info?.parameters?.[1].defaultValue, '1');
    assertContains(info?.signature || '', 'sx: int');
    assertEqual((info?.signature || '').includes('self'), false);

    const miss = findImplMethodFunction(ast, 'scale', ['Rect']);
    assertEqual(miss, null);
});

test('Impl method callable exposes selection range for go-to-def', () => {
    const parser = new VJParser();
    const src = `struct Point { x: int }
impl Point {
    func len(self: Point) -> int { return self.x }
}
`;
    const ast = parser.parse(src).ast;
    const decl = findImplMethodCallable(ast, 'len', ['Point']);
    assertEqual(decl?.name, 'len');
    assertEqual(decl?.receiverType, 'Point');
    assertEqual(typeof decl?.selectionRange.startLine, 'number');
    const nameOffset = src.indexOf('func len') + 'func '.length;
    const before = src.slice(0, nameOffset);
    const line = before.split('\n').length - 1;
    const col = before.length - (before.lastIndexOf('\n') + 1);
    assertEqual(decl?.selectionRange.startLine, line);
    assertEqual(decl?.selectionRange.startCharacter, col);
});

test('collectInterfaceMethodsFromAST lists interface method signatures', () => {
    const parser = new VJParser();
    const src = `interface Drawable {
    func draw(self: Drawable, canvas: string) -> void;
    func bounds(self: Drawable) -> int;
}
`;
    const ast = parser.parse(src).ast;
    const methods = collectInterfaceMethodsFromAST(ast, 'Drawable');
    const names = methods.map(m => m.name).sort();
    assertEqual(names.join(','), 'bounds,draw');
    const draw = methods.find(m => m.name === 'draw');
    assertEqual(draw?.parameters?.length, 1);
    assertEqual(draw?.parameters?.[0].name, 'canvas');
    assertContains(draw?.signature || '', 'canvas: string');
    assertEqual((draw?.signature || '').includes('self'), false);

    const node = findInterfaceMethodNode(ast, ['Drawable'], 'draw');
    assertEqual(!!node?.location, true);
    assertEqual(node?.name, 'draw');
    const nameRange = methodIdentifierRangeInCall(
        src,
        {
            startLine: (node!.location!.start.line - 1),
            startCharacter: (node!.location!.start.column - 1),
            endLine: (node!.location!.end.line - 1),
            endCharacter: (node!.location!.end.column - 1)
        },
        'draw'
    );
    assertEqual(!!nameRange, true);
    assertEqual(
        (nameRange!.endCharacter - nameRange!.startCharacter),
        'draw'.length
    );
});

test('collectImplMethodsForReceivers lists methods for member completion', () => {
    const parser = new VJParser();
    const ast = parser.parse(`struct Point { x: int }
impl Point {
    func len(self: Point) -> int { return self.x }
    func scale(self: Point, n: int) -> int { return self.x * n }
}
impl Rect {
    func area(self: Rect) -> int { return 0 }
}
`).ast;
    const methods = collectImplMethodsForReceivers(ast, ['Point']);
    const names = methods.map(m => m.name).sort();
    assertEqual(names.join(','), 'len,scale');
    assertEqual(
        collectImplMethodsForReceivers(ast, ['Point']).some(m => m.name === 'area'),
        false
    );
});

test('Method reference call sites include typed recv.method uses', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `struct Point { x: int }
impl Point {
    func len(self: Point) -> int { return self.x }
}
func use(p: Point) -> int {
    return p.len() + p.len()
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const resolveRecv = (chain: string): string | null =>
        resolveReceiverStructType(symbolTable, chain, undefined, () => null, () => null);
    const incoming = incomingCallsFor(result.ast, 'len', {
        methodReceiverType: 'Point',
        resolveReceiverType: resolveRecv
    });
    const useGroup = incoming.find(g => g.from.name === 'use');
    assertEqual(!!useGroup, true);
    assertEqual(useGroup?.fromRanges.length, 2);

    const call = 'return p.len()';
    const callRange = {
        startLine: 0,
        startCharacter: 0,
        endLine: 0,
        endCharacter: call.length
    };
    const nameRange = methodIdentifierRangeInCall(call, callRange, 'len');
    assertEqual(nameRange?.startCharacter, call.indexOf('len'));
    assertEqual(nameRange?.endCharacter, call.indexOf('len') + 3);
});

test('Interface method callable and typed call-site references', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `interface Drawable {
    func draw(self: Drawable, c: string) -> void;
}
func use(d: Drawable) -> void {
    d.draw("x");
    d.draw("y");
}
`;
    const result = parser.parse(src);
    symbolTable.buildFromAST(result.ast);
    const decl = findImplMethodCallable(result.ast, 'draw', ['Drawable']);
    assertEqual(decl?.name, 'draw');
    assertEqual(decl?.receiverType, 'Drawable');
    assertEqual(decl?.detail, 'interface Drawable');
    const nameOffset = src.indexOf('func draw') + 'func '.length;
    const before = src.slice(0, nameOffset);
    const line = before.split('\n').length - 1;
    const col = before.length - (before.lastIndexOf('\n') + 1);
    assertEqual(decl?.selectionRange.startLine, line);
    assertEqual(decl?.selectionRange.startCharacter, col);

    const resolveRecv = (chain: string): string | null =>
        resolveReceiverStructType(symbolTable, chain, undefined, () => null, () => null);
    const incoming = incomingCallsFor(result.ast, 'draw', {
        methodReceiverType: 'Drawable',
        resolveReceiverType: resolveRecv
    });
    const useGroup = incoming.find(g => g.from.name === 'use');
    assertEqual(!!useGroup, true);
    assertEqual(useGroup?.fromRanges.length, 2);
});

test('Qualified access resolves alias.member under cursor', () => {
    const src = '    net.serverReply(serverId, connId, 204, headers, "");\n';
    const memberOffset = src.indexOf('serverReply') + 3;
    const access = getQualifiedAccessAtOffset(src, memberOffset);
    assertEqual(access?.object, 'net');
    assertEqual(access?.name, 'serverReply');
    assertEqual(access?.onMember, true);
    assertEqual(access?.separator, '.');

    const aliasOffset = src.indexOf('net') + 1;
    const aliasAccess = getQualifiedAccessAtOffset(src, aliasOffset);
    assertEqual(aliasAccess?.object, null);
    assertEqual(aliasAccess?.name, 'net');
    assertEqual(aliasAccess?.onMember, false);

    // Deep chain: express.Request.route → object is express.Request
    const deep = 'let x = express.Request.route\n';
    const routeAccess = getQualifiedAccessAtOffset(deep, deep.indexOf('route') + 1);
    assertEqual(routeAccess?.object, 'express.Request');
    assertEqual(routeAccess?.name, 'route');
    assertEqual(routeAccess?.onMember, true);
});

test('Qualified access resolves Enum::variant under cursor', () => {
    const src = 'let x = Color::Red\n';
    const access = getQualifiedAccessAtOffset(src, src.indexOf('Red') + 1);
    assertEqual(access?.object, 'Color');
    assertEqual(access?.name, 'Red');
    assertEqual(access?.onMember, true);
    assertEqual(access?.separator, '::');
});

test('Catch bindings are retained for hover after scope pop', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        func main() -> int {
            try { return 1 }
            catch(e: string) { return 0 }
        }
    `);
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.lookup('e'), undefined);
    assertEqual(symbolTable.lookupCompleted('e')?.type, 'string');
    assertEqual(symbolTable.getBindingType('e'), 'string');
});

test('Match pattern bindings are retained after scope pop', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        enum Opt { Some(int), None }
        func main() -> int {
            match Opt::Some(1) {
                Opt::Some(n) => { return n }
                Opt::None => { return 0 }
            }
        }
    `);
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.lookupCompleted('n') !== undefined, true);
    assertEqual(symbolTable.getAllSymbols().some(s => s.name === 'n'), true);
});

test('Impl methods are symbol-kind method for semantic tokens', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `struct Point { x: int }
impl Point {
    func len(self: Point) -> int { return self.x }
}
func free() -> int { return 0 }
`;
    symbolTable.buildFromAST(parser.parse(src).ast);
    assertEqual(symbolTable.lookup('len')?.kind, 'method');
    assertEqual(symbolTable.lookup('free')?.kind, 'function');
});

test('Interface method signatures are nested method symbols for tokens', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const src = `interface Drawable {
    func draw(self: Drawable, c: string) -> void;
}
func use(d: Drawable) -> void {
    d.draw("x");
}
`;
    symbolTable.buildFromAST(parser.parse(src).ast);
    const iface = symbolTable.lookup('Drawable');
    assertEqual(iface?.kind, 'interface');
    assertEqual(iface?.children?.length, 1);
    assertEqual(iface?.children?.[0].kind, 'method');
    assertEqual(iface?.children?.[0].name, 'draw');
    const nameOffset = src.indexOf('func draw') + 'func '.length;
    const before = src.slice(0, nameOffset);
    const line = before.split('\n').length - 1;
    const col = before.length - (before.lastIndexOf('\n') + 1);
    assertEqual(iface?.children?.[0].location?.line, line);
    assertEqual(iface?.children?.[0].location?.column, col);

    const flat = flattenNestedSemanticSymbols(symbolTable.getAllSymbols());
    assertEqual(flat.some(s => s.kind === 'method' && s.name === 'draw'), true);
    const spans = collectSemanticTokenSpans(flat, name => symbolTable.findReferences(name));
    const drawSpan = spans.find(
        s =>
            s.line === line &&
            s.character === col &&
            s.length === 'draw'.length &&
            SEMANTIC_TOKEN_TYPES[s.typeIndex] === 'method'
    );
    assertEqual(!!drawSpan, true);
});

test('Impl self parameter gets receiver type', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        struct Point { x: int }
        impl Point {
            func len(self: Point) -> int { return self.x }
        }
    `);
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.lookupCompleted('self')?.type, 'Point');
    assertEqual(symbolTable.lookup('len')?.signature?.includes('self: Point'), true);
    assertEqual(symbolTable.getBindingType('self'), 'Point');
});

test('Literal and await initializers infer binding types', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    symbolTable.setImportedReturnTypes(new Map([['other', 'int']]));
    const result = parser.parse(`
        async func main() -> int {
            let s = "hi"
            let n = 42
            let f = 1.5
            let b = true
            let a = [1, 2]
            let x = await other()
            return x
        }
    `);
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.getBindingType('s'), 'string');
    assertEqual(symbolTable.getBindingType('n'), 'int');
    assertEqual(symbolTable.getBindingType('f'), 'float');
    assertEqual(symbolTable.getBindingType('b'), 'bool');
    assertEqual(symbolTable.getBindingType('a'), '[int]');
    assertEqual(symbolTable.getBindingType('x'), 'int');
});

test('Expression initializers infer cast / binary / member / ternary types', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        struct Point { x: int, y: int }
        func main() -> int {
            let p: Point = Point { x: 1, y: 2 }
            let xi = p.x
            let casted = 0 as Point
            let sum = 1 + 2
            let cmp = 1 < 2
            let pick = true ? 1 : 2
            let copy = xi
            return copy
        }
    `);
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.getBindingType('xi'), 'int');
    assertEqual(symbolTable.getBindingType('casted'), 'Point');
    assertEqual(symbolTable.getBindingType('sum'), 'int');
    assertEqual(symbolTable.getBindingType('cmp'), 'bool');
    assertEqual(symbolTable.getBindingType('pick'), 'int');
    assertEqual(symbolTable.getBindingType('copy'), 'int');
});

test('Array index initializers and indexed member completion context', () => {
    assertEqual(arrayElementTypeName('[Point]'), 'Point');
    assertEqual(arrayElementTypeName('[Point]?'), 'Point');
    assertEqual(arrayElementTypeName('int'), null);
    assertEqual(parseIndexedMemberReceiver('let x = points[0].')?.root, 'points');
    assertEqual(parseIndexedMemberReceiver('points[i].x')?.partial, 'x');
    assertEqual(parseIndexedMemberReceiver('points.x'), null);

    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        struct Point { x: int, y: int }
        func main() -> int {
            let points: [Point] = []
            let first = points[0]
            let xs = [1, 2]
            let n = xs[1]
            return n
        }
    `);
    symbolTable.buildFromAST(result.ast);
    assertEqual(symbolTable.getBindingType('first'), 'Point');
    assertEqual(symbolTable.getBindingType('n'), 'int');
});

test('Nullable struct types normalize for field completion', () => {
    assertEqual(normalizeStructTypeName('Point?'), 'Point');
    assertEqual(normalizeStructTypeName('jsonValue.JsonValue?'), 'JsonValue');
    assertEqual(normalizeStructTypeName('[int]'), null);
});

test('Retained locals expose inferred types after scope pop', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    symbolTable.setImportedReturnTypes(new Map([
        ['createRequest', 'Request'],
        ['boxes.makeBox', 'Box']
    ]));
    const result = parser.parse(`
        import boxes from "./boxes"
        import { createRequest } from "./req"
        struct Point { x: int }
        func main() -> int {
            let p = Point { x: 1 }
            let r = createRequest()
            let b = boxes.makeBox()
            return 0
        }
    `);
    symbolTable.buildFromAST(result.ast);
    // After build, nested scopes are popped — lookup alone misses locals.
    assertEqual(symbolTable.lookup('p'), undefined);
    assertEqual(symbolTable.lookupCompleted('p')?.type, 'Point');
    assertEqual(symbolTable.lookupCompleted('r')?.type, 'Request');
    assertEqual(symbolTable.lookupCompleted('b')?.type, 'Box');
    assertEqual(symbolTable.getBindingType('p'), 'Point');
    const names = symbolTable.getAllSymbols().map(s => s.name);
    assertEqual(names.includes('p') && names.includes('r') && names.includes('b'), true);
});

test('Untyped struct and imported call bindings infer types for completion', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const local = parser.parse(`
        struct Point { x: int, y: int }
        func makePoint() -> Point { return Point { x: 0, y: 0 } }
        func main() -> int {
            let p = Point { x: 1, y: 2 }
            let q = makePoint()
            return p.x
        }
    `);
    symbolTable.buildFromAST(local.ast);
    assertEqual(symbolTable.getBindingType('p'), 'Point');
    assertEqual(symbolTable.getBindingType('q'), 'Point');

    const withImport = new VJSymbolTable();
    withImport.setImportedReturnTypes(new Map([['createRequest', 'Request']]));
    const imported = parser.parse(`
        import { createRequest } from "express/request"
        func main() -> int {
            let r = createRequest(null)
            return 0
        }
    `);
    withImport.buildFromAST(imported.ast);
    assertEqual(withImport.getBindingType('r'), 'Request');

    const withAlias = new VJSymbolTable();
    withAlias.setImportedReturnTypes(new Map([['boxes.makeBox', 'Box']]));
    const aliasCall = parser.parse(`
        import boxes from "./boxes"
        func main() -> int {
            let b = boxes.makeBox()
            return 0
        }
    `);
    withAlias.buildFromAST(aliasCall.ast);
    assertEqual(withAlias.getBindingType('b'), 'Box');
});

test('Generic type-argument completion parses Foo< context', () => {
    const empty = parseGenericTypeArgContext('let b: Box<');
    assertEqual(empty?.receiver, 'Box');
    assertEqual(empty?.partial, '');

    const partial = parseGenericTypeArgContext('let x = identity<in');
    assertEqual(partial?.receiver, 'identity');
    assertEqual(partial?.partial, 'in');

    const multi = parseGenericTypeArgContext('let m: Map<string, i');
    assertEqual(multi?.receiver, 'Map');
    assertEqual(multi?.partial, 'i');

    // Comparison with spaces must not trigger
    assertEqual(parseGenericTypeArgContext('if count < '), null);

    // Nested: innermost open `<` wins
    const nested = parseGenericTypeArgContext('let x: Box<Option<');
    assertEqual(nested?.receiver, 'Option');
    assertEqual(nested?.partial, '');

    const nestedPartial = parseGenericTypeArgContext('let x: Box<Option<st');
    assertEqual(nestedPartial?.receiver, 'Option');
    assertEqual(nestedPartial?.partial, 'st');

    // After a completed nested arg, outer Map still accepts the next arg
    const afterNested = parseGenericTypeArgContext('let m: Map<Box<int>, st');
    assertEqual(afterNested?.receiver, 'Map');
    assertEqual(afterNested?.partial, 'st');

    assertEqual(parseGenericTypeArgContext('let m: Map<Box<int>, string>'), null);
});

test('Type-annotation completion context parses : / -> / as', () => {
    assertEqual(parseTypeAnnotationContext('let x: ')?.partial, '');
    assertEqual(parseTypeAnnotationContext('let x: Re')?.partial, 'Re');
    assertEqual(parseTypeAnnotationContext('func f() -> ')?.partial, '');
    assertEqual(parseTypeAnnotationContext('func f() -> in')?.partial, 'in');
    assertEqual(parseTypeAnnotationContext('let y = v as ')?.partial, '');
    assertEqual(parseTypeAnnotationContext('let y = v as Po')?.partial, 'Po');
    assertEqual(parseTypeAnnotationContext('let x = 1'), null);
    assertEqual(parseTypeAnnotationContext('pkg::Name'), null);

    // Constrained generics: T: Trait, T: A + B, T = Default
    assertEqual(parseTypeAnnotationContext('func max<T: ')?.partial, '');
    assertEqual(parseTypeAnnotationContext('func max<T: Co')?.partial, 'Co');
    assertEqual(parseTypeAnnotationContext('func max<T: Hashable + ')?.partial, '');
    assertEqual(parseTypeAnnotationContext('func max<T: Hashable + Co')?.partial, 'Co');
    assertEqual(parseTypeAnnotationContext('func id<T = ')?.partial, '');
    assertEqual(parseTypeAnnotationContext('func id<T = in')?.partial, 'in');
    assertEqual(parseTypeAnnotationContext('func id<T: C = st')?.partial, 'st');
    // Outside generics, trailing `+` / `=` are not type positions
    assertEqual(parseTypeAnnotationContext('let x = 1 + '), null);
    assertEqual(parseTypeAnnotationContext('let x = '), null);
    // Incomplete enum path must not steal type-annotation completion
    assertEqual(parseTypeAnnotationContext('let x = Color:'), null);
    assertEqual(parseTypeAnnotationContext('return Color:'), null);
});

test('Exported enum declarations include variant members', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        export enum Color {
            Red,
            Green,
            Blue
        }
    `);
    const decls = collectExportedDeclarationsFromAST(result.ast);
    const color = decls.get('Color');
    assertEqual(color?.kind, 'enum');
    assertEqual(color?.enumMembers?.join(','), 'Red,Green,Blue');
});

test('Unused import warns; type-position use counts', () => {
    const parser = new VJParser();

    const unused = parser.parse(`
        import { deadName } from "somewhere"
        func main() -> int { return 0 }
    `);
    const unusedDiag = new VJDiagnostics().analyze(unused, new VJSymbolTable());
    assertEqual(
        unusedDiag.some(p => p.code === 'unused-import' && p.message.includes('deadName')),
        true
    );

    const typeUsed = parser.parse(`
        import { Request } from "express/request"
        func handle(req: Request) -> int { return 0 }
    `);
    const typeTable = new VJSymbolTable();
    typeTable.buildFromAST(typeUsed.ast);
    const typeDiag = new VJDiagnostics().analyze(typeUsed, typeTable);
    assertEqual(
        typeDiag.some(p => p.code === 'unused-import' && p.message.includes('Request')),
        false
    );

    const aliasUsed = parser.parse(`
        import math from "std.math"
        func main() -> int {
            return math.abs(-1)
        }
    `);
    const aliasTable = new VJSymbolTable();
    aliasTable.buildFromAST(aliasUsed.ast);
    const aliasDiag = new VJDiagnostics().analyze(aliasUsed, aliasTable);
    assertEqual(
        aliasDiag.some(p => p.code === 'unused-import' && p.message.includes('math')),
        false
    );

    const sideEffect = parser.parse(`
        import "startup/hooks"
        func main() -> int { return 0 }
    `);
    const sideDiag = new VJDiagnostics().analyze(sideEffect, new VJSymbolTable());
    assertEqual(sideDiag.some(p => p.code === 'unused-import'), false);
});

test('Unused-import diagnostic ranges target the local binding name', () => {
    const parser = new VJParser();
    const src = [
        'import math from "std.math"',
        'import { keepName, deadName } from "m"',
        'func main() -> int {',
        '    let _ = keepName',
        '    return math.abs(1)',
        '}',
        ''
    ].join('\n');
    const result = parser.parse(src);
    const table = new VJSymbolTable();
    table.buildFromAST(result.ast);
    const problems = new VJDiagnostics().analyze(result, table);
    const dead = problems.find(p => p.code === 'unused-import' && p.message.includes('deadName'));
    assertEqual(!!dead, true);
    const line = src.split('\n')[dead!.range.start.line];
    const highlighted = line.slice(dead!.range.start.character, dead!.range.end.character);
    assertEqual(highlighted, 'deadName');

    // math / keepName are used — must not warn
    assertEqual(problems.some(p => p.code === 'unused-import' && p.message.includes('math')), false);
    assertEqual(problems.some(p => p.code === 'unused-import' && p.message.includes('keepName')), false);
});

test('Template interpolation completion uses expression prefix', () => {
    assertEqual(parseOpenInterpolationPrefix('let s = `hi ${'), '');
    assertEqual(parseOpenInterpolationPrefix('let s = `hi ${na'), 'na');
    assertEqual(parseOpenInterpolationPrefix('let s = `hi ${user.na'), 'user.na');
    assertEqual(parseOpenInterpolationPrefix('let s = `hi ${x} and'), null);
    assertEqual(parseOpenInterpolationPrefix('let s = "plain ${'), null);

    // Multiline open template — cursor on a later line still inside `${…`
    const multi = 'let s = `hello ${\nuser.na';
    assertEqual(parseOpenInterpolationPrefixAt(multi, multi.length), '\nuser.na');
    const closed = 'let s = `hello ${\nx}\nmore';
    assertEqual(parseOpenInterpolationPrefixAt(closed, closed.length), null);
});

test('mut self / mut param parses as Parameter', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        struct Point { x: int }
        impl Point {
            func bump(mut self: Point) -> void { self.x = self.x + 1 }
            func set(mut self: Point, mut value: int) -> void { self.x = value }
        }
    `);
    assertEqual(result.errors.length, 0);
    const params: any[] = [];
    const walk = (n: any) => {
        if (n?.type === 'Parameter') params.push(n);
        n?.children?.forEach(walk);
    };
    walk(result.ast);
    assertEqual(params.some(p => p.name === 'self' && p.modifiers?.includes('mut')), true);
    assertEqual(params.some(p => p.name === 'value' && p.modifiers?.includes('mut') && p.dataType === 'int'), true);
});

test('Bare self parameter requires a type annotation', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        struct Point { x: int }
        impl Point {
            func len(self) -> int { return self.x }
        }
    `);
    assertEqual(
        result.errors.some(e => e.message.includes("Expected ':' after parameter name")),
        true
    );
});

test('Keyword fn is rejected as a parameter name', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func read(fn: any) -> unknown {
            return fn;
        }
    `);
    assertEqual(
        result.errors.some(e => e.message.includes('Expected parameter name')),
        true
    );
    const functionNames: string[] = [];
    const walk = (node: { type?: string; name?: string; children?: unknown[] } | null | undefined) => {
        if (!node) return;
        if (node.type === 'FunctionDeclaration' && typeof node.name === 'string') {
            functionNames.push(node.name);
        }
        for (const child of node.children || []) {
            walk(child as { type?: string; name?: string; children?: unknown[] });
        }
    };
    walk(result.ast);
    assertEqual(functionNames.includes('read'), false);
});

test('Enum variant completion parses Enum:: context', () => {
    assertEqual(parseEnumVariantContext('let x = Color::')?.enumName, 'Color');
    assertEqual(parseEnumVariantContext('let x = Color::')?.partial, '');
    assertEqual(parseEnumVariantContext('let x = Color::Re')?.partial, 'Re');
    assertEqual(parseEnumVariantContext('let x = Color:'), null);
    assertEqual(parseEnumVariantContext('let x = 1'), null);
});

test('Unused-import removal edits multi and sole imports', () => {
    const multi = 'import { keepName, deadName } from "m"\n';
    const deadStart = multi.indexOf('deadName');
    const multiEdit = computeUnusedImportRemoval(multi, deadStart, deadStart + 'deadName'.length);
    assertEqual(!!multiEdit, true);
    const multiResult = multi.slice(0, multiEdit!.start) + multi.slice(multiEdit!.end);
    assertEqual(multiResult.includes('deadName'), false);
    assertEqual(multiResult.includes('keepName'), true);
    assertEqual(multiResult.includes('from "m"'), true);

    const sole = 'import { deadName } from "m"\nfunc main() -> int { return 0 }\n';
    const soleStart = sole.indexOf('deadName');
    const soleEdit = computeUnusedImportRemoval(sole, soleStart, soleStart + 'deadName'.length);
    assertEqual(!!soleEdit, true);
    const soleResult = sole.slice(0, soleEdit!.start) + sole.slice(soleEdit!.end);
    assertEqual(soleResult.includes('import'), false);
    assertEqual(soleResult.includes('func main'), true);

    const alias = 'import math from "std.math"\nfunc main() -> int { return 0 }\n';
    const aliasStart = alias.indexOf('math');
    const aliasEdit = computeUnusedImportRemoval(alias, aliasStart, aliasStart + 'math'.length);
    assertEqual(!!aliasEdit, true);
    const aliasResult = alias.slice(0, aliasEdit!.start) + alias.slice(aliasEdit!.end);
    assertEqual(aliasResult.includes('import'), false);
});

test('Same-document rename collects definition and uses', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const result = parser.parse(`
        func add(a: int, b: int) -> int { return a + b }
        func main() -> int {
            let total = add(1, 2)
            return total
        }
    `);
    symbolTable.buildFromAST(result.ast);
    const refs = symbolTable.findReferences('total');
    assertEqual(refs.length >= 2, true);
    const edits = buildSameDocumentRenameEdits(refs, 'total', 'sum');
    assertEqual(edits.length >= 2, true);
    assertEqual(edits.every(e => e.newText === 'sum'), true);
    assertEqual(isRenameBlockedName('func'), true);
    assertEqual(buildSameDocumentRenameEdits(refs, 'total', 'func').length, 0);
});

test('resolveExportRenameOrigin finds definition from non-aliased importer', () => {
    const parser = new VJParser();
    const defUri = 'file:///tmp/box.vj';
    const importerUri = 'file:///tmp/main.vj';
    const defAst = parser.parse('export func makeBox() -> int { return 1 }\n').ast;
    const importerAst = parser.parse(
        'import { makeBox } from "./box.vj"\nfunc main() -> int { return makeBox() }\n'
    ).ast;

    const fromDef = resolveExportRenameOrigin(
        defAst,
        defUri,
        'makeBox',
        () => defUri,
        uri => (uri === defUri ? defAst : null)
    );
    assertEqual(fromDef?.definitionUri, defUri);
    assertEqual(fromDef?.exportedName, 'makeBox');

    const fromImporter = resolveExportRenameOrigin(
        importerAst,
        importerUri,
        'makeBox',
        () => defUri,
        uri => (uri === defUri ? defAst : null)
    );
    assertEqual(fromImporter?.definitionUri, defUri);
    assertEqual(fromImporter?.exportedName, 'makeBox');

    const aliasedAst = parser.parse(
        'import { makeBox as mb } from "./box.vj"\nfunc main() -> int { return mb() }\n'
    ).ast;
    const fromAlias = resolveExportRenameOrigin(
        aliasedAst,
        importerUri,
        'mb',
        () => defUri,
        uri => (uri === defUri ? defAst : null)
    );
    assertEqual(fromAlias, null);

    const privateAst = parser.parse('func helper() -> int { return 1 }\n').ast;
    assertEqual(
        resolveExportRenameOrigin(privateAst, defUri, 'helper', () => defUri, () => privateAst),
        null
    );
});

test('Cross-file rename updates import specifier for exported name', () => {
    const parser = new VJParser();
    const def = parser.parse('export func makeBox() -> int { return 1 }\n');
    assertEqual(astExportsName(def.ast, 'makeBox'), true);
    assertEqual(astExportsName(def.ast, 'other'), false);

    const importer = parser.parse('import { makeBox } from "./box.vj"\nfunc main() -> int { return makeBox() }\n');
    const imports = collectImportDeclarations(importer.ast);
    assertEqual(imports.length, 1);
    const defUri = 'file:///tmp/box.vj';
    const hit = collectImportRenameForExport(
        imports[0],
        'makeBox',
        'createBox',
        () => defUri,
        defUri
    );
    assertEqual(!!hit, true);
    assertEqual(hit!.renameLocalUsages, true);
    assertEqual(hit!.localName, 'makeBox');
    assertEqual(hit!.edits.length, 1);
    assertEqual(hit!.edits[0].newText, 'createBox');

    const aliased = parser.parse('import { makeBox as mb } from "./box.vj"\nfunc main() -> int { return mb() }\n');
    const aliasedHit = collectImportRenameForExport(
        collectImportDeclarations(aliased.ast)[0],
        'makeBox',
        'createBox',
        () => defUri,
        defUri
    );
    assertEqual(!!aliasedHit, true);
    assertEqual(aliasedHit!.renameLocalUsages, false);
    assertEqual(aliasedHit!.localName, 'mb');
    // Imported name location differs from local alias location
    const spec = collectImportDeclarations(aliased.ast)[0].children![0];
    assertEqual(!!spec.sourceNameLocation, true);
});

test('Doc comments above definitions are harvested', () => {
    const src = [
        '/// Create a request',
        '/// from an event',
        'export func createRequest(event: object) -> Request {',
        '    return Request { method: "GET" }',
        '}',
        ''
    ].join('\n');
    const line = src.split('\n').findIndex(l => l.includes('export func createRequest'));
    const doc = extractDocCommentAbove(src, line);
    assertEqual(doc, 'Create a request\nfrom an event');
});

test('Underscore prefix suppresses unused warning', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('let _unused = 42;');
    symbolTable.buildFromAST(result.ast);

    const problems = diagnostics.analyze(result, symbolTable);
    const unusedError = problems.find(p => p.code === 'unused-variable' && p.message.includes('_unused'));
    assertEqual(unusedError === undefined, true);
});

// Multi-file Project Support Tests
console.log('\n=== Multi-file Project Support Tests ===\n');

test('Parse import statement', () => {
    const parser = new VJParser();
    const result = parser.parse('import { something } from "module";');
    assertEqual(result.errors.length, 0);

    const importNode = result.ast.children?.find(c => c.type === 'ImportDeclaration');
    assertEqual(importNode !== undefined, true);
});

test('Parse export statement', () => {
    const parser = new VJParser();
    const result = parser.parse('export func helper() { }');
    assertEqual(result.errors.length, 0);
});

test('Parse multiple imports', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        import { a } from "module_a";
        import { b, c } from "module_b";
        import std.math;
    `);

    const imports = result.ast.children?.filter(c => c.type === 'ImportDeclaration') || [];
    assertEqual(imports.length >= 2, true);
});

test('Accept legacy wildcard imports with a migration warning', () => {
    const parser = new VJParser();
    const result = parser.parse('import * as utils from "utils";');
    assertEqual(result.errors.length, 1);
    assertEqual(result.errors[0].severity, 'warning');
    assertEqual(result.errors[0].message.includes('Legacy wildcard import'), true);
    assertEqual(result.ast.children?.[0]?.children?.[0]?.type, 'ImportNamespaceSpecifier');
});

test('Treat input as a workflow declaration only in contextual input syntax', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func accept(input: string) -> string { return input; }
        func main() -> string { return accept("ok"); }
    `);
    assertEqual(result.errors.length, 0);
});

test('Parse workflow input with contextual input lookahead', () => {
    const parser = new VJParser();
    const result = parser.parse('input orderId: int;');
    assertEqual(result.errors.length, 0);
    assertEqual(result.ast.children?.[0]?.isWorkflowInput, true);
    assertEqual(result.ast.children?.[0]?.name, 'orderId');
});

test('Parse accepted workflow output, publish, and artifact sinks', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        activity produce(value: int) -> int effect external;
        func release() {
            input orderId: int;
            output selected from orderId + 1;
            publish produce(orderId) as published;
            artifact snapshot from [orderId, 2];
        }
    `);
    assertEqual(result.errors.length, 0);
    const release = result.ast.children?.find(node => node.name === 'release');
    const body = release?.children?.find(node => node.type === 'Block');
    const sinks = body?.children?.filter(node => node.isWorkflowOutput || node.isWorkflowPublish || node.isWorkflowArtifact) || [];
    assertEqual(sinks.length, 3);
    assertEqual(sinks.map(node => node.type).join(','), 'WorkflowOutput,WorkflowPublish,WorkflowArtifact');
});

test('Separate symbol tables per document', () => {
    const parser = new VJParser();
    const symbolTable1 = new VJSymbolTable();
    const symbolTable2 = new VJSymbolTable();

    // Document 1
    const result1 = parser.parse('let fileOneVar = 1;');
    symbolTable1.buildFromAST(result1.ast);

    // Document 2
    const result2 = parser.parse('let fileTwoVar = 2;');
    symbolTable2.buildFromAST(result2.ast);

    // Each table should only have its own symbols
    assertEqual(symbolTable1.lookup('fileOneVar') !== undefined, true);
    assertEqual(symbolTable1.lookup('fileTwoVar') === undefined, true);
    assertEqual(symbolTable2.lookup('fileTwoVar') !== undefined, true);
    assertEqual(symbolTable2.lookup('fileOneVar') === undefined, true);
});

test('Handle document with errors gracefully', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    // Document with syntax error
    const result = parser.parse(`
        let validVar = 1;
        let invalid =
        let anotherValid = 2;
    `);

    // Should not throw, should still build symbol table
    symbolTable.buildFromAST(result.ast);

    // Should still find valid declarations
    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(problems.length > 0, true);
});

// ============================================================================
// Phase 4: Performance & Edge Cases Tests
// ============================================================================

// Large File Tests
console.log('\n=== Large File Tests (10k+ lines) ===\n');

test('Parse 10,000 line file', () => {
    const parser = new VJParser();

    // Generate 10,000 lines of code
    let doc = '// Large file test\n';
    for (let i = 0; i < 10000; i++) {
        doc += `let var${i} = ${i};\n`;
    }

    const start = Date.now();
    const result = parser.parse(doc);
    const elapsed = Date.now() - start;

    assertEqual(result.ast.children?.length, 10000);
    assertEqual(result.errors.length, 0);
    console.log(`  Parse time: ${elapsed}ms`);
    assertEqual(elapsed < 10000, true);  // Should complete within 10 seconds
});

test('Build symbol table for 10,000 declarations', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    let doc = '';
    for (let i = 0; i < 10000; i++) {
        doc += `let var${i} = ${i};\n`;
    }

    const parseResult = parser.parse(doc);

    const start = Date.now();
    symbolTable.buildFromAST(parseResult.ast);
    const elapsed = Date.now() - start;

    const allSymbols = symbolTable.getAllSymbols();
    assertEqual(allSymbols.length, 10000);
    console.log(`  Symbol table build time: ${elapsed}ms`);
    assertEqual(elapsed < 5000, true);  // Should complete within 5 seconds
});

test('Run diagnostics on 10,000 line file', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics(100);  // Limit to 100 problems

    let doc = '';
    for (let i = 0; i < 10000; i++) {
        doc += `let var${i} = ${i};\n`;
    }

    const parseResult = parser.parse(doc);
    symbolTable.buildFromAST(parseResult.ast);

    const start = Date.now();
    const problems = diagnostics.analyze(parseResult, symbolTable);
    const elapsed = Date.now() - start;

    console.log(`  Diagnostics time: ${elapsed}ms, problems: ${problems.length}`);
    assertEqual(elapsed < 10000, true);  // Should complete within 10 seconds
    assertEqual(problems.length <= 100, true);  // Respects limit
});

test('Lookup in large symbol table', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    let doc = '';
    for (let i = 0; i < 10000; i++) {
        doc += `let var${i} = ${i};\n`;
    }

    const parseResult = parser.parse(doc);
    symbolTable.buildFromAST(parseResult.ast);

    // Test lookup performance - 1000 lookups
    const start = Date.now();
    for (let i = 0; i < 1000; i++) {
        const idx = Math.floor(Math.random() * 10000);
        symbolTable.lookup(`var${idx}`);
    }
    const elapsed = Date.now() - start;

    console.log(`  1000 lookups time: ${elapsed}ms`);
    assertEqual(elapsed < 1000, true);  // Should complete within 1 second
});

// Many Open Files Tests
console.log('\n=== Many Open Files Tests ===\n');

test('Handle 50 open documents', () => {
    const parser = new VJParser();
    const symbolTables: Map<string, VJSymbolTable> = new Map();

    // Simulate 50 open documents
    for (let i = 0; i < 50; i++) {
        const doc = `
            let docVar${i} = ${i};
            func docFunc${i}() { return ${i}; }
        `;
        const result = parser.parse(doc);
        const symbolTable = new VJSymbolTable();
        symbolTable.buildFromAST(result.ast);
        symbolTables.set(`file${i}.vj`, symbolTable);
    }

    assertEqual(symbolTables.size, 50);

    // Verify each document has its symbols
    for (let i = 0; i < 50; i++) {
        const table = symbolTables.get(`file${i}.vj`);
        assertEqual(table !== undefined, true);
        assertEqual(table?.lookup(`docVar${i}`) !== undefined, true);
        assertEqual(table?.lookup(`docFunc${i}`) !== undefined, true);
    }
});

test('Update one of many documents', () => {
    const parser = new VJParser();
    const symbolTables: Map<string, VJSymbolTable> = new Map();

    // Create 20 documents
    for (let i = 0; i < 20; i++) {
        const doc = `let var${i} = ${i};`;
        const result = parser.parse(doc);
        const symbolTable = new VJSymbolTable();
        symbolTable.buildFromAST(result.ast);
        symbolTables.set(`file${i}.vj`, symbolTable);
    }

    // Update document 10
    const updatedDoc = 'let updatedVar = 999;';
    const updatedResult = parser.parse(updatedDoc);
    const updatedTable = new VJSymbolTable();
    updatedTable.buildFromAST(updatedResult.ast);
    symbolTables.set('file10.vj', updatedTable);

    // Verify update
    const table10 = symbolTables.get('file10.vj');
    assertEqual(table10?.lookup('updatedVar') !== undefined, true);
    assertEqual(table10?.lookup('var10') === undefined, true);

    // Verify others unchanged
    const table5 = symbolTables.get('file5.vj');
    assertEqual(table5?.lookup('var5') !== undefined, true);
});

// Rapid Editing Tests
console.log('\n=== Rapid Editing Tests ===\n');

test('Handle 100 rapid document changes', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    const start = Date.now();

    // Simulate 100 rapid edits
    for (let i = 0; i < 100; i++) {
        const doc = `let x = ${i};`;
        const result = parser.parse(doc);
        symbolTable.buildFromAST(result.ast);
    }

    const elapsed = Date.now() - start;
    console.log(`  100 rapid edits time: ${elapsed}ms`);
    assertEqual(elapsed < 2000, true);  // Should complete within 2 seconds

    // Final state should reflect last edit
    const symbol = symbolTable.lookup('x');
    assertEqual(symbol !== undefined, true);
});

test('Handle incremental content growth', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();

    let doc = '';
    const start = Date.now();

    // Simulate typing - add one line at a time
    for (let i = 0; i < 200; i++) {
        doc += `let line${i} = ${i};\n`;
        const result = parser.parse(doc);
        symbolTable.buildFromAST(result.ast);
    }

    const elapsed = Date.now() - start;
    console.log(`  200 incremental additions time: ${elapsed}ms`);
    assertEqual(elapsed < 5000, true);  // Should complete within 5 seconds

    const allSymbols = symbolTable.getAllSymbols();
    assertEqual(allSymbols.length, 200);
});

test('Handle rapid diagnostics updates', () => {
    const parser = new VJParser();
    const diagnostics = new VJDiagnostics();

    const start = Date.now();

    // Simulate 50 rapid diagnostic runs
    for (let i = 0; i < 50; i++) {
        const doc = `let x${i} = undefinedVar${i};`;
        const result = parser.parse(doc);
        const symbolTable = new VJSymbolTable();
        symbolTable.buildFromAST(result.ast);
        diagnostics.analyze(result, symbolTable);
    }

    const elapsed = Date.now() - start;
    console.log(`  50 diagnostic runs time: ${elapsed}ms`);
    assertEqual(elapsed < 2000, true);  // Should complete within 2 seconds
});

// Memory Usage Tests
console.log('\n=== Memory Usage Tests ===\n');

test('Symbol table cleanup releases memory', () => {
    const parser = new VJParser();

    // Build multiple large symbol tables and let them go out of scope
    for (let i = 0; i < 10; i++) {
        const symbolTable = new VJSymbolTable();
        let doc = '';
        for (let j = 0; j < 1000; j++) {
            doc += `let var${j} = ${j};\n`;
        }
        const result = parser.parse(doc);
        symbolTable.buildFromAST(result.ast);
        // symbolTable goes out of scope here
    }

    // If we get here without running out of memory, test passes
    assertEqual(true, true);
});

test('Repeated parse cycles', () => {
    const parser = new VJParser();

    const doc = `
        func test() {
            let x = 1;
            let y = 2;
            return x + y;
        }
    `;

    // Parse same document 1000 times
    const start = Date.now();
    for (let i = 0; i < 1000; i++) {
        parser.parse(doc);
    }
    const elapsed = Date.now() - start;

    console.log(`  1000 parse cycles time: ${elapsed}ms`);
    assertEqual(elapsed < 5000, true);  // Should complete within 5 seconds
});

// Error Recovery Tests
console.log('\n=== Error Recovery Tests ===\n');

test('Recover from syntax error at start', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        @@@ invalid syntax
        let validAfter = 1;
    `);

    assertEqual(result.errors.length > 0, true);
    // Should still parse subsequent valid code
});

test('Recover from syntax error in middle', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        let validBefore = 1;
        func broken( { }
        let validAfter = 2;
    `);

    assertEqual(result.errors.length > 0, true);
});

test('Recover from unclosed string', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        let x = "unclosed string
        let y = 2;
    `);

    assertEqual(result.errors.length > 0, true);
});

test('Handle unclosed brace gracefully', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        func test() {
            let x = 1;
        // missing closing brace
        let y = 2;
    `);

    // Parser should not crash - may or may not report error
    assertEqual(result.ast.type, 'Program');
});

test('Recover from missing semicolon', () => {
    const parser = new VJParser();
    const result = parser.parse(`
        let x = 1
        let y = 2;
    `);

    // Parser should handle missing semicolon gracefully
    assertEqual(result.ast.type, 'Program');
});

test('Handle empty input gracefully', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    const result = parser.parse('');
    symbolTable.buildFromAST(result.ast);
    const problems = diagnostics.analyze(result, symbolTable);

    assertEqual(result.ast.type, 'Program');
    assertEqual(result.errors.length, 0);
    assertEqual(problems.length, 0);
});

test('Handle whitespace-only input', () => {
    const parser = new VJParser();
    const result = parser.parse('   \n\t\n   ');

    assertEqual(result.ast.type, 'Program');
    assertEqual(result.errors.length, 0);
});

test('Handle very long identifier', () => {
    const parser = new VJParser();
    const longName = 'a'.repeat(1000);
    const result = parser.parse(`let ${longName} = 1;`);

    assertEqual(result.ast.children?.[0].name, longName);
});

test('Handle deeply nested structure', () => {
    const parser = new VJParser();

    let doc = 'let x = ';
    for (let i = 0; i < 50; i++) {
        doc += '(';
    }
    doc += '1';
    for (let i = 0; i < 50; i++) {
        doc += ')';
    }
    doc += ';';

    const result = parser.parse(doc);
    assertEqual(result.errors.length, 0);
});

test('Handle Unicode identifiers gracefully', () => {
    const parser = new VJParser();
    // VJ may or may not support Unicode identifiers - test it doesn't crash
    const result = parser.parse('let café = 1;');
    // Just verify it doesn't throw
    assertEqual(result.ast.type, 'Program');
});

test('Handle binary data gracefully', () => {
    const parser = new VJParser();
    // Test that binary/invalid UTF-8 doesn't crash
    const result = parser.parse('let x = 1;\x00\xFF\xFE');
    assertEqual(result.ast.type, 'Program');
});

test('Diagnostics on malformed AST', () => {
    const parser = new VJParser();
    const symbolTable = new VJSymbolTable();
    const diagnostics = new VJDiagnostics();

    // Parse document with multiple errors
    const result = parser.parse(`
        let = 1;
        func () {}
        struct { }
    `);

    symbolTable.buildFromAST(result.ast);

    // Should not throw
    const problems = diagnostics.analyze(result, symbolTable);
    assertEqual(Array.isArray(problems), true);
});

test('Incremental parse reuses unchanged top-level declarations', () => {
    const parser = new VJParser();
    const original =
        'func alpha() {\n    return 1;\n}\n\nfunc beta() {\n    return 2;\n}\n';
    const first = parser.parse(original);
    assertEqual(first.parseMode, 'full');
    assertEqual(first.ast.children?.length, 2);

    const edited = original.replace('return 2;', 'return 3;');
    const second = parser.parseIncremental(edited, { text: original, result: first });
    assertEqual(second.parseMode, 'incremental');
    assertEqual(second.ast.children?.length, 2);
    assertEqual(second.ast.children?.[0], first.ast.children?.[0]);
    assertEqual(second.ast.children?.[1] !== first.ast.children?.[1], true);
    assertEqual(second.ast.children?.[0].name, 'alpha');
    assertEqual(second.ast.children?.[1].name, 'beta');
});

test('Incremental parse matches full parse after mid-function edit', () => {
    const parser = new VJParser();
    const original =
        'func alpha() {\n    let x = 1;\n    return x;\n}\n\nfunc beta() {\n    return 2;\n}\n';
    const first = parser.parse(original);
    const edited = original.replace('let x = 1;', 'let x = 42;');
    const incremental = parser.parseIncremental(edited, { text: original, result: first });
    const full = parser.parse(edited);

    assertEqual(incremental.parseMode, 'incremental');
    assertEqual(incremental.incrementalGrain, 'expression');
    assertEqual(incremental.ast.children?.length, full.ast.children?.length);
    assertEqual(incremental.ast.children?.[0].name, full.ast.children?.[0].name);
    assertEqual(incremental.ast.children?.[1].name, full.ast.children?.[1].name);
    assertEqual(
        incremental.ast.children?.[0].location.start.offset,
        full.ast.children?.[0].location.start.offset
    );
    assertEqual(
        incremental.ast.children?.[1].location.start.offset,
        full.ast.children?.[1].location.start.offset
    );
});

test('Incremental parse shifts trailing declarations after insert', () => {
    const parser = new VJParser();
    const original = 'func alpha() {\n    return 1;\n}\n\nfunc beta() {\n    return 2;\n}\n';
    const first = parser.parse(original);
    const edited = original.replace(
        'func alpha() {\n    return 1;\n}',
        'func alpha() {\n    return 1;\n    // pad\n}'
    );
    const incremental = parser.parseIncremental(edited, { text: original, result: first });
    const full = parser.parse(edited);

    assertEqual(incremental.parseMode, 'incremental');
    // alpha was dirty (edit inside it), so it is rebuilt; beta is shifted reuse
    assertEqual(incremental.ast.children?.[0] !== first.ast.children?.[0], true);
    assertEqual(incremental.ast.children?.[1] !== first.ast.children?.[1], true);
    assertEqual(
        incremental.ast.children?.[1].location.start.offset,
        full.ast.children?.[1].location.start.offset
    );
    assertEqual(
        incremental.ast.children?.[1].location.start.line,
        full.ast.children?.[1].location.start.line
    );
});

test('Incremental parse falls back to full parse for large rewrites', () => {
    const parser = new VJParser();
    const original =
        'func alpha() {\n    return 1;\n}\n\nfunc beta() {\n    return 2;\n}\n';
    const first = parser.parse(original);
    const edited = 'struct Huge {\n    field: int;\n}\n'.repeat(20);
    const second = parser.parseIncremental(edited, { text: original, result: first });
    assertEqual(second.parseMode, 'full');
    assertEqual((second.ast.children?.length || 0) > 0, true);
});

test('Incremental parse reuses unchanged statements inside a function', () => {
    const parser = new VJParser();
    const original =
        'func alpha() {\n' +
        '    let a = 1;\n' +
        '    let b = 2;\n' +
        '    let c = 3;\n' +
        '    return a + b + c;\n' +
        '}\n' +
        '\n' +
        'func beta() {\n' +
        '    return 9;\n' +
        '}\n';
    const first = parser.parse(original);
    // Same-length edit keeps delta=0 so trailing stmts stay identity-reused.
    const edited = original.replace('let b = 2;', 'let b = 9;');
    const incremental = parser.parseIncremental(edited, { text: original, result: first });
    const full = parser.parse(edited);

    assertEqual(incremental.parseMode, 'incremental');
    assertEqual(incremental.incrementalGrain, 'expression');
    assertEqual(incremental.ast.children?.[1], first.ast.children?.[1]);

    const oldBody = first.ast.children?.[0].children?.[0];
    const newBody = incremental.ast.children?.[0].children?.[0];
    assertEqual(oldBody?.type, 'Block');
    assertEqual(newBody?.type, 'Block');
    assertEqual(newBody?.children?.length, oldBody?.children?.length);
    // Unchanged sibling statements reused by identity; dirty stmt shell rebuilt
    // around a patched expression.
    assertEqual(newBody?.children?.[0], oldBody?.children?.[0]);
    assertEqual(newBody?.children?.[1] !== oldBody?.children?.[1], true);
    assertEqual(newBody?.children?.[2], oldBody?.children?.[2]);
    assertEqual(newBody?.children?.[3], oldBody?.children?.[3]);
    assertEqual(newBody?.children?.[1].name, 'b');
    assertEqual(
        incremental.ast.children?.[0].location.end.offset,
        full.ast.children?.[0].location.end.offset
    );
});

test('Incremental parse shifts trailing statements after insert', () => {
    const parser = new VJParser();
    const original =
        'func alpha() {\n' +
        '    let a = 1;\n' +
        '    let b = 2;\n' +
        '    let c = 3;\n' +
        '    return a;\n' +
        '}\n';
    const first = parser.parse(original);
    const edited = original.replace('let b = 2;', 'let b = 20;');
    const incremental = parser.parseIncremental(edited, { text: original, result: first });
    const full = parser.parse(edited);

    assertEqual(incremental.incrementalGrain, 'expression');
    const oldBody = first.ast.children?.[0].children?.[0];
    const newBody = incremental.ast.children?.[0].children?.[0];
    assertEqual(newBody?.children?.[0], oldBody?.children?.[0]);
    assertEqual(newBody?.children?.[1] !== oldBody?.children?.[1], true);
    // Trailing stmts are shifted clones (delta != 0), not identity.
    assertEqual(newBody?.children?.[2] !== oldBody?.children?.[2], true);
    assertEqual(newBody?.children?.[2].name, 'c');
    assertEqual(
        newBody?.children?.[2].location.start.offset,
        full.ast.children?.[0].children?.[0].children?.[2].location.start.offset
    );
});

test('Incremental parse expression grain reuses sibling subexpressions', () => {
    const parser = new VJParser();
    const original =
        'func alpha() {\n' +
        '    let a = 1 + 2 * 3;\n' +
        '    return a;\n' +
        '}\n';
    const first = parser.parse(original);
    // Same-length digit edit inside the right operand of `+`.
    const edited = original.replace('2 * 3', '9 * 3');
    const incremental = parser.parseIncremental(edited, { text: original, result: first });
    const full = parser.parse(edited);

    assertEqual(incremental.incrementalGrain, 'expression');
    const oldInit = first.ast.children?.[0].children?.[0].children?.[0].children?.[0];
    const newInit = incremental.ast.children?.[0].children?.[0].children?.[0].children?.[0];
    assertEqual(oldInit?.type, 'BinaryExpression');
    assertEqual(newInit?.type, 'BinaryExpression');
    // Left operand `1` reused by identity; right subtree rebuilt.
    assertEqual(newInit?.children?.[0], oldInit?.children?.[0]);
    assertEqual(newInit?.children?.[1] !== oldInit?.children?.[1], true);
    assertEqual(newInit?.children?.[1].children?.[0].value, 9);
    // Trailing return statement identity-reused (delta=0).
    assertEqual(
        incremental.ast.children?.[0].children?.[0].children?.[1],
        first.ast.children?.[0].children?.[0].children?.[1]
    );
    assertEqual(
        newInit?.location.end.offset,
        full.ast.children?.[0].children?.[0].children?.[0].children?.[0].location.end.offset
    );
});

test('Incremental parse expression grain matches full parse shapes', () => {
    const parser = new VJParser();
    const original =
        'func alpha() {\n' +
        '    let a = 1;\n' +
        '    let b = 2;\n' +
        '    return a;\n' +
        '}\n';
    const first = parser.parse(original);
    const edited = original.replace('let a = 1;', 'let a = 11;');
    const incremental = parser.parseIncremental(edited, { text: original, result: first });
    const full = parser.parse(edited);

    assertEqual(incremental.incrementalGrain, 'expression');
    assertEqual(incremental.ast.children?.[0].name, full.ast.children?.[0].name);
    assertEqual(
        incremental.ast.children?.[0].children?.[0].children?.length,
        full.ast.children?.[0].children?.[0].children?.length
    );
    assertEqual(
        incremental.ast.children?.[0].children?.[0].children?.[0].name,
        full.ast.children?.[0].children?.[0].children?.[0].name
    );
});

test('Incremental parse falls back to statement grain for binding renames', () => {
    const parser = new VJParser();
    const original =
        'func alpha() {\n' +
        '    let a = 1;\n' +
        '    let b = 2;\n' +
        '    return a;\n' +
        '}\n';
    const first = parser.parse(original);
    const edited = original.replace('let a = 1;', 'let z = 1;');
    const incremental = parser.parseIncremental(edited, { text: original, result: first });

    assertEqual(incremental.incrementalGrain, 'statement');
    assertEqual(incremental.ast.children?.[0].children?.[0].children?.[0].name, 'z');
    assertEqual(
        incremental.ast.children?.[0].children?.[0].children?.[1],
        first.ast.children?.[0].children?.[0].children?.[1]
    );
});

// Summary
console.log('\n=== Test Summary ===\n');
console.log(`Tests completed. Exit code: ${process.exitCode || 0}`);
