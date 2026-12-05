# Synchronous native operation boundary

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-05 -->

The checked C++ runtime admits immutable `ComponentOperationPlan` records and
passes them to typed native helper callbacks. Operation batches are bounded by
the owning function plan and frame. A `Boundary` plan retains the existing
execution/effect owner when an operation cannot be completed inside the native
borrow. The borrow and frame owner remain explicit across native/reference
execution.

Owners and focused probes:

- [Operation plan and batch catalog](../../engine/cpp/include/vj/component_operation_plan.hpp)
- [Native invocation ABI](../../engine/cpp/include/vj/component_native_invocation.hpp)
- [Native frame helper dispatch](../../engine/cpp/include/vj/component_job_frames.hpp)
- [Baseline cursor and fallback tests](../../tests/doctest/engine/component_baseline_cursor_test.cpp)
- [Product session tests](../../tests/doctest/engine/component_product_session_test.cpp)

The original CPU and transition-count acquisitions cited by this document are
unavailable in this checkout. Their reported results do not establish current
exclusive cost or product performance. This source map does not imply that all
allocating, suspending, or external-effect operations run inside native code.
