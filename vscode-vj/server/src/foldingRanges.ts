/**
 * Folding ranges from the VJ AST (multi-line declarations / blocks)
 * plus comment folds from source text.
 */

import type { ASTNode } from './parser';

export interface FoldRange {
    /** 0-based start line (inclusive). */
    startLine: number;
    /** 0-based end line (inclusive). */
    endLine: number;
    kind?: 'region' | 'comment';
}

function offsetToLine(text: string, offset: number): number {
    let line = 0;
    for (let i = 0; i < offset && i < text.length; i++) {
        if (text[i] === '\n') {
            line++;
        }
    }
    return line;
}

/**
 * Fold `/* … *\/` blocks and runs of consecutive `//` / `///` lines.
 */
export function collectCommentFoldingRanges(text: string): FoldRange[] {
    const ranges: FoldRange[] = [];

    const blockRe = /\/\*[\s\S]*?\*\//g;
    let match: RegExpExecArray | null;
    while ((match = blockRe.exec(text)) !== null) {
        const startLine = offsetToLine(text, match.index);
        const endLine = offsetToLine(text, match.index + match[0].length - 1);
        if (endLine > startLine) {
            ranges.push({ startLine, endLine, kind: 'comment' });
        }
    }

    const lines = text.split('\n');
    let runStart = -1;
    for (let i = 0; i < lines.length; i++) {
        const isLineComment = /^\s*\/\//.test(lines[i]);
        if (isLineComment) {
            if (runStart < 0) {
                runStart = i;
            }
        } else if (runStart >= 0) {
            if (i - 1 > runStart) {
                ranges.push({ startLine: runStart, endLine: i - 1, kind: 'comment' });
            }
            runStart = -1;
        }
    }
    if (runStart >= 0 && lines.length - 1 > runStart) {
        ranges.push({ startLine: runStart, endLine: lines.length - 1, kind: 'comment' });
    }

    return ranges;
}

const FOLDABLE = new Set([
    'FunctionDeclaration',
    'MacroDeclaration',
    'StructDeclaration',
    'EnumDeclaration',
    'InterfaceDeclaration',
    'ClassDeclaration',
    'ImplBlock',
    'ModuleDeclaration',
    'Block',
    'IfStatement',
    'WhileStatement',
    'ForStatement',
    'ForInStatement',
    'ForRangeStatement',
    'MatchExpression',
    'TryStatement',
    'CatchClause'
]);

/**
 * Collect foldable spans for nodes that span more than one line.
 */
export function collectFoldingRangesFromAst(ast: ASTNode): FoldRange[] {
    const ranges: FoldRange[] = [];
    const seen = new Set<string>();

    const visit = (node: ASTNode): void => {
        if (FOLDABLE.has(node.type) && node.location) {
            const startLine = node.location.start.line - 1;
            const endLine = node.location.end.line - 1;
            if (endLine > startLine) {
                const key = `${startLine}:${endLine}:${node.type}`;
                if (!seen.has(key)) {
                    seen.add(key);
                    ranges.push({ startLine, endLine, kind: 'region' });
                }
            }
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };

    visit(ast);
    return ranges;
}
