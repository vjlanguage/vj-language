/**
 * VJ Language Symbol Table for LSP
 *
 * Manages symbols for code intelligence features
 */

import { DocumentSymbol, SymbolKind, Range, Position } from 'vscode-languageserver';
import { ASTNode } from './parser';

export interface VJSymbol {
    /** Stable identity for one lexical binding within this document. */
    bindingId?: string;
    name: string;
    kind: string;
    type?: string;
    signature?: string;
    documentation?: string;
    location?: {
        uri?: string;
        line: number;
        column: number;
        endLine?: number;
        endColumn?: number;
    };
    parameters?: {
        name: string;
        type: string;
        /** Source text of a default argument when present (`= expr`). */
        defaultValue?: string;
        documentation?: string;
    }[];
    /** Generic parameters declared by a struct/interface/type owner. */
    typeParameters?: string[];
    children?: VJSymbol[];
}

export interface SymbolReference {
    uri?: string;
    line: number;
    column: number;
    bindingId?: string;
}

function parseGenericConstraintMap(typeText: string | undefined): Map<string, string[]> {
    const result = new Map<string, string[]>();
    if (!typeText) return result;
    const open = typeText.indexOf('<');
    const close = typeText.indexOf('>', open + 1);
    if (open < 0 || close < 0) return result;
    const parameters = typeText.slice(open + 1, close).split(',');
    for (const parameter of parameters) {
        const colon = parameter.indexOf(':');
        if (colon < 0) continue;
        const name = parameter.slice(0, colon).trim();
        const constraints = parameter
            .slice(colon + 1)
            .split('=')[0]
            .split('+')
            .map(item => item.trim())
            .filter(Boolean);
        if (name && constraints.length > 0) result.set(name, constraints);
    }
    return result;
}

function parseTypeParameterNames(typeText: string | undefined): string[] {
    if (!typeText) return [];
    const text = typeText.trim();
    if (!text.startsWith('<') || !text.endsWith('>')) return [];
    const body = text.slice(1, -1);
    const names: string[] = [];
    let depth = 0;
    let start = 0;
    const flush = (part: string): void => {
        const name = part.trim().split(/[:=]/, 1)[0]?.trim();
        if (name) names.push(name);
    };
    for (let i = 0; i < body.length; i++) {
        if (body[i] === '<') depth++;
        else if (body[i] === '>') depth--;
        else if (body[i] === ',' && depth === 0) {
            flush(body.slice(start, i));
            start = i + 1;
        }
    }
    flush(body.slice(start));
    return names;
}

function stripTypeApplication(typeText: string): string {
    const open = typeText.indexOf('<');
    return open >= 0 ? typeText.slice(0, open).trim() : typeText.trim();
}

function splitTopLevelUnionType(typeText: string): string[] {
    const parts: string[] = [];
    let start = 0;
    let angleDepth = 0;
    let bracketDepth = 0;
    let parenDepth = 0;
    for (let index = 0; index < typeText.length; index++) {
        switch (typeText[index]) {
            case '<': angleDepth++; break;
            case '>': angleDepth = Math.max(0, angleDepth - 1); break;
            case '[': bracketDepth++; break;
            case ']': bracketDepth = Math.max(0, bracketDepth - 1); break;
            case '(': parenDepth++; break;
            case ')': parenDepth = Math.max(0, parenDepth - 1); break;
            case '|':
                if (angleDepth === 0 && bracketDepth === 0 && parenDepth === 0) {
                    const part = typeText.slice(start, index).trim();
                    if (part) parts.push(part);
                    start = index + 1;
                }
                break;
            default: break;
        }
    }
    const last = typeText.slice(start).trim();
    if (last) parts.push(last);
    return parts.length > 1 ? parts : [];
}

function typeApplicationArguments(typeText: string): string[] {
    const open = typeText.indexOf('<');
    if (open < 0) return [];
    let depth = 0;
    let start = open + 1;
    const result: string[] = [];
    for (let index = open; index < typeText.length; index++) {
        const character = typeText[index];
        if (character === '<') depth++;
        else if (character === '>') {
            depth--;
            if (depth === 0) {
                const value = typeText.slice(start, index).trim();
                if (value) result.push(value);
                break;
            }
        } else if (character === ',' && depth === 1) {
            const value = typeText.slice(start, index).trim();
            if (value) result.push(value);
            start = index + 1;
        }
    }
    return result;
}

function substituteTypeParameters(typeText: string, substitutions: Map<string, string>): string {
    let result = typeText;
    for (const [name, value] of substitutions) {
        result = result.replace(new RegExp(`\\b${name}\\b`, 'g'), value);
    }
    return result;
}

function functionReturnType(dataType: string | undefined): string | undefined {
    if (!dataType) return undefined;
    const text = dataType.trim();
    if (!text.startsWith('<')) return text;
    let depth = 0;
    for (let index = 0; index < text.length; index++) {
        if (text[index] === '<') depth++;
        else if (text[index] === '>' && --depth === 0) {
            const result = text.slice(index + 1).trim();
            return result || undefined;
        }
    }
    return text;
}

export class VJSymbolTable {
    private symbols: Map<string, VJSymbol> = new Map();
    private scopes: Map<string, VJSymbol[]>[] = [new Map()];
    /** Parallel to scopes: narrowed path types such as `box.value` -> `int`. */
    private pathTypeScopes: Map<string, string>[] = [new Map()];
    private references: Map<string, SymbolReference[]> = new Map();
    /** Last-seen binding types across scopes (survives scope pop for member completion). */
    private bindingTypes: Map<string, string> = new Map();
    /** Definition sites that survive scope pop (rename / find-references). */
    private bindingLocations: Map<string, SymbolReference[]> = new Map();
    /**
     * Locals/params retained after nested scopes pop so hover/completion still
     * see inferred types (lookup alone only sees live scopes + globals).
     */
    private completedBindings: Map<string, VJSymbol> = new Map();
    /** Named-import / external call return types used for untyped `let` inference. */
    private importedReturnTypes: Map<string, string> = new Map();
    /** Named-import / external exported value types used for untyped bindings. */
    private importedValueTypes: Map<string, string> = new Map();
    /** Nested `impl Type` / inline struct method owners for `self` and method returns. */
    private implTypeStack: string[] = [];
    /** Constraints carried by generic parameter bindings in the active source. */
    private bindingConstraintTypes: Map<string, string[]> = new Map();
    /** Return types of methods indexed by their normalized implementation owner. */
    private methodReturnTypes: Map<string, Map<string, string>> = new Map();
    /** Return types and owner parameters for methods exported by imported modules. */
    private importedMethodReturnTypes: Map<string, Map<string, string>> = new Map();
    private importedTypeParameters: Map<string, string[]> = new Map();
    private nextBindingId = 1;
    private bindingsById: Map<string, VJSymbol> = new Map();

    /** Supply return types for imported functions before buildFromAST. */
    setImportedReturnTypes(types: Map<string, string>): void {
        this.importedReturnTypes = new Map(types);
    }

    /** Supply value types for imported variables before buildFromAST. */
    setImportedValueTypes(types: Map<string, string>): void {
        this.importedValueTypes = new Map(types);
    }

    setImportedMethodMetadata(
        methods: Map<string, Map<string, string>>,
        typeParameters: Map<string, string[]>
    ): void {
        this.importedMethodReturnTypes = new Map(
            [...methods].map(([owner, entries]) => [owner, new Map(entries)])
        );
        this.importedTypeParameters = new Map(
            [...typeParameters].map(([owner, parameters]) => [owner, [...parameters]])
        );
    }

    buildFromAST(ast: ASTNode): void {
        this.symbols.clear();
        this.scopes = [new Map()];
        this.pathTypeScopes = [new Map()];
        this.references.clear();
        this.bindingTypes.clear();
        this.bindingLocations.clear();
        this.completedBindings.clear();
        this.implTypeStack = [];
        this.bindingConstraintTypes.clear();
        this.methodReturnTypes.clear();
        this.nextBindingId = 1;
        this.bindingsById.clear();
        this.visitNode(ast);
    }

    private visitNode(node: ASTNode): void {
        switch (node.type) {
            case 'Program':
                node.children?.forEach(child => this.visitNode(child));
                break;

            case 'FunctionDeclaration':
                this.addFunction(node);
                break;

            case 'MacroDeclaration':
                this.addMacro(node);
                break;

            case 'VariableDeclaration':
                this.addVariable(node);
                break;

            case 'VariableDeclarationList':
                // Handle comma-separated declarations
                node.children?.forEach(child => this.visitNode(child));
                break;

            case 'ClassDeclaration':
                this.addClass(node);
                break;

            case 'StructDeclaration':
                this.addStruct(node);
                break;

            case 'EnumDeclaration':
                this.addEnum(node);
                break;

            case 'ModuleDeclaration':
                this.addModule(node);
                break;

            case 'InterfaceDeclaration':
                this.addInterface(node);
                break;

            case 'TypeAlias':
                this.addTypeAlias(node);
                break;

            case 'ImportDeclaration':
                this.addImport(node);
                break;

            case 'LetBinding': {
                // if-let / while-let: `if (let x = expr)` — infer from initializer when untyped
                if (node.name) {
                    const inferred =
                        node.dataType ||
                        (node.children?.[0]
                            ? this.inferExpressionType(node.children[0])
                            : undefined) ||
                        'unknown';
                    this.addSymbol({
                        name: node.name,
                        kind: 'variable',
                        type: inferred,
                        location: node.location ? {
                            line: node.location.start.line - 1,
                            column: node.location.start.column - 1,
                            endLine: node.location.end.line - 1,
                            endColumn: node.location.end.column - 1
                        } : undefined
                    });
                }
                node.children?.forEach(child => this.visitNode(child));
                break;
            }

            case 'Block':
                this.pushScope();
                node.children?.forEach(child => this.visitNode(child));
                this.popScope();
                break;

            case 'ForInStatement':
            case 'ForRangeStatement': {
                // children: [pattern, iterable, …, body] (range may include end/step)
                const pattern = node.children?.[0];
                const iterable = node.children?.[1];
                let loopType = 'int';
                if (node.type === 'ForInStatement' && iterable) {
                    const collType = this.inferExpressionType(iterable);
                    if (collType?.startsWith('[') && collType.endsWith(']')) {
                        loopType = collType.slice(1, -1).trim() || 'unknown';
                    } else if (collType === 'string') {
                        loopType = 'string';
                    } else {
                        loopType = 'unknown';
                    }
                }

                const loopName = node.name || pattern?.name;
                if (loopName) {
                    const loc = pattern?.location || node.location;
                    this.addSymbol({
                        name: loopName,
                        kind: 'variable',
                        type: loopType,
                        location: loc ? {
                            line: loc.start.line - 1,
                            column: loc.start.column - 1,
                            endLine: loc.end.line - 1,
                            endColumn: loc.end.column - 1
                        } : undefined
                    });
                }
                node.children?.forEach(child => this.visitNode(child));
                break;
            }

            case 'ForStatement':
                // C-style for loop - visit all children
                node.children?.forEach(child => this.visitNode(child));
                break;

            case 'CatchClause':
                // catch(e) / catch(e: Type) — register the exception binding
                if (node.name && node.name !== '_') {
                    this.addSymbol({
                        name: node.name,
                        kind: 'variable',
                        type: node.dataType || 'unknown',
                        location: node.location ? {
                            line: node.location.start.line - 1,
                            column: node.location.start.column - 1,
                            endLine: node.location.end.line - 1,
                            endColumn: node.location.end.column - 1
                        } : undefined
                    });
                }
                node.children?.forEach(child => this.visitNode(child));
                break;

            case 'ImplBlock':
                if (node.name) {
                    this.implTypeStack.push(node.name);
                }
                node.children?.forEach(child => this.visitNode(child));
                if (node.name) {
                    this.implTypeStack.pop();
                }
                break;

            case 'MatchExpression':
                this.visitMatchExpression(node);
                break;

            case 'Identifier':
                this.addReference(node);
                break;

            case 'MemberExpression':
            case 'OptionalMemberExpression':
                this.addConstrainedMemberReference(node);
                node.children?.forEach(child => this.visitNode(child));
                break;

            case 'LambdaExpression':
                // Lambda parameters are all children except the last one (body)
                if (node.children && node.children.length > 0) {
                    const params = node.children.slice(0, -1);
                    const body = node.children[node.children.length - 1];

                    // Create new scope for lambda body
                    this.pushScope();

                    // Add parameters to scope
                    params.forEach(param => {
                        if (param.name) {
                            this.addSymbol({
                                name: param.name,
                                kind: 'variable',
                                type: param.dataType || 'unknown',
                                location: param.location ? {
                                    line: param.location.start.line - 1,
                                    column: param.location.start.column - 1,
                                    endLine: param.location.end.line - 1,
                                    endColumn: param.location.end.column - 1
                                } : undefined
                            });
                        }
                    });

                    // Visit lambda body
                    this.visitNode(body);

                    this.popScope();
                }
                break;

            case 'IfStatement':
                this.visitIfStatement(node);
                break;

            default:
                node.children?.forEach(child => this.visitNode(child));
                break;
        }
    }

    private visitIfStatement(node: ASTNode): void {
        const condition = node.children?.[0];
        const consequent = node.children?.[1];
        const alternate = node.children?.[2];
        if (condition) {
            this.visitNode(condition);
        }
        const narrowing =
            this.nullCheckNarrowing(condition) || this.tagComparisonNarrowing(condition);
        if (consequent) {
            this.pushScope();
            if (narrowing) {
                if (narrowing.path.includes('.')) {
                    this.setPathType(narrowing.path, narrowing.type);
                } else {
                    this.addSymbol({
                        name: narrowing.path,
                        kind: 'variable',
                        type: narrowing.type,
                        location: condition?.location ? {
                            line: condition.location.start.line - 1,
                            column: condition.location.start.column - 1,
                            endLine: condition.location.end.line - 1,
                            endColumn: condition.location.end.column - 1
                        } : undefined
                    });
                }
            }
            this.visitNode(consequent);
            this.popScope();
        }
        if (alternate) {
            this.visitNode(alternate);
        }
    }

    /**
     * `subject.field == N` narrows subject to union variant N when every branch
     * exposes a common int discriminant field (language GUARD_COMPARISON).
     */
    private tagComparisonNarrowing(
        condition: ASTNode | undefined
    ): { path: string; type: string } | undefined {
        if (!condition || condition.type !== 'BinaryExpression' || condition.value !== '==') {
            return undefined;
        }
        const left = condition.children?.[0];
        const right = condition.children?.[1];
        let memberExpr: ASTNode | undefined;
        let literalExpr: ASTNode | undefined;
        if (left?.type === 'MemberExpression' && right?.type === 'NumberLiteral') {
            memberExpr = left;
            literalExpr = right;
        } else if (right?.type === 'MemberExpression' && left?.type === 'NumberLiteral') {
            memberExpr = right;
            literalExpr = left;
        }
        if (!memberExpr || !literalExpr || memberExpr.children?.[0]?.type !== 'Identifier') {
            return undefined;
        }
        const subject = memberExpr.children[0].name;
        const field = memberExpr.name;
        if (!subject || !field) {
            return undefined;
        }
        const rawIndex = Number(literalExpr.value ?? literalExpr.name);
        if (!Number.isInteger(rawIndex) || rawIndex < 0) {
            return undefined;
        }
        const subjectType = this.getBindingType(subject);
        const branches = splitTopLevelUnionType(subjectType || '');
        if (branches.length < 2 || rawIndex >= branches.length) {
            return undefined;
        }
        for (const branch of branches) {
            const owner = stripTypeApplication(branch);
            const structSym = this.lookup(owner);
            const fieldSym = structSym?.children?.find(child => child.name === field);
            if (!fieldSym || fieldSym.type !== 'int') {
                return undefined;
            }
        }
        const narrowed = branches[rawIndex];
        if (!narrowed || narrowed === 'any' || narrowed === 'unknown') {
            return undefined;
        }
        return { path: subject, type: narrowed };
    }

    private nullCheckNarrowing(
        condition: ASTNode | undefined
    ): { path: string; type: string } | undefined {
        if (!condition || condition.type !== 'BinaryExpression' || condition.value !== '!=') {
            return undefined;
        }
        const left = condition.children?.[0];
        const right = condition.children?.[1];
        let pathExpr: ASTNode | undefined;
        if (this.isNullLiteral(right)) {
            pathExpr = left;
        } else if (this.isNullLiteral(left)) {
            pathExpr = right;
        }
        const path = this.expressionPath(pathExpr);
        if (!path) {
            return undefined;
        }
        const declared =
            pathExpr?.type === 'Identifier'
                ? this.getBindingType(path)
                : this.inferExpressionType(pathExpr!);
        if (!declared || !declared.endsWith('?')) {
            return undefined;
        }
        let narrowed = declared;
        while (narrowed.endsWith('?')) {
            narrowed = narrowed.slice(0, -1);
        }
        if (!narrowed || narrowed === 'any' || narrowed === 'unknown') {
            return undefined;
        }
        return { path, type: narrowed };
    }

    private expressionPath(expr: ASTNode | undefined): string | undefined {
        if (!expr) {
            return undefined;
        }
        if (expr.type === 'Identifier' && expr.name) {
            return expr.name;
        }
        if (
            (expr.type === 'MemberExpression' || expr.type === 'OptionalMemberExpression') &&
            expr.name &&
            expr.children?.[0]
        ) {
            const objectPath = this.expressionPath(expr.children[0]);
            return objectPath ? `${objectPath}.${expr.name}` : undefined;
        }
        return undefined;
    }

    private setPathType(path: string, typeName: string): void {
        this.pathTypeScopes[this.pathTypeScopes.length - 1].set(path, typeName);
    }

    private lookupPathType(path: string): string | undefined {
        for (let i = this.pathTypeScopes.length - 1; i >= 0; i--) {
            const typeName = this.pathTypeScopes[i].get(path);
            if (typeName) {
                return typeName;
            }
        }
        return undefined;
    }

    private isNullLiteral(node: ASTNode | undefined): boolean {
        if (!node) {
            return false;
        }
        if (node.type === 'NullLiteral') {
            return true;
        }
        return node.type === 'Identifier' && node.name === 'null';
    }

    private currentImplType(): string | undefined {
        return this.implTypeStack.length > 0
            ? this.implTypeStack[this.implTypeStack.length - 1]
            : undefined;
    }

    private resolveParamType(param: ASTNode): string {
        if (param.dataType) {
            return param.dataType;
        }
        if (
            (param.name === 'self' || param.name === 'Self') &&
            this.currentImplType()
        ) {
            return this.currentImplType()!;
        }
        return 'unknown';
    }

    private visitMatchExpression(node: ASTNode): void {
        if (!node.children || node.children.length === 0) {
            return;
        }
        this.visitNode(node.children[0]);
        const subjectNode = node.children[0];
        const subjectType = this.inferExpressionType(subjectNode);
        const subjectName =
            subjectNode.type === 'Identifier' && subjectNode.name ? subjectNode.name : undefined;
        for (const arm of node.children.slice(1)) {
            if (arm.type !== 'MatchArm' || !arm.children || arm.children.length < 2) {
                continue;
            }
            const [pattern, body] = arm.children;
            // `DisjointLeft(x) if cond` wraps the type-pattern in GuardPattern;
            // narrowing must follow the inner pattern (native visits PATTERN_GUARD).
            const narrowingPattern =
                pattern.type === 'GuardPattern' && pattern.children?.[0]
                    ? pattern.children[0]
                    : pattern;
            this.pushScope();
            for (const binding of this.extractPatternBindings(pattern, subjectType)) {
                this.addSymbol({
                    name: binding.name,
                    kind: 'variable',
                    type: binding.type || 'unknown',
                    location: binding.location ? {
                        line: binding.location.start.line - 1,
                        column: binding.location.start.column - 1,
                        endLine: binding.location.end.line - 1,
                        endColumn: binding.location.end.column - 1
                    } : undefined
                });
            }
            // In-place subject narrowing for type-pattern arms:
            // `match value { DisjointLeft(x) => value.left }` sees the branch type.
            // Also covers guarded arms: `DisjointLeft(x) if cond => value.left`.
            if (
                subjectName &&
                narrowingPattern.type === 'ConstructorPattern' &&
                narrowingPattern.isTypePattern &&
                narrowingPattern.name
            ) {
                const narrowed = this.matchingAppliedUnionBranch(
                    subjectType,
                    narrowingPattern.name
                );
                if (narrowed && narrowed !== 'any' && narrowed !== 'unknown') {
                    this.addSymbol({
                        name: subjectName,
                        kind: 'variable',
                        type: narrowed,
                        location: narrowingPattern.location ? {
                            line: narrowingPattern.location.start.line - 1,
                            column: narrowingPattern.location.start.column - 1,
                            endLine: narrowingPattern.location.end.line - 1,
                            endColumn: narrowingPattern.location.end.column - 1
                        } : undefined
                    });
                }
            }
            this.visitNode(body);
            this.popScope();
        }
    }

    /**
     * Select the applied union/subject branch whose owner matches a type-pattern
     * name. Mirrors native matching_applied_union_branch / type_checker narrowing.
     */
    private matchingAppliedUnionBranch(
        subjectType: string | undefined,
        patternName: string | undefined
    ): string | undefined {
        if (!patternName) {
            return undefined;
        }
        if (!subjectType) {
            return patternName;
        }
        const branches = splitTopLevelUnionType(subjectType);
        const candidates = branches.length > 0 ? branches : [subjectType.trim()];
        for (const branch of candidates) {
            if (stripTypeApplication(branch) === patternName) {
                return branch;
            }
        }
        return patternName;
    }

    /** Binding names introduced by a match pattern (mirrors diagnostics extraction). */
    private extractPatternBindings(pattern: ASTNode, subjectType?: string): {
        name: string;
        type?: string;
        location?: ASTNode['location'];
    }[] {
        const bindings: {
            name: string;
            type?: string;
            location?: ASTNode['location'];
        }[] = [];
        const seen = new Set<string>();
        const extract = (node: ASTNode | undefined, patternType?: string): void => {
            if (!node) {
                return;
            }
            switch (node.type) {
                case 'Identifier':
                    if (
                        node.name &&
                        node.name !== '_' &&
                        !node.name.includes('::') &&
                        !node.name.includes('.') &&
                        !seen.has(node.name)
                    ) {
                        seen.add(node.name);
                        bindings.push({ name: node.name, type: patternType, location: node.location });
                    }
                    break;
                case 'ConstructorPattern':
                case 'ArrayExpression':
                case 'ArrayLiteral':
                case 'ObjectExpression':
                case 'ObjectLiteral':
                case 'StructExpression':
                case 'SpreadElement':
                    node.children?.forEach(child =>
                        extract(child, node.type === 'ConstructorPattern' && node.isTypePattern
                            ? this.matchingAppliedUnionBranch(subjectType, node.name)
                            : patternType)
                    );
                    break;
                case 'OrPattern':
                case 'GuardPattern':
                    if (node.children?.[0]) {
                        extract(node.children[0]);
                    }
                    break;
                case 'RestPattern':
                    if (node.name && node.name !== '_' && !seen.has(node.name)) {
                        seen.add(node.name);
                        bindings.push({ name: node.name, type: patternType, location: node.location });
                    }
                    break;
                case 'Property':
                    if (node.children && node.children.length > 0) {
                        extract(node.children[node.children.length > 1 ? 1 : 0]);
                    }
                    break;
                default:
                    node.children?.forEach(child => extract(child, patternType));
                    break;
            }
        };
        extract(pattern);
        return bindings;
    }

    private addFunction(node: ASTNode): void {
        if (!node.name) return;

        const params = node.children?.filter(c => c.type === 'Parameter') || [];
        const isMethod = this.implTypeStack.length > 0;
        // Match native LL(*): methods with bare/untyped parameters are parse
        // errors and must not enter the method index.
        if (isMethod && params.some(p => !p.dataType)) {
            return;
        }
        const paramList = params.map(p => ({
            name: p.modifiers?.includes('mut') ? `mut ${p.name || ''}` : (p.name || ''),
            type: this.resolveParamType(p),
            defaultValue: typeof p.value === 'string' && p.value.length > 0 ? p.value : undefined,
            documentation: undefined as string | undefined
        }));

        const formatParam = (p: { name: string; type: string; defaultValue?: string }): string =>
            p.defaultValue
                ? `${p.name}: ${p.type} = ${p.defaultValue}`
                : `${p.name}: ${p.type}`;

        const signature = `fn ${node.name}(${paramList.map(formatParam).join(', ')})${node.dataType ? ` -> ${node.dataType}` : ''}`;
        const symbol: VJSymbol = {
            name: node.name,
            kind: isMethod ? 'method' : 'function',
            type: node.dataType || 'void',
            signature,
            location: {
                line: node.location.start.line - 1,
                column: node.location.start.column - 1,
                endLine: node.location.end.line - 1,
                endColumn: node.location.end.column - 1
            },
            parameters: paramList
        };

        this.addSymbol(symbol);

        if (isMethod) {
            const owner = stripTypeApplication(this.currentImplType() || '');
            const returnType = functionReturnType(node.dataType);
            if (owner && returnType) {
                const methods = this.methodReturnTypes.get(owner) || new Map<string, string>();
                methods.set(node.name, returnType);
                this.methodReturnTypes.set(owner, methods);
            }
        }

        // Process function body
        this.pushScope();
        const genericConstraints = parseGenericConstraintMap(node.dataType);
        params.forEach(p => {
            if (p.name) {
                const parameterType = this.resolveParamType(p);
                this.addSymbol({
                    name: p.name,
                    kind: 'variable',
                    type: parameterType,
                    location: {
                        line: p.location.start.line - 1,
                        column: p.location.start.column - 1,
                        endLine: p.location.end.line - 1,
                        endColumn: p.location.end.column - 1
                    }
                });
                const constraints = genericConstraints.get(parameterType);
                if (constraints) this.bindingConstraintTypes.set(p.name, [...constraints]);
            }
        });

        const body = node.children?.find(c => c.type === 'Block');
        if (body) {
            body.children?.forEach(child => this.visitNode(child));
        }
        this.popScope();
    }

    private addVariable(node: ASTNode): void {
        if (!node.name) return;

        // Parse the kind from JSON value if present
        let kind = 'variable';
        if (node.value) {
            try {
                const parsed = JSON.parse(node.value);
                if (parsed.kind === 'const') {
                    kind = 'constant';
                }
            } catch {
                // If value is just 'const', use that
                if (node.value === 'const') {
                    kind = 'constant';
                }
            }
        }

        const inferredType = node.dataType || this.inferInitializerType(node) || 'unknown';

        const symbol: VJSymbol = {
            name: node.name,
            kind,
            // Untyped lets are unknown until inferred; only explicit `: any` is bare any.
            type: inferredType,
            location: {
                line: node.location.start.line - 1,
                column: node.location.start.column - 1,
                endLine: node.location.end.line - 1,
                endColumn: node.location.end.column - 1
            }
        };

        this.addSymbol(symbol);

        // Visit initializer
        node.children?.forEach(child => this.visitNode(child));
    }

    /**
     * Infer a concrete type for untyped bindings from common initializers:
     * - `Point { … }` / StructInstantiation
     * - local or imported function calls with a known return type
     */
    private inferInitializerType(node: ASTNode): string | undefined {
        const init = node.children?.[0];
        if (!init) {
            return undefined;
        }
        return this.inferExpressionType(init);
    }

    private inferExpressionType(expr: ASTNode): string | undefined {
        if (expr.type === 'StringLiteral' || expr.type === 'InterpolatedString') {
            return 'string';
        }
        if (expr.type === 'BooleanLiteral') {
            return 'bool';
        }
        if (expr.type === 'NumberLiteral') {
            const raw = typeof expr.raw === 'string' ? expr.raw : String(expr.value ?? '');
            return /[.\beE]/.test(raw) && !/^0[xX]/.test(raw) ? 'float' : 'int';
        }
        // Open-object literals are the dynamic `object` bag (VLDD / native TYPE_OBJECT).
        // Field reads still project `unknown`; do not invent concrete members here.
        if (expr.type === 'ObjectLiteral' || expr.type === 'ObjectExpression') {
            return 'object';
        }
        if (expr.type === 'StructInstantiation' && expr.name) {
            // Retain applied arguments inferred from field values for generic
            // structs, including nested struct literals and open-object bags.
            const owner = expr.name;
            const struct = this.lookup(owner);
            const typeParams =
                struct?.typeParameters || this.importedTypeParameters.get(owner) || [];
            if (typeParams.length === 0 || struct?.kind !== 'struct') {
                return owner;
            }
            const objectLiteral = expr.children?.[0];
            const fieldTypes = new Map<string, string>();
            for (const prop of objectLiteral?.children || []) {
                if (prop.type !== 'Property' || !prop.name) {
                    continue;
                }
                const valueNode = prop.children?.[0];
                if (!valueNode) {
                    continue;
                }
                const fieldType = this.inferExpressionType(valueNode);
                if (fieldType) {
                    fieldTypes.set(prop.name, fieldType);
                }
            }
            const applied: string[] = [];
            for (const param of typeParams) {
                let resolved: string | undefined;
                for (const field of struct.children || []) {
                    if (!field.name || field.type !== param) {
                        continue;
                    }
                    const fieldType = fieldTypes.get(field.name);
                    if (fieldType && fieldType !== 'unknown') {
                        resolved = fieldType;
                        break;
                    }
                }
                applied.push(resolved || 'unknown');
            }
            if (applied.every(arg => arg === 'unknown')) {
                return owner;
            }
            return `${owner}<${applied.join(', ')}>`;
        }
        if (expr.type === 'CastExpression' && expr.dataType) {
            return expr.dataType;
        }
        if (expr.type === 'AwaitExpression' && expr.children?.[0]) {
            return this.inferExpressionType(expr.children[0]);
        }
        if (expr.type === 'Identifier' && expr.name) {
            const importedType = this.importedValueTypes.get(expr.name);
            if (importedType) {
                return importedType;
            }
            const binding = expr.location
                ? this.getBindingTypeAtPosition(
                    expr.name,
                    expr.location.start.line - 1,
                    expr.location.start.column - 1
                )
                : this.getBindingType(expr.name);
            if (binding && binding !== 'unknown' && binding !== 'import') {
                return binding;
            }
            const sym = this.lookup(expr.name);
            if (
                sym?.type &&
                sym.type !== 'unknown' &&
                sym.type !== 'import' &&
                sym.kind !== 'function' &&
                sym.kind !== 'method'
            ) {
                return sym.type;
            }
            return undefined;
        }
        if (
            (expr.type === 'MemberExpression' || expr.type === 'OptionalMemberExpression') &&
            expr.name &&
            expr.children?.[0]
        ) {
            const path = this.expressionPath(expr);
            if (path) {
                const narrowed = this.lookupPathType(path);
                if (narrowed) {
                    return narrowed;
                }
            }
            const objType = this.inferExpressionType(expr.children[0]);
            if (!objType) {
                return undefined;
            }
            const sourceType = objType.trim();
            const branches = splitTopLevelUnionType(sourceType);
            const branchTypes = branches.length > 0 ? branches : [sourceType];
            const results: string[] = [];
            for (const branch of branchTypes) {
                let typeName = branch.trim();
                while (typeName.endsWith('?')) {
                    typeName = typeName.slice(0, -1).trim();
                }
                if (typeName.includes('.')) {
                    typeName = typeName.split('.').pop() || typeName;
                }
                const owner = stripTypeApplication(typeName);
                const struct = this.lookup(owner);
                if (struct?.kind !== 'struct') continue;
                const field = (struct.children || []).find(c => c.name === expr.name);
                if (!field?.type || field.type === 'unknown') continue;
                const substitutions = new Map<string, string>();
                const argumentsForOwner = typeApplicationArguments(typeName);
                (struct.typeParameters || []).forEach((parameter, index) => {
                    const argument = argumentsForOwner[index];
                    if (argument) substitutions.set(parameter, argument);
                });
                let result = substituteTypeParameters(field.type, substitutions);
                if (expr.type === 'OptionalMemberExpression' && !result.endsWith('?')) {
                    result = `${result}?`;
                }
                if (!results.includes(result)) results.push(result);
            }
            if (results.length > 0) {
                return results.join(' | ');
            }
            // Open/dynamic receivers project `unknown` (optionally nullable).
            for (const branch of branchTypes) {
                let typeName = branch.trim();
                const nullableBranch = typeName.endsWith('?');
                while (typeName.endsWith('?')) {
                    typeName = typeName.slice(0, -1).trim();
                }
                const owner = stripTypeApplication(typeName);
                if (owner === 'object' || owner === 'any' || owner === 'unknown') {
                    let result = 'unknown';
                    if (
                        expr.type === 'OptionalMemberExpression' ||
                        nullableBranch
                    ) {
                        result = 'unknown?';
                    }
                    return result;
                }
            }
            return undefined;
        }
        if (expr.type === 'UnaryExpression' && expr.children?.[0]) {
            const op = String(expr.value || '');
            if (op === '!' || op === 'not') {
                return 'bool';
            }
            return this.inferExpressionType(expr.children[0]);
        }
        if (expr.type === 'ConditionalExpression' && expr.children && expr.children.length >= 3) {
            const a = this.inferExpressionType(expr.children[1]);
            const b = this.inferExpressionType(expr.children[2]);
            if (a && b && a === b) {
                return a;
            }
            return a || b;
        }
        if (expr.type === 'BinaryExpression' && expr.children && expr.children.length >= 2) {
            const op = String(expr.value || '');
            const left = this.inferExpressionType(expr.children[0]);
            const right = this.inferExpressionType(expr.children[1]);
            if (
                op === '==' || op === '!=' || op === '<' || op === '>' ||
                op === '<=' || op === '>=' || op === '&&' || op === '||' ||
                op === 'and' || op === 'or'
            ) {
                return 'bool';
            }
            if (op === '??' || op === '?:') {
                if (left && right && left === right) {
                    return left;
                }
                return left || right;
            }
            if (op === '+' && (left === 'string' || right === 'string')) {
                return 'string';
            }
            if (
                (op === '+' || op === '-' || op === '*' || op === '/' || op === '%' ||
                    op === '**' || op === '&' || op === '|' || op === '^' ||
                    op === '<<' || op === '>>') &&
                left && right
            ) {
                if (left === 'float' || right === 'float') {
                    return 'float';
                }
                if (left === 'int' && right === 'int') {
                    return 'int';
                }
            }
            return undefined;
        }
        if (expr.type === 'IndexExpression' && expr.children?.[0]) {
            const collType = this.inferExpressionType(expr.children[0]);
            if (!collType) {
                // Fall back to binding annotation / inferred array type on the identifier.
                const obj = expr.children[0];
                if (obj.type === 'Identifier' && obj.name) {
                    const bound = this.getBindingType(obj.name);
                    if (bound?.startsWith('[') && bound.endsWith(']')) {
                        return bound.slice(1, -1).trim() || undefined;
                    }
                    if (bound === 'string') {
                        return 'string';
                    }
                }
                return undefined;
            }
            if (collType.startsWith('[') && collType.endsWith(']')) {
                return collType.slice(1, -1).trim() || undefined;
            }
            if (collType === 'string') {
                return 'string';
            }
            return undefined;
        }
        if (expr.type === 'ArrayLiteral' || expr.type === 'ArrayExpression') {
            const elems = expr.children || [];
            if (elems.length === 0) {
                return undefined;
            }
            const first = this.inferExpressionType(elems[0]);
            if (!first) {
                return undefined;
            }
            for (let i = 1; i < elems.length; i++) {
                const t = this.inferExpressionType(elems[i]);
                if (t !== first) {
                    return undefined;
                }
            }
            return `[${first}]`;
        }
        if (expr.type === 'CallExpression' && expr.children?.[0]) {
            const callee = expr.children[0];
            if (callee.type === 'Identifier' && callee.name) {
                const local = this.lookup(callee.name);
                if (
                    (local?.kind === 'function' || local?.kind === 'method') &&
                    local.type &&
                    local.type !== 'void' &&
                    local.type !== 'unknown'
                ) {
                    return local.type;
                }
                const imported = this.importedReturnTypes.get(callee.name);
                if (imported && imported !== 'void' && imported !== 'unknown') {
                    return imported;
                }
            } else if (callee.type === 'MemberExpression' && callee.name) {
                const objectType = callee.children?.[0]
                    ? this.inferExpressionType(callee.children[0])
                    : undefined;
                if (objectType) {
                    const owner = stripTypeApplication(objectType);
                    const returnType = this.methodReturnTypes.get(owner)?.get(callee.name) ||
                        this.importedMethodReturnTypes.get(owner)?.get(callee.name);
                    if (returnType) {
                        const struct = this.lookup(owner);
                        const substitutions = new Map<string, string>();
                        const argumentsForOwner = typeApplicationArguments(objectType);
                        (struct?.typeParameters || this.importedTypeParameters.get(owner) || [])
                            .forEach((parameter, index) => {
                            const argument = argumentsForOwner[index];
                            if (argument) substitutions.set(parameter, argument);
                            });
                        return substituteTypeParameters(returnType, substitutions);
                    }
                }
                // Module-alias call: boxes.makeBox()
                const object = callee.children?.[0];
                if (object?.type === 'Identifier' && object.name) {
                    const key = `${object.name}.${callee.name}`;
                    const imported = this.importedReturnTypes.get(key);
                    if (imported && imported !== 'void' && imported !== 'unknown') {
                        return imported;
                    }
                }
            }
        }
        return undefined;
    }

    private addMacro(node: ASTNode): void {
        if (!node.name) return;

        const parameters = node.children
            ?.filter(child => child.type === 'Parameter' && child.name)
            .map(parameter => ({
                name: parameter.name!,
                type: parameter.dataType || 'any'
            })) || [];

        const symbol: VJSymbol = {
            name: node.name,
            kind: 'function',
            type: 'macro',
            signature: `macro ${node.name}(${parameters.map(parameter => parameter.name).join(', ')})`,
            parameters,
            location: {
                line: node.location.start.line - 1,
                column: node.location.start.column - 1,
                endLine: node.location.end.line - 1,
                endColumn: node.location.end.column - 1
            }
        };

        this.addSymbol(symbol);
        node.children?.forEach(child => this.visitNode(child));
    }

    private addClass(node: ASTNode): void {
        if (!node.name) return;

        const symbol: VJSymbol = {
            name: node.name,
            kind: 'class',
            type: node.name,
            signature: node.value ? `class ${node.name} extends ${node.value}` : `class ${node.name}`,
            location: {
                line: node.location.start.line - 1,
                column: node.location.start.column - 1,
                endLine: node.location.end.line - 1,
                endColumn: node.location.end.column - 1
            },
            children: []
        };

        // Process class members
        this.pushScope();
        node.children?.forEach(child => {
            this.visitNode(child);
        });
        this.popScope();

        this.addSymbol(symbol);
    }

    private addStruct(node: ASTNode): void {
        if (!node.name) return;

        const fields = (node.children || []).filter(child => child.type === 'StructField' && child.name);

        const symbol: VJSymbol = {
            name: node.name,
            kind: 'struct',
            type: node.name,
            typeParameters: parseTypeParameterNames(node.dataType),
            signature: `struct ${node.name}`,
            location: {
                line: node.location.start.line - 1,
                column: node.location.start.column - 1,
                endLine: node.location.end.line - 1,
                endColumn: node.location.end.column - 1
            },
            children: fields.map(field => ({
                name: field.name!,
                kind: 'field',
                type: field.dataType || 'unknown',
                location: {
                    line: field.location.start.line - 1,
                    column: field.location.start.column - 1,
                    endLine: field.location.end.line - 1,
                    endColumn: field.location.end.column - 1
                }
            }))
        };

        this.pushScope();
        // Inline struct methods share the same method-return registry as `impl`
        // blocks so `receiver.method()` inference works for both declaration forms.
        this.implTypeStack.push(node.name);
        node.children?.forEach(child => this.visitNode(child));
        const methods = [...this.scopes[this.scopes.length - 1].values()]
            .flat().filter(member => member.kind === 'method');
        symbol.children!.push(...methods);
        this.implTypeStack.pop();
        this.popScope();

        this.addSymbol(symbol);
    }

    private addEnum(node: ASTNode): void {
        if (!node.name) return;

        const members = node.children?.filter(c => c.type === 'EnumMember') || [];

        const symbol: VJSymbol = {
            name: node.name,
            kind: 'enum',
            type: node.name,
            signature: `enum ${node.name}`,
            location: {
                line: node.location.start.line - 1,
                column: node.location.start.column - 1,
                endLine: node.location.end.line - 1,
                endColumn: node.location.end.column - 1
            },
            children: members.map(m => ({
                name: m.name || '',
                kind: 'enumMember',
                type: node.name,
                location: {
                    line: m.location.start.line - 1,
                    column: m.location.start.column - 1,
                    endLine: m.location.end.line - 1,
                    endColumn: m.location.end.column - 1
                }
            }))
        };

        this.addSymbol(symbol);

        // Add enum members to scope with :: notation (e.g., TrafficLight::Red)
        members.forEach(m => {
            if (m.name) {
                this.addSymbol({
                    name: `${node.name}::${m.name}`,
                    kind: 'enumMember',
                    type: node.name,
                    location: {
                        line: m.location.start.line - 1,
                        column: m.location.start.column - 1,
                        endLine: m.location.end.line - 1,
                        endColumn: m.location.end.column - 1
                    }
                });
            }
        });
    }

    private addModule(node: ASTNode): void {
        if (!node.name) return;

        const symbol: VJSymbol = {
            name: node.name,
            kind: 'module',
            type: 'module',
            signature: `mod ${node.name}`,
            location: {
                line: node.location.start.line - 1,
                column: node.location.start.column - 1,
                endLine: node.location.end.line - 1,
                endColumn: node.location.end.column - 1
            },
            children: []
        };

        this.addSymbol(symbol);

        // Process module members in a new scope
        this.pushScope();
        node.children?.forEach(child => {
            this.visitNode(child);
        });
        symbol.children = [...this.scopes[this.scopes.length - 1].values()].flat();
        this.popScope();
    }

    private addInterface(node: ASTNode): void {
        if (!node.name) return;

        const methodChildren: VJSymbol[] = [];
        for (const child of node.children || []) {
            if (child.type !== 'MethodSignature' || !child.name || !child.location) {
                continue;
            }
            const params = (child.children || [])
                .filter(c => c.type === 'Parameter')
                .map(p => ({
                    name: p.name || '',
                    type:
                        p.dataType ||
                        ((p.name === 'self' || p.name === 'Self') ? node.name! : 'unknown'),
                    defaultValue:
                        typeof p.value === 'string' && p.value.length > 0
                            ? p.value
                            : undefined,
                    documentation: undefined as string | undefined
                }));
            const formatParam = (p: {
                name: string;
                type: string;
                defaultValue?: string;
            }): string =>
                p.defaultValue
                    ? `${p.name}: ${p.type} = ${p.defaultValue}`
                    : `${p.name}: ${p.type}`;
            const nameColumn = child.location.start.column - 1;
            methodChildren.push({
                name: child.name,
                kind: 'method',
                type: child.dataType || 'void',
                signature:
                    `fn ${child.name}(${params.map(formatParam).join(', ')})` +
                    (child.dataType ? ` -> ${child.dataType}` : ''),
                location: {
                    line: child.location.start.line - 1,
                    column: nameColumn,
                    endLine: child.location.start.line - 1,
                    endColumn: nameColumn + child.name.length
                },
                parameters: params
            });
        }

        const symbol: VJSymbol = {
            name: node.name,
            kind: 'interface',
            type: node.name,
            signature: `interface ${node.name}`,
            location: {
                line: node.location.start.line - 1,
                column: node.location.start.column - 1,
                endLine: node.location.end.line - 1,
                endColumn: node.location.end.column - 1
            },
            children: methodChildren
        };

        this.pushScope();
        node.children?.forEach(child => this.visitNode(child));
        this.popScope();

        this.addSymbol(symbol);
    }

    private addTypeAlias(node: ASTNode): void {
        if (!node.name) return;

        const symbol: VJSymbol = {
            name: node.name,
            kind: 'type',
            type: node.dataType || 'unknown',
            signature: `type ${node.name} = ${node.dataType}`,
            location: {
                line: node.location.start.line - 1,
                column: node.location.start.column - 1,
                endLine: node.location.end.line - 1,
                endColumn: node.location.end.column - 1
            }
        };

        this.addSymbol(symbol);
    }

    private addImport(node: ASTNode): void {
        node.children?.forEach(child => {
            if (child.type === 'ImportSpecifier' && child.name) {
                const localName = child.name === 'default' ? child.value : (child.value || child.name);
                if (!localName) return;
                this.addSymbol({
                    name: localName,
                    kind: 'module',
                    type: 'import',
                    documentation: `Imported from "${node.value}"`,
                    location: child.location ? {
                        line: child.location.start.line - 1,
                        column: child.location.start.column - 1,
                        endLine: child.location.end.line - 1,
                        endColumn: child.location.end.column - 1
                    } : undefined
                });
            }
        });
    }

    private addReference(node: ASTNode): void {
        if (!node.name) return;

        const line = node.location.start.line - 1;
        const column = node.location.start.column - 1;
        this.addReferenceAt(node.name, line, column);
    }

    private addReferenceAt(name: string, line: number, column: number): void {
        if (!name) return;

        const refs = this.references.get(name) || [];
        refs.push({ line, column, bindingId: this.lookup(name)?.bindingId });
        this.references.set(name, refs);
    }

    private addConstrainedMemberReference(node: ASTNode): void {
        if (!node.name || !node.children?.[0] || node.children[0].type !== 'Identifier') {
            return;
        }
        const receiver = node.children[0].name;
        if (!receiver || this.bindingConstraintTypes.get(receiver)?.length === 0) return;
        const matchesConstraint = (owner: string): boolean => {
            const symbol = this.lookup(owner);
            return symbol?.kind === 'interface' &&
                (symbol.children || []).some(child => child.name === node.name);
        };
        if (!(this.bindingConstraintTypes.get(receiver) || []).some(matchesConstraint)) return;
        const endLine = node.location.end.line - 1;
        const endColumn = node.location.end.column - 1;
        this.addReferenceAt(node.name, endLine, Math.max(0, endColumn - node.name.length));
    }

    private pushScope(): void {
        this.scopes.push(new Map());
        this.pathTypeScopes.push(new Map());
    }

    private popScope(): void {
        if (this.scopes.length > 1) {
            this.scopes.pop();
        }
        if (this.pathTypeScopes.length > 1) {
            this.pathTypeScopes.pop();
        }
    }

    private addSymbol(symbol: VJSymbol): void {
        if (!symbol.bindingId) {
            symbol.bindingId = `binding-${this.nextBindingId++}`;
        }
        this.bindingsById.set(symbol.bindingId, symbol);
        // Keep document-level index for outline/globals only. Nested locals must not
        // overwrite globals (e.g. typed param `dispatchReq: Request` vs later `let dispatchReq`).
        if (this.scopes.length === 1) {
            this.symbols.set(symbol.name, symbol);
        }

        if (
            symbol.type &&
            (symbol.kind === 'variable' || symbol.kind === 'constant' || symbol.kind === 'parameter')
        ) {
            this.bindingTypes.set(symbol.name, symbol.type);
        }

        if (
            symbol.kind === 'variable' ||
            symbol.kind === 'constant' ||
            symbol.kind === 'parameter'
        ) {
            this.completedBindings.set(symbol.name, symbol);
        }

        if (symbol.location) {
            const defs = this.bindingLocations.get(symbol.name) || [];
            defs.push({
                line: symbol.location.line,
                column: symbol.location.column,
                uri: symbol.location.uri,
                bindingId: symbol.bindingId
            });
            this.bindingLocations.set(symbol.name, defs);
        }

        // Add to current scope
        const currentScope = this.scopes[this.scopes.length - 1];
        const scopeSymbols = currentScope.get(symbol.name) || [];
        scopeSymbols.push(symbol);
        currentScope.set(symbol.name, scopeSymbols);
    }

    lookup(name: string): VJSymbol | undefined {
        // Search from innermost scope to outermost
        for (let i = this.scopes.length - 1; i >= 0; i--) {
            const scope = this.scopes[i];
            const symbols = scope.get(name);
            if (symbols && symbols.length > 0) {
                return symbols[symbols.length - 1];
            }
        }

        // Search global symbols
        return this.symbols.get(name);
    }

    /**
     * Post-build lookup for editor features: live scopes/globals first, then
     * retained locals/params (with inferred types).
     */
    lookupCompleted(name: string): VJSymbol | undefined {
        return this.lookup(name) || this.completedBindings.get(name);
    }

    /** Type of a binding for member completion (works after scopes are popped). */
    getBindingType(name: string): string | undefined {
        const live = this.lookupCompleted(name);
        if (live?.type) {
            return live.type;
        }
        return this.bindingTypes.get(name);
    }

    getBindingConstraintTypes(name: string): string[] {
        return [...(this.bindingConstraintTypes.get(name) || [])];
    }

    getAllSymbols(): VJSymbol[] {
        const byName = new Map<string, VJSymbol>();
        for (const sym of this.symbols.values()) {
            byName.set(sym.name, sym);
        }
        // Include retained locals so completion can suggest in-function bindings.
        for (const [name, sym] of this.completedBindings) {
            if (!byName.has(name)) {
                byName.set(name, sym);
            }
        }
        return Array.from(byName.values());
    }

    findReferences(
        name: string,
        options?: { includeDeclaration?: boolean }
    ): SymbolReference[] {
        const includeDeclaration = options?.includeDeclaration !== false;
        const refs: SymbolReference[] = [];

        // Definitions (including locals after scopes were popped)
        if (includeDeclaration) {
            const defs = this.bindingLocations.get(name) || [];
            refs.push(...defs);

            const symbol = this.lookup(name);
            if (symbol?.location) {
                const already = defs.some(
                    d => d.line === symbol.location!.line && d.column === symbol.location!.column
                );
                if (!already) {
                    refs.push(symbol.location);
                }
            }
        }

        // Uses
        const symbolRefs = this.references.get(name) || [];
        refs.push(...symbolRefs);

        return refs;
    }

    /** Find references belonging to the lexical binding under a document position. */
    findReferencesAtPosition(
        name: string,
        line: number,
        column: number,
        options?: { includeDeclaration?: boolean }
    ): SymbolReference[] {
        const includeDeclaration = options?.includeDeclaration !== false;
        const contains = (reference: SymbolReference): boolean =>
            reference.line === line &&
            column >= reference.column &&
            column <= reference.column + name.length;
        const allDefinitions = this.bindingLocations.get(name) || [];
        const definition = allDefinitions.find(contains);
        const allReferences = this.references.get(name) || [];
        const reference = allReferences.find(contains);
        const bindingId = definition?.bindingId || reference?.bindingId;
        if (!bindingId) return this.findReferences(name, options);

        return [
            ...(includeDeclaration
                ? allDefinitions.filter(item => item.bindingId === bindingId)
                : []),
            ...allReferences.filter(item => item.bindingId === bindingId)
        ];
    }

    /** Resolve a binding without collapsing same-name locals across functions. */
    lookupCompletedAtPosition(
        name: string,
        line: number,
        column: number
    ): VJSymbol | undefined {
        const contains = (reference: SymbolReference): boolean =>
            reference.line === line &&
            column >= reference.column &&
            column <= reference.column + name.length;
        const definitions = this.bindingLocations.get(name) || [];
        const references = this.references.get(name) || [];
        const definition = definitions.find(contains);
        const reference = references.find(contains);
        const exactBindingId = definition?.bindingId || reference?.bindingId;
        if (exactBindingId) {
            return this.bindingsById.get(exactBindingId);
        }
        if (this.scopes.length > 1) {
            const live = this.lookup(name);
            if (live) {
                return live;
            }
        }
        const preceding = [...definitions, ...references]
            .filter(item =>
                !!item.bindingId &&
                (item.line < line || (item.line === line && item.column <= column))
            )
            .sort((left, right) =>
                left.line !== right.line ? left.line - right.line : left.column - right.column
            );
        const nearest = preceding[preceding.length - 1];
        if (nearest?.bindingId) {
            return this.bindingsById.get(nearest.bindingId);
        }
        return this.lookupCompleted(name);
    }

    /** Resolve a binding's type without collapsing shadowed names. */
    getBindingTypeAtPosition(name: string, line: number, column: number): string | undefined {
        return (
            this.lookupCompletedAtPosition(name, line, column)?.type ||
            this.getBindingType(name)
        );
    }

    /** True when this document defines `name` (survives scope pop). */
    hasLocalDefinition(name: string): boolean {
        if ((this.bindingLocations.get(name) || []).length > 0) {
            return true;
        }
        return !!this.lookup(name)?.location;
    }

    getDocumentSymbols(): DocumentSymbol[] {
        const result: DocumentSymbol[] = [];

        for (const symbol of this.symbols.values()) {
            const docSymbol = this.convertToDocumentSymbol(symbol);
            if (docSymbol) {
                result.push(docSymbol);
            }
        }

        return result;
    }

    private convertToDocumentSymbol(symbol: VJSymbol): DocumentSymbol | null {
        if (!symbol.location) return null;

        // Calculate positions
        const startLine = symbol.location.line;
        const startColumn = symbol.location.column;
        const nameLength = symbol.name.length;

        // Selection range is just the symbol name
        const selectionStart = Position.create(startLine, startColumn);
        const selectionEnd = Position.create(startLine, startColumn + nameLength);

        // Full range includes the entire symbol (function body, etc.)
        // Ensure endLine/endColumn are at least as large as the selection range
        let endLine = symbol.location.endLine ?? startLine;
        let endColumn = symbol.location.endColumn ?? (startColumn + nameLength);

        // Validate that end position is not before the selection end
        if (endLine < startLine || (endLine === startLine && endColumn < startColumn + nameLength)) {
            endLine = startLine;
            endColumn = startColumn + nameLength;
        }

        const range = Range.create(
            Position.create(startLine, startColumn),
            Position.create(endLine, endColumn)
        );

        const selectionRange = Range.create(selectionStart, selectionEnd);

        const kind = this.getSymbolKind(symbol.kind);

        const docSymbol: DocumentSymbol = {
            name: symbol.name,
            kind,
            range,
            selectionRange,
            detail: symbol.type,
            children: symbol.children?.map(c => this.convertToDocumentSymbol(c)).filter((s): s is DocumentSymbol => s !== null)
        };

        return docSymbol;
    }

    private getSymbolKind(kind: string): SymbolKind {
        switch (kind) {
            case 'function': return SymbolKind.Function;
            case 'variable': return SymbolKind.Variable;
            case 'constant': return SymbolKind.Constant;
            case 'class': return SymbolKind.Class;
            case 'interface': return SymbolKind.Interface;
            case 'struct': return SymbolKind.Struct;
            case 'enum': return SymbolKind.Enum;
            case 'enumMember': return SymbolKind.EnumMember;
            case 'type': return SymbolKind.TypeParameter;
            case 'module': return SymbolKind.Module;
            case 'property': return SymbolKind.Property;
            case 'method': return SymbolKind.Method;
            default: return SymbolKind.Variable;
        }
    }
}
