# Final-goal audit — asynchronous database execution owner

Date: 2026-10-17 Asia/Singapore. Original final conditions and contract v1
populations are unchanged. This checkpoint removes an obsolete execution branch;
it does not close the original historical missing-reset observation.

| Original final condition | Disposition | Current evidence and remaining limit |
|---|---|---|
| 1. Legacy architecture no longer owns ordinary execution | Unproven | Current services use checked C++ execution; complete production-owner retirement has not been audited. |
| 2. Express and Blog use the unified package/runtime model | Passed for integration | Express and Blog migration/API/worker pass ordinary source integration; scoped source/program/AOT service gates pass. Full application equivalence remains unproven. |
| 3. Five coordinated mechanisms | Unproven | Scoped tier tests pass; complete service promotion, invalidation and fallback qualification remains absent. |
| 4. Packages, artifacts, promotion, fallback and invalidation | Unproven | Scoped tests pass; full package/global/export and cross-lifecycle evidence remains absent. |
| 5. Lifecycle, cancellation, GC, host effects and shutdown | Failed observation; reopened | One retained historical source service acquisition lacks HTTP abort and native cancellation acknowledgement after reset. Later three-lane passes do not attribute or repair that failure. Four GC root cases have new scoped evidence; full lifecycle qualification remains open. |
| 6. Source-cold and artifact startup independently pass | Unproven | No accepted equivalent quantitative acquisition. |
| 7. Throughput, p95, CPU and memory independently pass | Unproven | All six performance categories and Node ratios remain unknown. |
| 8. Current equivalent evidence for every result | Unproven | Current scoped acquisitions are authenticated; final equivalent evidence is incomplete. |

## Confirmed root and implemented design

The ordinary HTTP coordinator selected inline SQL execution when at most one
request remained. Task-returning DbQuery/DbQueryOrNull could therefore execute
SQLite on the scheduler owner, including computation and lock waiting. All such
operations now submit to the existing native database worker owner and publish
managed results through owner drain. ReadDispatchPolicy, its setters, host
forwarder, HTTP request-count selection and the inline submit branch are removed.
The async query implementation paths decrease from two to one; this is a scoped
structural result, not an exhaustive legacy-owner inventory or speed estimate.

Explicit public queryDatabaseSync retains its synchronous language contract and
shared resource/value owners. No package/artifact format, GC root, scheduler,
thread, fallback cursor, busy budget or environment-variable behavior changed.
The prior rooted-frame fallback decision remains intact. Core placement reduces
hidden asynchronous behavior for backend services and automation and gives agents
one submission boundary to verify. Tiny-read queue overhead may increase; all
performance consequences remain unknown.

Boundaries, lifetimes, failure modes, migration and acceptance were recorded before
implementation in docs/design/vj-async-database-owner-2026-10-17.md. The old inline
path failed the new pending-task assertion before removal. The final native test
proves pending admission, owner-drain completion, immediate scoped cancellation,
independent read survival, subsequent recovery and close. Worker execution may
finish before drain; cancellation suppresses publication, not committed effects.

## Fresh scoped evidence

Cohort: docs/plan/evidence/async-database-owner-20261016T234302Z/.
Ordinary producer SHA-256:
19073ca2c8d8813c3ab92bd322becad1fb422e323e9ae6641dd8c4434001714d.

- Retained red old-branch guarded test exits 1 at the pending-task assertion.
- Stable final guarded ReleaseFast install/product/database and ReleaseSafe
  product/database both exit 0; exact markers yield R4/4.
- Fresh ordinary source/program/AOT services validate 240 responses: eight Express
  and 72 Blog per lane. Cancelled requests count zero. Inputs remain stable.
- Each lane validates an independent unauthenticated HTTP request (401, body,
  required headers and abandoned-post absence) after cancellation acknowledgement
  and before the external database lock is released. This is HTTP responsiveness;
  it does not prove another database write can finish under that lock.
- C12/12 control observations pass in this acquisition. The historical original
  failure remains unattributed; passing runs do not erase it.
- Eight existing service-oracle tests pass. C++ and Python reviews find no scoped
  correctness blockers; whitespace checks pass. Broad lifecycle, sanitizer,
  cross-platform and full five-tier qualification remain unproven.

The service workload expanded by one independently validated request per lane.
Prior 237-response results are historical; 237 to 240 is additional correctness
coverage, not increased throughput. Trace scheduler durations are diagnostic only.
No new Node comparison ran.

## Quantitative disposition

G remains one passed integration condition, one failed historical observation and
six unproven. R4/I4/C12 pass only their fixed scoped populations. B remains one
registered unresolved blocker; total remaining defects are unknown. P remains zero
accepted and six unknown. All fixed-state deltas from the previous checkpoint are
zero and the overall signal remains RED. The full goal remains active.

Remaining acceptance includes complete ordinary-owner retirement, five coordinated
tiers, package/global/export identity and invalidation, full lifecycle/GC/host-effect/
shutdown qualification, and separate equivalent startup and sustained-performance
acquisitions. No percentage or remaining-duration estimate is justified.
