# Checked operation plans

<!-- VJ-DOC-SCOPE: current source boundary; reviewed 2026-12-05 -->

`CheckedComponentProgram` admits immutable `ComponentOperationPlan` records for
checked function bodies. The baseline emitter consumes those records; native
invocation helpers receive a plan rather than a generic instruction index.
Execution validates the plan against its owning frame before applying the
operation. Artifact loading restores authenticated operation records through
the same checked-program owner.

Owners and focused probes:

- [Operation plan and catalog](../../engine/cpp/include/vj/component_operation_plan.hpp)
- [Checked program admission](../../engine/cpp/include/vj/checked_component_program.hpp)
- [Native invocation ABI](../../engine/cpp/include/vj/component_native_invocation.hpp)
- [Baseline execution probes](../../tests/doctest/engine/component_baseline_cursor_test.cpp)
- [Product session probes](../../tests/doctest/engine/component_product_session_test.cpp)

The dated telemetry and performance acquisitions referenced by the former
report are unavailable in this checkout. Its causal measurements and
performance conclusions are not current qualification evidence.
