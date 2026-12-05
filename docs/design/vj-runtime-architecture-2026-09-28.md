# VJ Runtime Architecture Decision

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical architecture reference.

This 2026-09-28 Rust replacement design and migration sequence is historical.
It does not describe current product selection or establish runtime acceptance.

The Rust/Cargo package has its own launcher and checked execution path. Its
current source owners include [`checked_program.rs`](../../engine/src/checked_program.rs),
[`cfg_ir.rs`](../../engine/src/cfg_ir.rs),
[`execution.rs`](../../engine/src/execution.rs), and
[`driver.rs`](../../engine/src/driver.rs). The ordinary selected product path
and separate Rust scope are shown in the
[current architecture map](vj-current-architecture-2026-11-09.md).

The selected shared-Task semantics remain in the
[async task execution decision](vj-async-task-execution-decision-2026-09-28.md).
Use the current [runtime backend validation record](../plan/vj-runtime-backend-validation-reset-2026-11-23.md)
for workload qualification.
