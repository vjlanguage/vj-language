/**
 * Completion context for generic type arguments: `Foo<`, `identity<in`, `Box<T, `.
 * Requires no space before `<` so `count < 10` comparisons are ignored.
 * Nested generics (`Map<Box<int>, st`) resolve to the innermost open `<`.
 */

export interface GenericTypeArgContext {
    /** Receiver before `<` (type or function name, may be qualified). */
    receiver: string;
    /** Partial type argument being typed. */
    partial: string;
}

function isGenericOpenAngle(text: string, index: number): boolean {
    return (
        text[index] === '<' &&
        index > 0 &&
        /[A-Za-z0-9_]/.test(text[index - 1])
    );
}

/**
 * Parse type-argument completion context at the end of `lineText`.
 */
export function parseGenericTypeArgContext(lineText: string): GenericTypeArgContext | null {
    const openStack: number[] = [];
    for (let i = 0; i < lineText.length; i++) {
        if (isGenericOpenAngle(lineText, i)) {
            openStack.push(i);
        } else if (lineText[i] === '>' && openStack.length > 0) {
            openStack.pop();
        }
    }

    if (openStack.length === 0) {
        return null;
    }

    const lt = openStack[openStack.length - 1];
    let receiverStart = lt - 1;
    while (receiverStart >= 0 && /[A-Za-z0-9_.]/.test(lineText[receiverStart])) {
        receiverStart--;
    }
    const receiver = lineText.slice(receiverStart + 1, lt);
    if (!/^[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*$/.test(receiver)) {
        return null;
    }

    const argsSoFar = lineText.slice(lt + 1);
    let depth = 0;
    let lastComma = -1;
    for (let i = 0; i < argsSoFar.length; i++) {
        if (isGenericOpenAngle(argsSoFar, i)) {
            depth++;
        } else if (argsSoFar[i] === '>' && depth > 0) {
            depth--;
        } else if (argsSoFar[i] === ',' && depth === 0) {
            lastComma = i;
        }
    }

    const current = argsSoFar.slice(lastComma + 1).replace(/^\s+/, '');
    const partialMatch = current.match(/^([A-Za-z_]\w*)?$/);
    if (!partialMatch) {
        return null;
    }

    return {
        receiver,
        partial: partialMatch[1] || ''
    };
}

export const GENERIC_BUILTIN_TYPES = [
    'int', 'float', 'string', 'bool', 'void', 'any', 'object', 'unknown'
] as const;
