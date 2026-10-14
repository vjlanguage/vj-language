/**
 * Re-export collision diagnostics — mirrors module_resolve_reexports /
 * module_insert_reexport conflict messages from the native module loader.
 */

import { Diagnostic, DiagnosticSeverity, Range, Position } from 'vscode-languageserver';
import { ASTNode } from './parser';
import { collectExportedDeclarationsFromAST } from './exportedDeclarations';

export interface ResolveModuleAst {
    (moduleUri: string): ASTNode | null;
}

export interface ResolveImportPath {
    (modulePath: string, fromUri: string): string | null;
}

function rangeFromNode(node: ASTNode): Range {
    const startLine = Math.max(0, (node.location?.start.line || 1) - 1);
    const startCol = Math.max(0, (node.location?.start.column || 1) - 1);
    return Range.create(
        Position.create(startLine, startCol),
        Position.create(startLine, startCol + 1)
    );
}

function diagnostic(message: string, node: ASTNode): Diagnostic {
    return {
        severity: DiagnosticSeverity.Error,
        range: rangeFromNode(node),
        message,
        source: 'vj/module',
        code: 'reexport-collision'
    };
}

/** Collect public local export names already owned by this module. */
function collectLocalExportNames(ast: ASTNode): Set<string> {
    const claimed = new Set<string>();
    const visit = (node: ASTNode): void => {
        if (node.modifiers?.includes('export') && node.name) {
            claimed.add(node.name);
        }
        if (node.type === 'ExportDeclaration') {
            for (const child of node.children || []) {
                if (child.type === 'ExportSpecifier') {
                    const publicName = child.value || child.name;
                    if (publicName && !node.value) {
                        // Local `export { name as alias }` (no from-module).
                        claimed.add(publicName);
                    }
                } else if (child.name && child.type !== 'ExportNamespaceSpecifier') {
                    claimed.add(child.name);
                }
            }
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };
    visit(ast);
    return claimed;
}

/**
 * Detect Conflicting named / export-all / namespace re-export collisions.
 * Returns at most one diagnostic (first conflict), matching native LSP policy.
 */
export function collectReexportCollisionDiagnostics(
    ast: ASTNode,
    documentUri: string,
    resolveImportPath: ResolveImportPath,
    loadModuleAst: ResolveModuleAst
): Diagnostic[] {
    const claimed = collectLocalExportNames(ast);

    const visit = (node: ASTNode): Diagnostic | null => {
        if (node.type === 'ExportDeclaration' && node.value) {
            const specifiers = node.children || [];
            const namespace = specifiers.find(
                child =>
                    child.type === 'ExportNamespaceSpecifier' &&
                    child.name &&
                    child.name !== '*'
            );
            if (namespace?.name) {
                if (claimed.has(namespace.name)) {
                    return diagnostic('Conflicting namespace re-export', node);
                }
                claimed.add(namespace.name);
                return null;
            }

            const isExportAll = specifiers.some(
                child =>
                    child.type === 'ExportNamespaceSpecifier' &&
                    (!child.name || child.name === '*')
            );
            if (isExportAll) {
                const targetUri = resolveImportPath(node.value, documentUri);
                if (targetUri) {
                    const targetAst = loadModuleAst(targetUri);
                    if (targetAst) {
                        for (const name of collectExportedDeclarationsFromAST(targetAst).keys()) {
                            if (name === 'default') continue;
                            if (claimed.has(name)) {
                                return diagnostic('Conflicting export-all symbol', node);
                            }
                            claimed.add(name);
                        }
                    }
                }
                return null;
            }

            for (const child of specifiers) {
                if (child.type !== 'ExportSpecifier') continue;
                const publicName = child.value || child.name;
                if (!publicName) continue;
                if (claimed.has(publicName)) {
                    return diagnostic('Conflicting named re-export', node);
                }
                claimed.add(publicName);
            }
        }

        for (const child of node.children || []) {
            const found = visit(child);
            if (found) return found;
        }
        return null;
    };

    const found = visit(ast);
    return found ? [found] : [];
}
