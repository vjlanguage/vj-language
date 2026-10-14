/**
 * Smart-select / expand-selection ranges from nested AST node locations.
 */

import type { ASTNode } from './parser';

export interface SourceSpan {
    start: { line: number; column: number; offset: number };
    end: { line: number; column: number; offset: number };
}

function containsOffset(loc: ASTNode['location'], offset: number): boolean {
    return offset >= loc.start.offset && offset <= loc.end.offset;
}

function spanSize(loc: ASTNode['location']): number {
    return Math.max(0, loc.end.offset - loc.start.offset);
}

/**
 * Return containing AST spans from innermost to outermost at `offset`.
 */
export function collectSelectionSpansAt(ast: ASTNode, offset: number): SourceSpan[] {
    const hits: ASTNode['location'][] = [];

    const visit = (node: ASTNode): void => {
        if (node.location && containsOffset(node.location, offset)) {
            hits.push(node.location);
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };
    visit(ast);

    hits.sort((a, b) => spanSize(a) - spanSize(b));

    const spans: SourceSpan[] = [];
    const seen = new Set<string>();
    for (const loc of hits) {
        const key = `${loc.start.offset}:${loc.end.offset}`;
        if (seen.has(key)) {
            continue;
        }
        seen.add(key);
        spans.push({
            start: { ...loc.start },
            end: { ...loc.end }
        });
    }
    return spans;
}
