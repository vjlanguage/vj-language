# Current Trace-JIT write waiting diagnostic

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This October 2026 instrumented category-edit cohort reported per-job worker, CPU, lease-wait, and client-loop observations. Its replay archive is unavailable in this checkout, and the report itself excludes performance scoring and causal attribution. Do not use its per-process maxima as current or as explanation for other benchmark failures.

Current database job lifecycle observations are implemented by [`DatabaseTaskTimeline`](../../engine/cpp/include/vj/database_task_timeline.hpp) and [`DatabaseTaskService`](../../engine/cpp/include/vj/database_task_service.hpp).
