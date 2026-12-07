# Rust native continuation boundary

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-05 -->

The current Rust native baseline builds a `NativeFunctionFramePlan` with a
`NativeContinuationLayout` for spill slots and suspension liveness. Generated
entries use `VjNativeFrame::resume_state`; the execution-state task arena owns
parked native activations and routes settled results back to them.

Owners and probes:

- [Continuation frame ABI](../../engine/rust/src/native_abi.rs)
- [Frame planning, spill layout, and generated resume dispatch](../../engine/rust/src/native_baseline.rs)
- [Task-owned continuation, settlement, roots, and resume](../../engine/rust/src/execution.rs)
- [Native continuation tests](../../engine/rust/src/native_baseline.rs)
- [Suspended task and root tests](../../engine/rust/src/execution.rs)

The former LLVM-oriented `NativeContinuationPlan` proposal is not a current
type or implementation contract. Existing state/slot machinery does not by
itself prove every CFG shape, managed aggregate, exception/defer path,
cancellation race, or application workload. Qualify those cases against the
owning frame plan and task tests before extending the native admission boundary.
