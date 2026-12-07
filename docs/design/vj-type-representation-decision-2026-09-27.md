# Replacement Type Representation

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
Date: 2026-09-27
Scope: Semantic type identities in the separate Rust/Cargo frontend.

The Rust checker interns normalized types in a session-owned `TypeStore`. Structural identity follows the exact constructor and child IDs; nominal types retain their declaration identity. Transparent aliases lower to their target type, and finite-layout validation rejects unbroken inline recursion. Portable CFG artifacts store `PortableTypeKind` rows and restore them into a fresh type store; serialized `TypeId` values are not stable cross-session identities.

`Any` compatibility applies to the complete source or target type. It does not widen array elements or function signatures. Generic enum constructors can use an expected enum type or infer type arguments from payloads; a bare constructor whose arguments cannot be inferred remains unsupported.

## Owners and regression coverage

- [`types.rs`](../../engine/rust/src/types.rs): `TypeId`, `TypeStore`, structural interning, foreign-arena rejection, and portable type rows.
- [`type_resolver.rs`](../../engine/rust/src/type_resolver.rs), [`type_definitions.rs`](../../engine/rust/src/type_definitions.rs), and [`type_layout.rs`](../../engine/rust/src/type_layout.rs): name resolution, alias lowering, and finite layouts.
- [`body_analysis.rs`](../../engine/rust/src/body_analysis.rs): assignability and contextual/payload generic enum construction.
- [`cfg_artifact.rs`](../../engine/rust/src/cfg_artifact.rs): portable artifact conversion and fresh-store restoration.
- Focused tests cover structural interning, cross-store ID rejection, portable round trips, alias cycles, generic enum construction, and non-recursive `Any` compatibility.

The Rust engine remains separate from the ordinary C++ product. These boundaries do not establish complete language coverage, runtime value layout, or an end-to-end performance result; see the [current architecture map](vj-current-architecture-2026-11-09.md).
