/**
 * Extract selected expression or statement block into a new `func`.
 */

import type { ASTNode } from './parser';
import { isExtractableExpression, nextUniqueBindingName } from './extractVariable';

export interface ExtractFunctionEdit {
    insertOffset: number;
    insertText: string;
    replaceStart: number;
    replaceEnd: number;
    replaceText: string;
    functionName: string;
    /** Locals/params from the enclosing function passed into the new func. */
    capturedParams: string[];
}

const EXPR_KEYWORDS = new Set([
    'true',
    'false',
    'null',
    'undefined',
    'as',
    'await',
    'async',
    'mut',
    'Self',
    'if',
    'else',
    'match',
    'for',
    'while',
    'return',
    'let',
    'const',
    'func',
    'fn',
    'in',
    'is',
    'and',
    'or',
    'not'
]);

/**
 * Extract `text[selectionStart:selectionEnd]` into a sibling `func` above the
 * enclosing function (or above the selection at module scope).
 *
 * Supports a single expression, or a multi-statement block when locals declared
 * in the selection are not referenced after it.
 */
export function computeExtractFunctionEdit(
    text: string,
    ast: ASTNode,
    selectionStart: number,
    selectionEnd: number,
    preferredName = 'extractedFn'
): ExtractFunctionEdit | null {
    if (
        selectionStart < 0 ||
        selectionEnd <= selectionStart ||
        selectionEnd > text.length
    ) {
        return null;
    }

    const raw = text.slice(selectionStart, selectionEnd);
    const trimmed = raw.trim();
    if (!trimmed || /^[A-Za-z_]\w*$/.test(trimmed)) {
        return null;
    }

    // Single-line (or compact) expressions keep the return-wrapper extract path.
    if (isExtractableExpression(trimmed) && !/\n/.test(trimmed)) {
        return buildExtractEdit(text, ast, selectionStart, selectionEnd, trimmed, 'expression', preferredName);
    }

    if (!isExtractableStatementBlock(trimmed)) {
        return null;
    }

    const enclosing = findEnclosingFunction(ast, selectionStart);
    const declared = collectDeclaredNamesInText(trimmed);
    if (enclosing?.location && declared.size > 0) {
        const after = text.slice(selectionEnd, enclosing.location.end.offset);
        for (const name of declared) {
            if (identifierAppearsIn(after, name)) {
                return null;
            }
        }
    }

    return buildExtractEdit(text, ast, selectionStart, selectionEnd, trimmed, 'statements', preferredName);
}

function buildExtractEdit(
    text: string,
    ast: ASTNode,
    selectionStart: number,
    selectionEnd: number,
    body: string,
    kind: 'expression' | 'statements',
    preferredName: string
): ExtractFunctionEdit {
    const enclosing = findEnclosingFunction(ast, selectionStart);
    const inScope = enclosing
        ? collectInScopeBindings(enclosing, selectionStart)
        : new Set<string>();
    const declared = kind === 'statements' ? collectDeclaredNamesInText(body) : new Set<string>();
    const capturedParams = collectExpressionIdentifiers(body).filter(
        id => inScope.has(id) && !declared.has(id)
    );

    const functionName = nextUniqueBindingName(text, preferredName);
    const insertOffset = findExtractFunctionInsertOffset(text, ast, selectionStart);
    const indent = indentAt(text, insertOffset);
    // VJ function parameters require an explicit type annotation.  The
    // lightweight editor AST does not retain a reliable type for every local
    // capture (especially inferred lets), so use the language's dynamic `any`
    // type rather than emitting syntactically invalid untyped parameters.
    const paramList = capturedParams.map(name => `${name}: any`).join(', ');
    const argList = capturedParams.join(', ');

    let funcBody: string;
    let replaceText: string;
    if (kind === 'expression') {
        funcBody = `${indent}    return ${body}\n`;
        replaceText = `${functionName}(${argList})`;
    } else {
        const innerIndent = `${indent}    `;
        const bodyLines = body.split('\n').map(line => {
            const stripped = line.replace(/^[ \t]*/, '');
            return stripped.length > 0 ? innerIndent + stripped : '';
        });
        funcBody = bodyLines.join('\n');
        if (!funcBody.endsWith('\n')) {
            funcBody += '\n';
        }
        const trailingReturn = statementBlockEndsWithReturn(body);
        replaceText = trailingReturn
            ? `return ${functionName}(${argList})`
            : `${functionName}(${argList})`;
    }

    const insertText =
        `${indent}func ${functionName}(${paramList}) {\n` +
        funcBody +
        `${indent}}\n` +
        `\n`;

    return {
        insertOffset,
        insertText,
        replaceStart: selectionStart,
        replaceEnd: selectionEnd,
        replaceText,
        functionName,
        capturedParams
    };
}

/** True when selection looks like one or more statements (not a bare expression). */
export function isExtractableStatementBlock(body: string): boolean {
    const trimmed = body.trim();
    if (!trimmed) {
        return false;
    }
    // Must look statement-like: keyword start, or multiple lines / separators.
    const statementLike =
        /^(let|const|mut|return|if|for|while|match|try|break|continue)\b/.test(trimmed) ||
        /\n/.test(trimmed) ||
        /;/.test(trimmed);
    if (!statementLike) {
        return false;
    }
    // Reject nested function declarations in the selection.
    if (/(^|\n)\s*(export\s+)?(async\s+)?(func|fn)\b/.test(trimmed)) {
        return false;
    }
    return isBalancedCode(trimmed);
}

function isBalancedCode(code: string): boolean {
    let paren = 0;
    let bracket = 0;
    let brace = 0;
    let inString: '"' | "'" | '`' | null = null;

    for (let i = 0; i < code.length; i++) {
        const ch = code[i];
        if (inString) {
            if (ch === '\\' && i + 1 < code.length) {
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

function collectDeclaredNamesInText(body: string): Set<string> {
    const names = new Set<string>();
    const re = /(?:^|\n)\s*(?:let|const|mut)\s+([A-Za-z_]\w*)/g;
    let match: RegExpExecArray | null;
    while ((match = re.exec(body)) !== null) {
        names.add(match[1]);
    }
    return names;
}

function statementBlockEndsWithReturn(body: string): boolean {
    const lines = body
        .split('\n')
        .map(l => l.trim())
        .filter(l => l.length > 0);
    if (lines.length === 0) {
        return false;
    }
    return /^return\b/.test(lines[lines.length - 1]);
}

function identifierAppearsIn(text: string, name: string): boolean {
    const re = new RegExp(`\\b${name.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}\\b`);
    // Skip obvious string/comment-only false positives lightly: strip strings first.
    let stripped = '';
    let inString: '"' | "'" | '`' | null = null;
    for (let i = 0; i < text.length; i++) {
        const ch = text[i];
        if (inString) {
            if (ch === '\\' && i + 1 < text.length) {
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
        if (ch === '/' && text[i + 1] === '/') {
            while (i < text.length && text[i] !== '\n') {
                i++;
            }
            continue;
        }
        stripped += ch;
    }
    return re.test(stripped);
}

/**
 * Identifiers in expression order, excluding member/qualifier tails and
 * expression keywords. `self` is included when present (for impl methods).
 */
export function collectExpressionIdentifiers(expr: string): string[] {
    const out: string[] = [];
    const seen = new Set<string>();
    let inString: '"' | "'" | '`' | null = null;
    let prevSignificant = '';

    for (let i = 0; i < expr.length; ) {
        const ch = expr[i];
        if (inString) {
            if (ch === '\\' && i + 1 < expr.length) {
                i += 2;
                continue;
            }
            if (ch === inString) {
                inString = null;
            }
            i++;
            continue;
        }
        if (ch === '"' || ch === "'" || ch === '`') {
            inString = ch;
            i++;
            continue;
        }
        if (/[A-Za-z_]/.test(ch)) {
            let j = i + 1;
            while (j < expr.length && /[\w]/.test(expr[j])) {
                j++;
            }
            const id = expr.slice(i, j);
            const afterDot = prevSignificant === '.';
            const afterColonColon = i >= 2 && expr.slice(i - 2, i) === '::';
            if (
                !afterDot &&
                !afterColonColon &&
                (id === 'self' || !EXPR_KEYWORDS.has(id)) &&
                !seen.has(id)
            ) {
                seen.add(id);
                out.push(id);
            }
            prevSignificant = 'id';
            i = j;
            continue;
        }
        if (!/\s/.test(ch)) {
            prevSignificant = ch;
        }
        i++;
    }
    return out;
}

function collectInScopeBindings(enclosing: ASTNode, beforeOffset: number): Set<string> {
    const names = new Set<string>();
    for (const child of enclosing.children || []) {
        if (child.type === 'Parameter' && child.name) {
            names.add(child.name);
        }
    }

    const visit = (node: ASTNode): void => {
        if (
            (node.type === 'VariableDeclaration' ||
                node.type === 'LetBinding' ||
                node.type === 'ConstDeclaration') &&
            node.name &&
            node.location &&
            node.location.start.offset < beforeOffset
        ) {
            names.add(node.name);
        }
        for (const child of node.children || []) {
            if (
                child.type === 'FunctionDeclaration' ||
                child.type === 'MacroDeclaration' ||
                child.type === 'LambdaExpression'
            ) {
                continue;
            }
            visit(child);
        }
    };

    for (const child of enclosing.children || []) {
        if (child.type === 'Parameter') {
            continue;
        }
        visit(child);
    }
    return names;
}

function indentAt(text: string, offset: number): string {
    const lineStart = text.lastIndexOf('\n', Math.max(0, offset - 1)) + 1;
    const match = text.slice(lineStart).match(/^[ \t]*/);
    return match ? match[0] : '';
}

function findExtractFunctionInsertOffset(
    text: string,
    ast: ASTNode,
    selectionStart: number
): number {
    const enclosing = findEnclosingFunction(ast, selectionStart);
    if (enclosing?.location) {
        return lineStartIncludingAsync(text, enclosing.location.start.offset);
    }
    return text.lastIndexOf('\n', Math.max(0, selectionStart - 1)) + 1;
}

function findEnclosingFunction(ast: ASTNode, offset: number): ASTNode | null {
    let best: ASTNode | null = null;
    let bestSize = Number.POSITIVE_INFINITY;

    const visit = (node: ASTNode): void => {
        if (
            (node.type === 'FunctionDeclaration' || node.type === 'MacroDeclaration') &&
            node.location &&
            offset >= node.location.start.offset &&
            offset <= node.location.end.offset
        ) {
            const size = node.location.end.offset - node.location.start.offset;
            if (size < bestSize) {
                best = node;
                bestSize = size;
            }
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };
    visit(ast);
    return best;
}

/** Line start of the `func`/`fn`/`async` line that owns `nameOffset`. */
function lineStartIncludingAsync(text: string, nameOffset: number): number {
    let lineStart = text.lastIndexOf('\n', Math.max(0, nameOffset - 1)) + 1;
    if (lineStart > 0) {
        const prevLineStart = text.lastIndexOf('\n', lineStart - 2) + 1;
        const prevLine = text.slice(prevLineStart, lineStart);
        if (/^\s*async\b/.test(prevLine)) {
            lineStart = prevLineStart;
        }
    }
    return lineStart;
}
