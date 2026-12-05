# Telemetry Native Baseline Root-Cause Record

<!-- VJ-DOC-SCOPE: historical-record; reviewed 2026-12-05 -->

This October 2026 file recorded diagnostic native-baseline runs, sampled call
paths, and a request-lifetime typed-value proposal. The cited acquisition
directories and profile artifacts are absent. Its measurements and root-cause
conclusions are therefore not retained evidence or current performance
guidance.

Current component value access, activation, and tier owners are implemented in
[`component_value_access.hpp`](../../engine/cpp/include/vj/component_value_access.hpp),
[`component_execution_tiers.hpp`](../../engine/cpp/include/vj/component_execution_tiers.hpp),
and [`component_job_runtime.hpp`](../../engine/cpp/include/vj/component_job_runtime.hpp).
Current workload results belong to the
[`runtime backend validation record`](../plan/vj-runtime-backend-validation-reset-2026-11-23.md).
