# Baseline publication after runtime admission

The admitted C++ runtime calls `request_baseline_after_admission`; tier ownership
schedules baseline compilation in the background while checked execution remains
the fallback. The guarded product tests cover in-flight retirement and initializer
behavior (`test-early-baseline-retirement` and
`test-early-baseline-initializer`).

The performance acquisitions named in the earlier draft are absent from this
checkout. Their reported counts and short-run ratios are historical observations,
not retained evidence for current performance acceptance.

Owners: [`component_job_runtime.hpp`](../../engine/cpp/include/vj/component_job_runtime.hpp),
[`component_execution_tiers.hpp`](../../engine/cpp/include/vj/component_execution_tiers.hpp),
[`build/runtime.zig`](../../build/runtime.zig).
