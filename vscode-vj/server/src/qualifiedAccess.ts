/**
 * Resolve identifier / alias.member / alias.Struct.field / Enum::variant under a document offset.
 */

export interface QualifiedAccess {
    /**
     * Receiver before `.` or `::` when cursor is on a member/variant.
     * May be dotted for deep chains (`express.Request` when cursor is on `route`).
     */
    object: string | null;
    /** Identifier under the cursor. */
    name: string;
    /** True when cursor is on the member after `.` or variant after `::`. */
    onMember: boolean;
    /** Separator used when onMember is true. */
    separator?: '.' | '::';
    start: number;
    end: number;
}

function isIdentChar(ch: string | undefined): boolean {
    return !!ch && /[a-zA-Z0-9_]/.test(ch);
}

/** Read a dotted identifier chain ending at `endExclusive` (position of trailing `.` or `::`). */
function readDottedObject(text: string, endExclusive: number): string | null {
    let pos = endExclusive - 1;
    if (pos < 0 || !isIdentChar(text[pos])) {
        return null;
    }

    while (true) {
        while (pos >= 0 && isIdentChar(text[pos])) {
            pos--;
        }
        if (pos >= 0 && text[pos] === '.') {
            // Continue into the previous segment.
            pos--;
            if (pos < 0 || !isIdentChar(text[pos])) {
                return null;
            }
            continue;
        }
        break;
    }

    const object = text.slice(pos + 1, endExclusive);
    if (!object || !/^[a-zA-Z_]/.test(object)) {
        return null;
    }
    return object;
}

export function getQualifiedAccessAtOffset(text: string, offset: number): QualifiedAccess | null {
    if (offset < 0 || offset > text.length) {
        return null;
    }

    // If cursor is right after an identifier, treat it as still on that word.
    let pos = offset;
    if (pos > 0 && (pos >= text.length || !/[a-zA-Z0-9_]/.test(text[pos]))) {
        if (/[a-zA-Z0-9_]/.test(text[pos - 1])) {
            pos = pos - 1;
        }
    }

    let start = pos;
    let end = pos;
    while (start > 0 && /[a-zA-Z0-9_]/.test(text[start - 1])) {
        start--;
    }
    while (end < text.length && /[a-zA-Z0-9_]/.test(text[end])) {
        end++;
    }

    const name = text.slice(start, end);
    if (!name || !/^[a-zA-Z_]/.test(name)) {
        return null;
    }

    if (start > 0 && text[start - 1] === '.') {
        const object = readDottedObject(text, start - 1);
        if (object) {
            return { object, name, onMember: true, separator: '.', start, end };
        }
    }

    if (start >= 2 && text.slice(start - 2, start) === '::') {
        const object = readDottedObject(text, start - 2);
        // Enum receivers are a single identifier; keep first segment only if dotted.
        if (object && !object.includes('.')) {
            return { object, name, onMember: true, separator: '::', start, end };
        }
        if (object) {
            const simple = object.split('.').pop()!;
            return { object: simple, name, onMember: true, separator: '::', start, end };
        }
    }

    return { object: null, name, onMember: false, start, end };
}
