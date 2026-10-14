/**
 * Text edits for removing an unused import binding.
 */

export interface TextSpan {
    start: number;
    end: number;
}

/**
 * Compute a deletion span for an unused import local name at [nameStart, nameEnd).
 * Handles `name`, `orig as name`, multi-specifier lists, and sole-import statements.
 */
export function computeUnusedImportRemoval(
    text: string,
    nameStart: number,
    nameEnd: number
): TextSpan | null {
    if (nameStart < 0 || nameEnd <= nameStart || nameEnd > text.length) {
        return null;
    }

    let start = nameStart;
    let end = nameEnd;

    // Expand `orig as local` so the whole specifier is removed.
    const before = text.slice(0, nameStart);
    const asMatch = before.match(/(?:[A-Za-z_]\w*|`[^`]+`)\s+as\s+$/);
    if (asMatch) {
        start = nameStart - asMatch[0].length;
    }

    // Prefer removing a trailing comma after the specifier.
    let i = end;
    while (i < text.length && (text[i] === ' ' || text[i] === '\t')) {
        i++;
    }
    if (text[i] === ',') {
        i++;
        while (i < text.length && (text[i] === ' ' || text[i] === '\t')) {
            i++;
        }
        if (text[i] === '\r') {
            i++;
        }
        if (text[i] === '\n') {
            i++;
        }
        end = i;
    } else {
        // Otherwise remove a preceding comma.
        const prefix = text.slice(0, start);
        const commaBefore = prefix.match(/,\s*$/);
        if (commaBefore) {
            start -= commaBefore[0].length;
        } else {
            // Trim trailing spaces after a lone specifier before `}`.
            while (end < text.length && (text[end] === ' ' || text[end] === '\t')) {
                end++;
            }
        }
    }

    // If braces become empty, delete the whole import statement.
    const braceRemoval = expandEmptyNamedImportStatement(text, start, end);
    if (braceRemoval) {
        return braceRemoval;
    }

    // Module-alias / sole binding: delete the entire import line/statement.
    if (isSoleImportBinding(text, start, end)) {
        return expandImportStatement(text, start);
    }

    return { start, end };
}

function expandEmptyNamedImportStatement(
    text: string,
    removalStart: number,
    removalEnd: number
): TextSpan | null {
    const open = text.lastIndexOf('{', removalStart);
    if (open < 0) {
        return null;
    }
    const close = text.indexOf('}', removalEnd);
    if (close < 0) {
        return null;
    }

    const importKw = text.lastIndexOf('import', open);
    if (importKw < 0) {
        return null;
    }
    // Ensure `{` belongs to this import, not an earlier object.
    const between = text.slice(importKw, open);
    if (between.includes(';') || between.includes('\n\n')) {
        return null;
    }

    const remaining = text.slice(open + 1, removalStart) + text.slice(removalEnd, close);
    if (remaining.trim().length > 0) {
        return null;
    }

    return expandImportStatement(text, importKw);
}

function isSoleImportBinding(text: string, start: number, end: number): boolean {
    const importKw = text.lastIndexOf('import', start);
    if (importKw < 0) {
        return false;
    }
    // Named brace imports are handled by expandEmptyNamedImportStatement.
    if (text.slice(importKw, start).includes('{')) {
        return false;
    }
    const stmt = expandImportStatement(text, importKw);
    if (!stmt) {
        return false;
    }
    // Deleting this span should leave only `import` / `from` / path noise with no other bindings.
    const leftover = text.slice(stmt.start, start) + text.slice(end, stmt.end);
    return !/[A-Za-z_]/.test(
        leftover
            .replace(/\bimport\b/g, '')
            .replace(/\bfrom\b/g, '')
            .replace(/\bas\b/g, '')
            .replace(/"[^"]*"/g, '')
            .replace(/'[^']*'/g, '')
    );
}

function expandImportStatement(text: string, fromOffset: number): TextSpan | null {
    const importKw = text.lastIndexOf('import', fromOffset);
    if (importKw < 0) {
        return null;
    }

    let i = importKw + 'import'.length;
    let depth = 0;
    let inString: '"' | "'" | null = null;

    while (i < text.length) {
        const ch = text[i];
        if (inString) {
            if (ch === '\\' && i + 1 < text.length) {
                i += 2;
                continue;
            }
            if (ch === inString) {
                inString = null;
            }
            i++;
            continue;
        }
        if (ch === '"' || ch === "'") {
            inString = ch;
            i++;
            continue;
        }
        if (ch === '{') {
            depth++;
            i++;
            continue;
        }
        if (ch === '}') {
            depth = Math.max(0, depth - 1);
            i++;
            continue;
        }
        if (ch === ';' && depth === 0) {
            i++;
            break;
        }
        if (ch === '\n' && depth === 0) {
            // Stop at newline once we have seen `from "..."` or a side-effect path.
            const slice = text.slice(importKw, i);
            if (/from\s+["']/.test(slice) || /import\s+["']/.test(slice) || /import\s+[A-Za-z_]/.test(slice)) {
                // Keep consuming if next non-ws is still part of a continued brace import.
                let j = i + 1;
                while (j < text.length && (text[j] === ' ' || text[j] === '\t')) {
                    j++;
                }
                if (text[j] === '}' || text[j] === ',' || /^(as|from)\b/.test(text.slice(j))) {
                    i++;
                    continue;
                }
                break;
            }
        }
        i++;
    }

    while (i < text.length && (text[i] === '\r' || text[i] === '\n')) {
        i++;
    }

    return { start: importKw, end: i };
}
