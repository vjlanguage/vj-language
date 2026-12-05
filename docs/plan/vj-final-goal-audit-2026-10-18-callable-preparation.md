# Final-goal audit: checked callable preparation

2026-10-18. **RED**. [Board](metrics/CURRENT.md).
[Scoped evidence](evidence/checked-callable-preparation-20261018T072415Z/acceptance-scoped.json) (unavailable).
[Design](../design/vj-checked-callable-body-boundary.md) (unavailable).

One compiler authority defect is repaired: named and closure type-root/frame
preparation, global lexical sharing and delayed lowering use checked entries.
The original pre-admission AST poison fails on missing published formals; original
and poisoned sync/async cases now execute to 42 in Fast/Safe, including a
captured-global hole. Summary retirement, source location poisoning and existing
malformed metadata controls remain qualified. Source-generation pointers remain
provenance, so this does not prove independent portable body admission.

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


3932 inputs and 20253 payloads verified without drift. All six portable checked
consumers still fail at authenticated external callable/body admission; consumer
program/AOT are not reached. Full portable declaration/binder/type/body encoding,
package/invalidation, new OOM qualification, lifecycle/reset, ordinary owner
retirement and representative five-tier acceptance remain open. No original final
condition or major blocker family closed. Internal diagnostic phase samples prove
no startup improvement. No Node comparison ran. All six performance categories
and remaining effort remain unknown.
