/**
 * Lightweight fuzzy ranking for workspace symbol search.
 */

/**
 * Score how well `name` matches `query`. Higher is better.
 * Returns null when there is no match (substring or subsequence).
 */
export function fuzzyMatchScore(name: string, query: string): number | null {
    const n = name.toLowerCase();
    const q = query.trim().toLowerCase();
    if (!q) {
        return 0;
    }
    if (n === q) {
        return 10_000;
    }
    if (n.startsWith(q)) {
        return 9_000 - Math.min(n.length - q.length, 100);
    }
    const idx = n.indexOf(q);
    if (idx >= 0) {
        return 5_000 - idx;
    }

    // Camel / boundary subsequence: "cfs" → createFooSomething
    let qi = 0;
    let score = 100;
    let prevMatch = -2;
    for (let i = 0; i < name.length && qi < q.length; i++) {
        if (name[i].toLowerCase() !== q[qi]) {
            continue;
        }
        score += 10;
        if (i === prevMatch + 1) {
            score += 15;
        }
        const isBoundary =
            i === 0 ||
            name[i - 1] === '_' ||
            name[i - 1] === '.' ||
            (name[i] >= 'A' && name[i] <= 'Z' && !(name[i - 1] >= 'A' && name[i - 1] <= 'Z'));
        if (isBoundary) {
            score += 25;
        }
        prevMatch = i;
        qi++;
    }
    return qi === q.length ? score : null;
}

/** True when `name` fuzzy-matches `query` (empty query matches all). */
export function fuzzyMatches(name: string, query: string): boolean {
    return fuzzyMatchScore(name, query) !== null;
}
