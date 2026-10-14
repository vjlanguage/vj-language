/**
 * Extract selected expression into a preceding `let` binding.
 */

export interface ExtractVariableEdit {
    /** Offset to insert `let name = expr\\n`. */
    insertOffset: number;
    insertText: string;
    replaceStart: number;
    replaceEnd: number;
    /** Replacement text (the new binding name). */
    replaceText: string;
    variableName: string;
}

/**
 * Compute edits to extract `text[selectionStart:selectionEnd]` into
 * `let <name> = <expr>` on the line above the selection.
 */
export function computeExtractVariableEdit(
    text: string,
    selectionStart: number,
    selectionEnd: number,
    preferredName = 'extracted'
): ExtractVariableEdit | null {
    if (
        selectionStart < 0 ||
        selectionEnd <= selectionStart ||
        selectionEnd > text.length
    ) {
        return null;
    }

    const raw = text.slice(selectionStart, selectionEnd);
    const expr = raw.trim();
    if (!expr) {
        return null;
    }

    // Extracting a bare identifier is a no-op rename; skip.
    if (/^[A-Za-z_]\w*$/.test(expr)) {
        return null;
    }

    if (!isExtractableExpression(expr)) {
        return null;
    }

    const variableName = nextUniqueBindingName(text, preferredName);
    const lineStart = text.lastIndexOf('\n', Math.max(0, selectionStart - 1)) + 1;
    const indentMatch = text.slice(lineStart).match(/^[ \t]*/);
    const indent = indentMatch ? indentMatch[0] : '';

    return {
        insertOffset: lineStart,
        insertText: `${indent}let ${variableName} = ${expr}\n`,
        replaceStart: selectionStart,
        replaceEnd: selectionEnd,
        replaceText: variableName,
        variableName
    };
}

/** Next unused binding/function name (`base`, `base2`, …). */
export function nextUniqueBindingName(text: string, base: string): string {
    if (!new RegExp(`\\b${escapeRegExp(base)}\\b`).test(text)) {
        return base;
    }
    let n = 2;
    while (new RegExp(`\\b${escapeRegExp(base + n)}\\b`).test(text)) {
        n++;
    }
    return base + n;
}

function escapeRegExp(s: string): string {
    return s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
}

/** True when `expr` looks like a balanced extractable expression (not a statement). */
export function isExtractableExpression(expr: string): boolean {
    // Reject statement keywords at the start of the selection.
    if (/^(let|const|mut|func|fn|struct|enum|import|export|return|if|for|while|match|try|async)\b/.test(expr)) {
        return false;
    }

    let paren = 0;
    let bracket = 0;
    let brace = 0;
    let inString: '"' | "'" | '`' | null = null;

    for (let i = 0; i < expr.length; i++) {
        const ch = expr[i];
        if (inString) {
            if (ch === '\\' && i + 1 < expr.length) {
                i++;
                continue;
            }
            if (ch === inString) {
                inString = null;
            }
            continue;
        }
        if (ch === '"' || ch === "'" || ch === '`') {
            inString = ch;
            continue;
        }
        if (ch === '(') paren++;
        else if (ch === ')') paren--;
        else if (ch === '[') bracket++;
        else if (ch === ']') bracket--;
        else if (ch === '{') brace++;
        else if (ch === '}') brace--;
        if (paren < 0 || bracket < 0 || brace < 0) {
            return false;
        }
    }

    return paren === 0 && bracket === 0 && brace === 0 && inString === null;
}
