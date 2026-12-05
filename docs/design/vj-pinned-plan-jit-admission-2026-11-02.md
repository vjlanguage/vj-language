# Pinned-plan JIT admission

The 2026-11-02 evaluation report described a pinned-plan hint as reverted and
reported no established performance gain. Its acquisition is absent from this
checkout, so the reported measurements cannot qualify current performance.

Current source passes the activation's pinned plan to
[`ComponentExecutionTiers::schedule_jit`](../../engine/cpp/include/vj/component_execution_tiers.hpp)
from [`ComponentJobFrames`](../../engine/cpp/include/vj/component_job_frames.hpp).
When the published JIT plan is that same plan and the checked program confirms
it is still current, admission returns before acquiring another shared plan
owner. Otherwise it follows the normal current-plan and publication path. The
hint is synchronous and non-owning; the cursor retains the plan.

The current implementation supersedes the report's reverted-status statement.
No focused test isolates this pointer-match fast path, and no current
performance qualification is claimed.
