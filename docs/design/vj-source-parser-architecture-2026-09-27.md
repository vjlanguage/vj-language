# Source Parser Architecture Decision

Date: 2026-09-27. This scoped decision records the selected parser shape; it does
not establish full-language or whole-product acceptance.

Use recursive descent for module items and statements, precedence climbing for
expressions, and source-backed spans for syntax names. The module graph derives
static imports from parsed AST items so parsing and import discovery share one
syntax owner. Unsupported syntax fails parsing instead of being skipped.

The current Rust owners are [`syntax.rs`](../../engine/rust/src/syntax.rs),
[`source_parser.rs`](../../engine/rust/src/source_parser.rs), and
[`module_graph.rs`](../../engine/rust/src/module_graph.rs). Focused parser tests in
those files cover declarations, precedence, spans, templates, imports, and
malformed syntax. The parser returns no partial module after a syntax error;
the maintained malformed-module fixture observes the first error.

The earlier 121-file corpus count is a dated survey, not a current regression
gate. The repository contains no maintained fixture asserting that corpus
count or complete grammar coverage. See the
[current architecture map](vj-current-architecture-2026-11-09.md) for product
routing.
