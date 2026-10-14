/**
 * Reference-count code lenses for top-level declarations and impl methods.
 */

import type { ASTNode } from './parser';
import { collectCallableDeclarations } from './callHierarchy';

export interface ReferenceCodeLensItem {
    /** 0-based line of the declaration name. */
    line: number;
    /** 0-based character of the declaration name. */
    character: number;
    /** Length of the name (for range end). */
    length: number;
    name: string;
    /** Same-document reference count (defs + uses). */
    referenceCount: number;
    /** True when the declaration is exported (eligible for importer counts). */
    exported: boolean;
    /** Bare concrete receiver type when this lens is an `impl` method. */
    receiverType?: string;
}

const LENS_KINDS = new Set([
    'FunctionDeclaration',
    'MacroDeclaration',
    'StructDeclaration',
    'EnumDeclaration',
    'InterfaceDeclaration',
    'ClassDeclaration',
    'TypeAlias'
]);

/**
 * Build code-lens items for indexable top-level declarations in `ast`.
 * `countReferences(name)` should return same-document (or richer) ref counts.
 */
export function collectReferenceCodeLenses(
    ast: ASTNode,
    countReferences: (name: string) => number
): ReferenceCodeLensItem[] {
    const items: ReferenceCodeLensItem[] = [];
    const seen = new Set<string>();

    const visit = (node: ASTNode, allow: boolean, fromExport: boolean): void => {
        if (
            allow &&
            LENS_KINDS.has(node.type) &&
            node.name &&
            node.location &&
            !seen.has(node.name)
        ) {
            seen.add(node.name);
            items.push({
                line: node.location.start.line - 1,
                character: node.location.start.column - 1,
                length: node.name.length,
                name: node.name,
                referenceCount: countReferences(node.name),
                exported: fromExport || !!node.modifiers?.includes('export')
            });
        }

        if (node.type === 'Program' || node.type === 'ModuleDeclaration') {
            for (const child of node.children || []) {
                visit(child, true, false);
            }
            return;
        }
        if (node.type === 'ExportDeclaration') {
            for (const child of node.children || []) {
                visit(child, true, true);
            }
        }
    };

    visit(ast, false, false);
    return items;
}

/** Code-lens anchors for `impl Type { func method… }` method names. */
export function collectImplMethodCodeLenses(ast: ASTNode): ReferenceCodeLensItem[] {
    const items: ReferenceCodeLensItem[] = [];
    const seen = new Set<string>();
    for (const decl of collectCallableDeclarations(ast)) {
        if (!decl.receiverType) {
            continue;
        }
        const bare = decl.receiverType.split('.').pop() || decl.receiverType;
        const key = `${bare}.${decl.name}`;
        if (seen.has(key)) {
            continue;
        }
        seen.add(key);
        items.push({
            line: decl.selectionRange.startLine,
            character: decl.selectionRange.startCharacter,
            length: decl.name.length,
            name: decl.name,
            referenceCount: 0,
            exported: false,
            receiverType: bare
        });
    }
    return items;
}

export function formatReferenceCodeLensTitle(count: number): string {
    if (count === 1) {
        return '1 reference';
    }
    return `${count} references`;
}
