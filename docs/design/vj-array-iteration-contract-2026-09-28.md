# Rust array iteration boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
> **Applicability:** This record describes the independent Rust engine under `engine/`. It does not define iteration behavior for the selected Zig-built C++ product.

The Rust engine accepts `for name in expression` when semantic analysis resolves the expression to an array. It binds the element type to an immutable local and rejects non-array iterables. Typed HIR retains the binding, element type, and iterable. CFG lowering emits `ForEachArray`; the interpreter stores iteration progress in the activation frame and removes it on exhaustion.

Owners: [`body_analysis.rs`](../../engine/rust/src/body_analysis.rs), [`typed_hir.rs`](../../engine/rust/src/typed_hir.rs), [`cfg_ir.rs`](../../engine/rust/src/cfg_ir.rs), [`cfg_liveness.rs`](../../engine/rust/src/cfg_liveness.rs), and [`execution.rs`](../../engine/rust/src/execution.rs).

Focused tests cover element typing, immutable bindings, non-array rejection, ordered traversal, `break`, `continue`, nested loop re-entry, empty arrays, and suspension across `await`. They do not establish general iterator protocols or per-iteration closure capture semantics. These Rust-engine results do not qualify the root C++ product.
