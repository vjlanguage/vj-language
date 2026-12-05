# Final-goal audit: checked instance use-site ownership

2026-10-18. **RED**. [Board](metrics/CURRENT.md).
[Scoped acceptance](evidence/checked-instance-sites-20261018T075005Z/acceptance-scoped.json) (unavailable).
[Design](../design/vj-checked-instance-sites-2026-10-18.md).

One owner contract repaired: concrete callable references are scoped to one
retained immutable body and local expression IDs, with no duplicate callable-type
map or AST expression API. Ordinary first-class collection survives binding/type
syntax poisoning. Snapshots preserve body scope and exact private placement;
foreign/range/conflict/frozen publication rejects. A same-signature different
declaration in call/callee discovery rejects before effects. Source-generation
identity lifetimes and full body/reference transport remain unresolved.

## Distance to the original final goal

| Original condition | Status | Remaining acceptance |
|---|---|---|
| 1. Retire ordinary legacy ownership | Incomplete | Complete ordinary product owner retirement |
| 2. Unified Express/Blog package/runtime | Scoped checks pass | Complete application and package/runtime contract |
| 3. Five coordinated mechanisms | Incomplete | Representative promotion, transition and fallback matrix |
| 4. Packages/artifacts/promotion/fallback/invalidation | Required portable template subset fails | Authenticated portable bodies, exact references and complete invalidation |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Scoped checks pass | Reset attribution and complete lifecycle acceptance |
| 6. Independent source-cold/artifact startup | Unknown | Equivalent current measurements after correctness |
| 7. Independent throughput/p95/CPU/memory | Unknown | Independent thresholds after correctness |
| 8. Complete reproducible equivalent evidence | Incomplete | Full final workload and lane coverage |


3934 inputs and 20874 payloads verify without drift.
All six required portable consumers still fail. No original final condition or
blocker family closed. No Node comparison ran. Performance categories, remaining
effort and delivery date remain unknown. Goal remains active.
