/**
 * Rename helpers for the VJ language server (same-document + open-document cross-file).
 */

import type { ASTNode } from './parser';

export interface RenameRef {
    line: number;
    column: number;
}

export interface TextEditPos {
    line: number;
    start: number;
    end: number;
    newText: string;
}

export function isValidVJIdentifier(name: string): boolean {
    return /^[a-zA-Z_]\w*$/.test(name);
}

const RENAME_BLOCKED = new Set([
    'if', 'else', 'elif', 'while', 'for', 'break', 'continue', 'return', 'match', 'defer',
    'async', 'await', 'try', 'catch', 'finally', 'throw',
    'func', 'struct', 'enum', 'interface', 'type', 'let', 'const', 'mut', 'mod', 'pub',
    'import', 'export', 'from', 'as',
    'true', 'false', 'null', 'undefined', 'this', 'super', 'in',
    'int', 'float', 'string', 'bool', 'void', 'any', 'object', 'unknown'
]);

export function isRenameBlockedName(name: string): boolean {
    return RENAME_BLOCKED.has(name);
}

/** Deduplicate refs and build text edits for a same-document rename. */
export function buildSameDocumentRenameEdits(
    refs: RenameRef[],
    oldName: string,
    newName: string
): TextEditPos[] {
    if (!isValidVJIdentifier(newName) || isRenameBlockedName(newName) || newName === oldName) {
        return [];
    }

    const seen = new Set<string>();
    const edits: TextEditPos[] = [];
    for (const ref of refs) {
        const key = `${ref.line}:${ref.column}`;
        if (seen.has(key)) {
            continue;
        }
        seen.add(key);
        edits.push({
            line: ref.line,
            start: ref.column,
            end: ref.column + oldName.length,
            newText: newName
        });
    }
    return edits;
}

/** Origin of a workspace export rename (definition file + public name). */
export interface ExportRenameOrigin {
    definitionUri: string;
    exportedName: string;
}

/**
 * Resolve whether `name` in `documentUri` is an exported symbol (defined here
 * or pulled in via a non-aliased named import). Aliased locals (`as foo`) are
 * file-local and return null so rename stays same-document.
 */
export function resolveExportRenameOrigin(
    ast: ASTNode,
    documentUri: string,
    name: string,
    resolveModuleUri: (modulePath: string) => string | null,
    loadAst: (uri: string) => ASTNode | null
): ExportRenameOrigin | null {
    if (astExportsName(ast, name)) {
        return { definitionUri: documentUri, exportedName: name };
    }

    for (const imp of collectImportDeclarations(ast)) {
        if (imp.type !== 'ImportDeclaration' || typeof imp.value !== 'string') {
            continue;
        }
        const target = resolveModuleUri(imp.value);
        if (!target) {
            continue;
        }
        for (const spec of imp.children || []) {
            if (spec.type !== 'ImportSpecifier' || !spec.name || spec.name === 'default') {
                continue;
            }
            const aliased = typeof spec.value === 'string' && spec.value.length > 0;
            const localName = aliased ? String(spec.value) : spec.name;
            // Only non-aliased imports participate in export workspace rename.
            if (aliased || localName !== name || spec.name !== name) {
                continue;
            }
            const defAst = loadAst(target);
            if (defAst && astExportsName(defAst, name)) {
                return { definitionUri: target, exportedName: name };
            }
        }
    }

    return null;
}

/** True when `name` is exported from this AST (declaration or export { name }). */
export function astExportsName(ast: ASTNode, name: string): boolean {
    let found = false;
    const walk = (node: ASTNode) => {
        if (found) {
            return;
        }
        if (node.modifiers?.includes('export') && node.name === name) {
            found = true;
            return;
        }
        if (node.type === 'ExportDeclaration' && node.children) {
            for (const child of node.children) {
                if (child.type === 'ExportSpecifier') {
                    // export { name } or export { name as alias } — local name is child.name
                    if (child.name === name) {
                        found = true;
                        return;
                    }
                } else if (child.name === name) {
                    found = true;
                    return;
                } else if (child.children) {
                    walk(child);
                    if (found) {
                        return;
                    }
                }
            }
        }
        node.children?.forEach(walk);
    };
    walk(ast);
    return found;
}

export interface CrossFileImportRename {
    /** Edits in the importing document. */
    edits: TextEditPos[];
    /** Local binding name used in the importer (alias or exported name). */
    localName: string;
    /** When true, also rename local usages of localName in the importer. */
    renameLocalUsages: boolean;
}

/**
 * If this import pulls `exportedName` from a module that resolves to `definitionUri`,
 * return edits to rename the import specifier (and whether local usages should follow).
 */
export function collectImportRenameForExport(
    importAst: ASTNode,
    exportedName: string,
    newName: string,
    resolveModuleUri: (modulePath: string) => string | null,
    definitionUri: string
): CrossFileImportRename | null {
    if (importAst.type !== 'ImportDeclaration' || typeof importAst.value !== 'string') {
        return null;
    }
    const target = resolveModuleUri(importAst.value);
    if (!target || target !== definitionUri) {
        return null;
    }

    for (const spec of importAst.children || []) {
        if (spec.type !== 'ImportSpecifier' || spec.name !== exportedName) {
            continue;
        }
        const aliased = typeof spec.value === 'string' && spec.value.length > 0;
        const importedLoc = (aliased && spec.sourceNameLocation)
            ? spec.sourceNameLocation
            : spec.location;
        if (!importedLoc) {
            continue;
        }

        const edits: TextEditPos[] = [{
            line: importedLoc.start.line - 1,
            start: importedLoc.start.column - 1,
            end: importedLoc.start.column - 1 + exportedName.length,
            newText: newName
        }];

        return {
            edits,
            localName: aliased ? String(spec.value) : exportedName,
            renameLocalUsages: !aliased
        };
    }
    return null;
}

/** Walk a program AST and collect ImportDeclaration nodes. */
export function collectImportDeclarations(ast: ASTNode): ASTNode[] {
    const out: ASTNode[] = [];
    const walk = (node: ASTNode) => {
        if (node.type === 'ImportDeclaration') {
            out.push(node);
        }
        node.children?.forEach(walk);
    };
    walk(ast);
    return out;
}

export interface ImporterRefPos {
    line: number;
    column: number;
    /** Identifier length at this reference. */
    length: number;
}

/**
 * Collect reference positions in an importing file for an exported symbol
 * (import specifier + local binding usages, including aliases).
 */
export function collectImporterExportReferences(
    ast: ASTNode,
    exportedName: string,
    resolveModuleUri: (modulePath: string) => string | null,
    definitionUri: string,
    findLocalReferences: (localName: string) => RenameRef[]
): ImporterRefPos[] {
    const refs: ImporterRefPos[] = [];
    const seen = new Set<string>();

    const push = (line: number, column: number, length: number): void => {
        const key = `${line}:${column}:${length}`;
        if (seen.has(key)) {
            return;
        }
        seen.add(key);
        refs.push({ line, column, length });
    };

    for (const imp of collectImportDeclarations(ast)) {
        const hit = collectImportRenameForExport(
            imp,
            exportedName,
            exportedName, // placeholder; we only need locations
            resolveModuleUri,
            definitionUri
        );
        if (!hit) {
            continue;
        }
        for (const e of hit.edits) {
            push(e.line, e.start, exportedName.length);
        }
        for (const ref of findLocalReferences(hit.localName)) {
            push(ref.line, ref.column, hit.localName.length);
        }
    }

    return refs;
}

/**
 * Collect rename edits in an importing file for an exported symbol rename
 * (import specifier + optional local usages).
 */
export function collectImporterFileRenameEdits(
    ast: ASTNode,
    exportedName: string,
    newName: string,
    resolveModuleUri: (modulePath: string) => string | null,
    definitionUri: string,
    findLocalReferences: (localName: string) => RenameRef[]
): TextEditPos[] {
    const fileEdits: TextEditPos[] = [];
    const seen = new Set<string>();

    const push = (edits: TextEditPos[]): void => {
        for (const e of edits) {
            const key = `${e.line}:${e.start}`;
            if (seen.has(key)) {
                continue;
            }
            seen.add(key);
            fileEdits.push(e);
        }
    };

    for (const imp of collectImportDeclarations(ast)) {
        const hit = collectImportRenameForExport(
            imp,
            exportedName,
            newName,
            resolveModuleUri,
            definitionUri
        );
        if (!hit) {
            continue;
        }
        push(hit.edits);
        if (hit.renameLocalUsages) {
            push(
                buildSameDocumentRenameEdits(
                    findLocalReferences(hit.localName),
                    hit.localName,
                    newName
                )
            );
        }
    }

    return fileEdits;
}
