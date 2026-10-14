/**
 * Same-document call hierarchy from FunctionDeclaration / CallExpression AST.
 */

import type { ASTNode } from './parser';

export interface HierarchyRange {
    startLine: number;
    startCharacter: number;
    endLine: number;
    endCharacter: number;
}

export interface CallableDecl {
    name: string;
    detail?: string;
    range: HierarchyRange;
    selectionRange: HierarchyRange;
    /** When set, Call Hierarchy item navigates to this document (imported callee). */
    uri?: string;
    /** Concrete type for methods from `impl Type` / `impl Interface for Type`. */
    receiverType?: string;
}

export interface CallSiteInfo {
    calleeName: string;
    callRange: HierarchyRange;
    from: CallableDecl | null;
}

function toRange(loc: ASTNode['location']): HierarchyRange {
    return {
        startLine: loc.start.line - 1,
        startCharacter: loc.start.column - 1,
        endLine: loc.end.line - 1,
        endCharacter: loc.end.column - 1
    };
}

function nameSelectionRange(name: string, loc: ASTNode['location']): HierarchyRange {
    return {
        startLine: loc.start.line - 1,
        startCharacter: loc.start.column - 1,
        endLine: loc.start.line - 1,
        endCharacter: loc.start.column - 1 + name.length
    };
}

function containsOffset(loc: ASTNode['location'], offset: number): boolean {
    return offset >= loc.start.offset && offset <= loc.end.offset;
}

function containsPosition(
    range: HierarchyRange,
    line: number,
    character: number
): boolean {
    if (line < range.startLine || line > range.endLine) {
        return false;
    }
    if (line === range.startLine && character < range.startCharacter) {
        return false;
    }
    if (line === range.endLine && character > range.endCharacter) {
        return false;
    }
    return true;
}

function offsetFromLineChar(source: string, line: number, character: number): number {
    let offset = 0;
    for (let i = 0; i < line; i++) {
        const next = source.indexOf('\n', offset);
        if (next < 0) {
            return source.length;
        }
        offset = next + 1;
    }
    return Math.min(offset + character, source.length);
}

function lineCharFromOffset(
    source: string,
    offset: number
): { line: number; character: number } {
    let line = 0;
    let lineStart = 0;
    for (let i = 0; i < offset && i < source.length; i++) {
        if (source[i] === '\n') {
            line++;
            lineStart = i + 1;
        }
    }
    return { line, character: offset - lineStart };
}

/**
 * Narrow a call-expression range to the method identifier (`len` in `p.len()`).
 */
export function methodIdentifierRangeInCall(
    source: string,
    callRange: HierarchyRange,
    methodName: string
): HierarchyRange | null {
    if (!methodName) {
        return null;
    }
    const start = offsetFromLineChar(
        source,
        callRange.startLine,
        callRange.startCharacter
    );
    const end = offsetFromLineChar(source, callRange.endLine, callRange.endCharacter);
    const slice = source.slice(start, end);
    const dotted = '.' + methodName;
    let rel = slice.lastIndexOf(dotted);
    let nameRel: number;
    if (rel >= 0) {
        nameRel = rel + 1;
    } else {
        rel = slice.indexOf(methodName);
        if (rel < 0) {
            return null;
        }
        nameRel = rel;
    }
    const after = nameRel + methodName.length;
    const rest = slice.slice(after).match(/^\s*(?:<[^>]*>\s*)?\(/);
    if (!rest) {
        return null;
    }
    const abs = start + nameRel;
    const startPos = lineCharFromOffset(source, abs);
    return {
        startLine: startPos.line,
        startCharacter: startPos.character,
        endLine: startPos.line,
        endCharacter: startPos.character + methodName.length
    };
}

function calleeNameFromNode(callee: ASTNode | undefined): string | null {
    if (!callee) {
        return null;
    }
    if (callee.type === 'Identifier' && callee.name) {
        return callee.name;
    }
    if (callee.type === 'GenericReference' && callee.name) {
        return callee.name;
    }
    if (callee.type === 'CallExpression' && callee.children?.[0]) {
        const called = calleeNameFromNode(callee.children[0]);
        return called ? `${called}()` : null;
    }
    // Module-alias / member / chained call: alias.member( or a.b.method(
    if (
        (callee.type === 'MemberExpression' || callee.type === 'OptionalMemberExpression') &&
        callee.name
    ) {
        const left = calleeNameFromNode(callee.children?.[0]);
        if (!left) {
            return null;
        }
        return `${left}.${callee.name}`;
    }
    return null;
}

function stripGenerics(name: string): string {
    const idx = name.indexOf('<');
    return (idx >= 0 ? name.slice(0, idx) : name).trim();
}

function declFromFunction(node: ASTNode, receiverType?: string): CallableDecl | null {
    if (!node.name || !node.location) {
        return null;
    }
    const decl: CallableDecl = {
        name: node.name,
        detail: node.dataType ? `-> ${node.dataType}` : undefined,
        range: toRange(node.location),
        selectionRange: nameSelectionRange(node.name, node.location)
    };
    if (receiverType) {
        decl.receiverType = receiverType;
        decl.detail = decl.detail || `${receiverType}.${node.name}`;
    }
    return decl;
}

function receiverTypeMatches(implReceiver: string, wanted: Set<string>): boolean {
    if (wanted.has(implReceiver)) {
        return true;
    }
    const bare = implReceiver.split('.').pop() || implReceiver;
    if (wanted.has(bare)) {
        return true;
    }
    for (const w of wanted) {
        if (w.split('.').pop() === bare) {
            return true;
        }
    }
    return false;
}

/**
 * Find an `impl` method FunctionDeclaration whose receiver matches any of
 * `receiverTypes` (bare type name and/or `alias.Type` spellings).
 */
export function findImplMethodFunction(
    ast: ASTNode,
    methodName: string,
    receiverTypes: Iterable<string>
): ASTNode | null {
    const wanted = new Set(
        [...receiverTypes].map(t => stripGenerics(t)).filter(t => t.length > 0)
    );
    if (wanted.size === 0) {
        return null;
    }
    let found: ASTNode | null = null;
    const visit = (node: ASTNode, receiverType?: string): void => {
        if (found) {
            return;
        }
        let nextReceiver = receiverType;
        if ((node.type === 'ImplBlock' || node.type === 'StructDeclaration') && node.name) {
            nextReceiver = stripGenerics(node.name);
        }
        if (
            node.type === 'FunctionDeclaration' &&
            node.name === methodName &&
            nextReceiver &&
            receiverTypeMatches(nextReceiver, wanted)
        ) {
            found = node;
            return;
        }
        for (const child of node.children || []) {
            visit(child, nextReceiver);
        }
    };
    visit(ast);
    return found;
}

export interface ImplMethodContext {
    method: ASTNode;
    ownerTypeParameters: string[];
}

function implTypeParameterNames(typeText: string | undefined): string[] {
    if (!typeText) return [];
    const text = typeText.trim();
    if (!text.startsWith('<') || !text.endsWith('>')) return [];
    return text.slice(1, -1).split(',').map(part =>
        part.trim().split(/[:=]/, 1)[0].trim()
    ).filter(Boolean);
}

/** Find an impl method together with the generic parameters owned by its impl. */
export function findImplMethodContext(
    ast: ASTNode,
    methodName: string,
    receiverTypes: Iterable<string>
): ImplMethodContext | null {
    const wanted = new Set(
        [...receiverTypes].map(t => stripGenerics(t)).filter(t => t.length > 0)
    );
    if (wanted.size === 0) return null;
    let found: ImplMethodContext | null = null;
    const visit = (node: ASTNode, receiverType?: string, ownerParams: string[] = []): void => {
        if (found) return;
        let nextReceiver = receiverType;
        let nextParams = ownerParams;
        if ((node.type === 'ImplBlock' || node.type === 'StructDeclaration') && node.name) {
            nextReceiver = stripGenerics(node.name);
            nextParams = implTypeParameterNames(node.dataType);
        }
        if (
            node.type === 'FunctionDeclaration' &&
            node.name === methodName &&
            nextReceiver &&
            receiverTypeMatches(nextReceiver, wanted)
        ) {
            found = { method: node, ownerTypeParameters: nextParams };
            return;
        }
        for (const child of node.children || []) visit(child, nextReceiver, nextParams);
    };
    visit(ast);
    return found;
}

/** CallableDecl for an `impl` method matching any of `receiverTypes`. */
export function findImplMethodCallable(
    ast: ASTNode,
    methodName: string,
    receiverTypes: Iterable<string>
): CallableDecl | null {
    const wanted = new Set(
        [...receiverTypes].map(t => stripGenerics(t)).filter(t => t.length > 0)
    );
    if (wanted.size === 0) {
        return null;
    }
    return (
        collectCallableDeclarations(ast).find(
            d =>
                d.name === methodName &&
                !!d.receiverType &&
                receiverTypeMatches(d.receiverType, wanted)
        ) || null
    );
}

/** All `impl` methods on any of `receiverTypes` (first match wins per name). */
export function collectImplMethodsForReceivers(
    ast: ASTNode,
    receiverTypes: Iterable<string>
): CallableDecl[] {
    const wanted = new Set(
        [...receiverTypes].map(t => stripGenerics(t)).filter(t => t.length > 0)
    );
    if (wanted.size === 0) {
        return [];
    }
    const seen = new Set<string>();
    const out: CallableDecl[] = [];
    for (const d of collectCallableDeclarations(ast)) {
        if (
            !d.receiverType ||
            !receiverTypeMatches(d.receiverType, wanted) ||
            seen.has(d.name)
        ) {
            continue;
        }
        seen.add(d.name);
        out.push(d);
    }
    return out;
}

/** Collect local function/macro declarations (impl methods include `receiverType`). */
export function collectCallableDeclarations(ast: ASTNode): CallableDecl[] {
    const out: CallableDecl[] = [];
    const visit = (node: ASTNode, receiverType?: string): void => {
        let nextReceiver = receiverType;
        if ((node.type === 'ImplBlock' || node.type === 'StructDeclaration') && node.name) {
            nextReceiver = stripGenerics(node.name);
        }
        if (node.type === 'InterfaceDeclaration' && node.name) {
            nextReceiver = stripGenerics(node.name);
        }
        if (
            (node.type === 'FunctionDeclaration' || node.type === 'MacroDeclaration') &&
            node.name &&
            node.location
        ) {
            const decl = declFromFunction(node, nextReceiver);
            // Methods with illegally untyped parameters (e.g. bare `self`) are
            // parse errors; keep them out of the callable index like native.
            const methodParams = (node.children || []).filter(child => child.type === 'Parameter');
            const hasUntypedMethodParam =
                !!nextReceiver && methodParams.some(param => !param.dataType);
            if (decl && !hasUntypedMethodParam) {
                out.push(decl);
            }
        }
        // MethodSignature locations start at `func`; name begins after `func `.
        if (
            node.type === 'MethodSignature' &&
            node.name &&
            node.location &&
            nextReceiver
        ) {
            const methodParams = (node.children || []).filter(child => child.type === 'Parameter');
            if (!methodParams.some(param => !param.dataType)) {
                const range = toRange(node.location);
                const nameStart = node.location.start.column - 1 + 'func '.length;
                out.push({
                    name: node.name,
                    receiverType: nextReceiver,
                    detail: `interface ${nextReceiver}`,
                    range,
                    selectionRange: {
                        startLine: range.startLine,
                        startCharacter: nameStart,
                        endLine: range.startLine,
                        endCharacter: nameStart + node.name.length
                    }
                });
            }
        }
        for (const child of node.children || []) {
            visit(child, nextReceiver);
        }
    };
    visit(ast);
    return out;
}

/** Collect exported function/macro declarations from a module AST. */
export function collectExportedCallableDeclarations(ast: ASTNode): CallableDecl[] {
    const out: CallableDecl[] = [];
    const consider = (node: ASTNode): void => {
        if (
            (node.type === 'FunctionDeclaration' || node.type === 'MacroDeclaration') &&
            node.name &&
            node.location
        ) {
            const decl = declFromFunction(node);
            if (decl) {
                out.push(decl);
            }
        }
    };
    const visit = (node: ASTNode): void => {
        if (node.type === 'ExportDeclaration' && node.children) {
            for (const child of node.children) {
                consider(child);
            }
        }
        if (node.modifiers?.includes('export')) {
            consider(node);
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };
    visit(ast);
    return out;
}

/** Synthetic caller for top-level / module-scope call sites. */
export const MODULE_CALLER_NAME = '<module>';

export function moduleCallerFromAst(ast: ASTNode): CallableDecl {
    const range = ast.location
        ? toRange(ast.location)
        : { startLine: 0, startCharacter: 0, endLine: 0, endCharacter: 0 };
    return {
        name: MODULE_CALLER_NAME,
        detail: 'module',
        range,
        selectionRange: {
            startLine: range.startLine,
            startCharacter: range.startCharacter,
            endLine: range.startLine,
            endCharacter: range.startCharacter
        }
    };
}

/** Collect call sites with enclosing callable (module scope uses `<module>`). */
export function collectCallSites(ast: ASTNode): CallSiteInfo[] {
    const sites: CallSiteInfo[] = [];
    const stack: CallableDecl[] = [];
    let moduleCaller: CallableDecl | null = null;
    const enclosing = (): CallableDecl => {
        if (stack.length > 0) {
            return stack[stack.length - 1];
        }
        if (!moduleCaller) {
            moduleCaller = moduleCallerFromAst(ast);
        }
        return moduleCaller;
    };

    const visit = (node: ASTNode, receiverType?: string): void => {
        let nextReceiver = receiverType;
        if ((node.type === 'ImplBlock' || node.type === 'StructDeclaration') && node.name) {
            nextReceiver = stripGenerics(node.name);
        }
        const isCallable =
            node.type === 'FunctionDeclaration' || node.type === 'MacroDeclaration';
        let pushed: CallableDecl | null = null;
        if (isCallable) {
            pushed = declFromFunction(node, nextReceiver);
            if (pushed) {
                stack.push(pushed);
            }
        }

        if (node.type === 'CallExpression' && node.location) {
            const name = calleeNameFromNode(node.children?.[0]);
            if (name) {
                sites.push({
                    calleeName: name,
                    callRange: toRange(node.location),
                    from: enclosing()
                });
            }
        } else if (node.type === 'MacroCallExpression' && node.name && node.location) {
            sites.push({
                calleeName: node.name,
                callRange: toRange(node.location),
                from: enclosing()
            });
        }

        for (const child of node.children || []) {
            visit(child, nextReceiver);
        }

        if (pushed) {
            stack.pop();
        }
    };

    visit(ast);
    return sites;
}

/**
 * Prepare call-hierarchy item for the callable under the cursor.
 * `resolveCallee` resolves `recv.method` / `alias.member` call sites.
 */
export function prepareCallHierarchyAt(
    ast: ASTNode,
    offset: number,
    line: number,
    character: number,
    word: string,
    resolveCallee?: (calleeName: string) => CallableDecl | null
): CallableDecl | null {
    const decls = collectCallableDeclarations(ast);
    for (const decl of decls) {
        if (containsPosition(decl.selectionRange, line, character)) {
            return decl;
        }
    }
    // Fallback: word matches a callable and cursor is inside that callable's range.
    if (word) {
        for (const decl of decls) {
            if (decl.name === word && containsPosition(decl.range, line, character)) {
                return decl;
            }
        }
        // Prefer an impl method when the word is a method name with a unique receiver.
        const methodMatches = decls.filter(d => d.name === word && d.receiverType);
        if (methodMatches.length === 1) {
            return methodMatches[0];
        }
        for (const decl of decls) {
            if (decl.name === word) {
                return decl;
            }
        }
    }

    // Cursor on a call: prepare local, method, or externally resolved callee.
    const visit = (node: ASTNode): CallableDecl | null => {
        if (node.type === 'CallExpression' && node.location && containsOffset(node.location, offset)) {
            const name = calleeNameFromNode(node.children?.[0]);
            if (name) {
                return (
                    decls.find(d => d.name === name) ||
                    resolveCallee?.(name) ||
                    null
                );
            }
        }
        for (const child of node.children || []) {
            const hit = visit(child);
            if (hit) {
                return hit;
            }
        }
        return null;
    };
    return visit(ast);
}

export interface IncomingCallsOptions {
    /** When set, also match `recv.method()` / `a.b.method()` where recv type is in this set. */
    methodReceiverType?: string | string[];
    /** Resolve `p` or `a.b` receiver chains to a concrete type name. */
    resolveReceiverType?: (receiverChain: string) => string | null;
}

function methodReceiverTypeSet(options?: IncomingCallsOptions): Set<string> | null {
    if (!options?.methodReceiverType) {
        return null;
    }
    const list = Array.isArray(options.methodReceiverType)
        ? options.methodReceiverType
        : [options.methodReceiverType];
    return new Set(list.filter(Boolean));
}

function siteMatchesCallee(
    calleeName: string,
    names: Set<string>,
    options?: IncomingCallsOptions
): boolean {
    if (names.has(calleeName)) {
        return true;
    }
    const receiverTypes = methodReceiverTypeSet(options);
    if (!receiverTypes || !options?.resolveReceiverType) {
        return false;
    }
    const lastDot = calleeName.lastIndexOf('.');
    if (lastDot <= 0) {
        return false;
    }
    const receiver = calleeName.slice(0, lastDot);
    const method = calleeName.slice(lastDot + 1);
    if (!method || !names.has(method)) {
        return false;
    }
    const resolved = options.resolveReceiverType(receiver);
    if (resolved === null) {
        return false;
    }
    // A generic receiver is resolved with its applied arguments (for example
    // `NestedLeaf<int>`), while method declarations and call-hierarchy
    // contexts may intentionally carry the owner spelling (`NestedLeaf`).
    // Match both forms without discarding the full applied type elsewhere.
    const resolvedOwner = stripGenerics(resolved);
    return receiverTypes.has(resolved) || receiverTypes.has(resolvedOwner) ||
        Array.from(receiverTypes).some(type => stripGenerics(type) === resolvedOwner);
}

export function incomingCallsFor(
    ast: ASTNode,
    functionName: string | string[],
    options?: IncomingCallsOptions
): Array<{ from: CallableDecl; fromRanges: HierarchyRange[] }> {
    const names = new Set(Array.isArray(functionName) ? functionName : [functionName]);
    const sites = collectCallSites(ast).filter(
        s => s.from !== null && siteMatchesCallee(s.calleeName, names, options)
    );
    const byFrom = new Map<string, { from: CallableDecl; fromRanges: HierarchyRange[] }>();
    for (const site of sites) {
        const from = site.from!;
        const uriKey = from.uri || '';
        const key = `${uriKey}|${from.name}@${from.selectionRange.startLine}:${from.selectionRange.startCharacter}`;
        let entry = byFrom.get(key);
        if (!entry) {
            entry = { from, fromRanges: [] };
            byFrom.set(key, entry);
        }
        entry.fromRanges.push(site.callRange);
    }
    return Array.from(byFrom.values());
}

/**
 * Callee spellings in an importing file that refer to `exportedName` from
 * `definitionUri` (bare named import local, or `alias.exportedName`).
 */
export function importerCalleeNamesForExport(
    ast: ASTNode,
    exportedName: string,
    resolveModuleUri: (modulePath: string) => string | null,
    definitionUri: string,
    resolvesReexport?: (moduleUri: string, exportedName: string) => boolean
): string[] {
    const names = new Set<string>();
    for (const imp of collectImportDeclarationsFromAst(ast)) {
        if (typeof imp.value !== 'string') {
            continue;
        }
        const target = resolveModuleUri(imp.value);
        if (!target || (target !== definitionUri &&
            !resolvesReexport?.(target, exportedName))) {
            continue;
        }
        for (const spec of imp.children || []) {
            if (spec.type !== 'ImportSpecifier') {
                continue;
            }
            if (spec.name === 'default' && spec.value) {
                names.add(`${spec.value}.${exportedName}`);
            } else if (spec.name === exportedName) {
                names.add(spec.value || exportedName);
            }
        }
    }
    return Array.from(names);
}

function collectImportDeclarationsFromAst(ast: ASTNode): ASTNode[] {
    const out: ASTNode[] = [];
    const walk = (node: ASTNode): void => {
        if (node.type === 'ImportDeclaration') {
            out.push(node);
        }
        node.children?.forEach(walk);
    };
    walk(ast);
    return out;
}

/**
 * Resolve `recv.method` / `a.b.method` to an impl method when
 * `resolveReceiverType(recvChain)` is the method's `receiverType`.
 */
export function resolveMethodCallee(
    ast: ASTNode,
    calleeName: string,
    resolveReceiverType: (receiverChain: string) => string | null
): CallableDecl | null {
    const lastDot = calleeName.lastIndexOf('.');
    if (lastDot <= 0) {
        return null;
    }
    const receiver = calleeName.slice(0, lastDot);
    const method = calleeName.slice(lastDot + 1);
    if (!method || method.includes('.')) {
        return null;
    }
    const receiverType = resolveReceiverType(receiver);
    if (!receiverType) {
        return null;
    }
    return (
        collectCallableDeclarations(ast).find(
            d => d.name === method && d.receiverType === receiverType
        ) || null
    );
}

export function outgoingCallsFor(
    ast: ASTNode,
    functionName: string,
    resolveExternalCallee?: (calleeName: string) => CallableDecl | null
): Array<{ to: CallableDecl; fromRanges: HierarchyRange[] }> {
    const decls = collectCallableDeclarations(ast);
    const byName = new Map(decls.map(d => [d.name, d]));
    const sites = collectCallSites(ast).filter(s => s.from?.name === functionName);
    const byTo = new Map<string, { to: CallableDecl; fromRanges: HierarchyRange[] }>();
    for (const site of sites) {
        const to = byName.get(site.calleeName) || resolveExternalCallee?.(site.calleeName) || null;
        if (!to) {
            continue;
        }
        const uriKey = to.uri || '';
        const recvKey = to.receiverType || '';
        const key = `${uriKey}|${recvKey}|${to.name}@${to.selectionRange.startLine}:${to.selectionRange.startCharacter}`;
        let entry = byTo.get(key);
        if (!entry) {
            entry = { to, fromRanges: [] };
            byTo.set(key, entry);
        }
        entry.fromRanges.push(site.callRange);
    }
    return Array.from(byTo.values());
}
