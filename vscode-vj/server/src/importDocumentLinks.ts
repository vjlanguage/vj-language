/**
 * Document-link ranges for import path strings in VJ source.
 */

export interface ImportPathRange {
    /** Module path without quotes. */
    path: string;
    /** 0-based line. */
    line: number;
    /** 0-based start column of the path text (inside quotes). */
    startCharacter: number;
    /** 0-based end column (exclusive). */
    endCharacter: number;
}

/**
 * Find `import … "path"` / `import "path"` path spans (one per matching line).
 */
export function collectImportPathRanges(text: string): ImportPathRange[] {
    const ranges: ImportPathRange[] = [];
    const lines = text.split('\n');

    for (let line = 0; line < lines.length; line++) {
        const lineText = lines[line];
        // Named / alias / side-effect imports ending in a quoted path.
        const match = lineText.match(/^\s*import\b[\s\S]*?["']([^"']+)["']/);
        if (!match) {
            continue;
        }
        const path = match[1];
        // Prefer the last quoted path on the line (the module path after `from`).
        let pathStart = -1;
        const double = lineText.lastIndexOf(`"${path}"`);
        const single = lineText.lastIndexOf(`'${path}'`);
        if (double >= 0 && (single < 0 || double > single)) {
            pathStart = double + 1;
        } else if (single >= 0) {
            pathStart = single + 1;
        }
        if (pathStart < 0) {
            continue;
        }
        ranges.push({
            path,
            line,
            startCharacter: pathStart,
            endCharacter: pathStart + path.length
        });
    }

    return ranges;
}
