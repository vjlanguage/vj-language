# Fixed Execution Host Registration

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

This record describes an October 2026 C++ scheduler host-registration change
and its five-strategy comparison. The measurement archive is unavailable in
this checkout. The performance scoreboard retains the dated outcome and its
scope in the [host-registration checkpoint](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md#previous-measured-checkpoint-host-registration-revision).

The current C++ runtime uses `ComponentJobRuntime` and a bound
`ComponentHostExecutor`; the former `VjCppHostCallFn`, scheduler registration,
and `call_product_runtime` interfaces are absent. See
[`component_job_runtime.hpp`](../../engine/cpp/include/vj/component_job_runtime.hpp),
[`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp),
and [`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp)
for current ownership. This historical record does not specify their API.
