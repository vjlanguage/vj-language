# C++ async continuation design

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

This 2026-09-29 design predates the selected `component-runtime` product path.
Its C++ B ABI, five-strategy sequence, and claim that ordinary product startup
rejects async entries are historical and do not describe the current runtime.
The original acquisition directory is not available here, so its dated test and
sanitizer results are not independently verified by this record.

## Current owners

- [`ComponentJobRuntime`](../../engine/cpp/include/vj/component_job_runtime.hpp)
  owns the selected component scheduler.
- [`ComponentJobScheduler`](../../engine/cpp/include/vj/component_job_scheduler.hpp)
  admits async roots and schedules suspended continuations.
- [`ComponentHttpJobCoordinator`](../../engine/cpp/include/vj/component_http_job_coordinator.hpp)
  validates an admitted async entry and submits it through that scheduler.
- Focused scheduler tests cover await, cancellation, and task settlement in
  [`component_job_scheduler_await_test.cpp`](../../tests/doctest/engine/component_job_scheduler_await_test.cpp)
  and [`component_job_async_test.cpp`](../../tests/doctest/engine/component_job_async_test.cpp).
  Product-session tests exercise async HTTP startup, cancellation, and late
  publication in [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).
- [`vj-current-architecture-2026-11-09.md`](vj-current-architecture-2026-11-09.md)
  maps selected product and Rust implementation boundaries.

These source and test paths establish the owners and covered cases only. They do
not qualify all async language behavior, backend parity, or workload performance.
