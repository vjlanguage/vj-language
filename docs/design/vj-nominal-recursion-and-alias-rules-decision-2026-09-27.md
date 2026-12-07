# Nominal recursion and alias rules

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

This decision describes the independent Rust/Cargo implementation in `engine/`.
It does not specify parity for the selected C++ `component-runtime` product.

Transparent aliases are acyclic, including cycles through arrays, pointers,
optionals, unions, or function types. Recursive data uses nominal structs and
enums. Dynamic arrays, pointers, and function values break inline-layout
recursion; optional and union payloads remain inline and must have finite size.
This gives recursive aliases no implicit fixed-point meaning while preserving
ordinary recursive tree values.

The Rust standard library represents JSON with a nominal recursive `JsonValue`
enum and ordered `JsonField` members. This is the Rust package API, not a
legacy C++ JSON compatibility contract.

## Current implementation and evidence

- [`type_resolver.rs`](../../engine/rust/src/type_resolver.rs) rejects direct,
  mutual, generic, structurally guarded, and cross-module alias cycles; its
  focused tests also cover recursive nominal types and transparent generic
  aliases.
- [`type_definitions.rs`](../../engine/rust/src/type_definitions.rs) lowers aliases
  to canonical types and recursive nominals by declaration identity.
- [`type_layout.rs`](../../engine/rust/src/type_layout.rs) validates finite inline
  layouts. Its tests reject inline cycles and accept array-, pointer-, and
  function-broken recursion.
- [`std/jsonValue.vj`](../../engine/vj/cpp/std/jsonValue.vj) defines the Rust
  package's recursive JSON value. The cold-source and cached-artifact round
  trip is covered by
  [`ordinary_run_round_trips_recursive_json_nominals_on_cold_and_cached_paths`](../../engine/rust/tests/cli.rs).
- The ordinary C++ product uses separate type owners. Its recursive-alias
  handling is not qualified by the Rust tests; do not infer cross-runtime
  parity from this record.

These links establish the named Rust behavior only. They do not establish C++
parity or a performance result.
