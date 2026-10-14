/**
 * Resolve a binding/type annotation string to a navigable type name.
 */

import type { ASTNode } from './parser';
import { arrayElementTypeName, normalizeStructTypeName } from './memberCompletion';

const EXPORTED_TYPE_NODES = new Set([
    'StructDeclaration',
    'EnumDeclaration',
    'InterfaceDeclaration',
    'TypeAlias',
    'ClassDeclaration'
]);

export interface ExportedTypeLocation {
    line: number;
    column: number;
    length: number;
}

/**
 * Find an exported type declaration name location in a module AST.
 */
export function findExportedTypeDeclarationLocation(
    ast: ASTNode,
    typeName: string
): ExportedTypeLocation | null {
    let found: ExportedTypeLocation | null = null;

    const consider = (node: ASTNode): void => {
        if (found || !EXPORTED_TYPE_NODES.has(node.type) || node.name !== typeName || !node.location) {
            return;
        }
        found = {
            line: node.location.start.line - 1,
            column: node.location.start.column - 1,
            length: typeName.length
        };
    };

    const visit = (node: ASTNode): void => {
        if (found) {
            return;
        }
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
    return found;
}

/**
 * From a binding type (`Point`, `Point?`, `[Point]`, `mod.Foo`) return the
 * local type identifier to jump to, or null for builtins / unknown.
 */
export function resolveTypeDefinitionTarget(typeName: string | undefined): string | null {
    if (!typeName) {
        return null;
    }
    const trimmed = typeName.trim();
    if (!trimmed) {
        return null;
    }

    const element = arrayElementTypeName(trimmed);
    if (element) {
        return normalizeStructTypeName(element) || namedTypeIdent(element);
    }

    return normalizeStructTypeName(trimmed) || namedTypeIdent(trimmed);
}

function namedTypeIdent(typeName: string): string | null {
    let t = typeName.trim();
    while (t.endsWith('?')) {
        t = t.slice(0, -1).trim();
    }
    if (t.includes('.')) {
        t = t.split('.').pop() || t;
    }
    const generic = t.indexOf('<');
    if (generic >= 0) {
        t = t.slice(0, generic).trim();
    }
    if (!/^[A-Za-z_]\w*$/.test(t)) {
        return null;
    }
    const builtins = new Set([
        'int', 'float', 'string', 'bool', 'void', 'any', 'object', 'unknown', 'import'
    ]);
    if (builtins.has(t)) {
        return null;
    }
    return t;
}
