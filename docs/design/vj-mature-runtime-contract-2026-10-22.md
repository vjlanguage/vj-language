# VJ Mature Runtime Contract

Status: working contract for the C++ component runtime. The Rust/Cargo package
is a separate implementation scope.

Optional execution tiers are representations of one checked C++ program. Tier
admission, publication, retirement, fallback, values, roots, host effects, and
task lifecycle must preserve that program's observable semantics. A stale
generation cannot publish or execute optional code; unsupported work returns to
the checked path.

Current owners: [`CheckedComponentProgram`](../../engine/cpp/include/vj/checked_component_program.hpp),
[`ComponentExecutionTiers`](../../engine/cpp/include/vj/component_execution_tiers.hpp),
[`ComponentJobScheduler`](../../engine/cpp/include/vj/component_job_scheduler.hpp),
and [`ComponentJobFrames`](../../engine/cpp/include/vj/component_job_frames.hpp).
Targeted generation, deoptimization, fallback, and cancellation fixtures are in
[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).
Those fixtures do not establish complete language or cross-tier workload parity.

For runtime-boundary changes, record the invariant, its owner, the fallback, and
the distinguishing test. Use the
[runtime backend validation record](../plan/vj-runtime-backend-validation-reset-2026-11-23.md)
for current workload qualification; this contract carries no performance score.
