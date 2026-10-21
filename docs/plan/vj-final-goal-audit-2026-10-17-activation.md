# Final-goal audit: accepted activation unwind

Date: 2026-10-17 Asia/Singapore. Scoped qualification complete. Overall RED.
The complete original objective remains active. No Node comparison was run.

## Confirmed owning boundary and design

Cohort: `docs/plan/evidence/product-activation-20261017T151041Z/`.
Baseline producer8502ddfc11afd03edfaa74164fa4e21b52b4695614ff0d31b6cd9dfd023a5767
passes the previous initializer checkpoint. A new maintained regression observes
post-initializer scheduler advancement, injects bad_alloc, then requires rejection
of an execute retry. It confirms the exception and one accepted activation before
failing retry rejection. The later submit variant is not reached before the
baseline assertion abort; do not claim a separately observed submit baseline.
The failing binary, source and complete build logs are retained.

The design preceded implementation in
`docs/design/vj-product-activation-unwind-2026-10-17.md`.
The product drive guard previously restored busy but left phase New/Ready during
exception unwinding after initialization. A caught exception could therefore expose
the same owner as ready for another accepted activation. The initializer-only
guard did not cover root execution or result publication. This is state/lifetime
attribution, not a runtime performance profile. The baseline demonstrates root
re-entry, not a quantified duplicate side-effect count.

Replace the busy-only guard with one accepted-activation guard. It observes the
exception count on construction and faults the session on escaped unwinding while
always clearing busy. It allocates nothing, throws nothing and preserves the
original exception. Remove the narrower initializer-only guard rather than add
another subsystem exception patch. Existing explicit false-return failures still
fault; pre-admission invalid-function/type rejection remains outside the guard.
The guard covers initialization, collection/promotion, synchronous execution,
async coordinator setup/run and retained result publication. Earlier results remain
owned and valid; close remains available. Earlier effects are not rolled back.
No new scheduler, cancellation owner, native tier, fallback or selector is added.

Backend/automation benefit is preventing implicit replay after accepted work fails.
Agent benefit is one lifecycle unwind boundary. Placement is the product owner;
complexity is the wider guard replacing the narrower one. Numeric improvement is
unknown. Prior initializer root-ID and diagnostic behavior remains unchanged.

## Regression acceptance scope

The new regression qualifies first execute and later submit on the final owner.
It uses the existing phase hook and allocator, arming only after initialization
and an actual scheduler advance. It requires bad_alloc, exactly one accepted
activation after retry attempts, normal idempotent close and survival of the prior
retained result in the submit case. It does not inject a pre-admission error or
introduce production test instrumentation. Previous initializer normal/OOM failure
and successful repeated-submit/GC tests remain required. C++ review has no remaining
scoped findings, including nested exception-count semantics and hook lifetimes.

## Original final conditions

| Condition | State | Evidence limit or missing acceptance |
|---|---|---|
| 1. Legacy ordinary-path retirement | Unproven | Local lifecycle consolidation does not prove complete transitive retirement. |
| 2. Express/Blog common package/runtime | Scoped integration pass | Current source/program/AOT services validate240 responses. |
| 3. Five coordinated mechanisms | Unproven | Complete representative tier/fallback/failure matrix remains absent. |
| 4. Packages/artifacts/invalidation | Unproven | Full semantic/package/artifact matrix remains incomplete. |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Historical failure unresolved | Original reset acknowledgement remains unattributed. |
| 6. Source-cold/artifact startup | Unproven | Separate equivalent measurements absent. |
| 7. Throughput/p95/CPU/memory | Unproven | Six independent performance categories and Node ratios remain unknown. |
| 8. Complete current equivalent evidence | Unproven | Scoped evidence cannot substitute for complete final acceptance. |

The newly confirmed unwind defect is not a reclassification of the original reset
failure. Final qualification is required before marking this local repair complete.
No fixed progress denominator, final-condition pass count, overall percentage or
remaining duration is estimated. Shared .env work remains independent.

## Completed checkpoint

Final producer:
20e689d24177672010a318a80c4d76f70315b347abd67010209bb30930077023.
Retained executable and installed compiler alias match. Fresh Fast/Safe
prelude/product/database/GC/scheduler/cost-profile gates pass. Both execute and
submit unwind regressions pass; initializer terminal/OOM regressions remain green.
Initializer CLI30, existing CLI78, source-authority10 and ordinary promotion6 pass.
The product-owner guard passes. An old-generation Blog migration package rejects
before stdout; current packages execute through the ordinary entry paths.
Native dependency18 qualification is retained solely for its unchanged declared
build/tool scope; no new execution of that qualification is claimed.

Fresh source/program/AOT services validate8 Express and72 Blog responses per lane,
240 total, including status/body/headers, database effects, background progress,
cancellation and shutdown. All87 declared application input identities match the
preceding cohort. Current C12 observations pass. This is bounded application
correctness, not proof of full error/input/lifecycle equivalence.

Register product-activation-exception-reentry as newly confirmed and closed with
this qualification. No previous published snapshot counted this defect open, so
B remains one registered open observation rather than reporting a fabricated
2-to1 movement. The original historical reset acknowledgement remains open and
unattributed. G remains one scoped pass, one historical failed acquisition and six
unproven conditions; R4/I4/C12 pass on current evidence. P remains zero accepted
and six unknown. No final condition is newly accepted. Scope consolidation and
regression counts do not establish a completion percentage or numeric speedup.
