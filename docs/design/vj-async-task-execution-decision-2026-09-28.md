# Async Task Semantics and Execution Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
Date: 2026-09-28
Status: Task semantics and state-machine execution are selected for the Rust/Cargo implementation scope.
Scope: Async functions, `Task<T>`, `await`, settlement, and cancellation in `engine/`. The ordinary C++ component product has separate Task owners; this record does not claim implementation parity.

## Decision

Calling an async function returns a hot, shared `Task<T>` and begins execution
immediately, through its first suspension or completion. Awaiting does not
consume the task; all awaiters observe its single terminal outcome. Cancellation
is cooperative and propagates from a host-created parent scope to child scopes;
the embedder processes cancellation notifications on the interpreter owner
thread. VJ-level scope syntax, joining, cancellation handlers, and automatic
host-loop safepoint scheduling remain open.

The interpreter lowers async functions into resumable state machines. Values
live across suspension are retained in task-owned continuations. Native task
calls use explicit activations and a caller stack, while interpreted tasks use
their frame continuation. Scheduler topology and frame allocation remain
implementation choices whose performance must be measured on equivalent
workloads.

## Owners and regression coverage

- Async syntax and typed `Task<T>`/`await` rules: [`body_analysis.rs`](../../engine/src/body_analysis.rs)
  and [`type_resolver.rs`](../../engine/src/type_resolver.rs).
- Task identity, settlement, cancellation scopes, task roots, and interpreted
  suspension: [`execution.rs`](../../engine/src/execution.rs).
- Native continuation state and suspension lowering:
  [`native_baseline.rs`](../../engine/src/native_baseline.rs) and
  [`cfg_liveness.rs`](../../engine/src/cfg_liveness.rs).
- Regression tests in `execution.rs` cover repeated/shared awaits, single
  settlement, cancellation propagation, task reclamation, and suspension
  liveness. CLI tests cover ordinary async entry and async HTTP/SQLite paths.

Historical comparisons with Rust, Go, Node, and Swift motivated questions for
this design; they do not establish a VJ performance result or select a future
parallel scheduler.
