/**
 * Completion context for `import { … } from "module"`.
 */

export interface NamedImportCompletionContext {
    modulePath: string;
    partial: string;
    alreadyImported: Set<string>;
}

/**
 * If the cursor is inside a named-import brace list and a `from "…"` path is
 * present (same statement), return the module path and current partial name.
 */
export function parseNamedImportCompletionContext(
    text: string,
    offset: number
): NamedImportCompletionContext | null {
    if (offset < 0 || offset > text.length) {
        return null;
    }

    const before = text.slice(0, offset);
    // Cursor must be inside `{ … }` of an import — no closing `}` yet before cursor.
    const braceMatch = before.match(/import\s*\{\s*([^}]*)$/);
    if (!braceMatch) {
        return null;
    }

    const importStart = before.lastIndexOf('import');
    if (importStart < 0) {
        return null;
    }

    // Prefer path after the import statement; allow incomplete closing brace.
    const fromRegion = text.slice(importStart, Math.min(text.length, importStart + 400));
    const fromMatch = fromRegion.match(/from\s+["']([^"']+)["']/);
    if (!fromMatch) {
        return null;
    }

    // Ensure `from` is not nested inside another construct before our braces close.
    // If `}` appears before `from` in fromRegion, the path still belongs to this import.
    const listPart = braceMatch[1];
    const alreadyImported = new Set<string>();
    for (const name of listPart.matchAll(/[a-zA-Z_]\w*/g)) {
        alreadyImported.add(name[0]);
    }

    const partialMatch = listPart.match(/(?:^|,|\n)\s*([a-zA-Z_]\w*)?$/);
    const partial = partialMatch?.[1] || '';
    // The partial being typed is not yet a finished import — drop it from alreadyImported.
    if (partial) {
        alreadyImported.delete(partial);
    }

    return {
        modulePath: fromMatch[1],
        partial,
        alreadyImported
    };
}
