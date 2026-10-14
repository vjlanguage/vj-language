# Replacement Source Lexer Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-27
Status: Corpus-tested token/source-span lexer implemented; full language coverage incomplete
Scope: The replacement frontend's shared source scanner and its first static-import consumer

## Decision

The replacement frontend has one lexer owner that converts immutable UTF-8 source into an ordered token stream. Tokens retain half-open byte start/end offsets and whether a line terminator occurred before them. The static import parser consumes this stream; it no longer owns or rescans lexical state for source keywords.

The lexer emits identifier, integer, float, quoted-string, template, punctuation, and operator token kinds. It stores no identifier or operator spelling in each token; consumers recover token text from the source span. The static import parser therefore allocates binding names and decoded module specifiers only when those values escape into the module graph. Unicode identifiers follow Unicode XID_Start/XID_Continue with underscore permitted at the start. Operators use longest-match tokenization from an explicit lexical table. The selected number forms are decimal integers/floats and `0x`/`0b`/`0o` integers, with `_` separators between digits; numeric suffixes are rejected.

The initial corpus check covered 121 non-test VJ source files under VJBlog, `stdlib/express`, and `stdlib/std`. These files use identifiers, decimal integer/float literals, quoted strings, both explicit semicolons and newline-terminated statements, grouping delimiters, `->`, arithmetic/comparison/logical operators, and null-coalescing `??`. They did not contain template literals, but templates are currently tokenized opaquely so their text cannot manufacture import declarations. This corpus is evidence for the selected application slice, not a complete language specification. Raw/byte strings, character literals, regex lexical goals, numeric suffixes, macros, and interpolation ASTs remain unimplemented or unselected.

VJ does not copy Go's automatic semicolon insertion rule. The source corpus disproves the earlier assumption that semicolons are required: many standard-library statements omit them and end at a line break. The lexer preserves the line-break bit; the parser accepts a statement terminator at an explicit semicolon, a line break after a complete statement, a closing block delimiter, or end of file. This is parser grammar behavior rather than insertion of synthetic semicolon tokens. Continuation remains controlled by expression parsing, so a following operator/call/member continuation stays attached to its expression.

## Mature implementation evidence

- The Go specification defines lexical token classes and precisely places automatic semicolon insertion in tokenization. This is a clean example of making newline semantics an explicit lexer contract; VJ adopts explicit token/source-position boundaries, not Go's semicolon rule. See [The Go Programming Language Specification](https://go.dev/ref/spec) and the [Go compiler scanner](https://go.dev/src/cmd/compile/internal/syntax/scanner.go).
- The Rust Reference defines a small set of lexical token families that the syntactic grammar consumes. This supports separating lexical recognition from declaration parsing; it does not dictate VJ's grammar or token representation. See [Rust tokens](https://doc.rust-lang.org/reference/tokens.html).
- rustc splits low-level token recognition from parser-specific spans, diagnostics, and interning. Its low-level lexer works over source text and returns token kinds paired with original text/length information. VJ adopts the source-span/no-per-token-spelling direction, while keeping VJ diagnostics in its current frontend layer. This reduces token-owned spelling copies by construction; end-to-end performance impact remains unmeasured. See [rustc_lexer design documentation](https://doc.rust-lang.org/nightly/nightly-rustc/rustc_lexer/index.html) and [rustc lexer source](https://github.com/rust-lang/rust/blob/main/compiler/rustc_lexer/src/lib.rs).
- ECMAScript templates require lexical context to distinguish template text from interpolation expressions. VJ's initial scanner treats template contents as opaque for static-import extraction, but correctly balances nested interpolation delimiters and nested templates instead of tokenizing their contents as top-level declarations. VJ has not adopted the full ECMAScript lexical-goal machinery. See [ECMA-262 lexical grammar](https://tc39.es/ecma262/#sec-ecmascript-language-lexical-grammar).

## Invariants

- Token spans are half-open UTF-8 byte ranges into the source buffer that owns them.
- Tokens are emitted in source order and never own or duplicate identifier/operator spelling. A parser may allocate decoded literal data only when that value must outlive the token stream.
- Comments and literal contents cannot manufacture top-level declaration tokens.
- Unterminated comments, strings, templates, and template interpolations produce deterministic source offsets.
- The lexer does not resolve names, load modules, or perform semantic work.
- The source parser consumes lexer tokens and emits static import declarations as module AST items. Imported/local identifier bindings retain source spans in the AST; their text is materialized when the module graph passes bindings to the resolver. The quoted module specifier is decoded once into the import node because resolution needs its semantic string value. Dynamic `import(...)` remains an expression and is not included in the static graph.
- Line terminator presence is preserved as metadata and interpreted by parser productions; no synthetic semicolon tokens are inserted.
- Unknown source characters and malformed numeric/comment/string/template forms fail with a source byte offset instead of becoming an undifferentiated token.

## Migration and acceptance

1. Expand token categories according to the selected language syntax before building the AST parser; do not let placeholder token kinds silently count as valid syntax.
2. Add lexer fixtures for every admitted literal, comment, operator, delimiter, and malformed form, plus the full representative application source corpus.
3. Only publish parsed modules after full syntax validation; import scanning alone must never be treated as parsing a program.

The lexer is not accepted as a performance improvement without end-to-end measurements. Its immediate gate is correctness and shared ownership of tokenization.
