# Historical C++ Continuation Compilation Result

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** The 2026-10-03 measurement acquisition is absent from this checkout. Its benchmark values, workload identity, and pass/fail claims cannot be independently verified here; they are not current qualification.

Current checked-component baseline preparation is owned by [`ComponentExecutionTiers::prepare_native_baseline`](../../engine/cpp/include/vj/component_execution_tiers.hpp). It compiles a `ComponentBaselineCode`, retains and publishes it under the publication lock, and reports failure without publishing. Background preparation is implemented by `schedule_native_baseline` in the same owner. The checked baseline admission state is defined in [`native_continuation.hpp`](../../engine/cpp/include/vj/native_continuation.hpp).

The former `NativeContinuationCompiler` described in the acquisition is absent from current source. This page retains no current performance or parity claim. Qualify a performance result only from a retained acquisition that identifies the tested source, target, configuration, and workload.
