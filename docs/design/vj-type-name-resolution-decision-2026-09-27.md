# Replacement Type-Name Resolution

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
Date: 2026-09-27
Scope: Type-name resolution in the separate Rust/Cargo frontend.

Type parameters resolve in their declaring scope, followed by builtins and then module type declarations. Type lookup stays separate from value and namespace lookup. A qualified type names one imported module namespace and one exported type; generic applications require the declaration's exact arity.

Aliases are transparent and their complete dependency graph must be acyclic. Nominal recursion is accepted only when finite-layout validation proves an inline representation. Declaration analysis visits reachable type roots before publishing results; any resolution or layout error rejects the analysis.

## Owners and regression coverage

- [`type_resolver.rs`](../../engine/rust/src/type_resolver.rs) resolves type paths, generic parameters, and constructor names.
- [`type_definitions.rs`](../../engine/rust/src/type_definitions.rs) lowers aliases and declaration types.
- [`type_layout.rs`](../../engine/rust/src/type_layout.rs) checks finite nominal layouts.
- Focused tests cover qualified exports, visibility, generic arity, parameter identity, duplicate parameters, struct constructors, alias cycles, layout recursion, and failed publication.

Body typing is a separate, incomplete boundary; unsupported forms fail with diagnostics. This record does not establish complete language coverage, C++ product parity, or performance acceptance.
