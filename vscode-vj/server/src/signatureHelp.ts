/**
 * Signature-help helpers for positional and named call arguments.
 */

/**
 * Active signature-help parameter index for positional and named (`name = expr`) args.
 */
export function activeParameterIndex(
    text: string,
    openParen: number,
    cursor: number,
    paramNames: string[]
): number {
    let depth = 0;
    let argStart = openParen + 1;
    let completedArgs = 0;
    for (let i = openParen + 1; i < cursor && i < text.length; i++) {
        const ch = text[i];
        if (ch === '(' || ch === '[' || ch === '{') {
            depth++;
        } else if (ch === ')' || ch === ']' || ch === '}') {
            depth = Math.max(0, depth - 1);
        } else if (ch === ',' && depth === 0) {
            completedArgs++;
            argStart = i + 1;
        }
    }
    const current = text.slice(argStart, cursor);
    const namedMatch = current.match(/^\s*([A-Za-z_][\w]*)\s*(=|$)/);
    if (namedMatch) {
        const name = namedMatch[1];
        const hasEquals = current.includes('=');
        const nameOnly = /^\s*[A-Za-z_][\w]*\s*$/.test(current);
        if (hasEquals || nameOnly) {
            const idx = paramNames.indexOf(name);
            if (idx >= 0) {
                return idx;
            }
        }
    }
    return completedArgs;
}

/** True when a parameter type uses postfix variadic ellipsis (`any...`). */
export function isRestParameterType(type: string | undefined): boolean {
    return typeof type === 'string' && type.endsWith('...');
}

/**
 * When the last parameter is variadic, clamp the active index so extra positional
 * arguments keep highlighting the rest parameter.
 */
export function clampActiveParameterForRest(
    activeParameter: number,
    paramTypes: Array<string | undefined>
): number {
    if (paramTypes.length === 0) {
        return 0;
    }
    if (!isRestParameterType(paramTypes[paramTypes.length - 1])) {
        return activeParameter;
    }
    return Math.min(Math.max(activeParameter, 0), paramTypes.length - 1);
}

/**
 * Estimate how many call arguments are present between `(` and the cursor
 * (positional commas at depth 0; empty `foo(|` → 0).
 */
export function estimateCallArity(
    text: string,
    openParen: number,
    cursor: number
): number {
    let depth = 0;
    let completedArgs = 0;
    let argStart = openParen + 1;
    for (let i = openParen + 1; i < cursor && i < text.length; i++) {
        const ch = text[i];
        if (ch === '(' || ch === '[' || ch === '{') {
            depth++;
        } else if (ch === ')' || ch === ']' || ch === '}') {
            depth = Math.max(0, depth - 1);
        } else if (ch === ',' && depth === 0) {
            completedArgs++;
            argStart = i + 1;
        }
    }
    const current = text.slice(argStart, cursor).trim();
    if (!current && completedArgs === 0) {
        return 0;
    }
    if (!current) {
        return completedArgs;
    }
    return completedArgs + 1;
}

/**
 * Choose the overload whose arity best matches `arity` (defaults / rest allowed).
 */
export function pickActiveSignatureIndex(
    overloads: Array<{
        parameters?: Array<{ type?: string; defaultValue?: string }>;
    }>,
    arity: number
): number {
    if (overloads.length === 0) {
        return 0;
    }
    let best = 0;
    let bestScore = Number.NEGATIVE_INFINITY;
    for (let i = 0; i < overloads.length; i++) {
        const params = overloads[i].parameters || [];
        const hasRest =
            params.length > 0 &&
            isRestParameterType(params[params.length - 1].type);
        const required = params.filter(
            p => !p.defaultValue && !isRestParameterType(p.type)
        ).length;
        const max = hasRest ? Number.POSITIVE_INFINITY : params.length;
        let score = 0;
        if (arity >= required && arity <= max) {
            score += 100;
        }
        if (!hasRest && arity === params.length) {
            score += 50;
        }
        const target = hasRest ? Math.max(required, Math.min(arity, params.length)) : params.length;
        score -= Math.abs(target - arity);
        score -= Math.abs(required - arity) * 0.25;
        if (score > bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}
