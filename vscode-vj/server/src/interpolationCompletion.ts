/**
 * Completion context inside open template interpolations: `...${expr`.
 */

/**
 * Line-local helper (kept for tests / simple callers).
 * Prefer {@link parseOpenInterpolationPrefixAt} for editor completion.
 */
export function parseOpenInterpolationPrefix(lineText: string): string | null {
    return parseOpenInterpolationPrefixAt(lineText, lineText.length);
}

/**
 * If the cursor is inside an unclosed `${…` within an open backtick string
 * anywhere in `text` before `offset` (supports multiline templates), return the
 * expression text after the last `${`. Otherwise null.
 */
export function parseOpenInterpolationPrefixAt(text: string, offset: number): string | null {
    if (offset < 0) {
        return null;
    }
    const end = Math.min(offset, text.length);
    let inBacktick = false;
    let lastOpen = -1;
    let depth = 0;

    for (let i = 0; i < end; i++) {
        const ch = text[i];

        if (ch === '\\' && inBacktick && i + 1 < end) {
            i++; // skip escaped character inside template
            continue;
        }

        if (ch === '`') {
            inBacktick = !inBacktick;
            if (!inBacktick) {
                lastOpen = -1;
                depth = 0;
            }
            continue;
        }

        if (!inBacktick) {
            continue;
        }

        if (ch === '$' && text[i + 1] === '{') {
            if (depth === 0) {
                lastOpen = i + 2;
            }
            depth++;
            i++; // skip '{'
            continue;
        }

        if (ch === '}' && depth > 0) {
            depth--;
            if (depth === 0) {
                lastOpen = -1;
            }
        }
    }

    if (!inBacktick || lastOpen < 0 || lastOpen > end) {
        return null;
    }
    return text.slice(lastOpen, end);
}
