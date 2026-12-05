# Final-goal audit: checked body image component

2026-10-18. **RED**. [Board](metrics/CURRENT.md).
[Acceptance](evidence/checked-body-image-20261018T081628Z/acceptance-scoped.json) (unavailable).
[Design](../design/vj-checked-body-image-2026-10-18.md).

A pointer-free checked body image, bounded codec and source capture component
are qualified in the normal Fast/Safe product tests. Each configuration transports
four real sealed bodies (generic, async, closure/loop and global initializer),
preserves bytes after AST payload poisoning and decodes after source-owner
destruction. 754 malformed wire controls and
29 malformed shape controls reject per build;
a 4096-statement chain verifies iterative graph validation. Fixture reference
tables prove transport only, not authenticated package ownership.

The ordinary package writer/reader and decoded-instance lowering do not consume
this component yet. All six registered portable generic consumers still fail at
`external callable is absent from the authenticated package export index`;
their downstream program/AOT execution is not reached. This checkpoint qualifies
one transport component, closes zero package roots, zero blocker families and
zero original final conditions. There is no performance improvement claim.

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

No full final condition is established by this component. Keep the full goal active.
