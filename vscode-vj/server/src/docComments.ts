/**
 * Harvest `///` doc comments from source text above a definition line.
 */

/** Return contiguous `///` lines immediately above `line` (0-based), joined. */
export function extractDocCommentAbove(source: string, line: number): string | null {
    if (line <= 0) {
        return null;
    }

    const lines = source.split('\n');
    const docs: string[] = [];
    let i = line - 1;

    // Skip blank lines between docs and the declaration.
    while (i >= 0 && lines[i].trim() === '') {
        i--;
    }

    while (i >= 0) {
        const trimmed = lines[i].trim();
        if (trimmed.startsWith('///')) {
            docs.push(trimmed.replace(/^\/\/\/\s?/, ''));
            i--;
            continue;
        }
        break;
    }

    if (docs.length === 0) {
        return null;
    }

    return docs.reverse().join('\n').trim() || null;
}
