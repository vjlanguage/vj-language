/**
 * Lightweight workspace index of top-level symbols in closed .vj files.
 */

import * as fs from 'fs';
import * as path from 'path';
import type { ASTNode } from './parser';

export interface IndexedWorkspaceSymbol {
    name: string;
    kind: string;
    uri: string;
    line: number;
    column: number;
    endLine: number;
    endColumn: number;
}

const SKIP_DIRS = new Set([
    '.git',
    'node_modules',
    'zig-out',
    'zig-cache',
    '.zig-cache',
    'dist',
    'build',
    'target',
    '.cursor',
    '.vscode',
    'vendor'
]);

const MAX_FILES = 2500;
const MAX_FILE_BYTES = 1_500_000;

const INDEXABLE = new Set([
    'FunctionDeclaration',
    'MacroDeclaration',
    'StructDeclaration',
    'EnumDeclaration',
    'InterfaceDeclaration',
    'ClassDeclaration',
    'TypeAlias',
    'ModuleDeclaration'
]);

function kindFromNodeType(type: string): string {
    switch (type) {
        case 'FunctionDeclaration':
            return 'function';
        case 'MacroDeclaration':
            return 'macro';
        case 'StructDeclaration':
            return 'struct';
        case 'EnumDeclaration':
            return 'enum';
        case 'InterfaceDeclaration':
            return 'interface';
        case 'ClassDeclaration':
            return 'class';
        case 'TypeAlias':
            return 'type';
        case 'ModuleDeclaration':
            return 'module';
        default:
            return 'variable';
    }
}

function pushDecl(uri: string, node: ASTNode, out: IndexedWorkspaceSymbol[]): void {
    if (!node.name || !node.location || !INDEXABLE.has(node.type)) {
        return;
    }
    out.push({
        name: node.name,
        kind: kindFromNodeType(node.type),
        uri,
        line: node.location.start.line - 1,
        column: node.location.start.column - 1,
        endLine: node.location.end.line - 1,
        endColumn: node.location.end.column - 1
    });
}

/**
 * Collect indexable top-level (and nested module/export) declarations from an AST.
 */
export function collectIndexableSymbolsFromAst(uri: string, ast: ASTNode): IndexedWorkspaceSymbol[] {
    const out: IndexedWorkspaceSymbol[] = [];

    const visit = (node: ASTNode, inExport: boolean): void => {
        if (INDEXABLE.has(node.type)) {
            pushDecl(uri, node, out);
        }

        if (node.type === 'ExportDeclaration') {
            for (const child of node.children || []) {
                if (INDEXABLE.has(child.type)) {
                    pushDecl(uri, child, out);
                } else if (child.type === 'ExportSpecifier' && (child.value || child.name) && child.location) {
                    const name = child.value || child.name!;
                    out.push({
                        name,
                        kind: 'variable',
                        uri,
                        line: child.location.start.line - 1,
                        column: child.location.start.column - 1,
                        endLine: child.location.end.line - 1,
                        endColumn: child.location.end.column - 1
                    });
                } else {
                    visit(child, true);
                }
            }
            return;
        }

        // Descend into modules; skip deep statement bodies for index lightness.
        if (
            node.type === 'Program' ||
            node.type === 'ModuleDeclaration' ||
            node.type === 'ExportDeclaration' ||
            inExport
        ) {
            for (const child of node.children || []) {
                visit(child, inExport);
            }
        }
    };

    visit(ast, false);
    return out;
}

/** Walk a directory tree for `.vj` files (skips heavy/vendor trees). */
export function listVjFilesUnder(rootDir: string): string[] {
    const results: string[] = [];

    const walk = (dir: string): void => {
        if (results.length >= MAX_FILES) {
            return;
        }
        let entries: fs.Dirent[];
        try {
            entries = fs.readdirSync(dir, { withFileTypes: true });
        } catch {
            return;
        }
        for (const entry of entries) {
            if (results.length >= MAX_FILES) {
                return;
            }
            const full = path.join(dir, entry.name);
            if (entry.isDirectory()) {
                if (SKIP_DIRS.has(entry.name) || entry.name.startsWith('.')) {
                    continue;
                }
                walk(full);
            } else if (entry.isFile() && entry.name.endsWith('.vj')) {
                results.push(full);
            }
        }
    };

    walk(rootDir);
    return results;
}

export function readVjFileForIndex(fsPath: string): string | null {
    try {
        const stat = fs.statSync(fsPath);
        if (!stat.isFile() || stat.size > MAX_FILE_BYTES) {
            return null;
        }
        return fs.readFileSync(fsPath, 'utf8');
    } catch {
        return null;
    }
}
