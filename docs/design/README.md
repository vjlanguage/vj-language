# Design Documentation

## Purpose
Architecture, parser, IR, type system, and migration-related design decisions for VJ Language.

## Current architecture

- [Current architecture map](vj-current-architecture-2026-11-09.md)

## Product policy reference

[Agent-first direction and change review](vj-agent-first-direction-2026-10-02.md)
records product-level placement and priority decisions. Consult it when a change
needs that judgment.

## Dated design records

The records below are not a current implementation coverage matrix. Check each
record's status, implementation scope, and evidence. Rust replacement decisions
and later C++ records have different owners; consult the current architecture map
for active product routing, then verify implementation claims in source and tests.
No host language is selected by this index. Retired queues remain historical.


### Replacement decisions recorded in September 2026
- `vj-source-parser-architecture-2026-09-27.md` - Replacement source parser architecture; dated parser design and implementation scope
- `vj-source-frontend-module-graph-decision-2026-09-27.md` - Compilation-session module graph and eager static-check boundary
- `vj-source-lexer-contract-2026-09-27.md` - Replacement source token and span contract
- `vj-package-resolution-decision-2026-09-27.md` - Versioned package and import resolution policy
- `vj-replacement-implementation-language-decision-2026-09-27.md` - Rust/Cargo host implementation decision
- `vj-semantic-validation-timing-decision-2026-09-27.md` - Complete static validation timing policy
- `vj-semantic-checker-architecture-2026-09-27.md` - Graph-wide declarations, canonical function signatures, initial body rules, and eager-checking architecture
- `vj-prelude-and-host-intrinsic-boundary-2026-09-28.md` - Minimal language prelude, imported standard-library APIs, and restricted host intrinsic boundary
- `vj-filesystem-runtime-boundary-2026-09-28.md` - Path and metadata boundary; async file IO and worker ownership contract
- `vj-http-runtime-boundary-2026-09-28.md` - Tokio transport ownership, VJ request dispatch, cancellation, and graceful shutdown boundary
- `vj-http-rate-limit-runtime-boundary-2026-09-28.md` - Scoped fixed-window accounting, process ownership, capacity bounds, and legacy behavior parity
- `vj-url-query-semantics-2026-09-28.md` - Ordered query parsing, duplicate-value semantics, and host/source ownership boundary
- `vjblog-http-composition-replacement-2026-09-28.md` - Single-owner VJBlog HTTP composition contract, route migration sequence, and Express cutover gates
- `vj-database-runtime-boundary-2026-09-28.md` - SQLx SQLite ownership, typed values, bounded host operations, and VJBlog migration boundary
- `vj-cryptography-runtime-boundary-2026-09-28.md` - Validated Ed25519 capabilities and bounded asynchronous bcrypt host service
- `vj-markdown-runtime-boundary-2026-09-28.md` - Replacement Markdown parser boundary, supported profile, and HTML safety policy
- `vj-array-and-string-value-contract-2026-09-28.md` - Copy-on-write array values, UTF-8 string units, runtime ownership, and standard-library migration contract
- `vj-struct-value-semantics-decision-2026-09-28.md` - Nominal struct construction, field checking, runtime identity, and host value ownership
- `vj-json-host-boundary-2026-09-28.md` - Dynamic JSON ingress/egress semantics and the replacement host ABI
- `vj-type-representation-decision-2026-09-27.md` - Session-local interned type identities for the replacement checker
- `vj-type-name-resolution-decision-2026-09-27.md` - Whole-graph type-name lookup, visibility, and generic arity rules
- `vj-nominal-recursion-and-alias-rules-decision-2026-09-27.md` - Acyclic transparent aliases and nominal recursive data
- `vj-enum-matching-decision-2026-09-28.md` - Exhaustive enum matching semantics and compiler/runtime ownership
- `vj-blank-identifier-decision-2026-09-28.md` - Discard declarations that evaluate without introducing lexical bindings
- `vj-async-task-execution-decision-2026-09-28.md` - Hot shared task semantics and backend-independent async state-machine contract
- `vj-validated-cfg-artifact-decision-2026-09-28.md` - Versioned, input-validated CFG artifact for ordinary source and warm-artifact runs

### Historical architecture references
- `vj-runtime-architecture-2026-09-28.md` - Rust runtime architecture and migration snapshot
- `architecture-overview.md` - High-level compiler and runtime architecture overview
- `architecture.md` - Historical compiler/runtime architecture
- `PARSER.md` - Parser design notes
- `ir-specification.md` - Historical IR draft; current declarations are in `include/vj/ir.hpp`
- `types.md` - Historical type-system notes

### Checked language references
- [`grammar.md`](grammar.md) - EBNF reference checked against the active grammar and language contract

### Historical C++ migration design
- `architecture-decisions.md` - C++20 migration ADRs
- `design-patterns-guide.md` - C++ migration design pattern guide
- `VJ_CPP_MIGRATION.md` - C++ migration design background

## Notes
- This directory is indexed by existing files only.
- Planning and execution documents live under `docs/plan/` and `docs/migration/`.
