# Callable root signature ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

## Current boundary

`ComponentJobScheduler::prepare_callable` validates a canonical function shape in the scheduler's reference arena, then resolves either an admitted closure through `ComponentEnvironmentStore` or a program function by its checked index. It obtains the target plan before publishing a `CallablePlan`. Submission validates the callable and arguments before creating scheduler-owned work. This current path does not scan every program signature for each callable root.

The owning implementation is [`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp); callable ABI admission for native host leaves is in [`component_native_callable.hpp`](../../engine/cpp/include/vj/component_native_callable.hpp). Maintained scheduler behavior is exercised by [`component_job_scheduler_queue_test.cpp`](../../tests/doctest/engine/component_job_scheduler_queue_test.cpp).

## Historical qualification

The October 2026 diagnostic and five-strategy comparisons below describe their retained binaries and workload only. Their raw result archives are unavailable in this checkout, so their figures do not establish current performance or acceptance. See [`callable root five-strategy results`](vj-cpp-callable-root-five-result-2026-10-02.md) for the historical report.
