/**
 * Exported declaration metadata from a module AST (for completion + signature help).
 */

import { ASTNode } from './parser';

export interface ExportedParamInfo {
    name: string;
    type: string;
    /** Default argument source text when the export parameter has `= expr`. */
    defaultValue?: string;
}

export interface ExportedDeclarationInfo {
    name: string;
    kind: 'function' | 'struct' | 'enum' | 'module' | 'other';
    signature?: string;
    returnType?: string;
    /** Inferred type for an exported variable/constant value. */
    valueType?: string;
    parameters?: ExportedParamInfo[];
    /** Enum variant names when kind === 'enum'. */
    enumMembers?: string[];
    /** Origin module path for `export * as name from "…"`. */
    modulePath?: string;
}

/** Infer the public type of a simple exported value without executing it. */
export function valueTypeFromNode(node: ASTNode): string | undefined {
    if (node.dataType) {
        return node.dataType;
    }
    const initializer = node.children?.[0];
    if (!initializer) {
        return undefined;
    }
    switch (initializer.type) {
        case 'NumberLiteral': {
            const raw = typeof initializer.raw === 'string'
                ? initializer.raw
                : String(initializer.value ?? '');
            return /[.eE]/.test(raw) && !/^0[xX]/.test(raw) ? 'float' : 'int';
        }
        case 'StringLiteral':
        case 'InterpolatedString':
            return 'string';
        case 'BooleanLiteral':
            return 'bool';
        case 'StructInstantiation':
            return initializer.name;
        case 'CastExpression':
            return initializer.dataType;
        default:
            return undefined;
    }
}

/** Parameter list from a FunctionDeclaration / MacroDeclaration AST node. */
export function functionParametersFromNode(node: ASTNode): ExportedParamInfo[] {
    return (node.children || [])
        .filter(c => c.type === 'Parameter')
        .map(p => ({
            name: p.name || '',
            type: p.dataType || 'unknown',
            defaultValue:
                typeof p.value === 'string' && p.value.length > 0 ? p.value : undefined
        }));
}

/** Signature metadata for a free `func` / `macro` declaration (keeps all parameters). */
export function declarationInfoFromFunctionNode(node: ASTNode): ExportedDeclarationInfo | null {
    if (!node.name) {
        return null;
    }
    const parameters = functionParametersFromNode(node);
    const formatParam = (p: ExportedParamInfo): string =>
        p.defaultValue ? `${p.name}: ${p.type} = ${p.defaultValue}` : `${p.name}: ${p.type}`;
    const kindLabel = node.type === 'MacroDeclaration' ? 'macro' : 'fn';
    const signature =
        `${kindLabel} ${node.name}(${parameters.map(formatParam).join(', ')})` +
        (node.dataType ? ` -> ${node.dataType}` : '');
    return {
        name: node.name,
        kind: 'function',
        signature,
        returnType: node.dataType || 'void',
        parameters
    };
}

/**
 * All top-level / module-scope functions named `name` (not `impl` methods).
 * Used for overloaded signature help.
 */
export function collectFunctionOverloadsFromAST(
    ast: ASTNode,
    name: string
): ExportedDeclarationInfo[] {
    const out: ExportedDeclarationInfo[] = [];
    const visit = (node: ASTNode, inImpl: boolean): void => {
        if (node.type === 'ImplBlock') {
            for (const child of node.children || []) {
                visit(child, true);
            }
            return;
        }
        if (
            !inImpl &&
            (node.type === 'FunctionDeclaration' || node.type === 'MacroDeclaration') &&
            node.name === name
        ) {
            const info = declarationInfoFromFunctionNode(node);
            if (info) {
                out.push(info);
            }
        }
        for (const child of node.children || []) {
            visit(child, inImpl);
        }
    };
    visit(ast, false);
    return out;
}

/**
 * Exported free-function overloads named `name` (`export func` / `export { }`
 * bodies). Used for cross-file signature help.
 */
export function collectExportedFunctionOverloadsFromAST(
    ast: ASTNode,
    name: string
): ExportedDeclarationInfo[] {
    const out: ExportedDeclarationInfo[] = [];
    const consider = (node: ASTNode): void => {
        if (
            (node.type === 'FunctionDeclaration' || node.type === 'MacroDeclaration') &&
            node.name === name
        ) {
            const info = declarationInfoFromFunctionNode(node);
            if (info) {
                out.push(info);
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

/**
 * Signature metadata for an impl method call site (`recv.method(`).
 * Leading `self` / `Self` is omitted — it is not a call-site argument.
 */
export function declarationInfoFromMethodFunction(
    node: ASTNode,
    substitutions: Map<string, string> = new Map()
): ExportedDeclarationInfo | null {
    if (!node.name) {
        return null;
    }
    let parameters = functionParametersFromNode(node);
    if (
        parameters.length > 0 &&
        (parameters[0].name === 'self' || parameters[0].name === 'Self')
    ) {
        parameters = parameters.slice(1);
    }
    const substitute = (type: string): string => {
        let result = type;
        for (const [name, value] of substitutions) {
            result = result.replace(new RegExp(`\\b${name}\\b`, 'g'), value);
        }
        return result;
    };
    parameters = parameters.map(parameter => ({
        ...parameter,
        type: substitute(parameter.type)
    }));
    const formatParam = (p: ExportedParamInfo): string =>
        p.defaultValue ? `${p.name}: ${p.type} = ${p.defaultValue}` : `${p.name}: ${p.type}`;
    let genericSuffix = '';
    let returnType = node.dataType || '';
    if (returnType.startsWith('<')) {
        let depth = 0;
        let close = -1;
        for (let index = 0; index < returnType.length; index++) {
            if (returnType[index] === '<') depth++;
            else if (returnType[index] === '>' && --depth === 0) {
                close = index;
                break;
            }
        }
        if (close >= 0) {
            genericSuffix = returnType.slice(0, close + 1);
            returnType = returnType.slice(close + 1).trim();
        }
    }
    returnType = substitute(returnType);
    const signature =
        `fn ${node.name}${genericSuffix}(${parameters.map(formatParam).join(', ')})` +
        (returnType ? ` -> ${returnType}` : '');
    return {
        name: node.name,
        kind: 'function',
        signature,
        returnType: returnType || 'void',
        parameters
    };
}

/** Collect exported functions/structs (and other named exports) from a module AST. */
export function collectExportedDeclarationsFromAST(
    ast: ASTNode
): Map<string, ExportedDeclarationInfo> {
    const result = new Map<string, ExportedDeclarationInfo>();

    const visit = (node: ASTNode): void => {
        if (node.type === 'ExportDeclaration' && node.children) {
            for (const child of node.children) {
                if (child.type === 'ExportSpecifier') {
                    const exportedName = child.value || child.name;
                    if (exportedName && !result.has(exportedName)) {
                        result.set(exportedName, { name: exportedName, kind: 'other' });
                    }
                    continue;
                }
                if (child.type === 'ExportNamespaceSpecifier') {
                    // `export * as alias from "…"` — module namespace binding.
                    // Plain `export * from "…"` uses name `"*"` and is a flatten.
                    if (child.name && child.name !== '*' && node.value) {
                        result.set(child.name, {
                            name: child.name,
                            kind: 'module',
                            modulePath: node.value
                        });
                    }
                    continue;
                }
                if (child.type === 'ExportDefaultDeclaration') {
                    continue;
                }
                if (child.type === 'FunctionDeclaration' && child.name) {
                    const params = functionParametersFromNode(child);
                    const formatParam = (p: ExportedParamInfo): string =>
                        p.defaultValue
                            ? `${p.name}: ${p.type} = ${p.defaultValue}`
                            : `${p.name}: ${p.type}`;
                    const signature =
                        `fn ${child.name}(${params.map(formatParam).join(', ')})` +
                        (child.dataType ? ` -> ${child.dataType}` : '');
                    result.set(child.name, {
                        name: child.name,
                        kind: 'function',
                        signature,
                        returnType: child.dataType || 'void',
                        parameters: params
                    });
                    continue;
                }
                if (child.type === 'StructDeclaration' && child.name) {
                    result.set(child.name, {
                        name: child.name,
                        kind: 'struct',
                        signature: `struct ${child.name}`
                    });
                    continue;
                }
                if (child.type === 'EnumDeclaration' && child.name) {
                    const enumMembers = (child.children || [])
                        .filter(c => c.type === 'EnumMember' && c.name)
                        .map(c => c.name as string);
                    result.set(child.name, {
                        name: child.name,
                        kind: 'enum',
                        signature: `enum ${child.name}`,
                        enumMembers
                    });
                    continue;
                }
                if (child.type === 'VariableDeclaration' && child.name) {
                    result.set(child.name, {
                        name: child.name,
                        kind: 'other',
                        valueType: valueTypeFromNode(child)
                    });
                    continue;
                }
                if (child.name && !result.has(child.name)) {
                    result.set(child.name, { name: child.name, kind: 'other' });
                }
            }
            return;
        }

        for (const child of node.children || []) {
            visit(child);
        }
    };

    visit(ast);
    return result;
}

/**
 * Parse a qualified call callee immediately before `(` at funcStart.
 *
 * The prefix is deliberately returned as one receiver path: `a.b.c()` must
 * preserve `a.b` rather than collapsing it to `b`.  Method signature
 * resolution uses that complete path to walk the field types from the root
 * binding to the concrete receiver.
 */
export function parseCallCallee(
    text: string,
    funcStart: number
): { alias: string | null; name: string } | null {
    if (funcStart <= 0) {
        return null;
    }

    let nameEnd = funcStart;
    while (nameEnd > 0 && /\s/.test(text[nameEnd - 1])) {
        nameEnd--;
    }
    if (nameEnd > 0 && text[nameEnd - 1] === '>') {
        let angleDepth = 0;
        let cursor = nameEnd;
        while (cursor > 0) {
            const character = text[cursor - 1];
            if (character === '>') {
                angleDepth++;
            } else if (character === '<') {
                angleDepth--;
                if (angleDepth === 0) {
                    nameEnd = cursor - 1;
                    break;
                }
            }
            cursor--;
        }
        while (nameEnd > 0 && /\s/.test(text[nameEnd - 1])) {
            nameEnd--;
        }
    }
    let nameStart = nameEnd - 1;
    while (nameStart >= 0 && /[a-zA-Z0-9_]/.test(text[nameStart])) {
        nameStart--;
    }
    nameStart++;
    const name = text.substring(nameStart, nameEnd);
    if (!name) {
        return null;
    }

    if (nameStart > 0 && text[nameStart - 1] === '.') {
        const aliasEnd = nameStart - 1;
        let aliasStart = aliasEnd - 1;
        while (aliasStart >= 0) {
            if (/[a-zA-Z0-9_]/.test(text[aliasStart])) {
                aliasStart--;
                continue;
            }
            if (text[aliasStart] === '.' && aliasStart > 0 &&
                /[a-zA-Z0-9_]/.test(text[aliasStart - 1])) {
                aliasStart--;
                continue;
            }
            break;
        }
        aliasStart++;
        const alias = text.substring(aliasStart, aliasEnd);
        if (alias) return { alias, name };
    }

    return { alias: null, name };
}
