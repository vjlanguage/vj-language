# Persistent Request Activation

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
Historical design checkpoint. The activation proposal and October 2026 handoff
measurements are not current runtime or performance contracts. The historical
measurements are summarized in the [performance scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md);
the run evidence directories linked there are absent from this checkout.

Current implementation owners are [`ComponentJobFrames`](../../engine/cpp/include/vj/component_job_frames.hpp)
and [`ComponentJobScheduler`](../../engine/cpp/include/vj/component_job_scheduler.hpp).
