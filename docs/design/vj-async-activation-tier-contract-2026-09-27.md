# Async activation ownership

<!-- VJ-DOC-SCOPE: current-source-map; reviewed 2026-12-06 -->

`Interpreter` and `RuntimeTask` own async task state. Interpreted continuations
park an `ExecutionFrame`; native continuations park a `NativeActivation` with
its resume state. Task IDs include arena, slot, and generation. Suspension
liveness is computed from typed CFGs and dead local/value slots are cleared
before an interpreted frame is parked.

| Contract | Owner | Source and coverage |
| --- | --- | --- |
| Suspension live set | `cfg_liveness` | [`cfg_liveness.rs`](../../engine/rust/src/cfg_liveness.rs); liveness and spill tests in [`driver.rs`](../../engine/rust/src/driver.rs) and [`execution.rs`](../../engine/rust/src/execution.rs) |
| Interpreted frame park/resume | `ExecutionFrame`, `TaskContinuation::Interpreted` | [`execution.rs`](../../engine/rust/src/execution.rs); `suspended_execution_frame_resumes_with_live_local_state`, `suspension_spills_live_ssa_values_across_the_await_edge` |
| Native task resume and cancellation state | `NativeActivation`, `VjNativeFrame::resume_state` | [`native_baseline.rs`](../../engine/rust/src/native_baseline.rs), [`native_abi.rs`](../../engine/rust/src/native_abi.rs); native task continuation and cancellation tests in [`execution.rs`](../../engine/rust/src/execution.rs) |
| Settlement and waiter wakeup | `Interpreter::settle_task` / `InterpreterState::settle_task` | [`execution.rs`](../../engine/rust/src/execution.rs); `async_calls_run_hot_share_settled_results_and_ignore_duplicate_wakeups`, `rejected_await_settles_async_task_with_the_same_failure` |
| Cancellation routing | task cancellation scope and continuation owner | [`execution.rs`](../../engine/rust/src/execution.rs); `cancellation_scopes_propagate_to_async_children_without_crossing_siblings`, `host_tasks_inherit_cancellation_scope_and_cancel_before_settlement` |
| HTTP request/response lifetime | transport and VM HTTP adapters | The historical investigation and remaining HTTP integration scope are in [`vj-async-http-vm-continuation-ownership-2026-09-26.md`](vj-async-http-vm-continuation-ownership-2026-09-26.md). |

The frame, task ID, and native resume-state types define the implementation
contract. Behavioral changes belong in those owners and their tests; this page
does not duplicate transition rules or claim whole-product acceptance.
