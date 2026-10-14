/**
 * Completion context for type annotations: `name: `, `) -> `, `as `,
 * plus constrained generic tails (`T: `, `T: A + `, `T = ` inside `<…>`).
 */

export interface TypeAnnotationContext {
    partial: string;
}

/** True when lineText ends inside an unclosed `Name<…` generic (no space before `<`). */
function hasUnclosedTypeGeneric(lineText: string): boolean {
    const openStack: number[] = [];
    for (let i = 0; i < lineText.length; i++) {
        if (
            lineText[i] === '<' &&
            i > 0 &&
            /[A-Za-z0-9_]/.test(lineText[i - 1])
        ) {
            openStack.push(i);
        } else if (lineText[i] === '>' && openStack.length > 0) {
            openStack.pop();
        }
    }
    return openStack.length > 0;
}

/**
 * Detect cursor in a type-position on the current line (before offset end of lineText).
 * Returns null for ordinary expression contexts.
 */
export function parseTypeAnnotationContext(lineText: string): TypeAnnotationContext | null {
    // Cast target: value as Type
    let match = lineText.match(/\bas\s+([A-Za-z_]\w*)?$/);
    if (match) {
        return { partial: match[1] || '' };
    }

    // Function / lambda return type: ) -> Type
    match = lineText.match(/\)\s*->\s*([A-Za-z_]\w*)?$/);
    if (match) {
        return { partial: match[1] || '' };
    }

    // Binding / parameter / field annotation: name: Type
    // Also covers type-param constraints: <T: Comparable
    // Avoid `::` path separators and bare `http://`-style colons by requiring an identifier before `:`.
    match = lineText.match(/(?:^|[^:])\b[A-Za-z_]\w*\s*:\s*([A-Za-z_]\w*)?$/);
    if (match) {
        // Expression positions like `= Color:` / `return Color:` are incomplete
        // enum-variant paths (`Color::`), not type annotations.
        if (/(?:=\s*|return\s+|throw\s+)[A-Za-z_]\w*\s*:\s*([A-Za-z_]\w*)?$/.test(lineText)) {
            return null;
        }
        return { partial: match[1] || '' };
    }

    // Inside type parameters only: additional constraints `T: A + B` and defaults `T = int`
    if (hasUnclosedTypeGeneric(lineText)) {
        match = lineText.match(/\+\s*([A-Za-z_]\w*)?$/);
        if (match) {
            return { partial: match[1] || '' };
        }

        // Default type: <T = int / <T: C = int  (not == or =>)
        if (!/==\s*([A-Za-z_]\w*)?$/.test(lineText) && !/=>\s*$/.test(lineText)) {
            match = lineText.match(/(?:^|[^=])=\s*([A-Za-z_]\w*)?$/);
            if (match) {
                return { partial: match[1] || '' };
            }
        }
    }

    return null;
}
