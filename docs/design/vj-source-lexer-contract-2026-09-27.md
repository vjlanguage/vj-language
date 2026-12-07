# Replacement Source Lexer

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
Date: 2026-09-27
Status: The shared lexer and module parser are implemented in the separate Rust/Cargo frontend. Full VJ language coverage and product parity are not established.

Tokens borrow spelling from the immutable source through half-open UTF-8 byte spans. The lexer records line breaks and recognizes identifiers, numbers, strings, templates, punctuation, and operators. The parser owns statement-boundary rules; VJ does not synthesize semicolon tokens. A line break terminates a complete statement, while expression parsing keeps valid continuations attached.

Template literals are parsed, including nested interpolation expressions. The earlier opaque-template description and the original 121-file corpus snapshot are historical and do not describe current parser coverage.

## Owners and regression coverage

- [`lexer.rs`](../../engine/rust/src/lexer.rs) defines token kinds and source spans, Unicode identifier rules, maximal-munch operators, numeric forms, and source-offset errors.
- [`syntax.rs`](../../engine/rust/src/syntax.rs) parses modules and template expressions and applies newline-aware statement termination.
- [`module_graph.rs`](../../engine/rust/src/module_graph.rs) admits parsed modules into the Rust compilation graph.
- Lexer and parser fixtures cover borrowed spans, operators, malformed forms, nested templates, source offsets, and newline-terminated statements.

These implementation facts do not establish complete language coverage or an end-to-end performance gain. Current product selection and Rust/C++ scope are documented in the [architecture map](vj-current-architecture-2026-11-09.md).
