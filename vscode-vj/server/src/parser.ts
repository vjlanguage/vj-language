/**
 * VJ Language Parser for LSP
 *
 * Lightweight parser for language server features
 */

export interface ASTNode {
    type: string;
    name?: string;
    value?: any;
    raw?: string; // Original source text (for number literals, etc.)
    dataType?: string;
    /** Callable return type without generic parameters. */
    returnType?: string;
    children?: ASTNode[];
    modifiers?: string[];
    /** ConstructorPattern spelling was parsed as a named type pattern. */
    isTypePattern?: boolean;
    originalKeyword?: string; // Store original keyword ('func' or 'fn')
    /** Native workflow fan-out metadata. */
    workflowItemName?: string;
    workflowCollectionName?: string;
    workflowResultName?: string;
    workflowReducerName?: string;
    workflowLimit?: number;
    workflowParallel?: boolean;
    /** Language-owned Activity declaration metadata. */
    isActivity?: boolean;
    activityEffect?: string;
    isWorkflowInput?: boolean;
    isWorkflowOutput?: boolean;
    isWorkflowPublish?: boolean;
    isWorkflowArtifact?: boolean;
    workflowSinkName?: string;
    /** Accepted Activity call data-flow suffix: `activityCall() with value`. */
    workflowWith?: ASTNode;
    /** ImportSpecifier: location of the imported (exported) name when aliased. */
    sourceNameLocation?: {
        start: { line: number; column: number; offset: number };
        end: { line: number; column: number; offset: number };
    };
    location: {
        start: { line: number; column: number; offset: number };
        end: { line: number; column: number; offset: number };
    };
}

export interface ParseError {
    message: string;
    line: number;
    column: number;
    length?: number;
    severity: 'error' | 'warning' | 'info';
}

export interface ParseResult {
    ast: ASTNode;
    errors: ParseError[];
    tokens: Token[];
    /** How the result was produced (full document vs incremental reuse). */
    parseMode?: 'full' | 'incremental';
    /**
     * When parseMode is incremental: top-level decls, statements inside a decl,
     * or expressions inside a single dirty statement.
     */
    incrementalGrain?: 'top-level' | 'statement' | 'expression';
}

/** Cached parse state used for top-level incremental reparsing. */
export interface IncrementalParseState {
    text: string;
    result: ParseResult;
}

export interface Token {
    type: string;
    value: string;
    line: number;
    column: number;
    offset: number;
}

function templateEnd(text: string, start: number): number {
    for (let i = start + 1; i < text.length; i++) {
        if (text[i] === '\\') { i++; continue; }
        if (text[i] === '`') return i + 1;
        if (text[i] === '$' && text[i + 1] === '{') {
            const end = interpolationEnd(text, i + 2);
            if (end < 0) return -1;
            i = end;
        }
    }
    return -1;
}

function interpolationEnd(text: string, start: number): number {
    let depth = 1;
    for (let i = start; i < text.length; i++) {
        if (text[i] === '/' && text[i + 1] === '/') {
            while (i < text.length && text[i] !== '\n') i++;
        } else if (text[i] === '/' && text[i + 1] === '*') {
            const end = text.indexOf('*/', i + 2);
            if (end < 0) return -1;
            i = end + 1;
        } else if (text[i] === '`') {
            const end = templateEnd(text, i);
            if (end < 0) return -1;
            i = end - 1;
        } else if (text[i] === '"' || text[i] === "'") {
            const quote = text[i++];
            while (i < text.length && text[i] !== quote) {
                if (text[i] === '\\') i++;
                i++;
            }
        } else if (text[i] === '{') {
            depth++;
        } else if (text[i] === '}' && --depth === 0) {
            return i;
        }
    }
    return -1;
}

export class VJParser {
    private text: string = '';
    private pos: number = 0;
    private line: number = 1;
    private column: number = 1;
    private tokens: Token[] = [];
    private tokenIndex: number = 0;
    private errors: ParseError[] = [];
    private atLineStart: boolean = true;
    private parsingMatchGuard: boolean = false;
    private parsingBlockHeader = false;
    private suppressAsCastInWorkflowPublish: boolean = false;

    parse(text: string): ParseResult {
        this.text = text;
        this.pos = 0;
        this.line = 1;
        this.column = 1;
        this.tokens = [];
        this.tokenIndex = 0;
        this.errors = [];
        this.atLineStart = true;
        this.parsingMatchGuard = false;
        this.suppressAsCastInWorkflowPublish = false;

        // Tokenize
        this.tokenize();
        this.selectConditionalTokens();

        // Parse
        const ast = this.parseProgram();

        return {
            ast,
            errors: this.errors,
            tokens: this.tokens,
            parseMode: 'full'
        };
    }

    /**
     * Reparse only top-level declarations that overlap the dirty edit region.
     * When a single function/macro body is dirty, also reuse unchanged statements
     * inside that body. Falls back to a full parse when the edit is too large or
     * boundaries are unclear.
     */
    parseIncremental(text: string, previous?: IncrementalParseState): ParseResult {
        if (!previous || previous.text === text) {
            if (previous && previous.text === text) {
                return { ...previous.result, parseMode: previous.result.parseMode || 'full' };
            }
            return this.parse(text);
        }

        // A directive edit can change declarations outside the edited span.
        if (/^\s*#\s*(?:if|ifdef|ifndef|elif|else|endif)\b/m.test(text) ||
            /^\s*#\s*(?:if|ifdef|ifndef|elif|else|endif)\b/m.test(previous.text)) {
            return this.parse(text);
        }

        const oldText = previous.text;
        const oldChildren = previous.result.ast.children || [];
        if (oldChildren.length === 0) {
            return this.parse(text);
        }

        const prefixLen = commonPrefixLength(oldText, text);
        const suffixLen = commonSuffixLength(oldText, text, prefixLen);
        const oldDirtyStart = prefixLen;
        const oldDirtyEnd = oldText.length - suffixLen;
        const newDirtyEnd = text.length - suffixLen;
        const dirtyOldSize = oldDirtyEnd - oldDirtyStart;
        const dirtyNewSize = newDirtyEnd - prefixLen;

        // Large rewrites: full parse is cheaper and safer than stitching.
        const oldLen = Math.max(oldText.length, 1);
        if (dirtyOldSize / oldLen > 0.4 || dirtyNewSize / oldLen > 0.4) {
            return this.parse(text);
        }

        // Top-level decls often store location.start on the name, not the
        // leading keyword (`func`/`struct`/...). Use the gap after the previous
        // sibling (or 0) so incremental fragments still include keywords.
        const spanStart = (index: number): number =>
            index <= 0 ? 0 : oldChildren[index - 1].location.end.offset;
        const spanEnd = (index: number): number => oldChildren[index].location.end.offset;

        let firstDirty = -1;
        let lastDirty = -1;
        for (let i = 0; i < oldChildren.length; i++) {
            const start = spanStart(i);
            const end = spanEnd(i);
            if (end > oldDirtyStart && start < oldDirtyEnd) {
                if (firstDirty < 0) firstDirty = i;
                lastDirty = i;
            }
        }

        // Edit only in trailing trivia after the last declaration: shift nothing
        // structural when the text length is unchanged; otherwise full-parse if
        // we cannot place the edit relative to a sibling boundary.
        if (firstDirty < 0) {
            const delta = text.length - oldText.length;
            // Prefer first child whose span begins at/after the dirty end.
            let after = -1;
            for (let i = 0; i < oldChildren.length; i++) {
                if (spanStart(i) >= oldDirtyEnd) {
                    after = i;
                    break;
                }
            }
            if (after < 0 && delta === 0) {
                return {
                    ...previous.result,
                    parseMode: 'incremental',
                    incrementalGrain: 'top-level'
                };
            }
            if (after < 0) {
                // Trailing insert/delete after final declaration.
                return {
                    ast: {
                        type: 'Program',
                        children: oldChildren,
                        location: {
                            start: { line: 1, column: 1, offset: 0 },
                            end: offsetToLocation(text, text.length)
                        }
                    },
                    errors: previous.result.errors,
                    tokens: [],
                    parseMode: 'incremental',
                    incrementalGrain: 'top-level'
                };
            }
            const reusedBefore = oldChildren.slice(0, after);
            const reusedAfter = oldChildren
                .slice(after)
                .map(child => shiftAstNode(child, delta, text, prefixLen));
            const children = [...reusedBefore, ...reusedAfter];
            const editLine = offsetToLocation(oldText, oldDirtyStart).line;
            const lineDelta =
                offsetToLocation(text, newDirtyEnd).line - offsetToLocation(oldText, oldDirtyEnd).line;
            return {
                ast: {
                    type: 'Program',
                    children,
                    location: {
                        start: { line: 1, column: 1, offset: 0 },
                        end: offsetToLocation(text, text.length)
                    }
                },
                errors: previous.result.errors.map(err => {
                    if (lineDelta !== 0 && err.line >= editLine) {
                        return { ...err, line: err.line + lineDelta };
                    }
                    return err;
                }),
                tokens: [],
                parseMode: 'incremental',
                incrementalGrain: 'top-level'
            };
        }

        // Single dirty function/macro: try statement reuse inside the body.
        if (firstDirty === lastDirty) {
            const stmtPatch = this.tryIncrementalStatementReuse(
                oldChildren[firstDirty],
                text,
                oldText,
                oldDirtyStart,
                oldDirtyEnd,
                prefixLen
            );
            if (stmtPatch) {
                const delta = text.length - oldText.length;
                const reusedBefore = oldChildren.slice(0, firstDirty);
                const reusedAfter = oldChildren
                    .slice(lastDirty + 1)
                    .map(child => shiftAstNode(child, delta, text, prefixLen));
                const children = [...reusedBefore, stmtPatch.decl, ...reusedAfter];
                const dirtyStartLine = oldChildren[firstDirty].location.start.line;
                const dirtyEndLineOld = oldChildren[lastDirty].location.end.line;
                const lineDelta =
                    offsetToLocation(text, oldChildren[lastDirty].location.end.offset + delta).line -
                    offsetToLocation(oldText, oldChildren[lastDirty].location.end.offset).line;
                const keptErrors = previous.result.errors
                    .filter(err => err.line < dirtyStartLine || err.line > dirtyEndLineOld)
                    .map(err => {
                        if (err.line > dirtyEndLineOld && lineDelta !== 0) {
                            return { ...err, line: err.line + lineDelta };
                        }
                        return err;
                    });
                return {
                    ast: {
                        type: 'Program',
                        children,
                        location: {
                            start: { line: 1, column: 1, offset: 0 },
                            end: offsetToLocation(text, text.length)
                        }
                    },
                    errors: [...keptErrors, ...stmtPatch.errors],
                    tokens: [],
                    parseMode: 'incremental',
                    incrementalGrain: stmtPatch.grain
                };
            }
        }

        const parseStart = spanStart(firstDirty);
        const parseEndOld = spanEnd(lastDirty);
        const parseEndNew = parseEndOld + (text.length - oldText.length);
        if (parseStart < 0 || parseEndNew < parseStart || parseEndNew > text.length) {
            return this.parse(text);
        }

        const fragment = text.slice(parseStart, parseEndNew);
        const base = offsetToLocation(text, parseStart);
        const fragmentResult = this.parse(fragment);
        const newDirtyChildren = (fragmentResult.ast.children || []).map(child =>
            shiftAstNodeAbsolute(child, parseStart, base.line, base.column)
        );
        const newDirtyErrors = fragmentResult.errors.map(err =>
            shiftParseErrorAbsolute(err, parseStart, base.line, base.column)
        );

        const delta = text.length - oldText.length;
        const reusedBefore = oldChildren.slice(0, firstDirty);
        const reusedAfter = oldChildren
            .slice(lastDirty + 1)
            .map(child => shiftAstNode(child, delta, text, prefixLen));
        const children = [...reusedBefore, ...newDirtyChildren, ...reusedAfter];

        const dirtyStartLine = oldChildren[firstDirty].location.start.line;
        const dirtyEndLineOld = oldChildren[lastDirty].location.end.line;
        const lineDelta =
            offsetToLocation(text, parseEndNew).line - offsetToLocation(oldText, parseEndOld).line;
        const keptErrors = previous.result.errors
            .filter(err => err.line < dirtyStartLine || err.line > dirtyEndLineOld)
            .map(err => {
                if (err.line > dirtyEndLineOld && lineDelta !== 0) {
                    return { ...err, line: err.line + lineDelta };
                }
                return err;
            });

        return {
            ast: {
                type: 'Program',
                children,
                location: {
                    start: { line: 1, column: 1, offset: 0 },
                    end: offsetToLocation(text, text.length)
                }
            },
            errors: [...keptErrors, ...newDirtyErrors],
            tokens: [],
            parseMode: 'incremental',
            incrementalGrain: 'top-level'
        };
    }

    /**
     * Reuse unchanged statements inside a single dirty function/macro body.
     * When only one statement is dirty, also try expression-tree reuse inside it.
     * Returns null when the edit touches the signature/braces or statement
     * boundaries are unclear (caller falls back to top-level decl reparse).
     */
    private tryIncrementalStatementReuse(
        oldDecl: ASTNode,
        text: string,
        oldText: string,
        oldDirtyStart: number,
        oldDirtyEnd: number,
        prefixLen: number
    ): { decl: ASTNode; errors: ParseError[]; grain: 'statement' | 'expression' } | null {
        if (oldDecl.type !== 'FunctionDeclaration' && oldDecl.type !== 'MacroDeclaration') {
            return null;
        }
        const declChildren = oldDecl.children || [];
        if (declChildren.length === 0) {
            return null;
        }
        const body = declChildren[declChildren.length - 1];
        if (!body || body.type !== 'Block') {
            return null;
        }

        // Body location: start at `{`, end past `}`.
        const bodyInnerStart = body.location.start.offset + 1;
        const bodyInnerEnd = body.location.end.offset - 1;
        if (bodyInnerEnd <= bodyInnerStart) {
            return null;
        }
        // Signature or outer braces dirty → reparse whole declaration.
        if (oldDirtyStart < bodyInnerStart || oldDirtyEnd > bodyInnerEnd) {
            return null;
        }

        const stmts = body.children || [];
        if (stmts.length === 0) {
            return null;
        }

        // Statement location.start is often the name (not `let`/`return`), and
        // location.end often points at `;` rather than past it. Build half-open
        // spans that include the terminator so fragments reparse cleanly.
        const stmtEndPastSemi = (stmt: ASTNode): number => {
            let end = stmt.location.end.offset;
            if (end < bodyInnerEnd && oldText[end] === ';') {
                end += 1;
            }
            return Math.min(end, bodyInnerEnd);
        };
        const spanStart = (index: number): number =>
            index <= 0 ? bodyInnerStart : stmtEndPastSemi(stmts[index - 1]);
        const spanEnd = (index: number): number =>
            index >= stmts.length - 1 ? bodyInnerEnd : stmtEndPastSemi(stmts[index]);

        let firstDirty = -1;
        let lastDirty = -1;
        const pointInsert = oldDirtyStart === oldDirtyEnd;
        for (let i = 0; i < stmts.length; i++) {
            const start = spanStart(i);
            const end = spanEnd(i);
            // Point insertions sit on a boundary; attribute them to the statement
            // that already started (so `2` → `20` dirties `let b = 2`, not the next).
            const overlaps = pointInsert
                ? start < oldDirtyStart && end >= oldDirtyStart
                : end > oldDirtyStart && start < oldDirtyEnd;
            if (overlaps) {
                if (firstDirty < 0) firstDirty = i;
                lastDirty = i;
            }
        }
        // Trivia-only body edit: fall back to decl-level reparse.
        if (firstDirty < 0) {
            return null;
        }

        const delta = text.length - oldText.length;

        // Single dirty statement: try expression-tree reuse inside it first.
        if (firstDirty === lastDirty) {
            const exprPatch = this.tryIncrementalExpressionReuse(
                stmts[firstDirty],
                text,
                oldText,
                oldDirtyStart,
                oldDirtyEnd,
                prefixLen
            );
            if (exprPatch) {
                const reusedBefore = stmts.slice(0, firstDirty);
                const reusedAfter = stmts
                    .slice(lastDirty + 1)
                    .map(stmt => shiftAstNode(stmt, delta, text, prefixLen));
                const newStmts = [...reusedBefore, exprPatch.stmt, ...reusedAfter];
                const newBody: ASTNode = {
                    type: 'Block',
                    children: newStmts,
                    location: {
                        start: body.location.start,
                        end: shiftPosition(body.location.end, delta, text, prefixLen)
                    }
                };
                const header = declChildren.slice(0, -1);
                return {
                    decl: {
                        ...oldDecl,
                        children: [...header, newBody],
                        location: {
                            start: oldDecl.location.start,
                            end: newBody.location.end
                        }
                    },
                    errors: exprPatch.errors,
                    grain: 'expression'
                };
            }
        }

        const parseStart = spanStart(firstDirty);
        const parseEndOld = spanEnd(lastDirty);
        const parseEndNew = parseEndOld + delta;
        if (parseStart < 0 || parseEndNew < parseStart || parseEndNew > text.length) {
            return null;
        }

        // Refuse fragments that break brace balance (incomplete nested block).
        const fragment = text.slice(parseStart, parseEndNew);
        if (!isBalancedBraces(fragment)) {
            return null;
        }

        const base = offsetToLocation(text, parseStart);
        const fragmentResult = this.parse(fragment);
        const newDirtyStmts = (fragmentResult.ast.children || []).map(child =>
            shiftAstNodeAbsolute(child, parseStart, base.line, base.column)
        );
        const newDirtyErrors = fragmentResult.errors.map(err =>
            shiftParseErrorAbsolute(err, parseStart, base.line, base.column)
        );

        const reusedBefore = stmts.slice(0, firstDirty);
        const reusedAfter = stmts
            .slice(lastDirty + 1)
            .map(stmt => shiftAstNode(stmt, delta, text, prefixLen));
        const newStmts = [...reusedBefore, ...newDirtyStmts, ...reusedAfter];

        const newBody: ASTNode = {
            type: 'Block',
            children: newStmts,
            location: {
                start: body.location.start,
                end: shiftPosition(body.location.end, delta, text, prefixLen)
            }
        };
        // Params / header children before the body are reused as-is (signature unchanged).
        const header = declChildren.slice(0, -1);
        const newDecl: ASTNode = {
            ...oldDecl,
            children: [...header, newBody],
            location: {
                start: oldDecl.location.start,
                end: newBody.location.end
            }
        };
        return { decl: newDecl, errors: newDirtyErrors, grain: 'statement' };
    }

    /**
     * Reuse unchanged expression subtrees inside a single dirty statement.
     * Only applies when the edit lies entirely inside expression children
     * (not the statement header like `let` / name / `return`).
     */
    private tryIncrementalExpressionReuse(
        stmt: ASTNode,
        text: string,
        oldText: string,
        oldDirtyStart: number,
        oldDirtyEnd: number,
        prefixLen: number
    ): { stmt: ASTNode; errors: ParseError[] } | null {
        const exprs = (stmt.children || []).filter(child => isExpressionAstNode(child));
        if (exprs.length === 0 || exprs.length !== (stmt.children || []).length) {
            // Mixed statement/expression children (if/for/etc.): not handled here.
            return null;
        }

        const firstExprStart = Math.min(...exprs.map(e => e.location.start.offset));
        const lastExprEnd = Math.max(...exprs.map(e => e.location.end.offset));
        const pointInsert = oldDirtyStart === oldDirtyEnd;
        if (pointInsert) {
            if (oldDirtyStart < firstExprStart || oldDirtyStart > lastExprEnd) {
                return null;
            }
        } else if (oldDirtyStart < firstExprStart || oldDirtyEnd > lastExprEnd) {
            return null;
        }

        const delta = text.length - oldText.length;
        const children = stmt.children || [];
        let firstDirty = -1;
        let lastDirty = -1;
        for (let i = 0; i < children.length; i++) {
            const start = children[i].location.start.offset;
            const end = children[i].location.end.offset;
            const overlaps = pointInsert
                ? start < oldDirtyStart && end >= oldDirtyStart
                : end > oldDirtyStart && start < oldDirtyEnd;
            if (overlaps) {
                if (firstDirty < 0) firstDirty = i;
                lastDirty = i;
            }
        }
        // Dirty in statement glue between header and exprs, or between exprs.
        if (firstDirty < 0) {
            return null;
        }

        const newChildren: ASTNode[] = [];
        const errors: ParseError[] = [];
        for (let i = 0; i < children.length; i++) {
            if (i < firstDirty) {
                newChildren.push(children[i]);
                continue;
            }
            if (i > lastDirty) {
                newChildren.push(shiftAstNode(children[i], delta, text, prefixLen));
                continue;
            }
            const patched = this.tryPatchExpressionTree(
                children[i],
                text,
                oldText,
                oldDirtyStart,
                oldDirtyEnd,
                prefixLen
            );
            if (!patched) {
                return null;
            }
            newChildren.push(patched.node);
            errors.push(...patched.errors);
        }

        return {
            stmt: {
                ...stmt,
                children: newChildren,
                location: {
                    start: stmt.location.start,
                    end: shiftPosition(stmt.location.end, delta, text, prefixLen)
                }
            },
            errors
        };
    }

    /**
     * Patch an expression AST: reuse clean sibling subtrees, reparse dirty leaves/glue.
     */
    private tryPatchExpressionTree(
        node: ASTNode,
        text: string,
        oldText: string,
        oldDirtyStart: number,
        oldDirtyEnd: number,
        prefixLen: number
    ): { node: ASTNode; errors: ParseError[] } | null {
        if (!isExpressionAstNode(node)) {
            return null;
        }

        const delta = text.length - oldText.length;
        const children = (node.children || []).filter(child => isExpressionAstNode(child));
        // Parenthesized / call nodes may have only expression children already.
        const allChildren = node.children || [];
        if (children.length !== allChildren.length) {
            // Non-expression child (rare): reparse whole node.
            return this.reparseExpressionNode(node, text, oldText, prefixLen);
        }

        if (children.length === 0) {
            return this.reparseExpressionNode(node, text, oldText, prefixLen);
        }

        const pointInsert = oldDirtyStart === oldDirtyEnd;
        let firstDirty = -1;
        let lastDirty = -1;
        for (let i = 0; i < children.length; i++) {
            const start = children[i].location.start.offset;
            const end = children[i].location.end.offset;
            const overlaps = pointInsert
                ? start < oldDirtyStart && end >= oldDirtyStart
                : end > oldDirtyStart && start < oldDirtyEnd;
            if (overlaps) {
                if (firstDirty < 0) firstDirty = i;
                lastDirty = i;
            }
        }

        // Dirty operator / punctuation between children → reparse this node.
        if (firstDirty < 0) {
            return this.reparseExpressionNode(node, text, oldText, prefixLen);
        }

        const newChildren: ASTNode[] = [];
        const errors: ParseError[] = [];
        for (let i = 0; i < children.length; i++) {
            if (i < firstDirty) {
                newChildren.push(children[i]);
                continue;
            }
            if (i > lastDirty) {
                newChildren.push(shiftAstNode(children[i], delta, text, prefixLen));
                continue;
            }
            const patched = this.tryPatchExpressionTree(
                children[i],
                text,
                oldText,
                oldDirtyStart,
                oldDirtyEnd,
                prefixLen
            );
            if (!patched) {
                return null;
            }
            newChildren.push(patched.node);
            errors.push(...patched.errors);
        }

        return {
            node: {
                ...node,
                children: newChildren,
                location: {
                    start: node.location.start,
                    end: shiftPosition(node.location.end, delta, text, prefixLen)
                }
            },
            errors
        };
    }

    /** Reparse a single expression node's source span in the new text. */
    private reparseExpressionNode(
        oldNode: ASTNode,
        text: string,
        oldText: string,
        _prefixLen: number
    ): { node: ASTNode; errors: ParseError[] } | null {
        const delta = text.length - oldText.length;
        // Contained edits keep node.start unchanged (it is at/before the dirty prefix).
        const start = oldNode.location.start.offset;
        const end = oldNode.location.end.offset + delta;
        if (start < 0 || end < start || end > text.length) {
            return null;
        }

        const fragment = text.slice(start, end);
        if (!isBalancedBraces(fragment) || !isBalancedParens(fragment)) {
            return null;
        }

        const parsed = this.parseExpressionText(fragment);
        if (!parsed.expr) {
            return null;
        }
        const base = offsetToLocation(text, start);
        return {
            node: shiftAstNodeAbsolute(parsed.expr, start, base.line, base.column),
            errors: parsed.errors.map(err =>
                shiftParseErrorAbsolute(err, start, base.line, base.column)
            )
        };
    }

    /** Tokenize and parse a stand-alone expression fragment. */
    parseExpressionText(fragment: string, allowTerminator = true): { expr: ASTNode | null; errors: ParseError[] } {
        this.text = fragment;
        this.pos = 0;
        this.line = 1;
        this.column = 1;
        this.tokens = [];
        this.tokenIndex = 0;
        this.errors = [];
        this.atLineStart = true;
        this.parsingMatchGuard = false;
        this.tokenize();
        if (this.currentToken().type === 'EOF') {
            return { expr: null, errors: this.errors };
        }
        const expr = this.parseExpression();
        if (allowTerminator && this.match('PUNCTUATION', ';')) {
            this.consume();
        }
        if (!this.match('EOF')) {
            const unexpected = this.currentToken();
            this.errors.push({ message: `Unexpected token: ${unexpected.value}`, line: unexpected.line, column: unexpected.column, length: unexpected.value.length, severity: 'error' });
        }
        return { expr, errors: this.errors };
    }

    private selectConditionalTokens(): void {
        const macros = new Map<string, string>();
        if (process.platform === 'darwin') macros.set('VJ_MACOS', '1');
        if (process.platform === 'linux') macros.set('VJ_LINUX', '1');
        if (process.platform === 'win32') macros.set('VJ_WINDOWS', '1');
        if (process.arch === 'arm64') macros.set('VJ_AARCH64', '1');
        if (process.arch === 'x64') macros.set('VJ_X86_64', '1');
        const stack: Array<{ parentActive: boolean; branchTaken: boolean; active: boolean }> = [];
        const selected: Token[] = [];
        let active = true;
        for (const token of this.tokens) {
            if (token.type !== 'PREPROCESSOR') {
                if (active || token.type === 'EOF') selected.push(token);
                continue;
            }
            const directive = token.value.match(/^#\s*(\w+)\b\s*(.*)/s);
            if (!directive) continue;
            const [, command, value] = directive;
            if (command === 'if' || command === 'ifdef' || command === 'ifndef') {
                const condition = command === 'if'
                    ? this.evaluatePreprocessorCondition(value, macros)
                    : macros.has(value.trim()) === (command === 'ifdef');
                const branch: { parentActive: boolean; branchTaken: boolean; active: boolean } =
                    { parentActive: active, branchTaken: active && condition,
                    active: active && condition };
                stack.push(branch);
                active = branch.active;
            } else if (command === 'elif' && stack.length) {
                const branch = stack[stack.length - 1];
                branch.active = branch.parentActive && !branch.branchTaken &&
                    this.evaluatePreprocessorCondition(value, macros);
                branch.branchTaken ||= branch.active;
                active = branch.active;
            } else if (command === 'else' && stack.length) {
                const branch = stack[stack.length - 1];
                branch.active = branch.parentActive && !branch.branchTaken;
                branch.branchTaken = true;
                active = branch.active;
            } else if (command === 'endif' && stack.length) {
                stack.pop();
                active = stack.length ? stack[stack.length - 1].active : true;
            } else if (active && command === 'define') {
                const definition = value.match(/^([A-Za-z_]\w*)(?:\s+(.*))?$/);
                if (definition) macros.set(definition[1], definition[2]?.trim() || '1');
                selected.push(token);
            } else if (active && command === 'undef') {
                macros.delete(value.trim());
            } else if (active) {
                selected.push(token);
            }
        }
        this.tokens = selected;
    }

    private evaluatePreprocessorCondition(source: string, macros: Map<string, string>): boolean {
        const parts = source.match(/defined|[A-Za-z_]\w*|\d+|&&|\|\||!|\(|\)/g) || [];
        let index = 0;
        const atom = (): boolean => {
            const token = parts[index++];
            if (token === '!') return !atom();
            if (token === '(') {
                const result = or();
                if (parts[index] === ')') index++;
                return result;
            }
            if (token === 'defined') {
                const paren = parts[index] === '(';
                if (paren) index++;
                const name = parts[index++];
                if (paren && parts[index] === ')') index++;
                return macros.has(name);
            }
            if (!token) return false;
            const value = macros.get(token) || (token === '1' ? '1' : '0');
            return value !== '0' && value !== 'false';
        };
        const and = (): boolean => {
            let result = atom();
            while (parts[index] === '&&') {
                index++;
                const right = atom();
                result = result && right;
            }
            return result;
        };
        const or = (): boolean => {
            let result = and();
            while (parts[index] === '||') {
                index++;
                const right = and();
                result = result || right;
            }
            return result;
        };
        return or();
    }

    private tokenize(): void {
        while (this.pos < this.text.length) {
            this.skipWhitespaceAndComments();
            if (this.pos >= this.text.length) break;

            const startLine = this.line;
            const startColumn = this.column;
            const startOffset = this.pos;
            const atStart = this.atLineStart;

            const ch = this.text[this.pos];

            // Preprocessor directive (# at logical start of line, possibly with leading whitespace)
            if (ch === '#' && atStart) {
                this.tokenizePreprocessorDirective(startLine, startColumn, startOffset);
                this.atLineStart = false;
            }
            // String
            else if (ch === '"' || ch === "'" || ch === '`') {
                this.tokenizeString(ch, startLine, startColumn, startOffset);
                this.atLineStart = false;
            }
            // Number
            else if (/[0-9]/.test(ch)) {
                this.tokenizeNumber(startLine, startColumn, startOffset);
                this.atLineStart = false;
            }
            // Identifier or keyword (supports Unicode)
            else if (/[a-zA-Z_]/.test(ch) || (ch.charCodeAt(0) > 127)) {
                this.tokenizeIdentifier(startLine, startColumn, startOffset);
                this.atLineStart = false;
            }
            // Operators and punctuation
            else {
                this.tokenizeOperator(startLine, startColumn, startOffset);
                this.atLineStart = false;
            }
        }

        // Add EOF token
        this.tokens.push({
            type: 'EOF',
            value: '',
            line: this.line,
            column: this.column,
            offset: this.pos
        });
    }

    private skipWhitespaceAndComments(): void {
        while (this.pos < this.text.length) {
            const ch = this.text[this.pos];

            if (ch === ' ' || ch === '\t' || ch === '\r') {
                this.advance();
            } else if (ch === '\n') {
                this.advance();
                this.line++;
                this.column = 1;
                this.atLineStart = true;
            } else if (ch === '/' && this.text[this.pos + 1] === '/') {
                // Line comment — keep as a token for semantic highlighting.
                const startLine = this.line;
                const startColumn = this.column;
                const startOffset = this.pos;
                let value = '';
                while (this.pos < this.text.length && this.text[this.pos] !== '\n') {
                    value += this.advance();
                }
                this.tokens.push({
                    type: 'COMMENT',
                    value,
                    line: startLine,
                    column: startColumn,
                    offset: startOffset
                });
            } else if (ch === '/' && this.text[this.pos + 1] === '*') {
                // Block comment — keep as a token for semantic highlighting.
                const startLine = this.line;
                const startColumn = this.column;
                const startOffset = this.pos;
                let value = this.advance(); // /
                value += this.advance(); // *
                while (this.pos < this.text.length) {
                    if (
                        this.pos + 1 < this.text.length &&
                        this.text[this.pos] === '*' &&
                        this.text[this.pos + 1] === '/'
                    ) {
                        value += this.advance();
                        value += this.advance();
                        break;
                    }
                    if (this.text[this.pos] === '\n') {
                        value += this.advance();
                        this.line++;
                        this.column = 1;
                    } else {
                        value += this.advance();
                    }
                }
                this.tokens.push({
                    type: 'COMMENT',
                    value,
                    line: startLine,
                    column: startColumn,
                    offset: startOffset
                });
            } else {
                break;
            }
        }
    }

    private advance(): string {
        const ch = this.text[this.pos];
        this.pos++;
        this.column++;
        return ch;
    }

    private tokenizeString(quote: string, line: number, column: number, offset: number): void {
        if (quote === '`') {
            const end = templateEnd(this.text, this.pos);
            const limit = end < 0 ? this.text.length : end;
            let value = '';
            while (this.pos < limit) {
                if (this.text[this.pos] === '\n') { this.line++; this.column = 0; }
                value += this.advance();
            }
            if (end < 0) this.errors.push({ message: 'Unterminated template literal', line, column, severity: 'error' });
            this.tokens.push({ type: 'STRING', value, line, column, offset });
            return;
        }
        let value = this.advance(); // opening quote
        let terminated = false;

        while (this.pos < this.text.length) {
            const ch = this.text[this.pos];

            if (ch === quote) {
                value += this.advance();
                terminated = true;
                break;
            }
            if (ch === '\\') {
                value += this.advance();
                if (this.pos < this.text.length) {
                    value += this.advance();
                }
            } else if (ch === '\n' && quote !== '`') {
                this.errors.push({
                    message: 'Unterminated string literal',
                    line,
                    column,
                    severity: 'error'
                });
                terminated = true;
                break;
            } else {
                if (ch === '\n') {
                    this.line++;
                    this.column = 0;
                }
                value += this.advance();
            }
        }

        if (!terminated) {
            this.errors.push({ message: 'Unterminated string literal', line, column, severity: 'error' });
        }

        this.tokens.push({
            type: 'STRING',
            value,
            line,
            column,
            offset
        });
    }

    private tokenizeNumber(line: number, column: number, offset: number): void {
        const consumeDigits = (pattern: RegExp): boolean => {
            const start = this.pos;
            while (this.pos < this.text.length && pattern.test(this.text[this.pos])) {
                this.advance();
            }
            const digits = this.text.slice(start, this.pos);
            return digits.length > 0 && !digits.startsWith('_') && !digits.endsWith('_') &&
                !digits.includes('__');
        };

        const prefix = this.text.slice(this.pos, this.pos + 2).toLowerCase();
        const radix = {
            '0x': { digits: /[0-9a-fA-F_]/, name: 'hexadecimal' },
            '0b': { digits: /[01_]/, name: 'binary' },
            '0o': { digits: /[0-7_]/, name: 'octal' },
        }[prefix];
        const decimalDigits = /[0-9_]/;
        const isWord = /[a-zA-Z0-9_]/;
        let message: string | undefined;
        if (radix) {
            this.advance();
            this.advance();
            if (!consumeDigits(radix.digits) || isWord.test(this.text[this.pos] ?? '')) {
                message = `Malformed ${radix.name} literal`;
            }
        } else {
            if (!consumeDigits(decimalDigits)) message = 'Malformed numeric separator';
            if (!message && this.text[this.pos] === '.' && /[0-9]/.test(this.text[this.pos + 1] ?? '')) {
                this.advance();
                if (!consumeDigits(decimalDigits)) message = 'Malformed numeric separator';
            }
            if (!message && /[eE]/.test(this.text[this.pos] ?? '')) {
                this.advance();
                if (/[+-]/.test(this.text[this.pos] ?? '')) this.advance();
                if (!consumeDigits(decimalDigits)) message = 'Malformed numeric exponent';
            }
        }

        if (message) {
            while (isWord.test(this.text[this.pos] ?? '')) this.advance();
            this.errors.push({ message, line, column, length: this.pos - offset, severity: 'error' });
        }
        this.tokens.push({ type: 'NUMBER', value: this.text.slice(offset, this.pos), line, column, offset });
    }

    private tokenizeIdentifier(line: number, column: number, offset: number): void {
        let value = '';

        // Read identifier characters (ASCII alphanumeric, underscore, or Unicode)
        while (this.pos < this.text.length) {
            const ch = this.text[this.pos];
            if (/[a-zA-Z0-9_]/.test(ch) || ch.charCodeAt(0) > 127) {
                value += this.advance();
            } else {
                break;
            }
        }

        // Keywords from grammar.md specification v1.2 (+ async/await 2026-07-31)
        const keywords = new Set([
            // Control flow
            'if', 'else', 'elif', 'while', 'for', 'break', 'continue', 'return', 'match', 'defer',
            // Declarations
            'func', 'fn', 'activity', 'effect', 'struct', 'enum', 'impl', 'interface', 'type', 'let', 'const', 'mut',
            // Async (Node-aligned product surface; Closed 2026-07-31)
            'async', 'await',
            // Modifiers and visibility
            'pub', 'static', 'readonly',
            // Literals
            'true', 'false', 'null', 'undefined',
            // Modules
            'import', 'export', 'from', 'as', 'mod', 'use',
            // Error handling
            'try', 'catch', 'finally', 'throw',
            // Operators
            'typeof', 'instanceof', 'new', 'delete', 'operator', 'get', 'set',
            // Special
            // Note: '_' is intentionally NOT a keyword - it's an identifier used as discard pattern
            'comptime', 'macro',
            // Object
            'this', 'super',
            // Loop control
            'in'
        ]);

        const type = keywords.has(value) ? 'KEYWORD' : 'IDENTIFIER';
        this.tokens.push({ type, value, line, column, offset });
    }

    private tokenizePreprocessorDirective(line: number, column: number, offset: number): void {
        const startPos = this.pos;

        // Consume until end of line, handling backslash line continuation
        while (this.pos < this.text.length) {
            if (this.text[this.pos] === '\n') {
                // Check if previous non-whitespace char is backslash (line continuation)
                let lookBack = this.pos - 1;
                while (lookBack > startPos && (this.text[lookBack] === ' ' || this.text[lookBack] === '\t' || this.text[lookBack] === '\r')) {
                    lookBack--;
                }
                if (lookBack >= startPos && this.text[lookBack] === '\\') {
                    // Line continuation: consume the newline and continue
                    this.pos++;
                    this.line++;
                    this.column = 1;
                    continue;
                }
                // Normal end of line
                break;
            }
            this.pos++;
            this.column++;
        }

        const value = this.text.substring(startPos, this.pos);
        this.tokens.push({ type: 'PREPROCESSOR', value, line, column, offset });
    }

    private tokenizeOperator(line: number, column: number, offset: number): void {
        const ch = this.text[this.pos];
        const next = this.pos + 1 < this.text.length ? this.text[this.pos + 1] : '';
        const next2 = this.pos + 2 < this.text.length ? this.text[this.pos + 2] : '';

        // Three character operators
        const threeChar = ch + next + next2;
        if (['===', '!==', '...', '>>>', '<<=', '>>=', '&&=', '||=', '??=', '..='].includes(threeChar)) {
            this.advance(); this.advance(); this.advance();
            this.tokens.push({ type: 'OPERATOR', value: threeChar, line, column, offset });
            return;
        }

        // Two character operators
        const twoChar = ch + next;
        if (['==', '!=', '<=', '>=', '&&', '||', '??', '?.', '?:', '**', '++', '--', '+=', '-=', '*=', '/=',
             '%=', '&=', '|=', '^=', '<<', '>>', '->', '=>', '::', '..'].includes(twoChar)) {
            this.advance(); this.advance();
            this.tokens.push({ type: 'OPERATOR', value: twoChar, line, column, offset });
            return;
        }

        // Single character
        this.advance();
        const punctuation = new Set('(){}[].,;:?@#');
        const type = punctuation.has(ch) ? 'PUNCTUATION' : 'OPERATOR';
        this.tokens.push({ type, value: ch, line, column, offset });
    }

    private parseProgram(): ASTNode {
        const children: ASTNode[] = [];
        const startLine = 1;
        const startColumn = 1;

        while (this.tokenIndex < this.tokens.length && this.currentToken().type !== 'EOF') {
            const stmt = this.parseStatement();
            if (stmt) {
                children.push(stmt);
            }
        }

        return {
            type: 'Program',
            children,
            location: {
                start: { line: startLine, column: startColumn, offset: 0 },
                end: { line: this.line, column: this.column, offset: this.pos }
            }
        };
    }

    private currentToken(): Token {
        return this.peek(0);
    }

    private peek(offset: number = 0): Token {
        let idx = this.tokenIndex;
        let seen = 0;
        while (idx < this.tokens.length) {
            // Comments are trivia for parsing but remain in the token stream
            // for semantic tokens / tooling.
            if (this.tokens[idx].type === 'COMMENT') {
                idx++;
                continue;
            }
            if (seen === offset) {
                return this.tokens[idx];
            }
            seen++;
            idx++;
        }
        return { type: 'EOF', value: '', line: 0, column: 0, offset: 0 };
    }

    private consume(): Token {
        while (
            this.tokenIndex < this.tokens.length &&
            this.tokens[this.tokenIndex].type === 'COMMENT'
        ) {
            this.tokenIndex++;
        }
        if (this.tokenIndex >= this.tokens.length) {
            return { type: 'EOF', value: '', line: this.line, column: this.column, offset: this.pos };
        }
        return this.tokens[this.tokenIndex++];
    }

    private expect(type: string, value?: string): Token {
        const token = this.currentToken();
        if (token.type !== type || (value !== undefined && token.value !== value)) {
            this.errors.push({
                message: `Expected ${value || type}, got '${token.value}'`,
                line: token.line,
                column: token.column,
                length: token.value.length || 1,
                severity: 'error'
            });
        }
        return this.consume();
    }

    private match(type: string, value?: string): boolean {
        const token = this.currentToken();
        return token.type === type && (value === undefined || token.value === value);
    }

    private parseStatement(): ASTNode | null {
        // Skip preprocessor directives in any parsing context
        let skippedPreprocessor = false;
        while (this.currentToken().type === 'PREPROCESSOR') {
            this.tokenIndex++;
            skippedPreprocessor = true;
            if (this.currentToken().type === 'EOF') return null;
        }

        // After skipping preprocessor tokens, if we landed on a closing brace,
        // return null so the enclosing block/struct can handle it
        if (skippedPreprocessor && this.match('PUNCTUATION', '}')) return null;

        const token = this.currentToken();

        // Workflow controls are contextual VJ syntax rather than reserved
        // keywords.  Recognize them before expression-statement parsing so
        // the editor parser follows the native LL(*) grammar.
        if (this.startsWorkflowReduce()) {
            return this.parseWorkflowReduce();
        }
        if (this.startsWorkflowInput()) {
            return this.parseWorkflowInputDeclaration();
        }
        if (this.startsWorkflowOutput()) {
            return this.parseWorkflowSink('output');
        }
        if (this.startsWorkflowArtifact()) {
            return this.parseWorkflowSink('artifact');
        }
        if (this.startsWorkflowPublish()) {
            return this.parseWorkflowPublish();
        }
        if (this.startsWorkflowTarget()) {
            return this.parseWorkflowTarget();
        }
        if (this.startsWorkflowBlock()) {
            return this.parseWorkflowBlock();
        }

        // Empty statement (grammar: empty_stmt = ";")
        if (this.match('PUNCTUATION', ';')) {
            const semi = this.consume();
            return {
                type: 'EmptyStatement',
                location: {
                    start: { line: semi.line, column: semi.column, offset: semi.offset },
                    end: { line: semi.line, column: semi.column + 1, offset: semi.offset + 1 }
                }
            };
        }

        if (this.match('PUNCTUATION', '[')) {
            const pattern = this.parseArrayPattern();
            if (this.match('OPERATOR', '=')) {
                const assignment = this.consume();
                const value = this.parseExpression();
                if (this.match('PUNCTUATION', ';')) this.consume();
                return {
                    type: 'AssignmentExpression',
                    value: assignment.value,
                    children: [pattern, value],
                    location: { start: pattern.location.start, end: value.location.end }
                };
            }
            return pattern;
        }

        // Standalone block statement (block scope)
        if (this.match('PUNCTUATION', '{') && !this.isObjectDestructuringAssignment()) {
            return this.parseBlock();
        }

        if (token.type === 'KEYWORD') {
            switch (token.value) {
                case 'pub':
                    return this.parseWithModifier('pub');
                case 'async':
                    return this.parseAsyncFunctionDeclaration();
                case 'func':
                case 'fn':
                    return this.parseFunctionDeclaration();
                case 'activity':
                    return this.parseActivityDeclaration();
                case 'let':
                case 'const':
                case 'mut':
                    return this.parseVariableDeclaration();
                case 'struct':
                    return this.parseStructDeclaration();
                case 'enum':
                    return this.parseEnumDeclaration();
                case 'impl':
                    return this.parseImplBlock();
                case 'interface':
                    return this.parseInterfaceDeclaration();
                case 'type':
                    return this.parseTypeAlias();
                case 'macro':
                    return this.parseMacroDeclaration();
                case 'comptime':
                    return this.parseComptimeStatement();
                case 'import':
                    return this.parseImport();
                case 'export':
                    return this.parseExport();
                case 'mod':
                    return this.parseModuleDeclaration();
                case 'if':
                    return this.parseIfStatement();
                case 'for':
                    return this.parseForStatement();
                case 'while':
                    return this.parseWhileStatement();
                case 'match':
                    return this.parseMatchExpression();
                case 'defer':
                    return this.parseDeferStatement();
                case 'return':
                    return this.parseReturnStatement();
                case 'try':
                    return this.parseTryStatement();
                case 'throw':
                    return this.parseThrowStatement();
                case 'break':
                    return this.parseBreakStatement();
                case 'continue':
                    return this.parseContinueStatement();
                default:
                    return this.parseExpressionStatement();
            }
        }

        return this.parseExpressionStatement();
    }

    private startsWorkflowBlock(): boolean {
        const token = this.currentToken();
        if (token.type !== 'IDENTIFIER') return false;
        const controls = new Set([
            'parallel', 'race', 'join', 'retry', 'timeout', 'onTimeout',
            'once', 'compensate', 'choose',
            'foreach', 'parallelFor', 'map'
        ]);
        if (!controls.has(token.value)) return false;

        for (let offset = 1; offset <= 64; offset++) {
            const next = this.peek(offset);
            if (next.type === 'EOF' || next.line !== token.line) return false;
            if (next.type === 'PUNCTUATION' && next.value === ':') return true;
        }
        return false;
    }

    private startsWorkflowTarget(): boolean {
        const token = this.currentToken();
        if (token.type !== 'IDENTIFIER') return false;
        return (token.value === 'wait' && this.peek(1).value === 'for') ||
            (token.value === 'cancel' && this.peek(1).type === 'IDENTIFIER');
    }

    private parseWorkflowTarget(): ASTNode {
        const start = this.consume();
        if (start.value === 'wait') this.consume();
        const target = this.parseExpression();
        if (this.match('PUNCTUATION', ';')) this.consume();
        return {
            type: start.value === 'wait' ? 'WorkflowWait' : 'WorkflowCancel',
            children: [target],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: target.location.end
            }
        };
    }

    private startsWorkflowReduce(): boolean {
        const token = this.currentToken();
        if (token.type !== 'IDENTIFIER' || token.value !== 'reduce') return false;
        const collection = this.peek(1);
        const withToken = this.peek(2);
        const reducer = this.peek(3);
        const asToken = this.peek(4);
        const result = this.peek(5);
        return collection.type === 'IDENTIFIER' && reducer.type === 'IDENTIFIER' &&
            result.type === 'IDENTIFIER' &&
            collection.line === token.line && withToken.line === token.line &&
            reducer.line === token.line && asToken.line === token.line &&
            result.line === token.line && withToken.value === 'with' && asToken.value === 'as';
    }

    /**
     * Workflow input is contextual: ordinary VJ identifiers may still be
     * named `input`. Only `input name: Type` owns the workflow declaration
     * form, matching the native parser's lookahead contract.
     */
    private startsWorkflowInput(): boolean {
        const token = this.currentToken();
        return token.type === 'IDENTIFIER' && token.value === 'input' &&
            this.peek(1).type === 'IDENTIFIER' &&
            this.peek(2).type === 'PUNCTUATION' && this.peek(2).value === ':';
    }

    private startsWorkflowOutput(): boolean {
        const token = this.currentToken();
        return token.type === 'IDENTIFIER' && token.value === 'output' &&
            this.peek(1).type === 'IDENTIFIER' &&
            this.peek(2).type === 'KEYWORD' && this.peek(2).value === 'from';
    }

    private startsWorkflowArtifact(): boolean {
        const token = this.currentToken();
        return token.type === 'IDENTIFIER' && token.value === 'artifact' &&
            this.peek(1).type === 'IDENTIFIER' &&
            this.peek(2).type === 'KEYWORD' && this.peek(2).value === 'from';
    }

    private startsWorkflowPublish(): boolean {
        const token = this.currentToken();
        if (token.type !== 'IDENTIFIER' || token.value !== 'publish' ||
            this.peek(1).value === '(') return false;
        let depth = 0;
        for (let offset = 1; offset < 512; offset++) {
            const next = this.peek(offset);
            if (next.type === 'EOF' || next.line !== token.line) return false;
            if (next.type === 'PUNCTUATION' && (next.value === '(' || next.value === '[' || next.value === '{')) {
                depth++;
            } else if (next.type === 'PUNCTUATION' && (next.value === ')' || next.value === ']' || next.value === '}')) {
                depth = Math.max(0, depth - 1);
            } else if (depth === 0 && next.type === 'KEYWORD' && next.value === 'as') {
                return this.peek(offset + 1).type === 'IDENTIFIER';
            } else if (depth === 0 && next.type === 'PUNCTUATION' && next.value === ';') {
                return false;
            }
        }
        return false;
    }

    private parseWorkflowSink(kind: 'output' | 'artifact'): ASTNode {
        const start = this.consume();
        const name = this.expect('IDENTIFIER');
        this.expect('KEYWORD', 'from');
        const value = this.parseExpression();
        if (this.match('PUNCTUATION', ';')) this.consume();
        return {
            type: kind === 'output' ? 'WorkflowOutput' : 'WorkflowArtifact',
            name: name.value,
            workflowSinkName: name.value,
            ...(kind === 'output' ? { isWorkflowOutput: true } : { isWorkflowArtifact: true }),
            children: [value],
            location: { start: { line: start.line, column: start.column, offset: start.offset }, end: value.location.end }
        };
    }

    private parseWorkflowPublish(): ASTNode {
        const start = this.consume();
        const oldSuppress = this.suppressAsCastInWorkflowPublish;
        this.suppressAsCastInWorkflowPublish = true;
        const value = this.parseExpression();
        this.suppressAsCastInWorkflowPublish = oldSuppress;
        this.expect('KEYWORD', 'as');
        const name = this.expect('IDENTIFIER');
        if (this.match('PUNCTUATION', ';')) this.consume();
        return {
            type: 'WorkflowPublish',
            name: name.value,
            workflowSinkName: name.value,
            isWorkflowPublish: true,
            children: [value],
            location: { start: { line: start.line, column: start.column, offset: start.offset }, end: name.line === 0 ? value.location.end : {
                line: name.line, column: name.column + name.value.length, offset: name.offset + name.value.length
            } }
        };
    }

    private parseWorkflowBlock(): ASTNode {
        const header = this.currentToken();
        const headerParts: string[] = [];
        while (!this.match('PUNCTUATION', ':') && !this.match('EOF') &&
               this.currentToken().line === header.line) {
            headerParts.push(this.consume().value);
        }
        this.expect('PUNCTUATION', ':');

        const kind = headerParts.join(' ');
        if (headerParts[0] === 'foreach' || headerParts[0] === 'parallelFor' ||
            headerParts[0] === 'map') {
            return this.parseWorkflowFanoutBlock(header, headerParts, kind);
        }
        if (headerParts[0] === 'choose') {
            const arms: ASTNode[] = [];
            while (!this.match('EOF')) {
                const arm = this.currentToken();
                if (arm.line <= header.line || arm.column <= header.column) break;
                if ((arm.type !== 'IDENTIFIER' && arm.type !== 'KEYWORD') ||
                    (arm.value !== 'when' && arm.value !== 'else')) {
                    this.errors.push({
                        message: "Expected 'when' or terminal 'else' in choose",
                        line: arm.line,
                        column: arm.column,
                        length: Math.max(1, arm.value.length),
                        severity: 'error'
                    });
                    break;
                }
                const armName = this.consume();
                const armChildren: ASTNode[] = [];
                if (armName.value === 'when') {
                    armChildren.push(this.parseExpression());
                }
                this.expect('PUNCTUATION', ':');
                const body = this.parseWorkflowChildren(armName.line, armName.column);
                arms.push({
                    type: 'WorkflowArm',
                    name: armName.value,
                    children: armChildren.concat(body),
                    location: {
                        start: { line: armName.line, column: armName.column, offset: armName.offset },
                        end: body.length > 0 ? body[body.length - 1].location.end : {
                            line: armName.line,
                            column: armName.column + armName.value.length,
                            offset: armName.offset + armName.value.length
                        }
                    }
                });
            }
            return {
                type: 'WorkflowBlock',
                name: 'choose',
                value: kind,
                children: arms,
                location: {
                    start: { line: header.line, column: header.column, offset: header.offset },
                    end: arms.length > 0 ? arms[arms.length - 1].location.end :
                        { line: header.line, column: header.column + header.value.length, offset: header.offset + header.value.length }
                }
            };
        }

        return this.parseWorkflowControlBody(header, headerParts, kind);
    }

    private parseWorkflowFanoutBlock(header: Token, headerParts: string[], kind: string): ASTNode {
        const control = headerParts[0];
        const isParallel = control === 'parallelFor';
        const isMap = control === 'map';
        const expectedLength = isMap ? 6 : (isParallel ? 6 : 4);
        const hasLimit = isMap && headerParts.length === 8;
        const validShape = (headerParts.length === expectedLength || hasLimit) &&
            headerParts[2] === 'in' &&
            (isMap ? headerParts[4] === 'as' : true) &&
            (!isParallel || headerParts[4] === 'limit') &&
            (!hasLimit || headerParts[6] === 'limit');
        if (!validShape) {
            this.errors.push({
                message: `Invalid ${control} workflow header`,
                line: header.line,
                column: header.column,
                length: Math.max(1, control.length),
                severity: 'error'
            });
        }
        let limit: number | undefined;
        const limitIndex = isMap ? 6 : 4;
        if (headerParts.length > limitIndex && headerParts[limitIndex] === 'limit') {
            const parsed = Number(headerParts[limitIndex + 1]);
            if (!Number.isInteger(parsed) || parsed <= 0) {
                this.errors.push({
                    message: `${control} requires a positive limit`,
                    line: header.line,
                    column: header.column,
                    length: Math.max(1, control.length),
                    severity: 'error'
                });
            } else {
                limit = parsed;
            }
        } else if (isParallel) {
            this.errors.push({
                message: 'parallelFor requires an explicit positive limit',
                line: header.line,
                column: header.column,
                length: control.length,
                severity: 'error'
            });
        }
        const children = this.parseWorkflowChildren(header.line, header.column);
        const end = children.length > 0 ? children[children.length - 1].location.end :
            { line: header.line, column: header.column + header.value.length, offset: header.offset + header.value.length };
        return {
            type: 'WorkflowBlock',
            name: control,
            value: kind,
            workflowItemName: headerParts[1],
            workflowCollectionName: headerParts[3],
            workflowResultName: isMap ? headerParts[5] : undefined,
            workflowLimit: limit,
            workflowParallel: isParallel,
            children,
            location: { start: { line: header.line, column: header.column, offset: header.offset }, end }
        };
    }

    private parseWorkflowReduce(): ASTNode {
        const header = this.currentToken();
        this.consume();
        const collection = this.consume();
        this.consume();
        const reducer = this.consume();
        this.consume();
        const result = this.consume();
        return {
            type: 'WorkflowBlock',
            name: 'reduce',
            value: 'reduce',
            workflowCollectionName: collection.value,
            workflowReducerName: reducer.value,
            workflowResultName: result.value,
            location: {
                start: { line: header.line, column: header.column, offset: header.offset },
                end: { line: result.line, column: result.column + result.value.length,
                    offset: result.offset + result.value.length }
            }
        };
    }

    private parseWorkflowControlBody(header: Token, headerParts: string[], kind: string): ASTNode {
        const children: ASTNode[] = [];
        children.push(...this.parseWorkflowChildren(header.line, header.column));

        const end = children.length > 0
            ? children[children.length - 1].location.end
            : { line: header.line, column: header.column + header.value.length, offset: header.offset + header.value.length };
        return {
            type: 'WorkflowBlock',
            name: headerParts[0],
            value: kind,
            children,
            location: {
                start: { line: header.line, column: header.column, offset: header.offset },
                end
            }
        };
    }

    private parseWorkflowChildren(headerLine: number, headerColumn: number): ASTNode[] {
        const children: ASTNode[] = [];
        while (!this.match('EOF')) {
            const next = this.currentToken();
            if (next.line <= headerLine || next.column <= headerColumn) break;
            const child = this.parseStatement();
            if (child) {
                children.push(child);
            } else if (this.currentToken() === next) {
                this.consume();
            }
        }
        return children;
    }

    private parseWithModifier(modifier: string): ASTNode {
        const modStart = this.currentToken();
        this.consume(); // consume the modifier

        // Collect additional modifiers
        const modifiers: string[] = [modifier];
        while (this.match('KEYWORD', 'pub') ||
               this.match('KEYWORD', 'static') || this.match('KEYWORD', 'override') ||
               this.match('KEYWORD', 'readonly') || this.match('KEYWORD', 'async')) {
            modifiers.push(this.consume().value);
        }

        // Parse the declaration that follows
        const token = this.currentToken();
        let node: ASTNode | null = null;

        if (this.match('KEYWORD', 'func') || this.match('KEYWORD', 'fn')) {
            node = this.parseFunctionDeclaration();
            if (modifiers.length > 0) {
                node.modifiers = [...modifiers, ...(node.modifiers || [])];
            }
        } else if (this.match('KEYWORD', 'struct')) {
            node = this.parseStructDeclaration();
        } else if (this.match('KEYWORD', 'enum')) {
            node = this.parseEnumDeclaration();
        } else if (this.match('KEYWORD', 'interface')) {
            node = this.parseInterfaceDeclaration();
        } else if (this.match('KEYWORD', 'let') || this.match('KEYWORD', 'const')) {
            node = this.parseVariableDeclaration();
        } else if (this.match('KEYWORD', 'type')) {
            node = this.parseTypeAlias();
        } else if (this.match('KEYWORD', 'mod')) {
            node = this.parseModuleDeclaration();
        } else if (this.match('IDENTIFIER')) {
            const fieldName = this.consume();
            this.expect('PUNCTUATION', ':');
            const fieldType = this.parseType();

            if (this.match('OPERATOR', '=')) {
                this.consume();
                this.parseExpression();
            }

            if (this.match('PUNCTUATION', ';') || this.match('PUNCTUATION', ',')) {
                this.consume();
            }

            node = {
                type: 'StructField',
                name: fieldName.value,
                dataType: fieldType,
                location: {
                    start: { line: fieldName.line, column: fieldName.column, offset: fieldName.offset },
                    end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                }
            };
        } else {
            node = this.parseExpressionStatement();
        }

        if (node) {
            node.modifiers = modifiers;
            node.location.start = {
                line: modStart.line,
                column: modStart.column,
                offset: modStart.offset
            };
        }
        return node!;
    }

    private parseMatchExpression(): ASTNode {
        const start = this.consume(); // match
        const subject = this.parseExpression();

        this.expect('PUNCTUATION', '{');

        const arms: ASTNode[] = [];
        while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
            // Skip preprocessor directives
            if (this.currentToken().type === 'PREPROCESSOR') {
                this.tokenIndex++;
                continue;
            }
            // Parse match pattern (NOT a lambda even if followed by =>)
            const pattern = this.parseMatchPattern();
            this.expect('OPERATOR', '=>');

            // Check if body is a block statement or an expression
            // If it starts with {, it's a block statement, not an object literal
            let body: ASTNode;
            if (this.match('PUNCTUATION', '{')) {
                body = this.parseBlock();
            } else {
                body = this.parseExpression();
            }

            arms.push({
                type: 'MatchArm',
                children: [pattern, body],
                location: {
                    start: pattern.location.start,
                    end: body.location.end
                }
            });

            if (this.match('PUNCTUATION', ',')) {
                this.consume();
            }
        }

        const end = this.expect('PUNCTUATION', '}');

        return {
            type: 'MatchExpression',
            children: [subject, ...arms],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: end.line, column: end.column, offset: end.offset + 1 }
            }
        };
    }

    /**
     * Parse a match pattern - handles identifiers, literals, wildcards (_)
     * without treating them as lambdas
     */
    private parseMatchPattern(): ASTNode {
        // Parse the first (primary) pattern
        const firstPattern = this.parseMatchPatternPrimary();

        // Check for or-pattern: pattern | pattern | pattern
        let pattern = firstPattern;
        if (this.match('OPERATOR', '|')) {
            const patterns: ASTNode[] = [firstPattern];

            while (this.match('OPERATOR', '|')) {
                this.consume(); // consume |
                patterns.push(this.parseMatchPatternPrimary());
            }

            pattern = {
                type: 'OrPattern',
                children: patterns,
                location: {
                    start: firstPattern.location.start,
                    end: patterns[patterns.length - 1].location.end
                }
            };
        }

        // Check for guard: pattern if condition
        if (this.match('KEYWORD', 'if')) {
            this.consume(); // consume 'if'
            const previousParsingMatchGuard = this.parsingMatchGuard;
            this.parsingMatchGuard = true;
            let condition: ASTNode;
            try {
                condition = this.parseExpression();
            } finally {
                this.parsingMatchGuard = previousParsingMatchGuard;
            }

            return {
                type: 'GuardPattern',
                children: [pattern, condition],
                location: {
                    start: pattern.location.start,
                    end: condition.location.end
                }
            };
        }

        return pattern;
    }

    /**
     * Parse a primary match pattern (single pattern, not or-pattern)
     */
    private parseMatchPatternPrimary(): ASTNode {
        const token = this.currentToken();

        // Number literal pattern (or start of range pattern)
        if (token.type === 'NUMBER') {
            const startToken = this.consume();
            const startNode: ASTNode = {
                type: 'NumberLiteral',
                value: parseFloat(startToken.value.replace(/_/g, '')),
                raw: startToken.value,
                location: {
                    start: { line: startToken.line, column: startToken.column, offset: startToken.offset },
                    end: { line: startToken.line, column: startToken.column + startToken.value.length, offset: startToken.offset + startToken.value.length }
                }
            };

            // Check for range pattern: 1..10, 1..=10, or 1..=upper
            if (this.match('OPERATOR', '..') || this.match('OPERATOR', '..=')) {
                const opToken = this.consume();
                const isInclusive = opToken.value === '..=';
                const endNode = this.parseMatchPatternPrimary();
                return {
                    type: 'RangePattern',
                    value: isInclusive ? '..=' : '..',
                    children: [startNode, endNode],
                    location: {
                        start: startNode.location.start,
                        end: endNode.location.end
                    }
                };
            }

            return startNode;
        }

        // String literal pattern
        if (token.type === 'STRING') {
            this.consume();
            return {
                type: 'StringLiteral',
                value: token.value.slice(1, -1),
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + token.value.length, offset: token.offset + token.value.length }
                }
            };
        }

        // Boolean literal pattern
        if (token.type === 'KEYWORD' && (token.value === 'true' || token.value === 'false')) {
            this.consume();
            return {
                type: 'BooleanLiteral',
                value: token.value === 'true',
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + token.value.length, offset: token.offset + token.value.length }
                }
            };
        }

        // Null pattern
        if (token.type === 'KEYWORD' && (token.value === 'null' || token.value === 'undefined')) {
            this.consume();
            return {
                type: 'NullLiteral',
                value: null,
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + token.value.length, offset: token.offset + token.value.length }
                }
            };
        }

        // Wildcard pattern (_) - underscore is an identifier used as discard pattern
        if (token.type === 'IDENTIFIER' && token.value === '_') {
            this.consume();
            return {
                type: 'Wildcard',
                name: '_',
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + 1, offset: token.offset + 1 }
                }
            };
        }

        // Enum pattern with :: (e.g., Color::Red)
        if (token.type === 'IDENTIFIER') {
            const start = this.consume();
            let fullName = start.value;

            // Check for :: or . separator (enum variant) - :: is tokenized as single operator
            while (this.match('OPERATOR', '::') || this.match('OPERATOR', '.') || this.match('PUNCTUATION', '.')) {
                const sep = this.consume(); // consume :: or .
                fullName += sep.value;
                if (this.match('IDENTIFIER')) {
                    fullName += this.consume().value;
                }
            }

            // Check for struct pattern: TypeName { ... }
            if (this.match('PUNCTUATION', '{')) {
                return this.parseStructPattern(fullName, start);
            }

            // Check for tuple/constructor pattern: TypeName(a, b, c)
            if (this.match('PUNCTUATION', '(')) {
                this.consume(); // (
                const elements: ASTNode[] = [];
                while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
                    const before = this.tokenIndex;
                    elements.push(this.parseMatchPattern());
                    if (this.tokenIndex === before) {
                        const stuck = this.currentToken();
                        this.errors.push({
                            message: `Unexpected token '${stuck.value}' in constructor pattern`,
                            line: stuck.line,
                            column: stuck.column,
                            length: stuck.value.length || 1,
                            severity: 'error'
                        });
                        this.consume();
                        continue;
                    }
                    if (this.match('PUNCTUATION', ',')) {
                        this.consume();
                    } else {
                        break;
                    }
                }
                const closeParen = this.expect('PUNCTUATION', ')');
                return {
                    type: 'ConstructorPattern',
                    name: fullName,
                    isTypePattern: !fullName.includes('::') && !fullName.includes('.'),
                    children: elements,
                    location: {
                        start: { line: start.line, column: start.column, offset: start.offset },
                        end: { line: closeParen.line, column: closeParen.column + 1, offset: closeParen.offset + 1 }
                    }
                };
            }

            const startNode: ASTNode = {
                type: 'Identifier',
                name: fullName,
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: {
                        line: start.line,
                        column: start.column + fullName.length,
                        offset: start.offset + fullName.length
                    }
                }
            };

            // Identifier range pattern: lower..=6 / start..end
            if (this.match('OPERATOR', '..') || this.match('OPERATOR', '..=')) {
                const opToken = this.consume();
                const isInclusive = opToken.value === '..=';
                const endNode = this.parseMatchPatternPrimary();
                return {
                    type: 'RangePattern',
                    value: isInclusive ? '..=' : '..',
                    children: [startNode, endNode],
                    location: {
                        start: startNode.location.start,
                        end: endNode.location.end
                    }
                };
            }

            return startNode;
        }

        // Array pattern [...]
        if (this.match('PUNCTUATION', '[')) {
            return this.parseArrayPattern();
        }

        // Tuple pattern: (left, right) or (single,).
        if (this.match('PUNCTUATION', '(')) {
            const start = this.consume();
            const elements: ASTNode[] = [];
            while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
                elements.push(this.parseMatchPattern());
                if (this.match('PUNCTUATION', ',')) this.consume();
                else break;
            }
            const end = this.expect('PUNCTUATION', ')');
            return {
                type: 'TuplePattern',
                children: elements,
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
                }
            };
        }

        // Object/Struct pattern without type name: { x, y }
        if (this.match('PUNCTUATION', '{')) {
            return this.parseStructPattern(undefined, token);
        }

        // Fallback to regular expression parsing for complex patterns
        return this.parseExpression();
    }

    /**
     * Parse array pattern: [a, b, c] or [first, ...rest]
     */
    private parseArrayPattern(): ASTNode {
        const start = this.expect('PUNCTUATION', '[');
        const elements: ASTNode[] = [];

        while (!this.match('PUNCTUATION', ']') && !this.match('EOF')) {
            // Check for rest pattern ...identifier
            if (this.match('OPERATOR', '...')) {
                const dotToken = this.consume();
                if (this.match('IDENTIFIER')) {
                    const idToken = this.consume();
                    elements.push({
                        type: 'RestPattern',
                        name: idToken.value,
                        location: {
                            start: { line: dotToken.line, column: dotToken.column, offset: dotToken.offset },
                            end: { line: idToken.line, column: idToken.column + idToken.value.length, offset: idToken.offset + idToken.value.length }
                        }
                    });
                } else {
                    this.errors.push({
                        message: "Expected identifier after '...' in array pattern",
                        line: dotToken.line,
                        column: dotToken.column,
                        length: 3,
                        severity: 'error'
                    });
                }
                // Rest should be last; if more elements follow, keep parsing with progress.
                if (this.match('PUNCTUATION', ',')) {
                    this.errors.push({
                        message: "Rest pattern '...' must be the last array pattern element",
                        line: dotToken.line,
                        column: dotToken.column,
                        length: 3,
                        severity: 'error'
                    });
                    this.consume();
                    continue;
                }
                break;
            } else {
                const before = this.tokenIndex;
                elements.push(this.parseMatchPattern());
                if (this.tokenIndex === before) {
                    const stuck = this.currentToken();
                    this.errors.push({
                        message: `Unexpected token '${stuck.value}' in array pattern`,
                        line: stuck.line,
                        column: stuck.column,
                        length: stuck.value.length || 1,
                        severity: 'error'
                    });
                    this.consume();
                    continue;
                }
            }

            if (this.match('PUNCTUATION', ',')) {
                this.consume();
            } else {
                break;
            }
        }

        const end = this.expect('PUNCTUATION', ']');

        return {
            type: 'ArrayExpression',
            children: elements,
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
            }
        };
    }

    /**
     * Parse struct pattern: Point { x, y } or Point { x: a, y: b } or { x, y }
     */
    private parseStructPattern(typeName: string | undefined, startToken: Token): ASTNode {
        const openBrace = this.expect('PUNCTUATION', '{');
        const properties: ASTNode[] = [];

        while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
            // Struct rest: .. or ...rest
            if (this.match('OPERATOR', '..') || this.match('OPERATOR', '...')) {
                const restTok = this.consume();
                let endLine = restTok.line;
                let endColumn = restTok.column + restTok.value.length;
                let endOffset = restTok.offset + restTok.value.length;
                let restName = restTok.value;
                if (this.match('IDENTIFIER')) {
                    const idTok = this.consume();
                    restName = idTok.value;
                    endLine = idTok.line;
                    endColumn = idTok.column + idTok.value.length;
                    endOffset = idTok.offset + idTok.value.length;
                }
                properties.push({
                    type: 'RestPattern',
                    name: restName,
                    location: {
                        start: { line: restTok.line, column: restTok.column, offset: restTok.offset },
                        end: { line: endLine, column: endColumn, offset: endOffset }
                    }
                });
                if (this.match('PUNCTUATION', ',')) {
                    this.consume();
                }
                break;
            }

            if (this.match('IDENTIFIER')) {
                const key = this.consume();

                // Check for explicit binding: x: a
                if (this.match('PUNCTUATION', ':')) {
                    this.consume(); // consume :
                    const value = this.parseMatchPattern();
                    properties.push({
                        type: 'Property',
                        name: key.value,
                        children: [
                            {
                                type: 'Identifier',
                                name: key.value,
                                location: {
                                    start: { line: key.line, column: key.column, offset: key.offset },
                                    end: { line: key.line, column: key.column + key.value.length, offset: key.offset + key.value.length }
                                }
                            },
                            value
                        ],
                        location: {
                            start: { line: key.line, column: key.column, offset: key.offset },
                            end: value.location.end
                        }
                    });
                } else {
                    // Shorthand: x is equivalent to x: x
                    properties.push({
                        type: 'Property',
                        name: key.value,
                        children: [
                            {
                                type: 'Identifier',
                                name: key.value,
                                location: {
                                    start: { line: key.line, column: key.column, offset: key.offset },
                                    end: { line: key.line, column: key.column + key.value.length, offset: key.offset + key.value.length }
                                }
                            },
                            {
                                type: 'Identifier',
                                name: key.value,
                                location: {
                                    start: { line: key.line, column: key.column, offset: key.offset },
                                    end: { line: key.line, column: key.column + key.value.length, offset: key.offset + key.value.length }
                                }
                            }
                        ],
                        location: {
                            start: { line: key.line, column: key.column, offset: key.offset },
                            end: { line: key.line, column: key.column + key.value.length, offset: key.offset + key.value.length }
                        }
                    });
                }
            } else {
                // Force progress on unexpected tokens (previously infinite-looped on `..` / `]`).
                const unexpected = this.currentToken();
                this.errors.push({
                    message: `Unexpected token '${unexpected.value}' in struct pattern`,
                    line: unexpected.line,
                    column: unexpected.column,
                    length: unexpected.value.length || 1,
                    severity: 'error'
                });
                this.consume();
                continue;
            }

            if (this.match('PUNCTUATION', ',')) {
                this.consume();
            } else {
                break;
            }
        }

        const closeBrace = this.expect('PUNCTUATION', '}');

        const node: ASTNode = {
            type: typeName ? 'StructExpression' : 'ObjectExpression',
            children: properties,
            location: {
                start: { line: startToken.line, column: startToken.column, offset: startToken.offset },
                end: { line: closeBrace.line, column: closeBrace.column + 1, offset: closeBrace.offset + 1 }
            }
        };

        if (typeName) {
            node.name = typeName;
        }

        return node;
    }

    /** async func|fn ... — product Node-aligned async declaration. */
    private parseAsyncFunctionDeclaration(): ASTNode {
        const asyncTok = this.consume(); // async
        if (!this.match('KEYWORD', 'func') && !this.match('KEYWORD', 'fn')) {
            this.errors.push({
                message: "Expected 'func' or 'fn' after 'async'",
                line: asyncTok.line,
                column: asyncTok.column,
                length: asyncTok.value.length,
                severity: 'error'
            });
            return {
                type: 'FunctionDeclaration',
                name: '',
                modifiers: ['async'],
                children: [],
                location: {
                    start: { line: asyncTok.line, column: asyncTok.column, offset: asyncTok.offset },
                    end: { line: asyncTok.line, column: asyncTok.column + 5, offset: asyncTok.offset + 5 }
                }
            };
        }
        const node = this.parseFunctionDeclaration();
        node.modifiers = [...(node.modifiers || []), 'async'];
        return node;
    }

    private isIdentifierLike(): boolean {
        const token = this.currentToken();
        return token.type === 'IDENTIFIER' ||
            (token.type === 'KEYWORD' && ['new', 'get', 'set', 'delete', 'type'].includes(token.value));
    }

    private parseIdentifierLike(): Token {
        if (this.isIdentifierLike()) return this.consume();
        return this.expect('IDENTIFIER');
    }

    private parseCallableName(): Token {
        return this.match('KEYWORD', 'use') ? this.consume() : this.parseIdentifierLike();
    }

    private parseMemberName(): Token {
        return this.match('KEYWORD', 'try') ? this.consume() : this.parseCallableName();
    }

    private parseFunctionDeclaration(): ASTNode {
        const start = this.currentToken();
        const originalKeyword = start.value; // Store 'func' or 'fn'
        this.consume(); // func/fn

        let name;
        if (this.match('KEYWORD', 'operator')) {
            const operatorKeyword = this.consume();
            const operator = this.consume();
            let operatorName = operator.value;
            if (operator.value === '[' && this.match('PUNCTUATION', ']')) {
                this.consume();
                operatorName = '[]';
            } else if (operator.type !== 'OPERATOR') {
                this.errors.push({
                    message: `Expected operator token after 'operator', got '${operator.value}'`,
                    line: operator.line,
                    column: operator.column,
                    length: operator.value.length || 1,
                    severity: 'error'
                });
            }
            name = {
                type: 'IDENTIFIER',
                value: `operator${operatorName}`,
                line: operatorKeyword.line,
                column: operatorKeyword.column,
                offset: operatorKeyword.offset
            };
        } else {
            name = this.parseCallableName();
        }

        // Parse optional generic type parameters: func name<T, U>(...)
        let typeParams: string[] = [];
        if (this.match('OPERATOR', '<')) {
            typeParams = this.parseTypeParameters();
        }

        this.expect('PUNCTUATION', '(');

        const params: ASTNode[] = [];
        let paramsValid = true;
        while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
            const param = this.parseParameter(true);
            if (!param) {
                paramsValid = false;
            } else {
                params.push(param);
            }
            if (this.match('PUNCTUATION', ',')) {
                this.consume();
            } else if (!this.match('PUNCTUATION', ')')) {
                break;
            }
        }
        this.expect('PUNCTUATION', ')');

        let returnType: string | undefined;
        if (this.match('OPERATOR', '->') || this.match('PUNCTUATION', ':')) {
            this.consume();
            returnType = this.parseType();
        }

        const body = this.parseBlock();

        // Combine generic params with return type
        const fullType = typeParams.length > 0
            ? `<${typeParams.join(', ')}>${returnType ? ' ' + returnType : ''}`
            : returnType;

        // Keyword-as-parameter-name failures match native LL(*): do not keep a
        // callable declaration surface for the broken parameter list.
        if (!paramsValid) {
            return {
                type: 'Error',
                name: name.value,
                location: {
                    start: { line: name.line, column: name.column, offset: name.offset },
                    end: body.location.end
                }
            };
        }

        return {
            type: 'FunctionDeclaration',
            name: name.value,
            originalKeyword: originalKeyword, // Store the original keyword
            dataType: fullType,
            returnType,
            children: [...params, body],
            location: {
                start: { line: name.line, column: name.column, offset: name.offset },
                end: body.location.end
            }
        };
    }

    /**
     * Parse the native Activity declaration surface. Activity calls remain
     * ordinary CallExpression nodes; this declaration only owns identity,
     * signature, effect, and optional local body metadata.
     */
    private parseActivityDeclaration(): ASTNode {
        const start = this.consume(); // activity
        const firstName = this.expect('IDENTIFIER');
        let name = firstName.value;
        while (this.match('PUNCTUATION', '.') || this.match('OPERATOR', '.')) {
            this.consume();
            const segment = this.expect('IDENTIFIER');
            name += `.${segment.value}`;
        }

        this.expect('PUNCTUATION', '(');
        const params: ASTNode[] = [];
        let paramsValid = true;
        while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
            const param = this.parseParameter(true);
            if (param) params.push(param);
            else paramsValid = false;
            if (this.match('PUNCTUATION', ',')) this.consume();
            else if (!this.match('PUNCTUATION', ')')) break;
        }
        this.expect('PUNCTUATION', ')');

        let returnType: string | undefined;
        if (this.match('OPERATOR', '->') || this.match('PUNCTUATION', ':')) {
            this.consume();
            returnType = this.parseType();
        }

        this.expect('KEYWORD', 'effect');
        const effect = this.match('IDENTIFIER') || this.match('KEYWORD')
            ? this.consume()
            : this.expect('IDENTIFIER');

        const children = [...params];
        let end = effect;
        if (this.match('PUNCTUATION', ';')) {
            end = this.consume();
        } else if (this.match('PUNCTUATION', '{')) {
            const body = this.parseBlock();
            children.push(body);
            end = {
                type: 'PUNCTUATION',
                value: '}',
                line: body.location.end.line,
                column: body.location.end.column - 1,
                offset: body.location.end.offset - 1
            };
        } else {
            const token = this.currentToken();
            this.errors.push({
                message: "Expected ';' or Activity body after effect",
                line: token.line,
                column: token.column,
                length: token.value.length || 1,
                severity: 'error'
            });
        }

        if (!paramsValid) {
            return {
                type: 'Error',
                name,
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
                }
            };
        }
        return {
            type: 'FunctionDeclaration',
            name,
            originalKeyword: 'activity',
            dataType: returnType,
            isActivity: true,
            activityEffect: effect.value,
            children,
            location: {
                start: { line: firstName.line, column: firstName.column, offset: firstName.offset },
                end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
            }
        };
    }

    private parseParameter(requireType = false): ASTNode | null {
        // Optional mutability: mut self / mut name: Type
        let mutable = false;
        let startTok = this.currentToken();
        if (this.match('KEYWORD', 'mut')) {
            startTok = this.consume();
            mutable = true;
        }

        // Match native llstar_identifier_like_token for parameter names.
        if (!this.isIdentifierLike()) {
            const token = this.currentToken();
            this.errors.push({
                message: 'Expected parameter name',
                line: token.line,
                column: token.column,
                length: token.value.length || 1,
                severity: 'error'
            });
            if (token.type !== 'EOF' &&
                !(token.type === 'PUNCTUATION' && (token.value === ')' || token.value === ','))) {
                this.consume();
            }
            if (this.match('PUNCTUATION', ':')) {
                this.consume();
                this.parseType();
                if (this.match('OPERATOR', '...')) {
                    this.consume();
                }
            }
            if (this.match('OPERATOR', '=')) {
                this.consume();
                this.parseExpression();
            }
            return null;
        }
        const name = this.consume();
        let type: string | undefined;

        if (this.match('PUNCTUATION', ':')) {
            this.consume();
            type = this.parseType();
            if (this.match('OPERATOR', '...')) {
                type += this.consume().value;
            }
        } else if (requireType) {
            // Match native LL(*) / grammar: method and function parameters use
            // `name: Type`. Bare `self` is not sugar; lambdas keep optional types.
            this.errors.push({
                message: "Expected ':' after parameter name",
                line: name.line,
                column: name.column,
                length: name.value.length || 1,
                severity: 'error'
            });
        }

        let defaultValue: string | undefined;
        let defaultExpr: ASTNode | undefined;
        if (this.match('OPERATOR', '=')) {
            this.consume();
            const exprStartTok = this.currentToken();
            defaultExpr = this.parseExpression();
            if (defaultExpr?.location) {
                defaultValue = this.text
                    .slice(exprStartTok.offset, defaultExpr.location.end.offset)
                    .trim();
            }
        }

        return {
            type: 'Parameter',
            name: name.value,
            dataType: type,
            /** Default argument source text when the parameter has `= expr`. */
            value: defaultValue,
            modifiers: mutable ? ['mut'] : undefined,
            children: defaultExpr ? [defaultExpr] : undefined,
            location: {
                start: { line: startTok.line, column: startTok.column, offset: startTok.offset },
                end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
            }
        };
    }

    private parseType(): string {
        let type = '';
        let prefix = '';

        // Reference and pointer types have distinct canonical prefixes.
        if (this.match('OPERATOR', '&')) {
            this.consume();
            prefix = '&';
        }

        // Pointer type: *T
        else if (this.match('OPERATOR', '*')) {
            this.consume();
            prefix = '*';
        }

        // Slice/Array type with prefix bracket syntax: [type] or [type; N]
        if (this.match('PUNCTUATION', '[')) {
            this.consume();
            if (this.match('PUNCTUATION', ']')) {
                const emptyArray = this.consume();
                const elementType = this.parseType();
                this.errors.push({
                    message: 'Prefix []T array types are not supported; use [T]',
                    line: emptyArray.line,
                    column: emptyArray.column,
                    length: 2,
                    severity: 'error'
                });
                type = '[]' + elementType;
            } else {
                // [type] or [type; N] syntax
                const elementType = this.parseType();
                if (this.match('PUNCTUATION', ';')) {
                    // [type; N] fixed-size array
                    this.consume();
                    const size = this.expect('NUMBER').value;
                    this.expect('PUNCTUATION', ']');
                    type = `[${elementType}; ${size}]`;
                } else {
                    this.expect('PUNCTUATION', ']');
                    type = `[${elementType}]`;
                }
            }
        }

        // Map type: {K: V}
        else if (this.match('PUNCTUATION', '{')) {
            const mapStart = this.currentToken();
            this.consume();
            const keyType = this.parseType();
            this.expect('PUNCTUATION', ':');
            const valueType = this.parseType();
            this.expect('PUNCTUATION', '}');
            this.errors.push({
                message: 'Map type syntax is reserved; use a public collection type',
                line: mapStart.line,
                column: mapStart.column,
                length: 1,
                severity: 'error'
            });
            type = `{${keyType}: ${valueType}}`;
        }
        // Parenthesized type group, for example TypeBox<(*int)?>.
        else if (this.match('PUNCTUATION', '(')) {
            this.consume();
            type = '(' + this.parseType();
            this.expect('PUNCTUATION', ')');
            type += ')';
        }
        // Function type: func(T, U) -> R
        else if (this.match('KEYWORD', 'func') || this.match('KEYWORD', 'fn')) {
            this.consume();
            type = 'func';

            if (!this.match('PUNCTUATION', '(')) {
                const token = this.currentToken();
                this.errors.push({ message: "Expected '(' after function type",
                    line: token.line, column: token.column, length: token.value.length || 1, severity: 'error' });
            } else {
                this.consume();
                type += '(';
                let first = true;
                while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
                    if (!first) type += ', ';
                    first = false;
                    if (this.isIdentifierLike() && this.peek(1).value === ':') {
                        type += this.consume().value + ': ';
                        this.consume();
                    }
                    type += this.parseType();
                    if (this.match('OPERATOR', '...')) {
                        type += this.consume().value;
                    }
                    if (this.match('PUNCTUATION', ',')) {
                        this.consume();
                    }
                }
                this.expect('PUNCTUATION', ')');
                type += ')';
            }

            if (this.match('OPERATOR', '->')) {
                this.consume();
                type += ' -> ' + this.parseType();
            }
        }
        // Regular type or identifier
        else if (this.isIdentifierLike() || this.match('KEYWORD', 'null')) {
            type = this.consume().value;
        } else {
            const token = this.currentToken();
            this.errors.push({ message: `Expected type name, got '${token.value}'`,
                line: token.line, column: token.column, length: token.value.length || 1, severity: 'error' });
            if (token.type !== 'EOF') this.consume();
        }

        // Qualified type names are valid VJ types, for example
        // `blogViewSupport.TemplateRenderResult`. Keep parsing the path before
        // considering generic, optional, or union suffixes.
        while (this.match('PUNCTUATION', '.') || this.match('OPERATOR', '.') || this.match('OPERATOR', '::')) {
            const separator = this.consume().value;
            const segment = this.parseIdentifierLike();
            type += separator + segment.value;
        }

        // Generic types
        if (this.match('OPERATOR', '<')) {
            type += this.consume().value;
            type += this.parseType();
            while (this.match('PUNCTUATION', ',')) {
                type += this.consume().value + ' ';
                type += this.parseType();
            }
            // Handle >> and >>= tokens that are actually two/three > tokens in generic context
            type += this.consumeClosingAngleBracket();
        }

        // Array type
        if (this.match('PUNCTUATION', '[')) {
            const arrayStart = this.consume();
            if (this.match('PUNCTUATION', ']')) {
                const close = this.consume();
                this.errors.push({
                    message: 'Postfix T[] array types are not supported; use [T]',
                    line: arrayStart.line,
                    column: arrayStart.column,
                    length: close.offset + 1 - arrayStart.offset,
                    severity: 'error'
                });
            } else {
                this.expect('PUNCTUATION', ']');
            }
        }

        // Optional type (? can be PUNCTUATION or OPERATOR depending on tokenizer)
        if (this.match('OPERATOR', '?') || this.match('PUNCTUATION', '?')) {
            type += this.consume().value;
        }

        // Non-nullable type: type!
        if (this.match('OPERATOR', '!')) {
            type += this.consume().value;
        }

        if (this.match('OPERATOR', '|')) {
            this.consume();
            type += ' | ' + this.parseType();
        }

        return prefix + type;
    }

    /**
     * Consume a closing angle bracket '>' which might be part of '>>', '>=', or '>>=' tokens.
     * This handles the common issue where nested generics like Map<string, List<int>>
     * get tokenized with '>>' as a single operator token.
     */
    private consumeClosingAngleBracket(): string {
        const token = this.currentToken();

        if (token.value === '>') {
            this.consume();
            return '>';
        }

        // Handle >>> (three closing brackets merged). The lexer emits the
        // shift operator for adjacent `>` characters; in a nested generic
        // type each character closes one application, so preserve the
        // remaining two brackets for the enclosing parseType calls.
        if (token.value === '>>>') {
            this.tokenIndex++;
            this.tokens.splice(this.tokenIndex, 0, {
                type: 'OPERATOR',
                value: '>>',
                line: token.line,
                column: token.column + 1,
                offset: token.offset + 1
            });
            return '>';
        }

        // Handle >> (two closing brackets merged)
        if (token.value === '>>') {
            // Consume and split - replace this token with a single >
            this.tokenIndex++;
            // Insert a > token for the remaining part
            this.tokens.splice(this.tokenIndex, 0, {
                type: 'OPERATOR',
                value: '>',
                line: token.line,
                column: token.column + 1,
                offset: token.offset + 1
            });
            return '>';
        }

        // Handle >>= (closing bracket + >= operator merged)
        if (token.value === '>>=') {
            // Consume and split - replace this token with >=
            this.tokenIndex++;
            // Insert >= token for the remaining part
            this.tokens.splice(this.tokenIndex, 0, {
                type: 'OPERATOR',
                value: '>=',
                line: token.line,
                column: token.column + 1,
                offset: token.offset + 1
            });
            return '>';
        }

        // Handle >= (closing bracket + = operator merged in some cases)
        if (token.value === '>=') {
            // Consume and split - replace this token with =
            this.tokenIndex++;
            // Insert = token for the remaining part
            this.tokens.splice(this.tokenIndex, 0, {
                type: 'OPERATOR',
                value: '=',
                line: token.line,
                column: token.column + 1,
                offset: token.offset + 1
            });
            return '>';
        }

        // Fallback - expect a > and report error if not found
        this.expect('OPERATOR', '>');
        return '>';
    }

    private parseBlock(): ASTNode {
        const start = this.expect('PUNCTUATION', '{');
        const children: ASTNode[] = [];

        while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
            const stmt = this.parseStatement();
            if (stmt) children.push(stmt);
        }

        const end = this.match('PUNCTUATION', '}') ? this.consume() : this.currentToken();
        if (end.type === 'EOF') {
            this.errors.push({ message: "Expected '}' after block", line: end.line,
                column: end.column, length: 1, severity: 'error' });
        }

        return {
            type: 'Block',
            children,
            location: {
                start: { line: start.line || 1, column: start.column || 1, offset: start.offset || 0 },
                end: { line: end.line || 1, column: (end.column || 1) + 1, offset: (end.offset || 0) + 1 }
            }
        };
    }

    private parseVariableDeclaration(): ASTNode {
        const keyword = this.consume(); // let or const
        const start = keyword;

        // Check for 'mut' modifier
        let isMutable = false;
        if (this.match('KEYWORD', 'mut')) {
            this.consume();
            isMutable = true;
        }

        if (this.match('PUNCTUATION', '[') ||
            this.match('PUNCTUATION', '{') ||
            this.match('PUNCTUATION', '(') ||
            (this.match('IDENTIFIER') && this.peek(1).type === 'PUNCTUATION' && this.peek(1).value === '{')) {
            const pattern = this.parseMatchPattern();
            this.expect('OPERATOR', '=');
            const value = this.parseExpression();
            if (this.match('PUNCTUATION', ';')) this.consume();
            return {
                type: 'DestructureDeclaration',
                children: [pattern, value],
                location: {
                    start: { line: keyword.line, column: keyword.column, offset: keyword.offset },
                    end: value.location.end
                }
            };
        }

        // Parse first declaration
        const declarations: ASTNode[] = [];

        do {
            const name = this.expect('IDENTIFIER');

            let type: string | undefined;
            if (this.match('PUNCTUATION', ':')) {
                this.consume();
                type = this.parseType();
            }

            let init: ASTNode | undefined;
            if (this.match('OPERATOR', '=')) {
                this.consume();
                init = this.parseExpression();
            }

            declarations.push({
                type: 'VariableDeclaration',
                name: name.value,
                dataType: type,
                value: JSON.stringify({ kind: keyword.value, mutable: isMutable }),
                children: init ? [init] : [],
                location: {
                    start: { line: name.line, column: name.column, offset: name.offset },
                    end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                }
            });

            // Check for comma-separated declarations
            if (this.match('PUNCTUATION', ',')) {
                this.consume();
            } else {
                break;
            }
        } while (!this.match('PUNCTUATION', ';') && !this.match('EOF') && !this.match('PUNCTUATION', '}'));

        if (this.match('PUNCTUATION', ';')) {
            this.consume();
        }

        // If single declaration, return it directly
        if (declarations.length === 1) {
            return declarations[0];
        }

        // If multiple declarations, wrap in a VariableDeclarationList
        return {
            type: 'VariableDeclarationList',
            children: declarations,
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
            }
        };
    }

    private parseWorkflowInputDeclaration(): ASTNode {
        this.consume(); // input
        const name = this.expect('IDENTIFIER');
        this.expect('PUNCTUATION', ':');
        const type = this.parseType();
        if (this.match('PUNCTUATION', ';')) this.consume();
        return {
            type: 'VariableDeclaration',
            name: name.value,
            dataType: type,
            value: JSON.stringify({ kind: 'input', mutable: false }),
            isWorkflowInput: true,
            children: [],
            location: {
                start: { line: name.line, column: name.column, offset: name.offset },
                end: {
                    line: this.currentToken().line,
                    column: this.currentToken().column,
                    offset: this.currentToken().offset
                }
            }
        };
    }

    // Note: 'class' keyword is not in grammar.md specification
    // Use 'struct' for data structures instead

    private parseStructDeclaration(): ASTNode {
        const start = this.consume(); // struct
        const name = this.expect('IDENTIFIER');

        // Parse optional generic type parameters: struct Name<T, U>
        let typeParams: string[] = [];
        if (this.match('OPERATOR', '<')) {
            typeParams = this.parseTypeParameters();
        }

        const body = this.parseStructBody();

        return {
            type: 'StructDeclaration',
            name: name.value,
            dataType: typeParams.length > 0 ? `<${typeParams.join(', ')}>` : undefined,
            children: body.children,
            location: {
                start: { line: name.line, column: name.column, offset: name.offset },
                end: body.location.end
            }
        };
    }

    private parseStructBody(): ASTNode {
        const start = this.expect('PUNCTUATION', '{');
        const members: ASTNode[] = [];

        while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
            // Skip preprocessor directives
            if (this.currentToken().type === 'PREPROCESSOR') {
                this.tokenIndex++;
                continue;
            }
            // Check for method modifiers
            if (this.match('KEYWORD', 'pub') ||
                this.match('KEYWORD', 'static') || this.match('KEYWORD', 'override') ||
                this.match('KEYWORD', 'readonly') || this.match('KEYWORD', 'async')) {
                members.push(this.parseWithModifier(this.currentToken().value));
            }
            // Check for method (func or fn)
            else if (this.match('KEYWORD', 'func') || this.match('KEYWORD', 'fn')) {
                members.push(this.parseFunctionDeclaration());
            }
            // Otherwise parse as field: name: type
            else if (this.match('IDENTIFIER')) {
                const fieldName = this.consume();
                this.expect('PUNCTUATION', ':');
                const fieldType = this.parseType();

                // Handle default value: field: Type = defaultValue
                if (this.match('OPERATOR', '=')) {
                    this.consume();
                    this.parseExpression(); // consume default value expression
                }

                members.push({
                    type: 'StructField',
                    name: fieldName.value,
                    dataType: fieldType,
                    location: {
                        start: { line: fieldName.line, column: fieldName.column, offset: fieldName.offset },
                        end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                    }
                });

                // Optional semicolon or comma
                if (this.match('PUNCTUATION', ';') || this.match('PUNCTUATION', ',')) {
                    this.consume();
                }
            } else {
                // Skip unexpected token to avoid infinite loop
                this.consume();
            }
        }

        const end = this.match('PUNCTUATION', '}') ? this.consume() : this.currentToken();
        if (end.type === 'EOF') {
            this.errors.push({ message: "Expected '}' after struct body", line: end.line,
                column: end.column, length: 1, severity: 'error' });
        }

        return {
            type: 'StructBody',
            children: members,
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
            }
        };
    }

    // Parse generic type parameters: <T, U, V> or <T: Constraint, U: A + B = Default>
    private parseTypeParameters(): string[] {
        const params: string[] = [];
        this.consume(); // <

        while (!this.match('OPERATOR', '>') && !this.match('EOF')) {
            const param = this.expect('IDENTIFIER');
            let paramStr = param.value;

            // Parse optional constraint: T: Comparable or T: Hashable + Comparable
            if (this.match('PUNCTUATION', ':')) {
                this.consume(); // :
                const constraint = this.parseType();
                paramStr += ': ' + constraint;

                // Parse additional constraints: + Constraint2 + Constraint3
                while (this.match('OPERATOR', '+')) {
                    this.consume(); // +
                    const extra = this.parseType();
                    paramStr += ' + ' + extra;
                }
            }

            // Parse optional default type: = int
            if (this.match('OPERATOR', '=')) {
                this.consume(); // =
                const defaultType = this.parseType();
                paramStr += ' = ' + defaultType;
            }

            params.push(paramStr);

            if (this.match('PUNCTUATION', ',')) {
                this.consume();
            }
        }

        this.expect('OPERATOR', '>');
        return params;
    }

    private parseGenericSuffix(): string {
        let depth = 0;
        let text = '';
        while (!this.match('EOF')) {
            const token = this.consume();
            text += token.value;
            if (token.value === '<') depth++;
            if (token.value === '>') {
                depth--;
                if (depth === 0) break;
            }
        }
        return text;
    }

    private parseEnumDeclaration(): ASTNode {
        const start = this.consume(); // enum
        const name = this.expect('IDENTIFIER');

        // Parse optional generic type parameters: enum Result<T, E>
        let typeParams: string[] = [];
        if (this.match('OPERATOR', '<')) {
            typeParams = this.parseTypeParameters();
        }

        this.expect('PUNCTUATION', '{');
        const members: ASTNode[] = [];

        while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
            // Skip preprocessor directives
            if (this.currentToken().type === 'PREPROCESSOR') {
                this.tokenIndex++;
                continue;
            }
            const memberName = this.expect('IDENTIFIER');
            let value: ASTNode | undefined;
            let associatedType: string | undefined;

            // Associated type: Ok(T) or RGB(int, int, int)
            if (this.match('PUNCTUATION', '(')) {
                this.consume();
                const types: string[] = [];
                if (!this.match('PUNCTUATION', ')')) {
                    types.push(this.parseType());
                    while (this.match('PUNCTUATION', ',')) {
                        this.consume();
                        types.push(this.parseType());
                    }
                }
                associatedType = types.join(', ');
                this.expect('PUNCTUATION', ')');
            }
            // Explicit value: Pending = 0
            else if (this.match('OPERATOR', '=')) {
                this.consume();
                value = this.parseExpression();
            }
            // Object payload variant: Error { code: int }
            else if (this.match('PUNCTUATION', '{')) {
                value = this.parseObjectLiteral();
                associatedType = 'object';
            }

            members.push({
                type: 'EnumMember',
                name: memberName.value,
                dataType: associatedType,
                children: value ? [value] : [],
                location: {
                    start: { line: memberName.line, column: memberName.column, offset: memberName.offset },
                    end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                }
            });

            if (this.match('PUNCTUATION', ',')) {
                this.consume();
            }
        }

        const end = this.expect('PUNCTUATION', '}');

        return {
            type: 'EnumDeclaration',
            name: name.value,
            dataType: typeParams.length > 0 ? `<${typeParams.join(', ')}>` : undefined,
            children: members,
            location: {
                start: { line: name.line, column: name.column, offset: name.offset },
                end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
            }
        };
    }

    private parseInterfaceDeclaration(): ASTNode {
        const start = this.consume(); // interface/trait
        const name = this.expect('IDENTIFIER');

        // Parse optional generic type parameters: interface Name<T>
        let typeParams: string[] = [];
        if (this.match('OPERATOR', '<')) {
            typeParams = this.parseTypeParameters();
        }

        // Parse optional extends clause: interface Name : Parent
        let extendsType: string | undefined;
        if (this.match('PUNCTUATION', ':')) {
            this.consume();
            extendsType = this.parseType();
        }

        // Parse interface body with method signatures (no body required)
        const body = this.parseInterfaceBody();

        return {
            type: 'InterfaceDeclaration',
            name: name.value,
            dataType: typeParams.length > 0 ? `<${typeParams.join(', ')}>` : undefined,
            value: extendsType, // extends stored in value field
            children: body.children,
            location: {
                start: { line: name.line, column: name.column, offset: name.offset },
                end: body.location.end
            }
        };
    }

    /**
     * Parse interface body - methods have signatures only (no body)
     */
    private parseInterfaceBody(): ASTNode {
        const start = this.expect('PUNCTUATION', '{');
        const children: ASTNode[] = [];

        while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
            // Skip preprocessor directives
            if (this.currentToken().type === 'PREPROCESSOR') {
                this.tokenIndex++;
                continue;
            }
            // Parse method signature: func name(...) -> type;
            if (this.match('KEYWORD', 'func') || this.match('KEYWORD', 'fn')) {
                const funcStart = this.currentToken();
                const originalKeyword = funcStart.value; // Store 'func' or 'fn'
                this.consume(); // func/fn
                const funcName = this.parseCallableName();

                // Parse optional generic type parameters
                let funcTypeParams: string[] = [];
                if (this.match('OPERATOR', '<')) {
                    funcTypeParams = this.parseTypeParameters();
                }

                this.expect('PUNCTUATION', '(');
                const params: ASTNode[] = [];
                let paramsValid = true;
                while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
                    const param = this.parseParameter(true);
                    if (!param) {
                        paramsValid = false;
                    } else {
                        params.push(param);
                    }
                    if (this.match('PUNCTUATION', ',')) {
                        this.consume();
                    } else if (!this.match('PUNCTUATION', ')')) {
                        break;
                    }
                }
                this.expect('PUNCTUATION', ')');

                // Optional return type
                let returnType: string | undefined;
                if (this.match('OPERATOR', '->') || this.match('PUNCTUATION', ':')) {
                    this.consume();
                    returnType = this.parseType();
                }

                // Expect semicolon for method signature (no body)
                const endToken = this.expect('PUNCTUATION', ';');

                const fullType = funcTypeParams.length > 0
                    ? `<${funcTypeParams.join(', ')}>${returnType ? ' ' + returnType : ''}`
                    : returnType;

                if (!paramsValid) {
                    continue;
                }

                children.push({
                    type: 'MethodSignature',
                    name: funcName.value,
                    originalKeyword: originalKeyword, // Store the original keyword
                    dataType: fullType,
                    children: params,
                    location: {
                        start: { line: funcName.line, column: funcName.column, offset: funcName.offset },
                        end: { line: endToken.line, column: endToken.column + 1, offset: endToken.offset + 1 }
                    }
                });
            }
            // Parse field-style method: name: func(params) -> type;
            else if (this.match('IDENTIFIER')) {
                const fieldStart = this.currentToken();
                const fieldName = this.consume(); // identifier

                if (this.match('PUNCTUATION', ':')) {
                    this.consume(); // :

                    // Check if it's a field-style function type: name: func(...) -> type
                    if (this.match('KEYWORD', 'func') || this.match('KEYWORD', 'fn')) {
                        const originalKeyword = this.currentToken().value;
                        this.consume(); // func/fn

                        this.expect('PUNCTUATION', '(');
                        const params: ASTNode[] = [];
                        let paramsValid = true;
                        while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
                            const param = this.parseParameter(true);
                            if (!param) {
                                paramsValid = false;
                            } else {
                                params.push(param);
                            }
                            if (this.match('PUNCTUATION', ',')) {
                                this.consume();
                            } else if (!this.match('PUNCTUATION', ')')) {
                                break;
                            }
                        }
                        this.expect('PUNCTUATION', ')');

                        // Optional return type
                        let returnType: string | undefined;
                        if (this.match('OPERATOR', '->')) {
                            this.consume();
                            returnType = this.parseType();
                        }

                        // Expect semicolon
                        const endToken = this.expect('PUNCTUATION', ';');

                        if (!paramsValid) {
                            continue;
                        }

                        children.push({
                            type: 'MethodSignature',
                            name: fieldName.value,
                            originalKeyword: originalKeyword,
                            dataType: returnType,
                            children: params,
                            location: {
                                start: { line: fieldStart.line, column: fieldStart.column, offset: fieldStart.offset },
                                end: { line: endToken.line, column: endToken.column + 1, offset: endToken.offset + 1 }
                            }
                        });
                    } else {
                        // Regular field type declaration
                        const fieldType = this.parseType();
                        const endToken = this.expect('PUNCTUATION', ';');

                        children.push({
                            type: 'StructField',
                            name: fieldName.value,
                            dataType: fieldType,
                            location: {
                                start: { line: fieldStart.line, column: fieldStart.column, offset: fieldStart.offset },
                                end: { line: endToken.line, column: endToken.column + 1, offset: endToken.offset + 1 }
                            }
                        });
                    }
                } else {
                    // Skip unknown pattern
                    this.consume();
                }
            } else {
                // Skip unknown tokens
                this.consume();
            }
        }

        const end = this.match('PUNCTUATION', '}') ? this.consume() : this.currentToken();

        return {
            type: 'Block',
            children,
            location: {
                start: { line: start.line || 1, column: start.column || 1, offset: start.offset || 0 },
                end: { line: end.line || 1, column: (end.column || 1) + 1, offset: (end.offset || 0) + 1 }
            }
        };
    }

    private parseTypeAlias(): ASTNode {
        const start = this.consume(); // type
        const name = this.expect('IDENTIFIER');
        const typeParams = this.match('OPERATOR', '<') ? this.parseTypeParameters() : [];
        this.expect('OPERATOR', '=');
        const type = this.parseType();

        if (this.match('PUNCTUATION', ';')) {
            this.consume();
        }

        return {
            type: 'TypeAlias',
            name: name.value,
            dataType: type,
            value: typeParams.length > 0 ? `<${typeParams.join(', ')}>` : undefined,
            location: {
                start: { line: name.line, column: name.column, offset: name.offset },
                end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
            }
        };
    }

    private parseImport(): ASTNode {
        const start = this.consume(); // import or use
        const originalKeyword = start.value; // Store 'import' or 'use'
        if (originalKeyword === 'use') {
            this.errors.push({
                message: 'VJ does not support use declarations; use import',
                line: start.line,
                column: start.column,
                length: originalKeyword.length,
                severity: 'error'
            });
        }
        const imports: {
            name: string;
            alias?: string;
            location: ASTNode['location'];
            sourceNameLocation?: ASTNode['location'];
        }[] = [];
        let isWildcard = false;
        let wildcardAlias: string | undefined;
        let wildcardAliasLocation: ASTNode['location'] | undefined;
        let modulePath = '';

        // VJ-style import: named, module-alias (import math from "std.math"), or side-effect
        if (this.match('IDENTIFIER')) {
            const firstIdent = this.consume();
            modulePath = firstIdent.value;
            let localBindingLocation = this.locationFromToken(firstIdent);

            // Check for module path with :: or . separators: std::io or std.math
            while (this.match('OPERATOR', '.') || this.match('PUNCTUATION', '.') ||
                   (this.match('OPERATOR', ':') && this.peek(1)?.type === 'OPERATOR' && this.peek(1)?.value === ':')) {

                // Handle :: separator
                if (this.match('OPERATOR', ':')) {
                    this.consume(); // first :
                    this.consume(); // second :
                    modulePath += '::';
                } else {
                    // Handle . separator
                    this.consume(); // .
                    modulePath += '.';
                }

                // Check for selective imports immediately after separator: std.math.{ PI, E }
                if (this.match('PUNCTUATION', '{')) {
                    this.consume(); // {
                    while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
                        const nameTok = this.parseImportSpecifierName();
                        let alias: string | undefined;
                        let localTok = nameTok;

                        if (this.match('KEYWORD', 'as')) {
                            this.consume();
                            localTok = this.expect('IDENTIFIER');
                            alias = localTok.value;
                        }

                        imports.push({
                            name: nameTok.value,
                            alias,
                            location: this.locationFromToken(localTok)
                        });
                        if (this.match('PUNCTUATION', ',')) {
                            this.consume();
                        }
                    }
                    this.expect('PUNCTUATION', '}');
                    break; // Exit the while loop after parsing selective imports
                }

                // Otherwise continue building module path
                if (this.match('IDENTIFIER')) {
                    modulePath += this.consume().value;
                } else {
                    break;
                }
            }

            if (imports.length === 0) {
                // Canonical module-alias import: import json from "std.json".
                // `modulePath` is the local binding until `from` identifies the
                // source module. Keep the imported name as `default`, matching
                // the representation used for other imported bindings.
                if (this.match('KEYWORD', 'from')) {
                    this.consume();
                    const source = this.expect('STRING');

                    if (this.match('PUNCTUATION', ';')) {
                        this.consume();
                    }

                    return {
                        type: 'ImportDeclaration',
                        value: source.value.slice(1, -1),
                        originalKeyword,
                        children: [{
                            type: 'ImportSpecifier',
                            name: 'default',
                            value: modulePath,
                            location: localBindingLocation
                        }],
                        location: {
                            start: { line: start.line, column: start.column, offset: start.offset },
                            end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                        }
                    };
                }

                let moduleAlias: string | undefined;
                if (this.match('KEYWORD', 'as')) {
                    this.consume();
                    const aliasTok = this.expect('IDENTIFIER');
                    moduleAlias = aliasTok.value;
                    localBindingLocation = this.locationFromToken(aliasTok);
                }
                imports.push({
                    name: modulePath,
                    alias: moduleAlias,
                    location: localBindingLocation
                });
            }

            // Optional semicolon
            if (this.match('PUNCTUATION', ';')) {
                this.consume();
            }

            const specifiers: ASTNode[] = imports.map(({ name, alias, location }) => ({
                type: 'ImportSpecifier',
                name,
                value: alias,
                location
            } as ASTNode));

            return {
                type: 'ImportDeclaration',
                value: modulePath,
                originalKeyword: originalKeyword, // Store the original keyword
                children: specifiers,
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                }
            };
        }

        // Side-effect-only import: import "startup/hooks".
        if (this.match('STRING')) {
            const source = this.consume();
            if (this.match('PUNCTUATION', ';')) {
                this.consume();
            }
            return {
                type: 'ImportDeclaration',
                value: source.value.slice(1, -1),
                originalKeyword,
                children: [],
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                }
            };
        }

        // Namespace imports remain parser-compatible legacy syntax. Keep the
        // AST path usable and surface migration guidance as a warning rather
        // than reporting a syntax error for valid existing source.
        if (this.match('OPERATOR', '*')) {
            const wildcardToken = this.consume();
            this.errors.push({
                message: 'Legacy wildcard import; prefer a module-alias import',
                line: wildcardToken.line,
                column: wildcardToken.column,
                length: wildcardToken.value.length,
                severity: 'warning'
            });
            isWildcard = true;
            wildcardAliasLocation = this.locationFromToken(wildcardToken);
            if (this.match('KEYWORD', 'as')) {
                this.consume();
                const aliasTok = this.expect('IDENTIFIER');
                wildcardAlias = aliasTok.value;
                wildcardAliasLocation = this.locationFromToken(aliasTok);
            }
        } else if (this.match('PUNCTUATION', '{')) {
            // Named imports with optional rename: import { a, b as c } from "..."
            this.consume();
            while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
                const nameTok = this.parseImportSpecifierName();
                let alias: string | undefined;
                let localTok = nameTok;

                // Check for rename: a as b
                if (this.match('KEYWORD', 'as')) {
                    this.consume();
                    localTok = this.expect('IDENTIFIER');
                    alias = localTok.value;
                }

                imports.push({
                    name: nameTok.value,
                    alias,
                    location: this.locationFromToken(localTok),
                    sourceNameLocation: this.locationFromToken(nameTok)
                });
                if (this.match('PUNCTUATION', ',')) {
                    this.consume();
                }
            }
            this.expect('PUNCTUATION', '}');
        }

        this.expect('KEYWORD', 'from');
        const source = this.expect('STRING');

        if (this.match('PUNCTUATION', ';')) {
            this.consume();
        }

        const specifiers: ASTNode[] = isWildcard ? [{
            type: 'ImportNamespaceSpecifier',
            name: wildcardAlias || '*',
            location: wildcardAliasLocation || {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
            }
        }] : imports.map(({ name, alias, location, sourceNameLocation }) => ({
            type: 'ImportSpecifier',
            name,
            value: alias, // alias stored in value field
            location,
            sourceNameLocation: alias ? sourceNameLocation : undefined
        } as ASTNode));

        return {
            type: 'ImportDeclaration',
            value: source.value.slice(1, -1), // Remove quotes
            children: specifiers,
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
            }
        };
    }

    private locationFromToken(token: Token): ASTNode['location'] {
        return {
            start: { line: token.line, column: token.column, offset: token.offset },
            end: {
                line: token.line,
                column: token.column + token.value.length,
                offset: token.offset + token.value.length
            }
        };
    }

    private parseImportSpecifierName(): Token {
        const token = this.currentToken();
        // Imported API names may be reserved VJ words (for example
        // `import { delete as deletePath } from "std/fs"`). They are legal in
        // an import specifier because the local binding is explicitly aliased.
        if (token.type === 'IDENTIFIER' || token.type === 'KEYWORD') {
            return this.consume();
        }
        return this.expect('IDENTIFIER');
    }

    private parseExport(): ASTNode {
        const start = this.consume(); // export

        if (this.match('OPERATOR', '*')) {
            this.consume();
            let alias: string | undefined;
            if (this.match('KEYWORD', 'as')) {
                this.consume();
                alias = this.expect('IDENTIFIER').value;
            }
            this.expect('KEYWORD', 'from');
            const source = this.expect('STRING');
            if (this.match('PUNCTUATION', ';')) this.consume();
            return {
                type: 'ExportDeclaration',
                value: source.value.slice(1, -1),
                children: [{
                    type: 'ExportNamespaceSpecifier',
                    name: alias || '*',
                    location: {
                        start: { line: start.line, column: start.column, offset: start.offset },
                        end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                    }
                }],
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                }
            };
        }

        // VJ exports are always named. Keep parsing the child for recovery, but
        // report the unsupported JavaScript-style spelling at its source token.
        if (this.match('KEYWORD', 'default')) {
            const defaultToken = this.consume(); // consume 'default'
            this.errors.push({
                message: 'VJ does not support default exports; use a named export',
                line: defaultToken.line,
                column: defaultToken.column,
                length: defaultToken.value.length,
                severity: 'error'
            });

            // Check if next token is a declaration keyword
            const isDeclKeyword = this.match('KEYWORD', 'func') ||
                                  this.match('KEYWORD', 'fn') ||
                                  this.match('KEYWORD', 'struct') ||
                                  this.match('KEYWORD', 'enum') ||
                                  this.match('KEYWORD', 'interface') ||
                                  this.match('KEYWORD', 'type');

            // Parse either declaration or expression
            const child = isDeclKeyword ? this.parseStatement() : this.parseExpression();

            if (this.match('PUNCTUATION', ';')) {
                this.consume();
            }

            return {
                type: 'InvalidExportDefaultDeclaration',
                children: child ? [child] : [],
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: child ? child.location.end : { line: start.line, column: start.column + 6, offset: start.offset + 6 }
                }
            };
        }

        // Named exports: export { foo, bar }
        if (this.match('PUNCTUATION', '{')) {
            this.consume();
            const specifiers: ASTNode[] = [];

            while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
                const name = this.expect('IDENTIFIER');
                let alias: string | undefined;

                if (this.match('KEYWORD', 'as')) {
                    this.consume();
                    alias = this.expect('IDENTIFIER').value;
                }

                specifiers.push({
                    type: 'ExportSpecifier',
                    name: name.value,
                    value: alias,
                    location: {
                        start: { line: name.line, column: name.column, offset: name.offset },
                        end: { line: name.line, column: name.column + name.value.length, offset: name.offset + name.value.length }
                    }
                });

                if (this.match('PUNCTUATION', ',')) {
                    this.consume();
                }
            }

            const end = this.expect('PUNCTUATION', '}');
            let source: string | undefined;
            if (this.match('KEYWORD', 'from')) {
                this.consume();
                source = this.expect('STRING').value.slice(1, -1);
            }
            if (this.match('PUNCTUATION', ';')) {
                this.consume();
            }

            return {
                type: 'ExportDeclaration',
                value: source,
                children: specifiers,
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
                }
            };
        }

        // Export declaration: export func foo() { ... }
        const child = this.parseStatement();

        return {
            type: 'ExportDeclaration',
            children: child ? [child] : [],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: child?.location.end || { line: start.line, column: start.column, offset: start.offset }
            }
        };
    }

    private parseBlockHeaderExpression(): ASTNode {
        const previous = this.parsingBlockHeader;
        this.parsingBlockHeader = true;
        try {
            return this.parseExpression();
        } finally {
            this.parsingBlockHeader = previous;
        }
    }

    private parseIfStatement(): ASTNode {
        const start = this.consume(); // if
        // Grammar: if_stmt = "if" , expression , block (no parentheses required)
        const condition = this.parseBlockHeaderExpression();
        const consequent = this.parseBlock();

        let alternate: ASTNode | undefined;
        // Support elif chains per grammar.md
        if (this.match('KEYWORD', 'elif')) {
            // elif is like else + if combined
            alternate = this.parseElifChain();
        } else if (this.match('KEYWORD', 'else')) {
            this.consume(); // else
            // Check if this is 'else if' (two tokens) or just 'else'
            if (this.match('KEYWORD', 'if')) {
                // 'else if' pattern - treat like elif
                // match() doesn't consume, so we're already at 'if'
                alternate = this.parseIfStatement();
            } else {
                // Just 'else' - parse the block
                alternate = this.parseBlock();
            }
        }

        return {
            type: 'IfStatement',
            children: alternate ? [condition, consequent, alternate] : [condition, consequent],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: (alternate || consequent).location.end
            }
        };
    }

    private parseElifChain(): ASTNode {
        const start = this.consume(); // elif
        const condition = this.parseBlockHeaderExpression();
        const body = this.parseBlock();

        let alternate: ASTNode | undefined;
        if (this.match('KEYWORD', 'elif')) {
            alternate = this.parseElifChain();
        } else if (this.match('KEYWORD', 'else')) {
            this.consume();
            if (this.match('KEYWORD', 'if')) {
                // match() doesn't consume, so we're already at 'if'
                alternate = this.parseIfStatement();
            } else {
                alternate = this.parseBlock();
            }
        }

        return {
            type: 'IfStatement',
            children: alternate ? [condition, body, alternate] : [condition, body],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: (alternate || body).location.end
            }
        };
    }

    private parseForStatement(): ASTNode {
        const start = this.consume(); // for

        // Grammar supports 3 styles:
        // 1. C-style: for init; condition; update { } or for (init; condition; update) { }
        // 2. For-in: for item in collection { }
        // 3. For-range: for i in 0..10 { } or for i in 0..10..2 { }

        // Check for optional parentheses in C-style for loop
        const hasParens = this.match('PUNCTUATION', '(') && !this.isParenthesizedForInPattern();
        if (hasParens) {
            this.consume(); // (
        }

        // Check for for-in style: identifier followed by 'in'
        if ((this.match('IDENTIFIER') && this.peek(1).value === 'in') ||
            this.isBracketedForInPattern() || this.isParenthesizedForInPattern() ||
            this.isStructForInPattern()) {
            const pattern = this.parseMatchPattern();
            this.expect('KEYWORD', 'in');

            const iterable = this.parseBlockHeaderExpression();

            // Check for range syntax: 0..10, 0..=10 (inclusive), or 0..10..2
            if (this.match('OPERATOR', '..') || this.match('OPERATOR', '..=')) {
                const isInclusive = this.match('OPERATOR', '..=');
                this.consume(); // .. or ..=
                const end = this.parseBlockHeaderExpression();

                let step: ASTNode | undefined;
                if (this.match('OPERATOR', '..')) {
                    this.consume();
                    step = this.parseBlockHeaderExpression();
                }

                const body = this.parseBlock();

                return {
                    type: 'ForRangeStatement',
                    name: pattern.name,
                    value: isInclusive ? 'inclusive' : 'exclusive',
                    children: step ? [pattern, iterable, end, step, body] : [pattern, iterable, end, body],
                    location: {
                        start: { line: start.line, column: start.column, offset: start.offset },
                        end: body.location.end
                    }
                };
            }

            const body = this.parseBlock();

            return {
                type: 'ForInStatement',
                name: pattern.name,
                children: [pattern, iterable, body],
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: body.location.end
                }
            };
        }

        // C-style for: for init; condition; update { } or for (init; condition; update) { }
        const init = this.match('PUNCTUATION', ';') ? undefined : this.parseForInit();
        this.expect('PUNCTUATION', ';');

        let condition: ASTNode | undefined;
        if (!this.match('PUNCTUATION', ';')) {
            condition = this.parseExpression();
        }
        this.expect('PUNCTUATION', ';');

        let update: ASTNode | undefined;
        if (!this.match('PUNCTUATION', '{') && !this.match('PUNCTUATION', ')')) {
            update = this.parseBlockHeaderExpression();
        }

        // Close parentheses if they were opened
        if (hasParens) {
            this.expect('PUNCTUATION', ')');
        }

        const body = this.parseBlock();

        return {
            type: 'ForStatement',
            children: [init!, condition!, update!, body].filter(Boolean),
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: body.location.end
            }
        };
    }

    private isParenthesizedForInPattern(): boolean {
        return this.isDelimitedForInPattern('(', ')');
    }

    private isBracketedForInPattern(): boolean {
        return this.isDelimitedForInPattern('[', ']');
    }

    private isStructForInPattern(): boolean {
        if (!this.match('IDENTIFIER') || this.peek(1).type !== 'PUNCTUATION' || this.peek(1).value !== '{') return false;

        let depth = 0;
        for (let offset = 1; this.peek(offset).type !== 'EOF'; offset++) {
            const token = this.peek(offset);
            if (token.type === 'PUNCTUATION' && token.value === '{') depth++;
            if (token.type === 'PUNCTUATION' && token.value === '}') {
                depth--;
                if (depth === 0) return this.peek(offset + 1).type === 'KEYWORD' && this.peek(offset + 1).value === 'in';
            }
        }
        return false;
    }

    private isDelimitedForInPattern(open: string, close: string): boolean {
        if (!this.match('PUNCTUATION', open)) return false;

        let depth = 0;
        for (let offset = 0; this.peek(offset).type !== 'EOF'; offset++) {
            const token = this.peek(offset);
            if (token.type === 'PUNCTUATION' && token.value === open) depth++;
            if (token.type === 'PUNCTUATION' && token.value === close) {
                depth--;
                if (depth === 0) return this.peek(offset + 1).type === 'KEYWORD' && this.peek(offset + 1).value === 'in';
            }
        }
        return false;
    }

    private isGenericCallSuffix(): boolean {
        if (!this.match('OPERATOR', '<')) return false;

        let depth = 0;
        for (let offset = 0; this.peek(offset).type !== 'EOF'; offset++) {
            const token = this.peek(offset);
            if (token.value === '<') depth++;
            if (token.value === '>') depth--;
            if (token.value === '>>' || token.value === '>>=') depth -= 2;
            if (depth === 0) {
                const next = this.peek(offset + 1);
                return next.type === 'PUNCTUATION' && next.value === '(';
            }
            if (depth < 0 || token.value === ';' || token.value === '{') return false;
        }
        return false;
    }

    private parseForInit(): ASTNode | null {
        // For init can be variable declaration (without semicolon) or expression
        if (this.match('KEYWORD', 'let') || this.match('KEYWORD', 'const')) {
            const keyword = this.consume();
            let isMutable = false;
            if (this.match('KEYWORD', 'mut')) {
                this.consume();
                isMutable = true;
            }
            const name = this.expect('IDENTIFIER');

            let type: string | undefined;
            if (this.match('PUNCTUATION', ':')) {
                this.consume();
                type = this.parseType();
            }

            let init: ASTNode | undefined;
            if (this.match('OPERATOR', '=')) {
                this.consume();
                init = this.parseExpression();
            }

            return {
                type: 'VariableDeclaration',
                name: name.value,
                dataType: type,
                value: JSON.stringify({ kind: keyword.value, mutable: isMutable }),
                children: init ? [init] : [],
                location: {
                    start: { line: name.line, column: name.column, offset: name.offset },
                    end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                }
            };
        }

        // Just identifier = expression (shorthand)
        if (this.match('IDENTIFIER') && this.peek(1).value === '=') {
            const name = this.consume();
            this.consume(); // =
            const init = this.parseExpression();

            return {
                type: 'VariableDeclaration',
                name: name.value,
                value: JSON.stringify({ kind: 'let', mutable: false }),
                children: [init],
                location: {
                    start: { line: name.line, column: name.column, offset: name.offset },
                    end: init.location.end
                }
            };
        }

        return this.parseExpression();
    }

    private parseWhileStatement(): ASTNode {
        const start = this.consume(); // while
        // Grammar: while_stmt = "while" , expression , block (no parentheses)
        const condition = this.parseBlockHeaderExpression();
        const body = this.parseBlock();

        return {
            type: 'WhileStatement',
            children: [condition, body],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: body.location.end
            }
        };
    }

    private parseReturnStatement(): ASTNode {
        const start = this.consume(); // return
        let value: ASTNode | undefined;

        if (!this.match('PUNCTUATION', ';') && !this.match('PUNCTUATION', '}')) {
            value = this.parseExpression();
        }

        if (this.match('PUNCTUATION', ';')) {
            this.consume();
        }

        return {
            type: 'ReturnStatement',
            children: value ? [value] : [],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: value?.location.end || { line: start.line, column: start.column + 6, offset: start.offset + 6 }
            }
        };
    }

    // try_stmt = "try" , block , { "catch" , "(" , identifier , [ ":" , type_expr ] , ")" , block } , [ "finally" , block ]
    private parseTryStatement(): ASTNode {
        const start = this.consume(); // try
        const tryBlock = this.parseBlock();

        const catches: ASTNode[] = [];
        while (this.match('KEYWORD', 'catch')) {
            const catchStart = this.consume(); // catch
            this.expect('PUNCTUATION', '(');
            const errorVar = this.expect('IDENTIFIER');

            let errorType: string | undefined;
            if (this.match('PUNCTUATION', ':')) {
                this.consume();
                errorType = this.parseType();
            }

            this.expect('PUNCTUATION', ')');
            const catchBlock = this.parseBlock();

            catches.push({
                type: 'CatchClause',
                name: errorVar.value,
                dataType: errorType,
                children: [catchBlock],
                location: {
                    start: { line: catchStart.line, column: catchStart.column, offset: catchStart.offset },
                    end: catchBlock.location.end
                }
            });
        }

        let finallyBlock: ASTNode | undefined;
        if (this.match('KEYWORD', 'finally')) {
            this.consume();
            finallyBlock = this.parseBlock();
        }

        return {
            type: 'TryStatement',
            children: [tryBlock, ...catches, ...(finallyBlock ? [finallyBlock] : [])],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: (finallyBlock || catches[catches.length - 1] || tryBlock).location.end
            }
        };
    }

    // throw_stmt = "throw" , expression , ";"
    private parseThrowStatement(): ASTNode {
        const start = this.consume(); // throw
        const next = this.currentToken();
        if (next.line > start.line) {
            this.errors.push({
                message: 'throw requires an expression on the same line',
                line: next.line,
                column: next.column,
                length: next.value.length || 1,
                severity: 'error'
            });
        }
        const value = this.parseExpression();

        if (this.match('PUNCTUATION', ';')) {
            this.consume();
        }

        return {
            type: 'ThrowStatement',
            children: [value],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: value.location.end
            }
        };
    }

    // break_stmt = "break" , [ identifier ] , ";"
    private parseBreakStatement(): ASTNode {
        const start = this.consume(); // break

        let label: string | undefined;
        if (this.match('IDENTIFIER')) {
            label = this.consume().value;
        }

        if (this.match('PUNCTUATION', ';')) {
            this.consume();
        }

        return {
            type: 'BreakStatement',
            name: label,
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
            }
        };
    }

    // continue_stmt = "continue" , [ identifier ] , ";"
    private parseContinueStatement(): ASTNode {
        const start = this.consume(); // continue

        let label: string | undefined;
        if (this.match('IDENTIFIER')) {
            label = this.consume().value;
        }

        if (this.match('PUNCTUATION', ';')) {
            this.consume();
        }

        return {
            type: 'ContinueStatement',
            name: label,
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
            }
        };
    }

    private parseExpressionStatement(): ASTNode {
        const expr = this.parseExpression();
        if (this.match('PUNCTUATION', ';')) {
            this.consume();
        }
        return {
            type: 'ExpressionStatement',
            children: [expr],
            location: expr.location
        };
    }

    private parseExpression(): ASTNode {
        return this.parseAssignment();
    }

    private parseAssignment(): ASTNode {
        const left = this.isObjectDestructuringAssignment()
            ? this.parseStructPattern(undefined, this.currentToken())
            : this.parseTernary();

        // Assignment operators (right-to-left associativity)
        if (this.match('OPERATOR', '=') || this.match('OPERATOR', '+=') ||
            this.match('OPERATOR', '-=') || this.match('OPERATOR', '*=') ||
            this.match('OPERATOR', '/=') || this.match('OPERATOR', '%=')) {
            const op = this.consume();
            const right = this.parseAssignment();
            return {
                type: 'AssignmentExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 2: Ternary conditional / elvis (right-to-left)
    private parseTernary(): ASTNode {
        const condition = this.parseNullCoalesce();

        // Elvis: a ?: b  (TOKEN_QUESTION_COLON)
        if (this.match('OPERATOR', '?:')) {
            const op = this.consume();
            const right = this.parseTernary();
            return {
                type: 'BinaryExpression',
                value: op.value,
                children: [condition, right],
                location: {
                    start: condition.location.start,
                    end: right.location.end
                }
            };
        }

        // Ternary: a ? b : c  (? is PUNCTUATION; ?. / ?? / ?: are separate operators)
        if (this.match('PUNCTUATION', '?') || this.match('OPERATOR', '?')) {
            this.consume();
            const consequent = this.parseExpression();
            this.expect('PUNCTUATION', ':');
            const alternate = this.parseTernary();
            return {
                type: 'ConditionalExpression',
                children: [condition, consequent, alternate],
                location: {
                    start: condition.location.start,
                    end: alternate.location.end
                }
            };
        }

        return condition;
    }

    // Precedence 3: Nullish coalescing (right-to-left)
    private parseNullCoalesce(): ASTNode {
        const left = this.parseLogicalOr();

        if (this.match('OPERATOR', '??')) {
            const op = this.consume();
            const right = this.parseNullCoalesce();
            return {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 4: Logical OR
    private parseLogicalOr(): ASTNode {
        let left = this.parseLogicalAnd();

        while (this.match('OPERATOR', '||')) {
            const op = this.consume();
            const right = this.parseLogicalAnd();
            left = {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 4: Logical AND
    private parseLogicalAnd(): ASTNode {
        let left = this.parseBitwiseOr();

        while (this.match('OPERATOR', '&&')) {
            const op = this.consume();
            const right = this.parseBitwiseOr();
            left = {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 5: Bitwise OR
    private parseBitwiseOr(): ASTNode {
        let left = this.parseBitwiseXor();

        while (this.match('OPERATOR', '|') && !this.match('OPERATOR', '||')) {
            const op = this.consume();
            const right = this.parseBitwiseXor();
            left = {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 6: Bitwise XOR
    private parseBitwiseXor(): ASTNode {
        let left = this.parseBitwiseAnd();

        while (this.match('OPERATOR', '^')) {
            const op = this.consume();
            const right = this.parseBitwiseAnd();
            left = {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 7: Bitwise AND
    private parseBitwiseAnd(): ASTNode {
        let left = this.parseEquality();

        while (this.match('OPERATOR', '&') && !this.match('OPERATOR', '&&')) {
            const op = this.consume();
            const right = this.parseEquality();
            left = {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 8: Equality
    private parseEquality(): ASTNode {
        let left = this.parseComparison();

        while (this.match('OPERATOR', '==') || this.match('OPERATOR', '!=')) {
            const op = this.consume();
            const right = this.parseComparison();
            left = {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 9: Relational (includes instanceof per grammar)
    private parseComparison(): ASTNode {
        let left = this.parseShift();

        while (this.match('OPERATOR', '<') || this.match('OPERATOR', '>') ||
               this.match('OPERATOR', '<=') || this.match('OPERATOR', '>=') ||
               this.match('KEYWORD', 'instanceof')) {
            const op = this.consume();
            if (op.value === 'instanceof') {
                this.errors.push({
                    message: 'VJ does not support instanceof expressions',
                    line: op.line,
                    column: op.column,
                    length: op.value.length,
                    severity: 'error'
                });
            }
            const right = this.parseShift();
            left = {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 10: Shift
    private parseShift(): ASTNode {
        let left = this.parseAdditive();

        while (this.match('OPERATOR', '<<') || this.match('OPERATOR', '>>')) {
            const op = this.consume();
            const right = this.parseAdditive();
            left = {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 11: Additive
    private parseAdditive(): ASTNode {
        let left = this.parseMultiplicative();

        while (this.match('OPERATOR', '+') || this.match('OPERATOR', '-')) {
            const op = this.consume();
            const right = this.parseMultiplicative();
            left = {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 12: Multiplicative
    private parseMultiplicative(): ASTNode {
        let left = this.parsePower();

        while (this.match('OPERATOR', '*') || this.match('OPERATOR', '/') || this.match('OPERATOR', '%')) {
            const op = this.consume();
            const right = this.parsePower();
            left = {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 13: Exponentiation (right-to-left)
    private parsePower(): ASTNode {
        const left = this.parseUnary();

        if (this.match('OPERATOR', '**')) {
            const op = this.consume();
            const right = this.parsePower(); // right-to-left
            return {
                type: 'BinaryExpression',
                value: op.value,
                children: [left, right],
                location: {
                    start: left.location.start,
                    end: right.location.end
                }
            };
        }

        return left;
    }

    // Precedence 14: Unary (right-to-left)
    // unary_expr = ( "!" | "-" | "+" | "~" | "++" | "--" | "typeof" | "new" | "delete" | "await" ) , unary_expr | postfix_expr
    private parseUnary(): ASTNode {
        // Prefix operators
        if (this.match('OPERATOR', '!') || this.match('OPERATOR', '-') ||
            this.match('OPERATOR', '+') || this.match('OPERATOR', '~') ||
            this.match('OPERATOR', '++') || this.match('OPERATOR', '--')) {
            const op = this.consume();
            const operand = this.parseUnary();
            return {
                type: 'UnaryExpression',
                value: op.value,
                children: [operand],
                location: {
                    start: { line: op.line, column: op.column, offset: op.offset },
                    end: operand.location.end
                }
            };
        }

        // await expr — Node-aligned product surface (LSP flags await-outside-async)
        if (this.match('KEYWORD', 'await')) {
            const op = this.consume();
            const operand = this.parseUnary();
            return {
                type: 'AwaitExpression',
                value: 'await',
                children: [operand],
                location: {
                    start: { line: op.line, column: op.column, offset: op.offset },
                    end: operand.location.end
                }
            };
        }

        // Reserved expression keywords are diagnosed rather than treated as
        // executable unary operators. The core grammar owns these names only
        // as reserved/unsupported surface terms.
        if (this.match('KEYWORD', 'typeof') || this.match('KEYWORD', 'new') || this.match('KEYWORD', 'delete')) {
            const op = this.consume();
            this.errors.push({
                message: `VJ does not support ${op.value} expressions`,
                line: op.line,
                column: op.column,
                length: op.value.length,
                severity: 'error'
            });
            const operand = this.parseUnary();
            return {
                type: op.value === 'new' ? 'NewExpression' : 'UnaryExpression',
                value: op.value,
                children: [operand],
                location: {
                    start: { line: op.line, column: op.column, offset: op.offset },
                    end: operand.location.end
                }
            };
        }

        return this.parsePostfix();
    }

    private parsePostfix(): ASTNode {
        let expr = this.parsePrimary();

        while (true) {
            if ((expr.type === 'Identifier' || expr.type === 'ScopeResolutionExpression' || expr.type === 'MemberExpression') &&
                this.isGenericCallSuffix()) {
                const start = expr.location.start;
                this.consume();
                const typeArguments: string[] = [this.parseType()];
                while (this.match('PUNCTUATION', ',')) {
                    this.consume();
                    typeArguments.push(this.parseType());
                }
                this.consumeClosingAngleBracket();
                expr = {
                    type: 'GenericReference',
                    name: expr.name,
                    value: `<${typeArguments.join(', ')}>` ,
                    children: [expr],
                    location: {
                        start,
                        end: { line: this.currentToken().line, column: this.currentToken().column, offset: this.currentToken().offset }
                    }
                };
            } else if (this.match('PUNCTUATION', '(')) {
                // Function call with optional named arguments
                // Grammar: call = ... "(" , [ arg_list ] , ")"
                //          arg_list = arg , { "," , arg }
                //          arg = expression | identifier , "=" , expression  (named argument)
                this.consume();
                const args: ASTNode[] = [];
                while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
                    // Check for named argument: name = value
                    if (this.match('IDENTIFIER') && this.peek(1).value === '=') {
                        const name = this.consume();
                        this.consume(); // =
                        const value = this.parseExpression();
                        args.push({
                            type: 'NamedArgument',
                            name: name.value,
                            children: [value],
                            location: {
                                start: { line: name.line, column: name.column, offset: name.offset },
                                end: value.location.end
                            }
                        });
                    } else {
                        args.push(this.parseExpression());
                    }
                    if (this.match('PUNCTUATION', ',')) {
                        this.consume();
                    }
                }
                const end = this.expect('PUNCTUATION', ')');
                expr = {
                    type: 'CallExpression',
                    children: [expr, ...args],
                    location: {
                        start: expr.location.start,
                        end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
                    }
                };
                if (this.match('IDENTIFIER', 'with')) {
                    this.consume();
                    const workflowWith = this.parseExpression();
                    expr.workflowWith = workflowWith;
                    expr.location.end = workflowWith.location.end;
                }
            } else if (this.match('PUNCTUATION', '[')) {
                // Index access
                this.consume();
                const index = this.parseExpression();
                const end = this.expect('PUNCTUATION', ']');
                expr = {
                    type: 'IndexExpression',
                    children: [expr, index],
                    location: {
                        start: expr.location.start,
                        end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
                    }
                };
            } else if (this.match('PUNCTUATION', '.')) {
                // Member access
                this.consume();
                const member = this.parseMemberName();
                expr = {
                    type: 'MemberExpression',
                    name: member.value,
                    children: [expr],
                    location: {
                        start: expr.location.start,
                        end: { line: member.line, column: member.column + member.value.length, offset: member.offset + member.value.length }
                    }
                };
            } else if (this.match('OPERATOR', '?.')) {
                // Optional / safe member access: a?.b
                this.consume();
                const member = this.parseMemberName();
                expr = {
                    type: 'OptionalMemberExpression',
                    name: member.value,
                    children: [expr],
                    location: {
                        start: expr.location.start,
                        end: { line: member.line, column: member.column + member.value.length, offset: member.offset + member.value.length }
                    }
                };
            } else if (this.match('KEYWORD', 'as') && !this.suppressAsCastInWorkflowPublish) {
                // Cast: value as Type  (PREC_CALL, same band as member access)
                this.consume();
                const targetType = this.parseType();
                const endToken = this.currentToken();
                expr = {
                    type: 'CastExpression',
                    dataType: targetType,
                    children: [expr],
                    location: {
                        start: expr.location.start,
                        end: {
                            line: endToken.line,
                            column: endToken.column,
                            offset: endToken.offset
                        }
                    }
                };
            } else if (this.match('OPERATOR', '->')) {
                // Pointer member access (grammar: member_op = "." | "->" | "::")
                this.consume();
                const member = this.expect('IDENTIFIER');
                expr = {
                    type: 'PointerMemberExpression',
                    name: member.value,
                    children: [expr],
                    location: {
                        start: expr.location.start,
                        end: { line: member.line, column: member.column + member.value.length, offset: member.offset + member.value.length }
                    }
                };
            } else if (this.match('OPERATOR', '::')) {
                // Scope resolution
                this.consume();
                const member = this.parseMemberName();
                expr = {
                    type: 'ScopeResolutionExpression',
                    name: member.value,
                    children: [expr],
                    location: {
                        start: expr.location.start,
                        end: { line: member.line, column: member.column + member.value.length, offset: member.offset + member.value.length }
                    }
                };
            } else if (this.match('OPERATOR', '++') || this.match('OPERATOR', '--')) {
                // Postfix increment/decrement
                const op = this.consume();
                expr = {
                    type: 'UpdateExpression',
                    value: op.value,
                    children: [expr],
                    location: {
                        start: expr.location.start,
                        end: { line: op.line, column: op.column + op.value.length, offset: op.offset + op.value.length }
                    }
                };
            } else if (expr.type === 'Identifier' && this.match('PUNCTUATION', '{')) {
                // Struct instantiation: TypeName { field: value, ... }
                // We need to lookahead to distinguish from block statements
                // Struct literal: Type { field: value, ... } or Type { field, ... }
                // Block statement: something else { statements; }

                // Look ahead to check if this is really a struct instantiation
                // by checking if the first token inside is an identifier followed by : or ,
                const nextToken = this.peek(1);
                const tokenAfterNext = this.peek(2);

                // Check if it looks like a struct literal:
                // - Empty: Type {}
                // - Field with colon: Type { field: ...
                // - Field shorthand: Type { field, ...
                // - Field shorthand closing: Type { field }
                const looksLikeStruct = (nextToken.value === '}' &&
                                           (!this.parsingBlockHeader || tokenAfterNext.value === '{' ||
                                            tokenAfterNext.value === '.' || tokenAfterNext.value === '?.')) ||
                                       (nextToken.type === 'IDENTIFIER' &&
                                        (tokenAfterNext.value === ':' ||
                                         tokenAfterNext.value === ',' ||
                                         tokenAfterNext.value === '}'));

                if (looksLikeStruct) {
                    const objLiteral = this.parseObjectLiteral();
                    expr = {
                        type: 'StructInstantiation',
                        name: expr.name,
                        children: [objLiteral],
                        location: {
                            start: expr.location.start,
                            end: objLiteral.location.end
                        }
                    };
                } else {
                    break;
                }
            } else {
                break;
            }
        }

        return expr;
    }

    private isParenthesizedLambdaTail(): boolean {
        let depth = 0;
        for (let offset = 0; this.peek(offset).type !== 'EOF'; offset++) {
            const token = this.peek(offset);
            if (token.type === 'PUNCTUATION' && token.value === '(') depth++;
            if (token.type === 'PUNCTUATION' && token.value === ')') {
                if (depth === 0) {
                    const next = this.peek(offset + 1);
                    return next.type === 'OPERATOR' && (next.value === '->' || next.value === '=>');
                }
                depth--;
            }
        }
        return false;
    }

    private isObjectDestructuringAssignment(): boolean {
        if (!this.match('PUNCTUATION', '{')) return false;

        let depth = 0;
        for (let offset = 0; this.peek(offset).type !== 'EOF'; offset++) {
            const token = this.peek(offset);
            if (token.type === 'PUNCTUATION' && token.value === '{') depth++;
            if (token.type === 'PUNCTUATION' && token.value === '}') {
                depth--;
                if (depth === 0) return this.peek(offset + 1).type === 'OPERATOR' && this.peek(offset + 1).value === '=';
            }
        }
        return false;
    }

    private parsePrimary(): ASTNode {
        const token = this.currentToken();

        if (token.type === 'KEYWORD' && token.value === 'async') {
            this.consume();
            const expression = this.parsePrimary();
            if (expression.type === 'LambdaExpression') {
                expression.modifiers = [...(expression.modifiers || []), 'async'];
                expression.location.start = { line: token.line, column: token.column, offset: token.offset };
            } else {
                this.errors.push({ message: "Expected lambda after 'async'", line: token.line, column: token.column, length: token.value.length, severity: 'error' });
            }
            return expression;
        }

        if (token.type === 'NUMBER') {
            this.consume();
            return {
                type: 'NumberLiteral',
                value: parseFloat(token.value.replace(/_/g, '')),
                raw: token.value,
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + token.value.length, offset: token.offset + token.value.length }
                }
            };
        }

        if (token.type === 'STRING') {
            this.consume();
            // Backtick strings may contain `${expr}` interpolations (product InterpolatedString).
            if (token.value.startsWith('`') && token.value.endsWith('`')) {
                return this.parseInterpolatedStringLiteral(token);
            }
            return {
                type: 'StringLiteral',
                value: token.value.slice(1, -1), // Remove quotes
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + token.value.length, offset: token.offset + token.value.length }
                }
            };
        }

        if (token.type === 'KEYWORD' && (token.value === 'true' || token.value === 'false')) {
            this.consume();
            return {
                type: 'BooleanLiteral',
                value: token.value === 'true',
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + token.value.length, offset: token.offset + token.value.length }
                }
            };
        }

        if (token.type === 'KEYWORD' && (token.value === 'null' || token.value === 'undefined')) {
            this.consume();
            return {
                type: 'NullLiteral',
                value: null,
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + token.value.length, offset: token.offset + token.value.length }
                }
            };
        }

        // Handle 'this' keyword (grammar: primary = ... | "this")
        if (token.type === 'KEYWORD' && token.value === 'this') {
            this.consume();
            return {
                type: 'ThisExpression',
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + 4, offset: token.offset + 4 }
                }
            };
        }

        // Handle 'super' keyword (grammar: primary = ... | "super")
        if (token.type === 'KEYWORD' && token.value === 'super') {
            this.consume();
            return {
                type: 'SuperExpression',
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + 5, offset: token.offset + 5 }
                }
            };
        }

        // Handle 'match' expression (grammar: match_stmt used as expression)
        if (token.type === 'KEYWORD' && token.value === 'match') {
            return this.parseMatchExpression();
        }

        if (token.type === 'KEYWORD' && token.value === 'comptime') {
            const start = this.consume();
            const expression = this.parseExpression();
            return {
                type: 'ComptimeExpression',
                children: [expression],
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: expression.location.end
                }
            };
        }

        // Single identifier lambda: x -> x * 2 or x => x * 2
        // MUST check for lambda BEFORE plain identifier to handle x=>... correctly
        if (!this.parsingMatchGuard && token.type === 'IDENTIFIER' && (this.peek(1).value === '->' || this.peek(1).value === '=>')) {
            const param = this.consume();
            const paramNode: ASTNode = {
                type: 'Parameter',
                name: param.value,
                location: {
                    start: { line: param.line, column: param.column, offset: param.offset },
                    end: { line: param.line, column: param.column + param.value.length, offset: param.offset + param.value.length }
                }
            };
            return this.parseLambdaBody([paramNode], param);
        }

        if (token.type === 'IDENTIFIER') {
            this.consume();
            return {
                type: 'Identifier',
                name: token.value,
                location: {
                    start: { line: token.line, column: token.column, offset: token.offset },
                    end: { line: token.line, column: token.column + token.value.length, offset: token.offset + token.value.length }
                }
            };
        }

        // Lambda or grouped expression
        // Grammar: lambda_expr = "(" , [ param_list ] , ")" , ("=>" | "->") , ( expression | block )
        //                      | identifier , ("=>" | "->") , ( expression | block )
        if (this.match('PUNCTUATION', '(')) {
            // Could be lambda or grouping - need to look ahead
            const startToken = this.consume();

            // Check if this looks like a lambda parameter list
            if (this.match('PUNCTUATION', ')')) {
                // Empty params: () -> ... or () => ...
                const endToken = this.consume();
                if (this.match('OPERATOR', '->') || this.match('OPERATOR', '=>')) {
                    return this.parseLambdaBody([], startToken);
                }
                // Empty parens () is a unit type/empty tuple (not an error)
                return {
                    type: 'UnitLiteral',
                    value: '()',
                    location: {
                        start: { line: startToken.line, column: startToken.column, offset: startToken.offset },
                        end: { line: endToken.line, column: endToken.column + 1, offset: endToken.offset + 1 }
                    }
                };
            }

            // Check for identifier followed by : or , or ) -> which indicates lambda
            if (this.match('IDENTIFIER')) {
                // Lambda params: (a: int) -> or (a, b) -> or (a, b) =>
                // For (a) case, we must also check that ) is followed by -> or =>
                const isLambdaStart = this.isParenthesizedLambdaTail();

                if (isLambdaStart) {
                    // Parse as lambda parameters
                    const params: ASTNode[] = [];
                    let paramsValid = true;
                    while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
                        const param = this.parseParameter();
                        if (!param) {
                            paramsValid = false;
                        } else {
                            params.push(param);
                        }
                        if (this.match('PUNCTUATION', ',')) {
                            this.consume();
                        } else if (!this.match('PUNCTUATION', ')')) {
                            break;
                        }
                    }
                    this.expect('PUNCTUATION', ')');

                    if (paramsValid &&
                        (this.match('OPERATOR', '->') || this.match('OPERATOR', '=>'))) {
                        return this.parseLambdaBody(params, startToken);
                    }

                    // Not a lambda, but we already consumed params - this is an error
                    this.errors.push({
                        message: 'Expected => for lambda expression',
                        line: this.currentToken().line,
                        column: this.currentToken().column,
                        severity: 'error'
                    });
                }
            }

            // Regular grouped expression
            const expr = this.parseExpression();
            if (this.match('PUNCTUATION', ',')) {
                const elements: ASTNode[] = [expr];
                while (this.match('PUNCTUATION', ',')) {
                    this.consume();
                    if (this.match('PUNCTUATION', ')')) break;
                    elements.push(this.parseExpression());
                }
                const end = this.expect('PUNCTUATION', ')');
                return {
                    type: 'TupleLiteral',
                    children: elements,
                    location: {
                        start: { line: startToken.line, column: startToken.column, offset: startToken.offset },
                        end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
                    }
                };
            }
            this.expect('PUNCTUATION', ')');
            return expr;
        }

        if (this.match('PUNCTUATION', '[')) {
            return this.parseArrayLiteral();
        }

        if (this.match('PUNCTUATION', '{')) {
            return this.parseObjectLiteral();
        }

        if (this.match('PUNCTUATION', '@')) {
            const start = this.consume();
            const name = this.expect('IDENTIFIER');
            this.expect('PUNCTUATION', '(');
            const args: ASTNode[] = [];
            while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
                args.push(this.parseExpression());
                if (this.match('PUNCTUATION', ',')) this.consume();
            }
            const end = this.expect('PUNCTUATION', ')');
            return {
                type: 'MacroCallExpression',
                name: name.value,
                children: args,
                location: {
                    start: { line: start.line, column: start.column, offset: start.offset },
                    end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
                }
            };
        }

        // Let/mut binding expression (for if-let patterns: if (let x = expr))
        if (token.type === 'KEYWORD' && (token.value === 'let' || token.value === 'mut')) {
            const letToken = this.consume();
            if (this.match('IDENTIFIER')) {
                const name = this.consume();
                let type: string | undefined;
                if (this.match('PUNCTUATION', ':')) {
                    this.consume();
                    type = this.parseType();
                }
                if (this.match('OPERATOR', '=')) {
                    this.consume();
                    const value = this.parseExpression();
                    return {
                        type: 'LetBinding',
                        name: name.value,
                        dataType: type,
                        children: [value],
                        location: {
                            start: { line: letToken.line, column: letToken.column, offset: letToken.offset },
                            end: value.location.end
                        }
                    };
                }
                return {
                    type: 'LetBinding',
                    name: name.value,
                    dataType: type,
                    location: {
                        start: { line: letToken.line, column: letToken.column, offset: letToken.offset },
                        end: { line: name.line, column: name.column + name.value.length, offset: name.offset + name.value.length }
                    }
                };
            }
            // Fallback: just return as identifier-like node
            return {
                type: 'Identifier',
                name: letToken.value,
                location: {
                    start: { line: letToken.line, column: letToken.column, offset: letToken.offset },
                    end: { line: letToken.line, column: letToken.column + letToken.value.length, offset: letToken.offset + letToken.value.length }
                }
            };
        }

        // Error recovery
        this.errors.push({
            message: `Unexpected token: ${token.value}`,
            line: token.line,
            column: token.column,
            severity: 'error'
        });
        this.consume();

        return {
            type: 'Error',
            value: token.value,
            location: {
                start: { line: token.line, column: token.column, offset: token.offset },
                end: { line: token.line, column: token.column + (token.value?.length || 1), offset: token.offset + (token.value?.length || 1) }
            }
        };
    }

    private parseArrayLiteral(): ASTNode {
        const start = this.consume(); // [
        const elements: ASTNode[] = [];

        while (!this.match('PUNCTUATION', ']') && !this.match('EOF')) {
            if (this.match('OPERATOR', '...')) {
                const spreadToken = this.consume();
                const value = this.parseExpression();
                elements.push({
                    type: 'SpreadElement',
                    children: [value],
                    location: {
                        start: { line: spreadToken.line, column: spreadToken.column, offset: spreadToken.offset },
                        end: value.location.end
                    }
                });
            } else {
                elements.push(this.parseExpression());
            }
            if (this.match('PUNCTUATION', ',')) {
                this.consume();
            }
        }

        const end = this.expect('PUNCTUATION', ']');

        return {
            type: 'ArrayLiteral',
            children: elements,
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
            }
        };
    }

    /**
     * Parse a backtick string that contains `${…}` into InterpolatedString parts.
     * Expression segments are re-parsed so diagnostics/completion see identifiers.
     */
    private parseInterpolatedStringLiteral(token: Token): ASTNode {
        const location = {
            start: { line: token.line, column: token.column, offset: token.offset },
            end: offsetToLocation(this.text, token.offset + token.value.length)
        };
        const inner = token.value.slice(1, -1);
        const parts: ASTNode[] = [];
        let i = 0;
        let litStart = 0;

        const pushLiteral = (text: string) => {
            if (text.length === 0) {
                return;
            }
            for (let index = 0; index < text.length; index++) {
                if (text[index] !== '\\' || index + 1 >= text.length) continue;
                const escape = text[++index];
                if ((escape >= '1' && escape <= '9') ||
                    (escape === '0' && text[index + 1] >= '0' && text[index + 1] <= '9')) {
                    const at = offsetToLocation(this.text, token.offset + 1 + litStart + index - 1);
                    this.errors.push({ message: 'Invalid template escape', line: at.line, column: at.column, length: 2, severity: 'error' });
                    continue;
                }
                if (escape !== 'x' && escape !== 'u') continue;
                const tail = text.slice(index + 1);
                const matched = escape === 'u' && tail.startsWith('{')
                    ? /^\{([0-9a-fA-F]+)\}/.exec(tail)
                    : new RegExp(`^([0-9a-fA-F]{${escape === 'x' ? 2 : 4}})`).exec(tail);
                const codepoint = matched ? Number.parseInt(matched[1], 16) : -1;
                const pair = matched && escape === 'u' && codepoint >= 0xd800 && codepoint <= 0xdbff
                    ? /^\\u(?:\{([0-9a-fA-F]+)\}|([0-9a-fA-F]{4}))/.exec(tail.slice(matched[0].length)) : null;
                const low = pair ? Number.parseInt(pair[1] || pair[2], 16) : -1;
                const validPair = low >= 0xdc00 && low <= 0xdfff;
                if (!matched || codepoint > 0x10ffff ||
                    (codepoint >= 0xd800 && codepoint <= 0xdfff && !validPair)) {
                    const at = offsetToLocation(this.text, token.offset + 1 + litStart + index - 1);
                    this.errors.push({ message: 'Invalid template escape', line: at.line, column: at.column, length: 2, severity: 'error' });
                } else {
                    index += matched[0].length + (validPair ? pair![0].length : 0);
                }
            }
            parts.push({
                type: 'StringLiteral',
                value: text,
                location
            });
        };

        while (i < inner.length) {
            if (inner[i] === '\\' && i + 1 < inner.length) {
                i += 2;
                continue;
            }
            if (inner[i] === '$' && i + 1 < inner.length && inner[i + 1] === '{') {
                pushLiteral(inner.slice(litStart, i));
                i += 2;
                const exprStart = i;
                const end = interpolationEnd(inner, i);
                i = end < 0 ? inner.length : end;
                const exprSource = inner.slice(exprStart, i);
                const expr = this.parseEmbeddedExpression(exprSource, token.offset + 1 + exprStart);
                if (expr) {
                    parts.push(expr);
                }
                if (i < inner.length && inner[i] === '}') {
                    i++;
                } else {
                    const start = offsetToLocation(this.text, token.offset + 1 + exprStart - 2);
                    this.errors.push({ message: 'Unterminated template interpolation', line: start.line, column: start.column, length: 2, severity: 'error' });
                }
                litStart = i;
                continue;
            }
            i++;
        }
        pushLiteral(inner.slice(litStart));

        if (parts.length === 0) {
            return {
                type: 'StringLiteral',
                value: inner,
                location
            };
        }
        if (parts.length === 1 && parts[0].type === 'StringLiteral') {
            return parts[0];
        }

        return {
            type: 'InterpolatedString',
            children: parts,
            location
        };
    }

    private parseEmbeddedExpression(
        source: string,
        offset: number
    ): ASTNode | null {
        const base = offsetToLocation(this.text, offset);
        if (!source.trim()) {
            this.errors.push({ message: 'Expected template interpolation expression', line: base.line, column: base.column, severity: 'error' });
            return null;
        }
        const result = new VJParser().parseExpressionText(source, false);
        this.errors.push(...result.errors.map(error => shiftParseErrorAbsolute(error, offset, base.line, base.column)));
        return result.expr ? shiftAstNodeAbsolute(result.expr, offset, base.line, base.column) : null;
    }

    private parseObjectLiteral(): ASTNode {
        const start = this.consume(); // {
        const properties: ASTNode[] = [];

        while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
            // Object spread: { ...expr, key: value } (product grammar; array spread remains rejected by compiler)
            if (this.match('OPERATOR', '...')) {
                const spreadTok = this.consume();
                const expr = this.parseExpression();
                properties.push({
                    type: 'SpreadElement',
                    children: [expr],
                    location: {
                        start: { line: spreadTok.line, column: spreadTok.column, offset: spreadTok.offset },
                        end: expr.location.end
                    }
                });
                if (this.match('PUNCTUATION', ',')) {
                    this.consume();
                }
                continue;
            }

            let keyName: string;
            let keyToken: Token;

            // Support both identifier and string literal keys
            if (this.match('STRING')) {
                keyToken = this.consume();
                keyName = keyToken.value.slice(1, -1); // Remove quotes
            } else {
                keyToken = this.expect('IDENTIFIER');
                keyName = keyToken.value;
            }

            let value: ASTNode;

            // Shorthand property: { x } is equivalent to { x: x }
            if (this.match('PUNCTUATION', ',') || this.match('PUNCTUATION', '}')) {
                // Shorthand - value is same as key
                value = {
                    type: 'Identifier',
                    name: keyName,
                    location: {
                        start: { line: keyToken.line, column: keyToken.column, offset: keyToken.offset },
                        end: { line: keyToken.line, column: keyToken.column + keyName.length, offset: keyToken.offset + keyName.length }
                    }
                };
            } else {
                this.expect('PUNCTUATION', ':');
                value = this.parseExpression();
            }

            properties.push({
                type: 'Property',
                name: keyName,
                children: [value],
                location: {
                    start: { line: keyToken.line, column: keyToken.column, offset: keyToken.offset },
                    end: value.location.end
                }
            });

            if (this.match('PUNCTUATION', ',')) {
                this.consume();
            }
        }

        const end = this.expect('PUNCTUATION', '}');

        return {
            type: 'ObjectLiteral',
            children: properties,
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
            }
        };
    }

    // Parse lambda body after -> token
    // Grammar: lambda_expr = ... "->" , ( expression | block )
    private parseLambdaBody(params: ASTNode[], startToken: Token): ASTNode {
        this.consume(); // ->

        let body: ASTNode;
        if (this.match('PUNCTUATION', '{')) {
            body = this.parseBlock();
        } else {
            body = this.parseExpression();
        }

        return {
            type: 'LambdaExpression',
            children: [...params, body],
            location: {
                start: { line: startToken.line, column: startToken.column, offset: startToken.offset },
                end: body.location.end
            }
        };
    }

    private parseImplBlock(): ASTNode {
        const start = this.consume(); // impl

        // Parse optional generic type parameters: impl<T>
        let typeParams: string[] = [];
        if (this.match('OPERATOR', '<')) {
            typeParams = this.parseTypeParameters();
        }

        const firstName = this.expect('IDENTIFIER');
        let firstNameText = firstName.value;
        while (this.match('PUNCTUATION', '.') || this.match('OPERATOR', '.') || this.match('OPERATOR', '::')) {
            const separator = this.consume();
            firstNameText += separator.value + this.expect('IDENTIFIER').value;
        }
        if (this.match('OPERATOR', '<')) {
            firstNameText += this.parseGenericSuffix();
        }

        // Check for 'impl Interface for Type { ... }' syntax
        let typeName: string;
        let interfaceName: string | undefined;
        if (this.match('KEYWORD', 'for')) {
            this.consume(); // for
            interfaceName = firstNameText;
            const typeToken = this.expect('IDENTIFIER');
            typeName = typeToken.value;
            while (this.match('PUNCTUATION', '.') || this.match('OPERATOR', '.') || this.match('OPERATOR', '::')) {
                const separator = this.consume();
                typeName += separator.value + this.expect('IDENTIFIER').value;
            }
            if (this.match('OPERATOR', '<')) {
                typeName += this.parseGenericSuffix();
            }
        } else {
            typeName = firstNameText;
        }

        this.expect('PUNCTUATION', '{');
        const methods: ASTNode[] = [];

        while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
            // Skip preprocessor directives
            if (this.currentToken().type === 'PREPROCESSOR') {
                this.tokenIndex++;
                continue;
            }
            if (this.match('KEYWORD', 'pub') || this.match('KEYWORD', 'static') ||
                this.match('KEYWORD', 'async')) {
                methods.push(this.parseWithModifier(this.currentToken().value));
            } else if (this.match('KEYWORD', 'func') || this.match('KEYWORD', 'fn')) {
                methods.push(this.parseFunctionDeclaration());
            } else {
                // Skip unexpected tokens
                this.consume();
            }
        }

        const end = this.expect('PUNCTUATION', '}');

        return {
            type: 'ImplBlock',
            name: typeName,
            dataType: typeParams.length > 0 ? `<${typeParams.join(', ')}>` : undefined,
            value: interfaceName, // Store the interface name in value field
            children: methods,
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
            }
        };
    }

    private parseMacroDeclaration(): ASTNode {
        const start = this.consume();
        const name = this.expect('IDENTIFIER');
        this.expect('PUNCTUATION', '(');
        const params: ASTNode[] = [];
        while (!this.match('PUNCTUATION', ')') && !this.match('EOF')) {
            const param = this.expect('IDENTIFIER');
            params.push({ type: 'Parameter', name: param.value, location: {
                start: { line: param.line, column: param.column, offset: param.offset },
                end: { line: param.line, column: param.column + param.value.length, offset: param.offset + param.value.length }
            }});
            if (this.match('PUNCTUATION', ',')) this.consume();
        }
        this.expect('PUNCTUATION', ')');
        const body = this.parseBlock();
        return {
            type: 'MacroDeclaration',
            name: name.value,
            children: [...params, body],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: body.location.end
            }
        };
    }

    private parseComptimeStatement(): ASTNode {
        const start = this.consume();
        const body = this.parseBlock();
        return {
            type: 'ComptimeStatement',
            children: [body],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: body.location.end
            }
        };
    }

    private parseDeferStatement(): ASTNode {
        const start = this.consume(); // defer

        // defer can be followed by an expression or a block
        let body: ASTNode;
        if (this.match('PUNCTUATION', '{')) {
            body = this.parseBlock();
        } else {
            body = this.parseExpression();
            if (this.match('PUNCTUATION', ';')) {
                this.consume();
            }
        }

        return {
            type: 'DeferStatement',
            children: [body],
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: body.location.end
            }
        };
    }

    private parseModuleDeclaration(): ASTNode {
        const start = this.consume(); // mod
        const name = this.expect('IDENTIFIER');

        this.expect('PUNCTUATION', '{');
        const declarations: ASTNode[] = [];

        while (!this.match('PUNCTUATION', '}') && !this.match('EOF')) {
            const stmt = this.parseStatement();
            if (stmt) {
                declarations.push(stmt);
            }
        }

        const end = this.expect('PUNCTUATION', '}');

        return {
            type: 'ModuleDeclaration',
            name: name.value,
            children: declarations,
            location: {
                start: { line: start.line, column: start.column, offset: start.offset },
                end: { line: end.line, column: end.column + 1, offset: end.offset + 1 }
            }
        };
    }
}

const EXPRESSION_AST_TYPES = new Set([
    'Identifier',
    'NumberLiteral',
    'StringLiteral',
    'BooleanLiteral',
    'NullLiteral',
    'BinaryExpression',
    'UnaryExpression',
    'CallExpression',
    'MemberExpression',
    'IndexExpression',
    'AssignmentExpression',
    'ConditionalExpression',
    'CastExpression',
    'AwaitExpression',
    'ArrayLiteral',
    'ObjectLiteral',
    'Property',
    'SpreadElement',
    'ParenthesizedExpression',
    'TemplateLiteral',
    'LambdaExpression',
    'RangeExpression',
    'NullishCoalescingExpression',
    'OptionalMemberExpression'
]);

function isExpressionAstNode(node: ASTNode): boolean {
    return EXPRESSION_AST_TYPES.has(node.type);
}

/** True when `(` / `)` counts match and never go negative (strings ignored coarsely). */
function isBalancedParens(text: string): boolean {
    let depth = 0;
    let inString: '"' | "'" | '`' | null = null;
    let escape = false;
    for (let i = 0; i < text.length; i++) {
        const ch = text[i];
        if (inString) {
            if (escape) {
                escape = false;
                continue;
            }
            if (ch === '\\' && inString !== '`') {
                escape = true;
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
        if (ch === '/' && text[i + 1] === '*') {
            i += 2;
            while (i + 1 < text.length && !(text[i] === '*' && text[i + 1] === '/')) {
                i++;
            }
            i++;
            continue;
        }
        if (ch === '(') {
            depth++;
        } else if (ch === ')') {
            depth--;
            if (depth < 0) {
                return false;
            }
        }
    }
    return depth === 0;
}

/** True when `{` / `}` counts match and never go negative (strings ignored coarsely). */
function isBalancedBraces(text: string): boolean {
    let depth = 0;
    let inString: '"' | "'" | '`' | null = null;
    let escape = false;
    for (let i = 0; i < text.length; i++) {
        const ch = text[i];
        if (inString) {
            if (escape) {
                escape = false;
                continue;
            }
            if (ch === '\\' && inString !== '`') {
                escape = true;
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
        if (ch === '/' && text[i + 1] === '*') {
            i += 2;
            while (i + 1 < text.length && !(text[i] === '*' && text[i + 1] === '/')) {
                i++;
            }
            i++;
            continue;
        }
        if (ch === '{') {
            depth++;
        } else if (ch === '}') {
            depth--;
            if (depth < 0) {
                return false;
            }
        }
    }
    return depth === 0;
}

function commonPrefixLength(a: string, b: string): number {
    const max = Math.min(a.length, b.length);
    let i = 0;
    while (i < max && a[i] === b[i]) {
        i++;
    }
    return i;
}

function commonSuffixLength(a: string, b: string, prefixLen: number): number {
    const max = Math.min(a.length - prefixLen, b.length - prefixLen);
    let i = 0;
    while (i < max && a[a.length - 1 - i] === b[b.length - 1 - i]) {
        i++;
    }
    return i;
}

function offsetToLocation(text: string, offset: number): { line: number; column: number; offset: number } {
    let line = 1;
    let column = 1;
    const end = Math.min(Math.max(offset, 0), text.length);
    for (let i = 0; i < end; i++) {
        if (text[i] === '\n') {
            line++;
            column = 1;
        } else {
            column++;
        }
    }
    return { line, column, offset: end };
}

function shiftPosition(
    pos: { line: number; column: number; offset: number },
    delta: number,
    text: string,
    editPrefix: number
): { line: number; column: number; offset: number } {
    if (pos.offset < editPrefix) {
        return { ...pos };
    }
    const nextOffset = Math.max(0, pos.offset + delta);
    const loc = offsetToLocation(text, nextOffset);
    return loc;
}

function shiftAstNode(node: ASTNode, delta: number, text: string, editPrefix: number): ASTNode {
    if (delta === 0) {
        return node;
    }
    const clone: ASTNode = {
        ...node,
        location: {
            start: shiftPosition(node.location.start, delta, text, editPrefix),
            end: shiftPosition(node.location.end, delta, text, editPrefix)
        }
    };
    if (node.sourceNameLocation) {
        clone.sourceNameLocation = {
            start: shiftPosition(node.sourceNameLocation.start, delta, text, editPrefix),
            end: shiftPosition(node.sourceNameLocation.end, delta, text, editPrefix)
        };
    }
    if (node.children) {
        clone.children = node.children.map(child => shiftAstNode(child, delta, text, editPrefix));
    }
    return clone;
}

function shiftAstNodeAbsolute(
    node: ASTNode,
    baseOffset: number,
    baseLine: number,
    baseColumn: number
): ASTNode {
    const shiftPos = (pos: { line: number; column: number; offset: number }) => {
        const line = pos.line + baseLine - 1;
        const column = pos.line === 1 ? pos.column + baseColumn - 1 : pos.column;
        return {
            line,
            column,
            offset: pos.offset + baseOffset
        };
    };
    const clone: ASTNode = {
        ...node,
        location: {
            start: shiftPos(node.location.start),
            end: shiftPos(node.location.end)
        }
    };
    if (node.sourceNameLocation) {
        clone.sourceNameLocation = {
            start: shiftPos(node.sourceNameLocation.start),
            end: shiftPos(node.sourceNameLocation.end)
        };
    }
    if (node.children) {
        clone.children = node.children.map(child =>
            shiftAstNodeAbsolute(child, baseOffset, baseLine, baseColumn)
        );
    }
    return clone;
}

function shiftParseErrorAbsolute(
    err: ParseError,
    baseOffset: number,
    baseLine: number,
    baseColumn: number
): ParseError {
    const line = err.line + baseLine - 1;
    const column = err.line === 1 ? err.column + baseColumn - 1 : err.column;
    return {
        ...err,
        line,
        column,
        ...( { offset: ((err as ParseError & { offset?: number }).offset ?? 0) + baseOffset } as object)
    };
}
