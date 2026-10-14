/**
 * Source-organize-imports: sort leading import blocks and named specifiers.
 */

import type { ASTNode } from './parser';

export interface OrganizeImportsEdit {
    start: number;
    end: number;
    newText: string;
}

type ImportKind = 'sideEffect' | 'named' | 'moduleAlias' | 'raw';

interface NormalizedImport {
    kind: ImportKind;
    path: string;
    /** Local binding for module-alias imports. */
    alias?: string;
    /** Named brace specifiers (exported name + optional local alias). */
    specifiers: Array<{ exported: string; local?: string }>;
    /** Fallback: keep original statement text when the form is not rewritten. */
    rawText?: string;
    start: number;
    end: number;
}

/**
 * Compute a text edit that organizes each contiguous top-level import block:
 * - sorts statements by path (then kind)
 * - sorts named `{ a, b as c }` specifiers alphabetically by exported name
 */
export function computeOrganizeImportsEdits(
    text: string,
    importNodes: ASTNode[]
): OrganizeImportsEdit[] {
    const normalized = importNodes
        .map(node => normalizeImport(text, node))
        .filter((n): n is NormalizedImport => n !== null)
        .sort((a, b) => a.start - b.start);

    if (normalized.length === 0) {
        return [];
    }

    const blocks = groupContiguousImports(text, normalized);
    const edits: OrganizeImportsEdit[] = [];

    for (const block of blocks) {
        const sorted = [...block].sort(compareImports);
        const formatted = sorted.map(formatImport).join('\n');
        const start = block[0].start;
        const end = expandBlockEnd(text, block[block.length - 1].end);
        const existing = text.slice(start, end);
        const desired = formatted + trailingNewlineAfterBlock(existing);
        if (existing === desired) {
            continue;
        }
        edits.push({ start, end, newText: desired });
    }

    return edits;
}


/** Apply organize-import span edits (right-to-left) to produce new source text. */
export function applyOrganizeImportsEdits(text: string, edits: OrganizeImportsEdit[]): string {
    let result = text;
    for (const edit of [...edits].sort((a, b) => b.start - a.start)) {
        result = result.slice(0, edit.start) + edit.newText + result.slice(edit.end);
    }
    return result;
}

/** Sort import blocks/specifiers in `text` using the given import AST nodes. */
export function organizeImportsInText(text: string, importNodes: ASTNode[]): string {
    return applyOrganizeImportsEdits(text, computeOrganizeImportsEdits(text, importNodes));
}
function normalizeImport(text: string, node: ASTNode): NormalizedImport | null {
    if (!node.location) {
        return null;
    }
    const start = node.location.start.offset;
    const end = node.location.end.offset;
    if (start < 0 || end <= start || end > text.length) {
        return null;
    }

    const path = node.value || '';
    const children = node.children || [];

    if (children.length === 0) {
        return { kind: 'sideEffect', path, specifiers: [], start, end };
    }

    if (
        children.length === 1 &&
        children[0].type === 'ImportSpecifier' &&
        children[0].name === 'default' &&
        children[0].value
    ) {
        return {
            kind: 'moduleAlias',
            path,
            alias: children[0].value,
            specifiers: [],
            start,
            end
        };
    }

    if (children.every(c => c.type === 'ImportSpecifier' && c.name && c.name !== 'default')) {
        return {
            kind: 'named',
            path,
            specifiers: children.map(c => ({
                exported: c.name!,
                local: c.value || undefined
            })),
            start,
            end
        };
    }

    // Preserve uncommon / legacy import spellings byte-for-byte.
    return {
        kind: 'raw',
        path,
        specifiers: [],
        rawText: text.slice(start, end).replace(/\s+$/, ''),
        start,
        end
    };
}

function groupContiguousImports(text: string, imports: NormalizedImport[]): NormalizedImport[][] {
    const blocks: NormalizedImport[][] = [];
    let current: NormalizedImport[] = [imports[0]];

    for (let i = 1; i < imports.length; i++) {
        const prev = current[current.length - 1];
        const next = imports[i];
        const between = text.slice(prev.end, next.start);
        if (between.trim().length === 0) {
            current.push(next);
        } else {
            blocks.push(current);
            current = [next];
        }
    }
    blocks.push(current);
    return blocks;
}

function compareImports(a: NormalizedImport, b: NormalizedImport): number {
    const pathCmp = a.path.localeCompare(b.path);
    if (pathCmp !== 0) {
        return pathCmp;
    }
    const kindOrder: Record<ImportKind, number> = {
        sideEffect: 0,
        named: 1,
        moduleAlias: 2,
        raw: 3
    };
    return kindOrder[a.kind] - kindOrder[b.kind];
}

function formatImport(imp: NormalizedImport): string {
    if (imp.kind === 'raw' && imp.rawText !== undefined) {
        return imp.rawText;
    }
    if (imp.kind === 'sideEffect') {
        return `import "${imp.path}"`;
    }
    if (imp.kind === 'moduleAlias') {
        return `import ${imp.alias} from "${imp.path}"`;
    }
    const specs = [...imp.specifiers].sort((a, b) => {
        const byExport = a.exported.localeCompare(b.exported);
        if (byExport !== 0) {
            return byExport;
        }
        return (a.local || '').localeCompare(b.local || '');
    });
    const body = specs
        .map(s => (s.local ? `${s.exported} as ${s.local}` : s.exported))
        .join(', ');
    return `import { ${body} } from "${imp.path}"`;
}

function expandBlockEnd(text: string, end: number): number {
    let i = end;
    while (i < text.length && (text[i] === ' ' || text[i] === '\t' || text[i] === '\r')) {
        i++;
    }
    if (i < text.length && text[i] === '\n') {
        i++;
    }
    return i;
}

function trailingNewlineAfterBlock(existing: string): string {
    if (existing.endsWith('\n')) {
        return '\n';
    }
    return '';
}
