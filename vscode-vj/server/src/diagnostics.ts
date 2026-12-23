/**
 * VJ Language Diagnostics for LSP
 *
 * Provides error detection and analysis
 */

import { Diagnostic, DiagnosticSeverity, Range, Position } from 'vscode-languageserver';
import { ParseResult, ASTNode } from './parser';
import { VJSymbolTable } from './symbols';
import { resolveInterfaceMethodNode } from './memberCompletion';

type DeclaredBindingKind = 'variable' | 'function' | 'parameter';

export class VJDiagnostics {
    private maxProblems: number;
    private problems: Diagnostic[] = [];
    private problemSignatures: Set<string> = new Set();
    private declaredVariables: Map<string, ASTNode['location']> = new Map();
    private declaredBindingKinds: Map<string, DeclaredBindingKind> = new Map();
    private usedVariables: Set<string> = new Set();
    private insideStruct: number = 0;
    private hasConditionalCompilation: boolean = false;
    private importedNames: Set<string> = new Set();
    /** Local import bindings eligible for unused-import (name → location). */
    private importedBindings: Map<string, ASTNode['location']> = new Map();
    /** Scoped binding types for GRAMMAR-045 (explicit `any` only). */
    private typeScopes: Map<string, string>[] = [new Map()];
    private mutableScopes: Map<string, boolean>[] = [new Map()];
    /** Nesting depth of `async func` bodies for await-outside-async checks. */
    private asyncDepth = 0;
    private currentAst: ASTNode | null = null;

    private static readonly TYPE_STRING_NOISE = new Set([
        'int', 'float', 'string', 'bool', 'void', 'any', 'object', 'never',
        'i8', 'i16', 'i32', 'i64', 'u8', 'u16', 'u32', 'u64', 'f32', 'f64', 'uint', 'char',
        'func', 'mut', 'const', 'readonly', 'true', 'false', 'null', 'undefined'
    ]);

    constructor(maxProblems: number = 100) {
        this.maxProblems = maxProblems;
    }

    analyze(parseResult: ParseResult, symbolTable: VJSymbolTable, externalNames?: Iterable<string>): Diagnostic[] {
        this.problems = [];
        this.problemSignatures.clear();
        this.declaredVariables.clear();
        this.declaredBindingKinds.clear();
        this.usedVariables.clear();
        this.insideStruct = 0;
        this.importedNames.clear();
        this.importedBindings.clear();
        this.typeScopes = [new Map()];
        this.mutableScopes = [new Map()];
        this.asyncDepth = 0;
        this.currentAst = parseResult.ast;

        // Extract imported module names
        this.extractImportedNames(parseResult);

        if (externalNames) {
            for (const name of externalNames) {
                if (name) {
                    this.importedNames.add(name);
                }
            }
        }

        // Extract macro names from #define preprocessor directives
        this.extractMacroNames(parseResult, symbolTable);

        // Check for conditional compilation (#if/#ifdef/#ifndef)
        this.hasConditionalCompilation = parseResult.tokens.some(
            t => t.type === 'PREPROCESSOR' && /^#\s*(if|ifdef|ifndef)\b/.test(t.value)
        );

        // Add parse errors
        for (const error of parseResult.errors) {
            if (this.problems.length >= this.maxProblems) break;

            // Validate error location
            const line = Math.max(0, (error.line || 1) - 1);
            const column = Math.max(0, (error.column || 1) - 1);
            const length = error.length || 1;

            this.problems.push({
                severity: this.getSeverity(error.severity),
                range: Range.create(
                    Position.create(line, column),
                    Position.create(line, column + length)
                ),
                message: error.message,
                source: 'vj',
                code: 'parse-error'
            });
        }

        // Analyze AST
        this.analyzeNode(parseResult.ast, symbolTable);

        // Check for unused variables / imports
        this.checkUnusedVariables();
        this.checkUnusedImports();

        return this.problems;
    }

    analyzeWithExternalNames(
        parseResult: ParseResult,
        symbolTable: VJSymbolTable,
        externalNames: Iterable<string>
    ): Diagnostic[] {
        return this.analyze(parseResult, symbolTable, externalNames);
    }

    private getSeverity(severity: string): DiagnosticSeverity {
        switch (severity) {
            case 'error': return DiagnosticSeverity.Error;
            case 'warning': return DiagnosticSeverity.Warning;
            case 'info': return DiagnosticSeverity.Information;
            default: return DiagnosticSeverity.Error;
        }
    }

    private pushTypeScope(): void {
        this.typeScopes.push(new Map());
        this.mutableScopes.push(new Map());
    }

    private popTypeScope(): void {
        if (this.typeScopes.length > 1) {
            this.typeScopes.pop();
            this.mutableScopes.pop();
        }
    }

    private declareBindingType(name: string, dataType?: string): void {
        // Untyped bindings are unknown — only explicit `: any` triggers hard-any rules.
        this.typeScopes[this.typeScopes.length - 1].set(name, dataType || 'unknown');
    }

    private lookupBindingType(name: string, symbolTable: VJSymbolTable): string | undefined {
        for (let i = this.typeScopes.length - 1; i >= 0; i--) {
            const type = this.typeScopes[i].get(name);
            if (type !== undefined) {
                return type;
            }
        }
        return symbolTable.lookup(name)?.type;
    }

    private hasScopedBinding(name: string): boolean {
        return this.typeScopes.slice(1).some(scope => scope.has(name));
    }

    private analyzeNode(node: ASTNode, symbolTable: VJSymbolTable): void {
        if (this.problems.length >= this.maxProblems) return;

        switch (node.type) {
            case 'Program':
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                break;

            case 'Block':
                this.pushTypeScope();
                this.analyzeBlockStatements(node, symbolTable);
                this.popTypeScope();
                break;

            case 'VariableDeclaration':
                this.analyzeVariableDeclaration(node, symbolTable);
                break;

            case 'VariableDeclarationList':
                // Handle comma-separated declarations: let a = 1, b = 2, c = 3
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                break;

            case 'FunctionDeclaration': {
                const outerAsyncDepth = this.asyncDepth;
                this.asyncDepth = node.modifiers?.includes('async') ? 1 : 0;
                this.analyzeFunctionDeclaration(node, symbolTable);
                this.asyncDepth = outerAsyncDepth;
                break;
            }

            case 'ExportDeclaration':
                this.markExportUsed(node);
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                break;

            case 'Identifier':
                this.analyzeIdentifier(node, symbolTable);
                break;

            case 'CallExpression':
                this.analyzeCallExpression(node, symbolTable);
                break;

            case 'AwaitExpression':
                this.analyzeAwaitExpression(node, symbolTable);
                break;

            case 'AssignmentExpression':
                this.analyzeAssignment(node, symbolTable);
                break;

            case 'MemberExpression':
            case 'OptionalMemberExpression':
                this.analyzeMemberAccess(node, symbolTable);
                break;

            case 'CastExpression':
                this.markTypeStringUsed(node.dataType);
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                break;

            case 'StructInstantiation':
                if (node.name) {
                    this.usedVariables.add(node.name);
                }
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                break;

            case 'GenericReference':
                if (node.name) {
                    this.usedVariables.add(node.name);
                }
                this.markTypeStringUsed(node.value);
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                break;

            case 'ReturnStatement':
                this.analyzeReturn(node, symbolTable);
                break;

            case 'BinaryExpression':
                this.analyzeBinaryExpression(node, symbolTable);
                break;

            case 'IfStatement':
            case 'WhileStatement':
            case 'ForStatement':
                this.analyzeControlFlow(node, symbolTable);
                break;

            case 'ForRangeStatement':
            case 'ForInStatement':
                this.analyzeForBindingLoop(node, symbolTable);
                break;

            case 'WorkflowBlock':
                this.analyzeWorkflowBlock(node, symbolTable);
                break;

            case 'MatchExpression':
                this.analyzeMatchExpression(node, symbolTable);
                break;

            case 'StructDeclaration':
                this.insideStruct++;
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                this.insideStruct--;
                break;

            case 'LetBinding':
                // if-let binding: register the bound variable
                if (node.name) {
                    this.declareBinding(node.name, node.location, 'variable');
                    this.usedVariables.add(node.name);
                    this.declareBindingType(node.name, node.dataType);
                }
                this.checkPublicTypeAnnotation(node.dataType, node.location, 'binding');
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                break;

            case 'CatchClause':
                // catch(e) or catch(e: TypeError) — register the exception variable
                if (node.name && node.name !== '_') {
                    this.declareBinding(node.name, node.location, 'variable');
                    this.declareBindingType(node.name, node.dataType);
                }
                this.checkPublicTypeAnnotation(node.dataType, node.location, 'catch binding');
                this.markTypeStringUsed(node.dataType);
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                break;

            case 'StructField':
            case 'TypeAlias':
                this.checkPublicTypeAnnotation(node.dataType, node.location, 'declared');
                this.markTypeStringUsed(node.dataType);
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                break;

            case 'LambdaExpression':
                this.analyzeLambdaExpression(node, symbolTable);
                break;

            default:
                node.children?.forEach(child => this.analyzeNode(child, symbolTable));
                break;
        }
    }

    private markExportUsed(node: ASTNode): void {
        for (const child of node.children || []) {
            if (child.type === 'ExportSpecifier') {
                const exportedName = child.value || child.name;
                if (exportedName) {
                    this.usedVariables.add(exportedName);
                }
                continue;
            }
            if (child.name) {
                this.usedVariables.add(child.name);
            }
        }
    }

    private declareBinding(
        name: string,
        location: ASTNode['location'],
        kind: DeclaredBindingKind
    ): void {
        this.declaredVariables.set(name, location);
        this.declaredBindingKinds.set(name, kind);
    }

    private analyzeVariableDeclaration(node: ASTNode, symbolTable: VJSymbolTable): void {
        if (!node.name) return;

        // Allow variable shadowing - VJ supports redeclaring variables with the same name
        this.declareBinding(node.name, node.location, 'variable');
        this.declareBindingType(node.name, node.dataType);
        this.checkPublicTypeAnnotation(node.dataType, node.location, 'declared');
        this.markTypeStringUsed(node.dataType);

        // Check for const without initializer
        let isConst = false;
        let isMutable = false;
        if (node.value) {
            try {
                const parsed = JSON.parse(node.value);
                isConst = parsed.kind === 'const';
                isMutable = parsed.mutable === true || parsed.kind === 'mut';
            } catch {
                isConst = node.value === 'const';
            }
        }
        this.mutableScopes[this.mutableScopes.length - 1].set(node.name, !isConst && isMutable);
        if (isConst && (!node.children || node.children.length === 0)) {
            this.addProblem(
                DiagnosticSeverity.Error,
                node.location,
                `Const declaration '${node.name}' must have an initializer`,
                'const-no-init'
            );
        }

        // VJLANG-GRAMMAR-045: soft any → concrete T requires `as T`
        const init = node.children?.[0];
        if (node.dataType && init && this.isConcreteProductType(node.dataType)) {
            if (this.expressionIsBareAny(init, symbolTable)) {
                this.addProblem(
                    DiagnosticSeverity.Error,
                    node.location,
                    `Cannot soft-assign any to '${node.dataType}'; narrow with \`as ${node.dataType}\``,
                    'hard-any-assign'
                );
            }
        }

        // Analyze initializer
        node.children?.forEach(child => this.analyzeNode(child, symbolTable));
    }

    private analyzeFunctionDeclaration(node: ASTNode, symbolTable: VJSymbolTable): void {
        if (!node.name) return;

        // Register function name as declared (kind drives unused message wording)
        this.declareBinding(node.name, node.location, 'function');
        this.declareBindingType(node.name, node.dataType || 'function');
        // Program entry points are invoked by the runtime, not by source call sites.
        if (node.name === 'main') {
            this.usedVariables.add(node.name);
        }

        // Check for duplicate function — suppress for struct methods and conditional compilation
        const declarations = this.topLevelFunctions(node.name);
        if (this.insideStruct === 0 && !this.hasConditionalCompilation &&
            declarations.some(previous => previous !== node &&
                previous.location.start.offset < node.location.start.offset &&
                this.sameCallableParameters(previous, node))) {
                this.addProblem(
                    DiagnosticSeverity.Warning,
                    node.location,
                    `Function '${node.name}' is already defined`,
                    'duplicate-function'
                );
        }

        // Track function parameters in a type scope that outlives nested Block scopes.
        this.pushTypeScope();
        const params = node.children?.filter(c => c.type === 'Parameter') || [];
        const paramNames = new Set<string>();

        for (const param of params) {
            if (param.name) {
                if (paramNames.has(param.name)) {
                    this.addProblem(
                        DiagnosticSeverity.Error,
                        param.location,
                        `Duplicate parameter name '${param.name}'`,
                        'duplicate-param'
                    );
                }
                paramNames.add(param.name);
                this.declareBindingType(param.name, param.dataType);
                this.checkPublicTypeAnnotation(param.dataType, param.location, 'parameter');
                this.markTypeStringUsed(param.dataType);
                // Params count as declared for unused tracking; undefined uses typeScopes.
                this.declareBinding(param.name, param.location, 'parameter');
            }
        }

        this.checkPublicTypeAnnotation(node.dataType, node.location, 'return');
        this.markTypeStringUsed(node.dataType);

        // Analyze function body
        const body = node.children?.find(c => c.type === 'Block');
        if (body) {
            this.analyzeNode(body, symbolTable);
        }

        // Check for missing return (if return type specified)
        if (node.returnType && node.returnType !== 'void') {
            if (!body || !this.statementExitsUnconditionally(body)) {
                this.addProblem(
                    DiagnosticSeverity.Warning,
                    node.location,
                    `Function '${node.name}' should return a value of type '${node.returnType}'`,
                    'missing-return'
                );
            }
        }

        this.popTypeScope();
    }


    /**
     * Analyze block statements in order; flag statements after an unconditional
     * exit (`return` / `throw`, or if/else where both branches exit) as unreachable.
     */
    private analyzeBlockStatements(node: ASTNode, symbolTable: VJSymbolTable): void {
        const children = node.children || [];
        let unreachable = false;
        for (const child of children) {
            if (unreachable && child.location) {
                this.addProblem(
                    DiagnosticSeverity.Warning,
                    child.location,
                    'Unreachable code',
                    'unreachable-code'
                );
            }
            this.analyzeNode(child, symbolTable);
            if (this.statementExitsUnconditionally(child)) {
                unreachable = true;
            }
        }
    }

    /** True when executing `node` always leaves the enclosing function/block. */
    private statementExitsUnconditionally(node: ASTNode): boolean {
        if (node.type === 'ReturnStatement' || node.type === 'ThrowStatement') {
            return true;
        }
        if (node.type === 'Block') {
            for (const child of node.children || []) {
                if (this.statementExitsUnconditionally(child)) {
                    return true;
                }
            }
            return false;
        }
        if (node.type === 'IfStatement') {
            const kids = node.children || [];
            // children: [condition, then, else?]
            if (kids.length < 3) {
                return false;
            }
            return (
                this.statementExitsUnconditionally(kids[1]) &&
                this.statementExitsUnconditionally(kids[2])
            );
        }
        if (node.type === 'MatchExpression') {
            const arms = (node.children || []).filter(c => c.type === 'MatchArm');
            if (arms.length === 0) {
                return false;
            }
            return arms.every(arm => {
                const body = arm.children?.[1];
                return !!body && this.statementExitsUnconditionally(body);
            });
        }
        if (node.type === 'TryStatement') {
            const kids = node.children || [];
            if (kids.length === 0) {
                return false;
            }
            const tryBlock = kids[0];
            const catches = kids.filter(c => c.type === 'CatchClause');
            const finallyBlock = kids.find(
                (c, index) => index > 0 && c.type === 'Block'
            );
            if (finallyBlock && this.statementExitsUnconditionally(finallyBlock)) return true;
            if (catches.length === 0) {
                return this.statementExitsUnconditionally(tryBlock);
            }
            return (
                this.statementExitsUnconditionally(tryBlock) &&
                catches.every(clause =>
                    this.statementExitsUnconditionally(clause.children?.[0] || clause)
                )
            );
        }
        return false;
    }

    private analyzeScopeResolution(node: ASTNode, symbolTable: VJSymbolTable): void {
        if (!node.children || node.children.length === 0) return;

        const leftSide = node.children[0];

        // For qualified names like utils::helper, check if the module/namespace exists
        // But only if it's a simple identifier (not a nested expression)
        if (leftSide.type === 'Identifier' && leftSide.name) {
            const moduleSymbol = symbolTable.lookup(leftSide.name);
            if (!moduleSymbol && !this.isBuiltin(leftSide.name)) {
                // Only report error if we're not inside a call expression context
                // (the call expression analyzer will handle function resolution)
                this.addProblem(
                    DiagnosticSeverity.Error,
                    leftSide.location,
                    `'${leftSide.name}' is not defined`,
                    'undefined-variable'
                );
            }
        }

        // Don't recursively analyze the left side to avoid double-checking identifiers
    }

    private analyzeIdentifier(node: ASTNode, symbolTable: VJSymbolTable): void {
        if (!node.name) return;

        this.usedVariables.add(node.name);

        // Prefer scoped bindings (params / locals). After locals stopped writing into the
        // flat symbol map, symbolTable.lookup alone misses in-scope parameters.
        if (this.isDefinedName(node.name, symbolTable)) {
            return;
        }

        this.addProblem(
            DiagnosticSeverity.Error,
            node.location,
            `'${node.name}' is not defined`,
            'undefined-variable'
        );
    }

    private isDefinedName(name: string, symbolTable: VJSymbolTable): boolean {
        if (name.includes('::')) {
            return true;
        }
        if (this.lookupBindingType(name, symbolTable) !== undefined) {
            return true;
        }
        if (this.importedNames.has(name)) {
            return true;
        }
        if (this.isBuiltin(name)) {
            return true;
        }
        return false;
    }

    private analyzeCallExpression(node: ASTNode, symbolTable: VJSymbolTable): void {
        if (!node.children || node.children.length === 0) return;

        const callee = node.children[0];
        const args = node.children.slice(1);
        // An accepted Activity `call() with value` transports one argument
        // through the workflow data-flow suffix. Keep it out of the generic
        // CallExpression children, but include it in call validation.
        const callArgs = node.workflowWith ? [...args, node.workflowWith] : args;

        // Analyze callee
        this.analyzeNode(callee, symbolTable);

        // For macro calls (ALL_CAPS callee), don't check arguments as undefined
        // because macro arguments are often tokens/labels, not variable references
        const isMacroCall = callee.type === 'Identifier' && callee.name &&
            (this.macroNames.has(callee.name) || /^[A-Z][A-Z0-9_]{1,}$/.test(callee.name));

        if (!isMacroCall) {
            // Analyze arguments (only for non-macro calls)
            args.forEach(arg => this.analyzeNode(arg, symbolTable));
        }
        if (node.workflowWith) {
            this.analyzeNode(node.workflowWith, symbolTable);
        }

        // Equal-score constrained interface methods are ambiguous at the call site.
        if (
            this.currentAst &&
            (callee.type === 'MemberExpression' || callee.type === 'OptionalMemberExpression') &&
            callee.name &&
            callee.children?.[0]?.type === 'Identifier' &&
            callee.children[0].name
        ) {
            const receiverName = callee.children[0].name;
            const constraints = symbolTable.getBindingConstraintTypes(receiverName);
            if (constraints.length > 1) {
                const argumentTypes = callArgs.map(arg => this.inferArgumentTypeName(arg, symbolTable));
                const resolution = resolveInterfaceMethodNode(
                    this.currentAst,
                    constraints,
                    callee.name,
                    callArgs.length,
                    argumentTypes
                );
                if (resolution.ambiguous) {
                    this.addProblem(
                        DiagnosticSeverity.Error,
                        callee.location || node.location,
                        `Ambiguous constrained method '${callee.name}'`,
                        'ambiguous-constrained-method'
                    );
                }
            }
        }

        // Check function call
        if (callee.type === 'Identifier' && callee.name) {
            if (callee.name === 'assert' && callArgs.length < 2) {
                this.addProblem(DiagnosticSeverity.Error, node.location,
                    `Expected at least 2 arguments, but got ${callArgs.length}`, 'wrong-arg-count');
            }
            const candidates = this.hasScopedBinding(callee.name) ? [] :
                this.topLevelFunctions(callee.name);
            if (candidates.length > 0 && !candidates.some(candidate =>
                this.callMatches(candidate, callArgs, symbolTable))) {
                this.addProblem(DiagnosticSeverity.Error, node.location,
                    `No overload of '${callee.name}' accepts ${callArgs.length} argument(s)`,
                    'wrong-arg-count');
            } else if (candidates.length === 0 && !this.hasScopedBinding(callee.name)) {
                const symbol = symbolTable.lookup(callee.name);
                if (symbol?.kind === 'function' && symbol.parameters) {
                    const required = symbol.parameters.filter(parameter =>
                        !parameter.defaultValue && !parameter.type.endsWith('...')).length;
                    const variadic = symbol.parameters.at(-1)?.type.endsWith('...') === true;
                    if (callArgs.length < required || (!variadic && callArgs.length > symbol.parameters.length)) {
                        this.addProblem(DiagnosticSeverity.Error, node.location,
                            `Expected ${required}${variadic ? ' or more' : ` to ${symbol.parameters.length}`} ` +
                            `arguments, but got ${callArgs.length}`, 'wrong-arg-count');
                    }
                }
            }
        }
        if ((callee.type === 'MemberExpression' || callee.type === 'OptionalMemberExpression') &&
            callee.name && callee.children?.[0]) {
            const receiver = callee.children[0];
            const receiverType = receiver.type === 'Identifier' && receiver.name
                ? (this.lookupBindingType(receiver.name, symbolTable) === 'unknown'
                    ? symbolTable.getBindingType(receiver.name)
                    : this.lookupBindingType(receiver.name, symbolTable))
                : receiver.type === 'StructInstantiation' ? receiver.name : undefined;
            const candidates = this.memberFunctions(receiverType, callee.name);
            if (candidates.length > 0 && !candidates.some(candidate =>
                this.callMatches(candidate, callArgs, symbolTable, true))) {
                this.addProblem(DiagnosticSeverity.Error, node.location,
                    `No method '${callee.name}' accepts ${callArgs.length} argument(s)`,
                    'wrong-arg-count');
            }
        }
    }

    private topLevelFunctions(name: string): ASTNode[] {
        return (this.currentAst?.children || []).flatMap(child =>
            child.type === 'ExportDeclaration' ? child.children || [] : [child])
            .filter(child => child.type === 'FunctionDeclaration' && child.name === name);
    }

    private sameCallableParameters(left: ASTNode, right: ASTNode): boolean {
        const types = (node: ASTNode): string[] =>
            (node.children || []).filter(child => child.type === 'Parameter')
                .map(child => child.dataType || 'unknown');
        return JSON.stringify(types(left)) === JSON.stringify(types(right));
    }

    private memberFunctions(ownerType: string | undefined, name: string): ASTNode[] {
        if (!ownerType) return [];
        const ownerName = ownerType.replace(/<.*$/, '').replace(/\?$/, '');
        return (this.currentAst?.children || []).flatMap(child =>
            child.type === 'ExportDeclaration' ? child.children || [] : [child])
            .filter(child => (child.type === 'StructDeclaration' || child.type === 'ImplBlock') &&
                child.name === ownerName)
            .flatMap(child => child.children || [])
            .filter(child => child.type === 'FunctionDeclaration' && child.name === name);
    }

    private callMatches(declaration: ASTNode, args: ASTNode[], symbolTable: VJSymbolTable,
        memberCall = false): boolean {
        const allParams = (declaration.children || []).filter(child => child.type === 'Parameter');
        const params = memberCall && allParams[0]?.name === 'self' ? allParams.slice(1) : allParams;
        const variadic = params.at(-1)?.dataType?.endsWith('...') === true;
        const required = params.filter(param => !param.value && !param.dataType?.endsWith('...')).length;
        if (args.length < required || (!variadic && args.length > params.length)) return false;
        return args.every((arg, index) => {
            const param = params[Math.min(index, params.length - 1)];
            const actual = this.inferArgumentTypeName(arg, symbolTable);
            const expected = param?.dataType?.replace(/\.\.\.$/, '');
            if (!actual || actual === 'unknown' || !expected || expected === 'any' || expected === actual ||
                (expected.endsWith('?') && actual === expected.slice(0, -1))) return true;
            const numeric = new Set(['int', 'uint', 'float', 'i8', 'i16', 'i32', 'i64',
                'u8', 'u16', 'u32', 'u64', 'f32', 'f64']);
            return numeric.has(actual) && numeric.has(expected);
        });
    }

    private inferArgumentTypeName(expr: ASTNode, symbolTable: VJSymbolTable): string {
        if (expr.type === 'NumberLiteral') {
            const raw = typeof expr.raw === 'string' ? expr.raw : String(expr.value ?? '');
            return raw.includes('.') ? 'float' : 'int';
        }
        if (expr.type === 'StringLiteral') {
            return 'string';
        }
        if (expr.type === 'BooleanLiteral') {
            return 'bool';
        }
        if (expr.type === 'Identifier' && expr.name) {
            if (!this.hasScopedBinding(expr.name) &&
                symbolTable.lookup(expr.name)?.kind === 'function') return '';
            return this.lookupBindingType(expr.name, symbolTable) || '';
        }
        return '';
    }

    private analyzeAwaitExpression(node: ASTNode, symbolTable: VJSymbolTable): void {
        if (this.asyncDepth === 0) {
            this.addProblem(
                DiagnosticSeverity.Error,
                node.location,
                "'await' is only allowed inside an async function",
                'await-outside-async'
            );
        }
        node.children?.forEach(child => this.analyzeNode(child, symbolTable));
    }

    private analyzeAssignment(node: ASTNode, symbolTable: VJSymbolTable): void {
        if (!node.children || node.children.length < 2) return;

        const left = node.children[0];
        const right = node.children[1];

        // Check if assigning to const
        if (left.type === 'Identifier' && left.name) {
            const symbol = symbolTable.lookup(left.name);
            let localMutable: boolean | undefined;
            for (let index = this.mutableScopes.length - 1; index >= 0; index--) {
                if (this.mutableScopes[index].has(left.name)) {
                    localMutable = this.mutableScopes[index].get(left.name);
                    break;
                }
            }
            if (localMutable === false || (localMutable === undefined && symbol?.kind === 'constant')) {
                this.addProblem(
                    DiagnosticSeverity.Error,
                    node.location,
                    `Cannot assign to '${left.name}' because it is a constant`,
                    'assign-to-const'
                );
            }
            const targetType = this.lookupBindingType(left.name, symbolTable);
            if (targetType && this.isConcreteProductType(targetType) &&
                this.expressionIsBareAny(right, symbolTable)) {
                this.addProblem(
                    DiagnosticSeverity.Error,
                    node.location,
                    `Cannot soft-assign any to '${targetType}'; narrow with \`as ${targetType}\``,
                    'hard-any-assign'
                );
            }
        }

        // Analyze both sides
        this.analyzeNode(left, symbolTable);
        this.analyzeNode(right, symbolTable);
    }

    private analyzeMemberAccess(node: ASTNode, symbolTable: VJSymbolTable): void {
        const object = node.children?.[0];
        if (object && this.expressionIsBareAny(object, symbolTable)) {
            this.addProblem(
                DiagnosticSeverity.Error,
                node.location,
                'member access on any requires narrowing to object (use `value as object`)',
                'hard-any-member'
            );
        }
        node.children?.forEach(child => this.analyzeNode(child, symbolTable));
    }

    /** Types that must not soft-accept bare `any` (VJLANG-GRAMMAR-045). */
    private isConcreteProductType(typeName: string): boolean {
        const t = typeName.trim();
        if (!t || t === 'any' || t === 'unknown') return false;
        return true;
    }

    private expressionIsBareAny(expr: ASTNode, symbolTable: VJSymbolTable): boolean {
        if (!expr) return false;
        if (expr.type === 'CastExpression') return false;
        if (expr.type === 'Identifier' && expr.name) {
            return this.lookupBindingType(expr.name, symbolTable) === 'any';
        }
        return false;
    }

    private analyzeReturn(node: ASTNode, symbolTable: VJSymbolTable): void {
        // Division-in-return is valid product semantics (int/int truncates; see grammar §8.9).
        node.children?.forEach(child => this.analyzeNode(child, symbolTable));
    }

    private analyzeBinaryExpression(node: ASTNode, symbolTable: VJSymbolTable): void {
        // Analyze children first
        node.children?.forEach(child => this.analyzeNode(child, symbolTable));
    }

    private analyzeControlFlow(node: ASTNode, symbolTable: VJSymbolTable): void {
        node.children?.forEach(child => this.analyzeNode(child, symbolTable));
    }

    private analyzeWorkflowBlock(node: ASTNode, symbolTable: VJSymbolTable): void {
        const requiresMultipleChildren = node.name === 'parallel' ||
            node.name === 'join' || node.name === 'race';
        if (requiresMultipleChildren && (node.children?.length || 0) < 2) {
            this.addProblem(
                DiagnosticSeverity.Error,
                node.location,
                'workflow parallel, join all, and race firstSuccess controls require at least two child scopes',
                'workflow-child-count'
            );
        }
        const bindsIterationItem = node.name === 'foreach' || node.name === 'parallelFor' ||
            node.name === 'map';
        if (bindsIterationItem && node.workflowItemName) {
            this.pushTypeScope();
            this.declareBinding(node.workflowItemName, node.location, 'variable');
            this.declareBindingType(node.workflowItemName, 'any');
            node.children?.forEach(child => this.analyzeNode(child, symbolTable));
            this.popTypeScope();
            return;
        }
        node.children?.forEach(child => this.analyzeNode(child, symbolTable));
    }

    /** `for x in …` / `for x in a..b` — bind loop variable before analyzing range/body. */
    private analyzeForBindingLoop(node: ASTNode, symbolTable: VJSymbolTable): void {
        this.pushTypeScope();
        if (node.name) {
            this.declareBinding(node.name, node.location, 'variable');
            this.declareBindingType(node.name, node.dataType ||
                (node.type === 'ForRangeStatement' ? 'int' : 'unknown'));
        }

        for (const child of node.children || []) {
            // Skip the binding identifier child — it is a declaration, not a use.
            if (child.type === 'Identifier' && node.name && child.name === node.name) {
                continue;
            }
            this.analyzeNode(child, symbolTable);
        }

        this.popTypeScope();
    }

    private checkUnusedVariables(): void {
        for (const [name, location] of this.declaredVariables) {
            if (!this.usedVariables.has(name) && !name.startsWith('_')) {
                if (this.problems.length >= this.maxProblems) return;
                const kind = this.declaredBindingKinds.get(name) || 'variable';
                const label = kind === 'function' ? 'Function' : kind === 'parameter' ? 'Parameter' : 'Variable';
                const code = kind === 'function' ? 'unused-function' : kind === 'parameter' ? 'unused-parameter' : 'unused-variable';
                this.problems.push({
                    severity: DiagnosticSeverity.Warning,
                    range: Range.create(
                        Position.create(location.start.line - 1, location.start.column - 1),
                        Position.create(location.start.line - 1, location.start.column - 1 + name.length)
                    ),
                    message: `${label} '${name}' is declared but never used`,
                    source: 'vj',
                    code
                });
            }
        }
    }

    private checkUnusedImports(): void {
        for (const [name, location] of this.importedBindings) {
            if (this.usedVariables.has(name) || name.startsWith('_')) {
                continue;
            }
            if (this.problems.length >= this.maxProblems) return;
            this.problems.push({
                severity: DiagnosticSeverity.Warning,
                range: Range.create(
                    Position.create(location.start.line - 1, location.start.column - 1),
                    Position.create(location.start.line - 1, location.start.column - 1 + name.length)
                ),
                message: `Import '${name}' is declared but never used`,
                source: 'vj',
                code: 'unused-import'
            });
        }
    }

    /** Mark identifiers embedded in type strings (`Request`, `jsonValue.Foo`, `[T]?`). */
    private markTypeStringUsed(typeName?: string): void {
        if (!typeName) {
            return;
        }
        for (const match of typeName.matchAll(/[A-Za-z_]\w*/g)) {
            const id = match[0];
            if (!VJDiagnostics.TYPE_STRING_NOISE.has(id)) {
                this.usedVariables.add(id);
            }
        }
    }

    /** `unknown` is an internal inference state, never a public annotation. */
    private checkPublicTypeAnnotation(
        typeName: string | undefined,
        location: ASTNode['location'] | undefined,
        context: string
    ): void {
        if (!typeName || !location || !/(^|[^A-Za-z0-9_])unknown([^A-Za-z0-9_]|$)/.test(typeName)) {
            return;
        }
        this.addProblem(
            DiagnosticSeverity.Error,
            location,
            `Unknown ${context} type`,
            'undefined-type'
        );
    }

    private macroNames: Set<string> = new Set();

    private extractImportedNames(parseResult: ParseResult): void {
        this.importedNames.clear();
        this.importedBindings.clear();

        // Walk the AST to find ImportDeclaration nodes
        const walkNode = (node: ASTNode) => {
            if (node.type === 'ImportDeclaration' && node.children) {
                for (const specifier of node.children) {
                    if (specifier.type === 'ImportNamespaceSpecifier' && specifier.name) {
                        // import math from "std.math"
                        // The module alias (math) is now a valid identifier
                        this.importedNames.add(specifier.name);
                        this.importedBindings.set(specifier.name, specifier.location || node.location);
                    } else if (specifier.type === 'ImportSpecifier') {
                        // Handle canonical module alias: import col from "std.collections"
                        // specifier.name is the imported name, specifier.value is the alias
                        if (specifier.value && specifier.name && specifier.name.includes('.')) {
                            // This is a module import with alias (e.g., col from "std.collections")
                            this.importedNames.add(specifier.value);
                            this.importedBindings.set(specifier.value, specifier.location || node.location);
                        } else if (specifier.name === 'default' && specifier.value) {
                            // import alias from "module"
                            this.importedNames.add(specifier.value);
                            this.importedBindings.set(specifier.value, specifier.location || node.location);
                        } else {
                            // import { a, b as c } from "module"
                            // Use alias if provided, otherwise use the original name
                            const importedName = specifier.value || specifier.name;
                            if (importedName) {
                                this.importedNames.add(importedName);
                                this.importedBindings.set(importedName, specifier.location || node.location);
                            }
                        }
                    }
                }
            }

            // Recursively walk children
            if (node.children) {
                for (const child of node.children) {
                    walkNode(child);
                }
            }
        };

        walkNode(parseResult.ast);
    }

    private extractMacroNames(parseResult: ParseResult, symbolTable: VJSymbolTable): void {
        this.macroNames.clear();
        for (const token of parseResult.tokens) {
            if (token.type === 'PREPROCESSOR' && token.value) {
                // Match #define NAME or #define NAME(args)
                const defineMatch = token.value.match(/^#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)/);
                if (defineMatch) {
                    this.macroNames.add(defineMatch[1]);
                }
            }
        }
    }

    private isBuiltin(name: string): boolean {
        // Check if it's a known macro name (from #define directives)
        if (this.macroNames.has(name)) return true;

        // Names starting with _ are typically internal/runtime functions
        if (name.startsWith('_') && name.length > 1) return true;

        // ALL_CAPS identifiers are typically preprocessor macros
        if (/^[A-Z][A-Z0-9_]{1,}$/.test(name)) return true;

        // Only true language globals / literals / type names. Module APIs
        // (std.math, std.collections, std.promise, …) require imports.
        // Underscore natives are already accepted above via startsWith('_').
        const builtins = new Set([
            // Language assertion builtin
            'assert',
            // Literals
            'true', 'false', 'null', 'undefined',
            // Contextual names
            'this', 'self', 'super', '_',
            // Product type names (not language Map/Set/Promise)
            'int', 'float', 'bool', 'string', 'char', 'void', 'any', 'object',
            'JsonValue', 'JsonValueOrNull', 'Error',
            // Preprocessor builtins
            '__FILE__', '__LINE__', '__DATE__', '__TIME__', '__COUNTER__',
            '__FUNCTION__', '__VA_ARGS__',
        ]);
        return builtins.has(name);
    }

    private analyzeMatchExpression(node: ASTNode, symbolTable: VJSymbolTable): void {
        if (!node.children || node.children.length === 0) return;

        // First child is the scrutinee (value being matched)
        const scrutinee = node.children[0];
        this.analyzeNode(scrutinee, symbolTable);

        // Remaining children are match arms
        const arms = node.children.slice(1);
        for (const arm of arms) {
            if (arm.type !== 'MatchArm' || !arm.children || arm.children.length < 2) continue;

            const [pattern, body] = arm.children;
            this.pushTypeScope();

            // Extract and register pattern variables
            const patternVars = this.extractPatternVariables(pattern);
            for (const varName of patternVars) {
                // Register the variable as declared and used (pattern variables are used by definition)
                this.declareBinding(varName, pattern.location, 'variable');
                this.declareBindingType(varName);
                this.usedVariables.add(varName);
            }

            // Analyze the arm body (pattern variables are now tracked in declaredVariables)
            this.analyzeNode(body, symbolTable);

            // Remove pattern variables after analyzing this arm
            // (they're only valid within this arm's scope)
            for (const varName of patternVars) {
                this.declaredVariables.delete(varName);
                this.declaredBindingKinds.delete(varName);
                this.usedVariables.delete(varName);
            }
            this.popTypeScope();
        }
    }

    private analyzeLambdaExpression(node: ASTNode, symbolTable: VJSymbolTable): void {
        if (!node.children || node.children.length === 0) return;

        // Lambda parameters are all children except the last one (body)
        const params = node.children.slice(0, -1);
        const body = node.children[node.children.length - 1];

        // Check for duplicate parameter names
        this.pushTypeScope();
        const paramNames = new Set<string>();
        for (const param of params) {
            if (param.name) {
                if (paramNames.has(param.name)) {
                    this.addProblem(
                        DiagnosticSeverity.Error,
                        param.location,
                        `Duplicate parameter name '${param.name}'`,
                        'duplicate-param'
                    );
                }
                paramNames.add(param.name);
                this.declareBindingType(param.name, param.dataType);
                this.checkPublicTypeAnnotation(param.dataType, param.location, 'parameter');
                this.markTypeStringUsed(param.dataType);
                this.declareBinding(param.name, param.location, 'parameter');
            }
        }

        this.checkPublicTypeAnnotation(node.dataType, node.location, 'return');
        this.markTypeStringUsed(node.dataType);
        const outerAsyncDepth = this.asyncDepth;
        this.asyncDepth = node.modifiers?.includes('async') ? 1 : 0;
        this.analyzeNode(body, symbolTable);
        this.asyncDepth = outerAsyncDepth;
        this.popTypeScope();
    }

    private extractPatternVariables(pattern: ASTNode): Set<string> {
        const variables = new Set<string>();

        const extract = (node: ASTNode) => {
            if (!node) return;

            switch (node.type) {
                case 'Identifier':
                    // Bind identifier unless it's a wildcard, builtin, or qualified name (enum variant)
                    if (node.name && node.name !== '_' && !this.isBuiltin(node.name) && !node.name.includes('::') && !node.name.includes('.')) {
                        variables.add(node.name);
                    }
                    break;

                case 'ArrayExpression':
                case 'ArrayLiteral':
                    // Extract variables from array elements
                    node.children?.forEach(child => extract(child));
                    break;

                case 'ObjectExpression':
                case 'StructExpression':
                case 'ObjectLiteral':
                    // Extract variables from struct fields / spreads
                    node.children?.forEach(child => {
                        if (child.type === 'SpreadElement') {
                            child.children?.forEach(c => extract(c));
                        } else if (child.type === 'Property' && child.children && child.children.length > 0) {
                            // Property value is children[0] (shorthand or full)
                            extract(child.children[child.children.length > 1 ? 1 : 0]);
                        } else if (child.type === 'Identifier') {
                            // Shorthand property { x } is equivalent to { x: x }
                            extract(child);
                        }
                    });
                    break;

                case 'SpreadElement':
                    node.children?.forEach(child => extract(child));
                    break;

                case 'OrPattern':
                    // For or-patterns, all branches must bind the same variables
                    // We extract from the first pattern (they should be consistent)
                    if (node.children && node.children.length > 0) {
                        extract(node.children[0]);
                    }
                    break;

                case 'GuardPattern':
                    // For guard patterns, extract from the pattern part (child[0])
                    // The guard condition (child[1]) should use already-bound variables
                    if (node.children && node.children.length > 0) {
                        extract(node.children[0]);
                    }
                    break;

                case 'Wildcard':
                    // Wildcard doesn't bind any variables
                    break;

                case 'ConstructorPattern':
                    // Constructor pattern like Color.RGB(r, g, b) — extract children
                    node.children?.forEach(child => extract(child));
                    break;

                case 'RestPattern':
                    // Rest pattern binds a variable: ...rest
                    if (node.name && node.name !== '_') {
                        variables.add(node.name);
                    }
                    break;

                case 'NumberLiteral':
                case 'StringLiteral':
                case 'BooleanLiteral':
                case 'RangePattern':
                    // Literals don't bind variables
                    break;

                default:
                    // For other node types, recursively check children
                    node.children?.forEach(child => extract(child));
                    break;
            }
        };

        extract(pattern);
        return variables;
    }

    private addProblem(
        severity: DiagnosticSeverity,
        location: ASTNode['location'],
        message: string,
        code?: string
    ): void {
        if (this.problems.length >= this.maxProblems) return;

        // Validate location - use defaults if invalid
        const startLine = Math.max(0, (location?.start?.line ?? 1) - 1);
        const startCol = Math.max(0, (location?.start?.column ?? 1) - 1);
        const endLine = Math.max(0, (location?.end?.line ?? 1) - 1);
        const endCol = Math.max(0, (location?.end?.column ?? 1) - 1);
        const signature = `${severity}|${startLine}:${startCol}-${endLine}:${endCol}|${code || ''}|${message}`;

        if (this.problemSignatures.has(signature)) {
            return;
        }

        this.problemSignatures.add(signature);

        this.problems.push({
            severity,
            range: Range.create(
                Position.create(startLine, startCol),
                Position.create(endLine, endCol)
            ),
            message,
            source: 'vj',
            code
        });
    }
}
