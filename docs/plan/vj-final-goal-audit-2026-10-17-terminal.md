# Final-goal audit: one scheduler root settlement owner

Date: 2026-10-17 Asia/Singapore. Scoped qualification complete. Overall RED.
The complete original objective remains active. No Node comparison was run.

## Baseline, failed hypothesis and selected ownership

Cohort: docs/plan/evidence/terminal-outcome-20261017T151833Z/.
The initial test failed before its Task-state prerequisite: injection at
cpp.scheduler.advance occurs after coalesced root settlement. The retained failing
binary/source/logs therefore do not prove the proposed terminal-kind mismatch.
No new product defect or blocker closure is registered from that test.

Runtime construction fixes both scheduler coalescing flags true. The pump only
borrows that runtime scheduler; no public alternate scheduler or flag setter exists.
advance_impl calls finish internally on root Return, returning Step.finished and
the actual FailureKind. The pump's second Return finisher was unreachable. Repairing
that branch's discarded finish result would preserve an obsolete completion owner.

The revised design preceded production edits in
docs/design/vj-terminal-outcome-publication-2026-10-17.md.
The corrected positive qualification passed on the unmodified pump: inject before
pumping an already admitted constant scalar asynchronous root, verify actual
Rejected/OutOfMemory state plus matching callback, healthy peer result44 and a later
successful root with fresh identity. The test has no new production hook/selector.
It is a positive control, not a red-to-green live defect repair.

Remove the pump's finish call. Unexpected Return is an explicit protocol failure;
silently ignoring it would strand a Running slot. The scheduler remains the sole
actual result/Task/frame settlement owner. One private helper captures diagnostics
before notification; merge the equivalent Step.finished/failure arms. Typed failures
remain isolated from ready peers. Existing activation unwind owns escaped callback
or diagnostic allocation exceptions. No scheduler/tier/GC/cancellation model changes.

Backend/automation benefit is a single completion owner with typed notifications.
Agent benefit is an explicit runtime invariant. Placement is shared runtime pump;
complexity falls through one removed obsolete finisher and one diagnostic/notification
helper replacing three duplicated sites. Numeric speedup is unknown. Runtime root
settlement owners remain one; retained pump finish sites fall from one to zero.

C++ review reports no actionable findings. Static analyzers were unavailable; no
static-analysis execution is claimed. Opaque ID inequality proves fresh identity;
it does not independently expose physical slot reuse. No final gate is promoted
on the basis of this bounded qualification. Shared .env work is independent.

## Original final conditions

| Condition | State | Remaining acceptance |
|---|---|---|
| 1. Legacy ordinary-path retirement | Unproven | Complete transitive ownership audit. |
| 2. Express/Blog common package/runtime | Scoped integration pass | Preserve representative source/program/AOT behavior. |
| 3. Five coordinated mechanisms | Unproven | Full representative tier/transition/failure/fallback matrix. |
| 4. Packages/artifacts/invalidation | Unproven | Complete semantic/package/artifact matrix. |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Historical failure open | Attribute original missing reset acknowledgement and complete lifecycle coverage. |
| 6. Source-cold/artifact startup | Unproven | Separate equivalent acquisitions. |
| 7. Throughput/p95/CPU/memory | Unproven | Independent current measurements; all P6 remain unknown. |
| 8. Complete current equivalent evidence | Unproven | Every required result authenticated and reproducible. |

Fixed denominators remain G8/R4/I4/C12/B0/P6. Total remaining defects, effort and
remaining duration remain unknown. The original historical reset acquisition
remains open; passing retries alone cannot close it.

## Completed checkpoint

Final producer:
494bd3b44115d8409d57f231aa4ae35bb4b89ba11e84a90ec2cd189ed423c9e0.
Installed compiler alias and retained executable hashes match. Fresh Fast/Safe
prelude/product/database/GC/scheduler/cost-profile checks pass, including the real
coalesced publication OOM qualification. Previous initializer failure, diagnostic
allocation, accepted activation unwind and HTTP failure isolation remain green.
Initializer CLI30, import CLI78, source-authority10 and ordinary promotion6 pass.
The product-owner guard passes. A previous-generation migration package rejects
with exit1 before stdout. Native dependency18 evidence is retained solely for its
unchanged declared build/tool scope; no new acquisition is claimed.

Fresh source/program/AOT services validate8 Express and72 Blog responses per lane,
240 total, including status/body/headers, database effects, background progress,
cancellation and shutdown. All87 declared application source/manifest inputs match
the preceding generation. This is bounded application correctness, not complete
input/error/lifecycle equivalence. Current C12 observations pass; the original
historical missing reset acknowledgement remains open and unattributed.

No new defect is confirmed or closed by this acquisition. The invalid initial
fixture is retained and explicitly rejected as defect evidence. B remains1. G
remains1 scoped pass,1 historical failure and6 unproven conditions; R4/I4/C12 pass.
P remains0 accepted and6 unknown. No final condition newly passes. This cleanup
retires a second retained finish site, not a second reachable product runtime.
It establishes no numeric speedup or overall completion percentage.
