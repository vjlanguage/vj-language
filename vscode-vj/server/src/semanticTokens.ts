/**
 * Semantic tokens from the document symbol table (declarations + references).
 */

export const SEMANTIC_TOKEN_TYPES = [
    'namespace',
    'type',
    'class',
    'enum',
    'interface',
    'struct',
    'typeParameter',
    'parameter',
    'variable',
    'property',
    'enumMember',
    'function',
    'method',
    'macro',
    'keyword',
    'modifier',
    'comment',
    'string',
    'number',
    'regexp',
    'operator'
] as const;

export const SEMANTIC_TOKEN_MODIFIERS = [
    'declaration',
    'definition',
    'readonly',
    'static',
    'deprecated',
    'abstract',
    'async',
    'modification',
    'documentation',
    'defaultLibrary'
] as const;

export interface SemanticTokenSpan {
    /** 0-based line. */
    line: number;
    /** 0-based character. */
    character: number;
    length: number;
    typeIndex: number;
    modifiers: number;
}

export interface SemanticTokenSymbolLike {
    name: string;
    kind: string;
    location?: {
        line: number;
        column: number;
        endLine?: number;
        endColumn?: number;
    };
}

export interface SemanticTokenReferenceLike {
    line: number;
    column: number;
}

const TYPE_INDEX: Record<(typeof SEMANTIC_TOKEN_TYPES)[number], number> = Object.fromEntries(
    SEMANTIC_TOKEN_TYPES.map((t, i) => [t, i])
) as Record<(typeof SEMANTIC_TOKEN_TYPES)[number], number>;

const MOD_INDEX: Record<(typeof SEMANTIC_TOKEN_MODIFIERS)[number], number> = Object.fromEntries(
    SEMANTIC_TOKEN_MODIFIERS.map((m, i) => [m, i])
) as Record<(typeof SEMANTIC_TOKEN_MODIFIERS)[number], number>;

function modBit(name: (typeof SEMANTIC_TOKEN_MODIFIERS)[number]): number {
    return 1 << MOD_INDEX[name];
}

function kindToTokenType(kind: string): number | undefined {
    switch (kind) {
        case 'function':
            return TYPE_INDEX.function;
        case 'method':
            return TYPE_INDEX.method;
        case 'macro':
            return TYPE_INDEX.macro;
        case 'struct':
            return TYPE_INDEX.struct;
        case 'class':
            return TYPE_INDEX.class;
        case 'enum':
            return TYPE_INDEX.enum;
        case 'enumMember':
        case 'enum-member':
            return TYPE_INDEX.enumMember;
        case 'interface':
            return TYPE_INDEX.interface;
        case 'type':
        case 'typeAlias':
            return TYPE_INDEX.type;
        case 'parameter':
            return TYPE_INDEX.parameter;
        case 'property':
        case 'field':
            return TYPE_INDEX.property;
        case 'module':
        case 'namespace':
            return TYPE_INDEX.namespace;
        case 'constant':
        case 'variable':
            return TYPE_INDEX.variable;
        default:
            return undefined;
    }
}

function kindModifiers(kind: string, isDeclaration: boolean): number {
    let mods = 0;
    if (isDeclaration) {
        mods |= modBit('declaration') | modBit('definition');
    }
    if (kind === 'constant') {
        mods |= modBit('readonly');
    }
    return mods;
}

/**
 * Flatten interface/struct child members (e.g. interface `MethodSignature`s)
 * into the top-level list used for semantic tokens.
 */
export function flattenNestedSemanticSymbols(
    symbols: Array<SemanticTokenSymbolLike & { children?: SemanticTokenSymbolLike[] }>
): SemanticTokenSymbolLike[] {
    const out: SemanticTokenSymbolLike[] = [];
    for (const sym of symbols) {
        out.push(sym);
        for (const child of sym.children || []) {
            if (child.kind === 'method' || child.kind === 'field' || child.kind === 'property') {
                out.push(child);
            }
        }
    }
    return out;
}

/**
 * Build sorted, deduped semantic-token spans for a document's symbols/refs.
 * `extraSpans` merges additional ranges (e.g. `recv.method` call-site methods).
 */
export function collectSemanticTokenSpans(
    symbols: SemanticTokenSymbolLike[],
    findReferences: (name: string) => SemanticTokenReferenceLike[],
    extraSpans: SemanticTokenSpan[] = []
): SemanticTokenSpan[] {
    const byKey = new Map<string, SemanticTokenSpan>();

    const push = (
        line: number,
        character: number,
        length: number,
        typeIndex: number,
        modifiers: number
    ): void => {
        if (line < 0 || character < 0 || length <= 0) {
            return;
        }
        // Symbol and call-site spans precede lexical fallbacks at the same range.
        const key = `${line}:${character}:${length}`;
        const prev = byKey.get(key);
        if (prev) {
            if (prev.typeIndex === typeIndex) prev.modifiers |= modifiers;
            return;
        }
        byKey.set(key, { line, character, length, typeIndex, modifiers });
    };

    for (const sym of symbols) {
        const typeIndex = kindToTokenType(sym.kind);
        if (typeIndex === undefined) {
            continue;
        }

        if (sym.location) {
            push(
                sym.location.line,
                sym.location.column,
                sym.name.length,
                typeIndex,
                kindModifiers(sym.kind, true)
            );
        }

        for (const ref of findReferences(sym.name)) {
            const isDecl =
                !!sym.location &&
                ref.line === sym.location.line &&
                ref.column === sym.location.column;
            push(
                ref.line,
                ref.column,
                sym.name.length,
                typeIndex,
                kindModifiers(sym.kind, isDecl)
            );
        }
    }

    for (const span of extraSpans) {
        push(span.line, span.character, span.length, span.typeIndex, span.modifiers);
    }

    return Array.from(byKey.values()).sort((a, b) =>
        a.line !== b.line ? a.line - b.line : a.character - b.character
    );
}

/** Token type index for `method` (for call-site method spans). */
export const SEMANTIC_TOKEN_METHOD_INDEX = TYPE_INDEX.method;

export const SEMANTIC_TOKEN_KEYWORD_INDEX = TYPE_INDEX.keyword;
export const SEMANTIC_TOKEN_OPERATOR_INDEX = TYPE_INDEX.operator;

const MODIFIER_KEYWORDS = new Set([
    'pub',
    'static',
    'readonly',
    'async',
    'mut',
    'export',
    'override'
]);

const BUILTIN_TYPE_NAMES = new Set([
    'int',
    'float',
    'string',
    'bool',
    'void',
    'any',
    'object',
    'unknown'
]);

export interface LexicalTokenLike {
    type: string;
    value: string;
    line: number;
    column: number;
}

/**
 * Map lexer tokens (keywords, operators, literals, builtins, comments) to
 * semantic spans. Complements symbol-table spans; TextMate remains a fallback
 * for uncovered text (e.g. punctuation).
 */
export function collectLexicalSemanticTokenSpans(
    tokens: LexicalTokenLike[]
): SemanticTokenSpan[] {
    const spans: SemanticTokenSpan[] = [];

    for (const token of tokens) {
        if (!token.value || token.line < 1 || token.column < 1) {
            continue;
        }
        const line = token.line - 1;
        const character = token.column - 1;
        const length = token.value.length;
        if (length <= 0) {
            continue;
        }

        switch (token.type) {
            case 'KEYWORD':
                spans.push({
                    line,
                    character,
                    length,
                    typeIndex: MODIFIER_KEYWORDS.has(token.value)
                        ? TYPE_INDEX.modifier
                        : TYPE_INDEX.keyword,
                    modifiers: 0
                });
                break;
            case 'OPERATOR':
                spans.push({
                    line,
                    character,
                    length,
                    typeIndex: TYPE_INDEX.operator,
                    modifiers: 0
                });
                break;
            case 'STRING':
                // TextMate owns template delimiters, literal fragments and embedded expressions.
                if (token.value.startsWith('`')) break;
                spans.push({
                    line,
                    character,
                    length,
                    typeIndex: TYPE_INDEX.string,
                    modifiers: 0
                });
                break;
            case 'NUMBER':
                spans.push({
                    line,
                    character,
                    length,
                    typeIndex: TYPE_INDEX.number,
                    modifiers: 0
                });
                break;
            case 'PREPROCESSOR':
                spans.push({
                    line,
                    character,
                    length,
                    typeIndex: TYPE_INDEX.macro,
                    modifiers: 0
                });
                break;
            case 'COMMENT':
                pushCommentSemanticSpans(spans, token);
                break;
            case 'IDENTIFIER':
                if (BUILTIN_TYPE_NAMES.has(token.value)) {
                    spans.push({
                        line,
                        character,
                        length,
                        typeIndex: TYPE_INDEX.type,
                        modifiers: modBit('defaultLibrary')
                    });
                }
                break;
            default:
                break;
        }
    }

    return spans;
}

/** Split a (possibly multi-line) COMMENT token into one span per source line. */
function pushCommentSemanticSpans(
    spans: SemanticTokenSpan[],
    token: LexicalTokenLike
): void {
    const isDoc =
        token.value.startsWith('///') ||
        token.value.startsWith('/**') ||
        token.value.startsWith('/*!');
    const modifiers = isDoc ? modBit('documentation') : 0;
    const parts = token.value.split('\n');
    for (let i = 0; i < parts.length; i++) {
        const part = parts[i];
        if (part.length <= 0) {
            continue;
        }
        spans.push({
            line: token.line - 1 + i,
            character: i === 0 ? token.column - 1 : 0,
            length: part.length,
            typeIndex: TYPE_INDEX.comment,
            modifiers
        });
    }
}
