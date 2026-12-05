# Final-goal audit: checked callable entry

2026-10-18. **RED**. [Decision board](metrics/CURRENT.md).
[Scoped evidence](evidence/checked-callable-entry-20261018T065107Z/acceptance-scoped.json) (unavailable).
[Implementation contract](../design/vj-checked-callable-body-boundary.md) (unavailable).

Two scoped owning defects are repaired: callable entry metadata now belongs to
checked typed bodies, and bare async programs no longer require HTTP nominal
values. One private callable lowerer replaces the two AST callable entry APIs;
synthetic function/return ASTs are removed. Fast/Safe original and poisoned
sync/async tests execute to 42; seven malformed entry variants reject, including
same-arity alias collision. Ordinary bare async source/program/AOT pass in both
configurations. Existing HTTP/service/cancellation checks remain qualified.

| Original final condition | Current status | Remaining proof |
|---|---|---|
| 1. Retire ordinary legacy owner | Incomplete | Complete ordinary owner retirement |
| 2. Unified Express/Blog package/runtime | Scoped checks pass; full condition unproven | Complete application package/runtime contract |
| 3. Five coordinated mechanisms | Incomplete | Full representative promotion, transition and fallback matrix |
| 4. Packages/artifacts/promotion/fallback/invalidation | Required template subset fails | Portable checked bodies, exact declaring-owner/argument references and complete invalidation |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Registered controls pass; full condition incomplete | Reset attribution and complete lifecycle acceptance |
| 6. Independent source-cold/artifact startup | Unknown | Equivalent current measurements after correctness |
| 7. Independent throughput/p95/CPU/memory | Unknown | Independent thresholds after correctness |
| 8. Complete current reproducible equivalent evidence | Incomplete | Full final workload and lane coverage |


The current cohort verified 3930 inputs and 31255 payloads without drift.
Complete portable checked body/reference transport is absent. All six checked
generic consumers still fail before effects at authenticated external callable
admission. Consumer program/AOT are not reached. No final condition or major
blocker family closed. Complete lifecycle/reset, owner retirement, five-tier
representative qualification and new callable allocation-failure checks remain
open. No new Node comparison ran. Performance and remaining effort are unknown.
