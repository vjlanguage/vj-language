# Replacement Implementation Language Decision

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
Date: 2026-09-27

Rust/Cargo remains the selected host for the independent replacement engine. The choice does not select VJ language semantics, establish performance, or replace the ordinary C++ product.

`engine/Cargo.toml` defines the `vj-engine` package. Its default execution feature is the specialized interpreter; Cranelift is optional behind the native-baseline and tiered-JIT features. The current product map records Rust/Cargo and the root Zig/C++ build as separate implementation scopes.

The decision favored explicit ownership boundaries for compiler state and runtime resources. The dated Go, Swift, Zig, and C++ comparison informed that choice; it is not a current technology scorecard or a product acceptance record.

See the [current architecture map](vj-current-architecture-2026-11-09.md), [Cargo manifest](../../engine/rust/Cargo.toml), and [Rust launcher](../../engine/rust/src/main.rs).
