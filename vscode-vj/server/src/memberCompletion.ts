/**
 * Struct / imported-type member completion helpers for the VJ language server.
 */

import { ASTNode } from './parser';
import { VJSymbolTable } from './symbols';

export interface StructFieldInfo {
    name: string;
    type: string;
}

export interface StructTypeInfo {
    name: string;
    typeParameters: string[];
    fields: StructFieldInfo[];
}

export interface InterfaceMethodInfo {
    name: string;
    signature: string;
    parameters: Array<{ name: string; type: string; defaultValue?: string }>;
}

export interface ImportedBindingLike {
    name: string;
    modulePath: string;
    resolveToModule?: boolean;
}

export type ResolveExportedStructType = (
    moduleUri: string,
    structName: string
) => StructTypeInfo | null;

function splitTopLevelUnion(typeText: string): string[] {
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

/** Element type of `[T]` / `[T]?` annotations, or null if not an array type. */
export function arrayElementTypeName(typeName: string | undefined): string | null {
    if (!typeName) {
        return null;
    }
    let t = typeName.trim();
    while (t.endsWith('?')) {
        t = t.slice(0, -1).trim();
    }
    if (!t.startsWith('[') || !t.endsWith(']')) {
        return null;
    }
    const inner = t.slice(1, -1).trim();
    return inner || null;
}

/**
 * Parse `name[index].partial` member completion (index is any non-`]` span).
 */
export function parseIndexedMemberReceiver(
    lineText: string
): { root: string; partial: string } | null {
    const match = lineText.match(/([a-zA-Z_]\w*)\s*\[[^\]]+\]\s*\.\s*([a-zA-Z_]\w*)?$/);
    if (!match) {
        return null;
    }
    return { root: match[1], partial: match[2] || '' };
}

export function normalizeStructTypeName(typeName: string): string | null {
    let t = typeName.trim();
    if (!t || t === 'unknown' || t === 'any' || t === 'object' || t === 'string' ||
        t === 'int' || t === 'float' || t === 'bool' || t === 'void') {
        return null;
    }
    // Arrays / pointers are not struct receivers for field completion.
    if (t.startsWith('[') || t.startsWith('*') || t.startsWith('&')) {
        return null;
    }
    // Nullable / optional wrappers: Point? / Point? → Point for field access.
    while (t.endsWith('?')) {
        t = t.slice(0, -1).trim();
    }
    if (!t) {
        return null;
    }
    const applied = parseAppliedStructType(t);
    if (applied) {
        t = applied.base;
    }
    // Qualified type: jsonValue.JsonValueOrNull → JsonValueOrNull
    if (t.includes('.')) {
        t = t.split('.').pop() || t;
    }
    return t;
}

/** Parse a balanced `Outer<Inner<int>>` type without using a regex. */
function parseAppliedStructType(typeName: string): { base: string; args: string[] } | null {
    let text = typeName.trim();
    while (text.endsWith('?')) text = text.slice(0, -1).trim();
    const open = text.indexOf('<');
    if (open <= 0 || !text.endsWith('>')) return null;

    let depth = 0;
    let close = -1;
    for (let i = open; i < text.length; i++) {
        if (text[i] === '<') depth++;
        else if (text[i] === '>') {
            depth--;
            if (depth === 0) {
                close = i;
                break;
            }
        }
    }
    if (close !== text.length - 1 || depth !== 0) return null;

    const args: string[] = [];
    let start = open + 1;
    depth = 0;
    for (let i = open + 1; i < close; i++) {
        if (text[i] === '<') depth++;
        else if (text[i] === '>') depth--;
        else if (text[i] === ',' && depth === 0) {
            const arg = text.slice(start, i).trim();
            if (!arg) return null;
            args.push(arg);
            start = i + 1;
        }
    }
    const last = text.slice(start, close).trim();
    if (!last) return null;
    args.push(last);
    return { base: text.slice(0, open).trim(), args };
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

function substituteType(typeName: string, substitutions: Map<string, string>): string {
    const text = typeName.trim();
    const direct = substitutions.get(text);
    if (direct) return direct;

    const applied = parseAppliedStructType(text);
    if (applied) {
        return `${applied.base}<${applied.args.map(arg => substituteType(arg, substitutions)).join(', ')}>`;
    }
    if (text.endsWith('?')) {
        return `${substituteType(text.slice(0, -1), substitutions)}?`;
    }
    if (text.startsWith('[') && text.endsWith(']')) {
        return `[${substituteType(text.slice(1, -1), substitutions)}]`;
    }
    if ((text.startsWith('*') || text.startsWith('&')) && text.length > 1) {
        return `${text[0]}${substituteType(text.slice(1), substitutions)}`;
    }
    return text;
}

function instantiateStructFields(
    fields: StructFieldInfo[],
    typeParameters: string[],
    typeName: string
): StructFieldInfo[] {
    const applied = parseAppliedStructType(typeName);
    if (!applied || typeParameters.length === 0) return fields;
    const substitutions = new Map<string, string>();
    typeParameters.forEach((parameter, index) => {
        if (applied.args[index]) substitutions.set(parameter, applied.args[index]);
    });
    return fields.map(field => ({
        name: field.name,
        type: substituteType(field.type, substitutions)
    }));
}

/** Extract fields from `export struct Name { ... }` in a module AST. */
export function collectExportedStructFieldsFromAST(
    ast: ASTNode,
    structName: string
): StructFieldInfo[] | null {
    const found = collectExportedStructTypeFromAST(ast, structName);
    return found?.fields || null;
}

export function collectExportedStructTypeFromAST(
    ast: ASTNode,
    structName: string
): StructTypeInfo | null {
    let found: StructFieldInfo[] | null = null;
    let typeParameters: string[] = [];

    const visit = (node: ASTNode): void => {
        if (found) {
            return;
        }
        if (node.type === 'ExportDeclaration' && node.children) {
            for (const child of node.children) {
                if (child.type === 'StructDeclaration' && child.name === structName) {
                    found = (child.children || [])
                        .filter(field => field.type === 'StructField' && field.name)
                        .map(field => ({
                            name: field.name!,
                            type: field.dataType || 'unknown'
                        }));
                    typeParameters = parseTypeParameterNames(child.dataType);
                    return;
                }
            }
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };

    visit(ast);
    return found ? { name: structName, typeParameters, fields: found } : null;
}

function findInterfaceDeclaration(
    ast: ASTNode,
    interfaceName: string
): ASTNode | null {
    let found: ASTNode | null = null;
    const visit = (node: ASTNode): void => {
        if (found) {
            return;
        }
        if (node.type === 'InterfaceDeclaration' && node.name === interfaceName) {
            found = node;
            return;
        }
        if (node.type === 'ExportDeclaration' && node.children) {
            for (const child of node.children) {
                if (
                    child.type === 'InterfaceDeclaration' &&
                    child.name === interfaceName
                ) {
                    found = child;
                    return;
                }
            }
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };
    visit(ast);
    return found;
}

function interfaceMethodInfoFromNode(child: ASTNode): InterfaceMethodInfo | null {
    if (child.type !== 'MethodSignature' || !child.name) {
        return null;
    }
    let parameters = (child.children || [])
        .filter(c => c.type === 'Parameter')
        .map(p => ({
            name: p.name || '',
            type: p.dataType || 'unknown',
            defaultValue:
                typeof p.value === 'string' && p.value.length > 0
                    ? p.value
                    : undefined
        }));
    if (
        parameters.length > 0 &&
        (parameters[0].name === 'self' || parameters[0].name === 'Self')
    ) {
        parameters = parameters.slice(1);
    }
    const formatParam = (p: {
        name: string;
        type: string;
        defaultValue?: string;
    }): string =>
        p.defaultValue
            ? `${p.name}: ${p.type} = ${p.defaultValue}`
            : `${p.name}: ${p.type}`;
    const ret = child.dataType ? ` -> ${child.dataType}` : '';
    return {
        name: child.name,
        signature: `fn ${child.name}(${parameters.map(formatParam).join(', ')})${ret}`,
        parameters
    };
}

/**
 * Method signatures from `interface Name { func …; }` (local or exported).
 * Leading `self` / `Self` is omitted from the parameter list.
 */
export function collectInterfaceMethodsFromAST(
    ast: ASTNode,
    interfaceName: string
): InterfaceMethodInfo[] {
    const iface = findInterfaceDeclaration(ast, interfaceName);
    if (!iface) {
        return [];
    }
    const out: InterfaceMethodInfo[] = [];
    for (const child of iface.children || []) {
        const info = interfaceMethodInfoFromNode(child);
        if (info) {
            out.push(info);
        }
    }
    return out;
}

export interface InterfaceMethodResolution {
    node: ASTNode | null;
    ambiguous: boolean;
}

/** Score constrained-interface method owners; report equal-score ambiguity. */
export function resolveInterfaceMethodNode(
    ast: ASTNode,
    interfaceNames: Iterable<string>,
    methodName: string,
    argumentCount?: number,
    argumentTypes?: string[]
): InterfaceMethodResolution {
    let best: ASTNode | null = null;
    let bestScore = -1;
    let ambiguous = false;
    for (const ifaceName of interfaceNames) {
        if (!ifaceName) {
            continue;
        }
        const bare = ifaceName.split('.').pop() || ifaceName;
        for (const name of new Set([ifaceName, bare])) {
            const iface = findInterfaceDeclaration(ast, name);
            if (!iface) {
                continue;
            }
            for (const child of iface.children || []) {
                if (
                    child.type === 'MethodSignature' &&
                    child.name === methodName &&
                    child.location &&
                    (argumentCount === undefined ||
                        (child.children || []).filter(
                            parameter => parameter.type === 'Parameter' &&
                                parameter.name !== 'self' && parameter.name !== 'Self'
                        ).length === argumentCount)
                ) {
                    const parameters = (child.children || []).filter(
                        parameter => parameter.type === 'Parameter' &&
                            parameter.name !== 'self' && parameter.name !== 'Self'
                    );
                    let score = 0;
                    let compatible = true;
                    if (argumentTypes) {
                        for (let index = 0; index < Math.min(parameters.length, argumentTypes.length); index++) {
                            const expected = parameters[index].dataType?.trim();
                            const actual = argumentTypes[index]?.trim();
                            if (!expected || !actual || expected === 'any' || expected === 'unknown') {
                                continue;
                            }
                            if (expected === actual) {
                                score += 2;
                            } else {
                                compatible = false;
                                break;
                            }
                        }
                    }
                    if (!compatible) {
                        continue;
                    }
                    if (score > bestScore) {
                        best = child;
                        bestScore = score;
                        ambiguous = false;
                    } else if (score === bestScore && best && best !== child) {
                        ambiguous = true;
                    }
                }
            }
        }
    }
    return { node: ambiguous ? null : best, ambiguous };
}

/** `MethodSignature` AST node for `interfaceName.methodName`, if present. */
export function findInterfaceMethodNode(
    ast: ASTNode,
    interfaceNames: Iterable<string>,
    methodName: string,
    argumentCount?: number,
    argumentTypes?: string[]
): ASTNode | null {
    return resolveInterfaceMethodNode(
        ast,
        interfaceNames,
        methodName,
        argumentCount,
        argumentTypes
    ).node;
}

export function fieldsFromLocalStruct(
    symbolTable: VJSymbolTable,
    typeName: string
): StructFieldInfo[] | null {
    const local = symbolTable.lookup(normalizeStructTypeName(typeName) || typeName);
    if (local?.kind === 'struct' && local.children?.length) {
        const fields = local.children
            .filter(child => child.kind === 'field' && !!child.name)
            .map(child => ({ name: child.name, type: child.type || 'unknown' }));
        return instantiateStructFields(fields, local.typeParameters || [], typeName);
    }
    return null;
}

/**
 * Resolve struct fields for a type name using local symbols, then imported modules.
 * `loadModuleAst` returns a parsed AST for a module URI, or null if unavailable.
 */
export function lookupStructFields(
    symbolTable: VJSymbolTable,
    typeName: string,
    bindings: Map<string, ImportedBindingLike> | undefined,
    resolveModuleUri: (modulePath: string) => string | null,
    loadModuleAst: (moduleUri: string) => ASTNode | null,
    resolveExportedStructType?: ResolveExportedStructType
): StructFieldInfo[] | null {
    const unionMembers = splitTopLevelUnion(typeName);
    if (unionMembers.length > 0) {
        const memberFields = unionMembers.map(member => lookupStructFields(
            symbolTable,
            member,
            bindings,
            resolveModuleUri,
            loadModuleAst,
            resolveExportedStructType
        ));
        if (memberFields.some(fields => !fields)) {
            return null;
        }
        const first = memberFields[0] || [];
        const common = new Map<string, string[]>();
        for (const field of first) {
            common.set(field.name, [field.type]);
        }
        for (const fields of memberFields.slice(1)) {
            const names = new Set((fields || []).map(field => field.name));
            for (const name of [...common.keys()]) {
                if (!names.has(name)) common.delete(name);
            }
            for (const field of fields || []) {
                const types = common.get(field.name);
                if (types) types.push(field.type);
            }
        }
        return [...common.entries()].map(([name, types]) => ({
            name,
            type: [...new Set(types)].join(' | ')
        }));
    }
    const local = fieldsFromLocalStruct(symbolTable, typeName);
    if (local) {
        return local;
    }

    if (!bindings) {
        return null;
    }

    // Named import: import { Request } from "express/request"
    const baseTypeName = normalizeStructTypeName(typeName) || typeName;
    const binding = bindings.get(baseTypeName);
    if (binding && binding.name !== 'default' && !binding.resolveToModule) {
        const targetUri = resolveModuleUri(binding.modulePath);
        if (targetUri) {
            const ast = loadModuleAst(targetUri);
            if (ast) {
                const info = resolveExportedStructType
                    ? resolveExportedStructType(targetUri, binding.name || baseTypeName)
                    : collectExportedStructTypeFromAST(ast, binding.name || baseTypeName);
                if (info) {
                    return instantiateStructFields(info.fields, info.typeParameters, typeName);
                }
            }
        }
    }

    // Scan imported modules for an exported struct of this name.
    const seen = new Set<string>();
    for (const b of bindings.values()) {
        const targetUri = resolveModuleUri(b.modulePath);
        if (!targetUri || seen.has(targetUri)) {
            continue;
        }
        seen.add(targetUri);
        const ast = loadModuleAst(targetUri);
        if (!ast) {
            continue;
        }
        const info = resolveExportedStructType
            ? resolveExportedStructType(targetUri, baseTypeName)
            : collectExportedStructTypeFromAST(ast, baseTypeName);
        if (info) {
            return instantiateStructFields(info.fields, info.typeParameters, typeName);
        }
    }

    return null;
}

function isModuleAliasBinding(binding: ImportedBindingLike | undefined): boolean {
    return !!binding && (binding.name === 'default' || !!binding.resolveToModule);
}

/**
 * Walk `alias.ExportStruct[.field*]` when `alias` is a module-alias import.
 * Returns the struct type at the end of the path (for field completion).
 */
export function resolveModuleAliasReceiverStructType(
    receiver: string,
    bindings: Map<string, ImportedBindingLike> | undefined,
    resolveModuleUri: (modulePath: string) => string | null,
    loadModuleAst: (moduleUri: string) => ASTNode | null,
    resolveExportedStructType?: ResolveExportedStructType
): string | null {
    const parts = receiver.split('.');
    if (parts.length < 2 || !bindings) {
        return null;
    }

    const binding = bindings.get(parts[0]);
    if (!isModuleAliasBinding(binding)) {
        return null;
    }

    const targetUri = resolveModuleUri(binding!.modulePath);
    if (!targetUri) {
        return null;
    }
    const ast = loadModuleAst(targetUri);
    if (!ast) {
        return null;
    }

    const loadFields = (structName: string): StructFieldInfo[] | null => {
        const base = normalizeStructTypeName(structName) || structName;
        const info = resolveExportedStructType
            ? resolveExportedStructType(targetUri, base)
            : collectExportedStructTypeFromAST(ast, base);
        return info ? instantiateStructFields(info.fields, info.typeParameters, structName) : null;
    };

    let typeName = parts[1];
    let fields = loadFields(typeName);
    if (!fields) {
        return null;
    }

    for (let i = 2; i < parts.length; i++) {
        const field = fields.find(f => f.name === parts[i]);
        if (!field?.type) {
            return null;
        }
        const nextType = normalizeStructTypeName(field.type);
        if (!nextType) {
            return null;
        }
        typeName = field.type;
        fields = loadFields(field.type);
        if (!fields) {
            return null;
        }
    }

    return typeName;
}

/** Walk `req`, `req.route`, or `alias.Request[.route]` to a concrete struct type name. */
export function resolveReceiverStructType(
    symbolTable: VJSymbolTable,
    receiver: string,
    bindings: Map<string, ImportedBindingLike> | undefined,
    resolveModuleUri: (modulePath: string) => string | null,
    loadModuleAst: (moduleUri: string) => ASTNode | null,
    resolveExportedStructType?: ResolveExportedStructType,
    rootPosition?: { line: number; character: number }
): string | null {
    const directCall = receiver.match(/^([a-zA-Z_]\w*)\(([^)]*)\)(?:\.(.*))?$/);
    const parts = directCall
        ? [directCall[1], ...(directCall[3] ? directCall[3].split('.') : [])]
        : receiver.split('.');

    // Module-alias chains: import mod from "…" then mod.Request. / mod.Request.route.
    const fromAlias = resolveModuleAliasReceiverStructType(
        receiver,
        bindings,
        resolveModuleUri,
        loadModuleAst,
        resolveExportedStructType
    );
    if (fromAlias) {
        return fromAlias;
    }

    const rootType = directCall
        ? symbolTable.lookup(parts[0])?.type
        : rootPosition
            ? symbolTable.getBindingTypeAtPosition(
                parts[0],
                rootPosition.line,
                rootPosition.character
            )
            : symbolTable.getBindingType(parts[0]);
    if (!rootType) {
        return null;
    }
    // Module aliases are typed as `import` — not a struct receiver by themselves.
    if (rootType === 'import') {
        return null;
    }
    if (!normalizeStructTypeName(rootType)) {
        return null;
    }
    let typeName = rootType;

    for (let i = 1; i < parts.length; i++) {
        const fields = lookupStructFields(
            symbolTable,
            typeName,
            bindings,
            resolveModuleUri,
            loadModuleAst,
            resolveExportedStructType
        );
        if (!fields) {
            return null;
        }
        const field = fields.find(f => f.name === parts[i]);
        if (!field?.type) {
            return null;
        }
        const nextType = normalizeStructTypeName(field.type);
        if (!nextType) {
            return null;
        }
        typeName = field.type;
    }
    return typeName;
}
