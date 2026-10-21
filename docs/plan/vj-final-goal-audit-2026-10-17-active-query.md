# Final-goal audit — physical query cancellation

Date: 2026-10-17 Asia/Singapore. Original final conditions and fixed v1
populations remain unchanged. Scoped physical cancellation is newly proven;
complete lifecycle acceptance is not.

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

## Root, design and repair

Cancellation previously reached only Job/publication state. The detached worker
had no cancellation state and continued sqlite3_step to completion. A public
SQLite extension barrier proves physical query entry before scope cancellation.
The finite million-row fixture executes all 1,000,000 callbacks on the old owner
and fails its early-stop assertion. Preliminary fixture spelling and scope-drain
ordering failures are retained separately and are not root-cause evidence.

Each accepted native Job/Request now shares one atomic cancellation token. Cancel
and shutdown request cancellation before drain/join. A lease-exclusive worker turn
rejects cancelled queued work and installs a scoped SQLite progress callback for
prepare/step work. The callback only reads the atomic; its context remains pinned
across request moves and is removed before completion publication or lease reuse.
No raw native handle crosses to the scheduler. Writer reclassification waits until
the callback is gone before releasing its lease. Cleanup rollback is not governed
by a cancelled callback. No new runtime, selector, queue, package/artifact format,
GC root or fallback path exists.

The design was recorded before implementation in
`docs/design/vj-active-query-cancellation-2026-10-17.md`, including official SQLite
API comparison, lifetimes, races, failure modes, migration and acceptance. One token
allocation and periodic atomic checks add unknown performance cost. Core placement
benefits backend/automation cancellation and agent verification. The stale build
comment about the removed inline read policy was corrected.

## Current scoped acquisition

Cohort: `docs/plan/evidence/active-query-cancellation-20261016T235520Z/`.
Producer SHA-256: `9f9a0c738e51fa27295424328423b1235e50392b8d5f111402dff526b7c875ab`.

- Stable final guarded ReleaseFast install/product/database and ReleaseSafe product/
  database both exit 0. The active-query fixture observes 52 callbacks in each
  configuration, proves pending physical work drains, keeps the Task cancelled,
  validates exactly one Integer value 42 on the same database, and closes cleanly.
- Fresh ordinary source/program/AOT service checks pass 240 validated responses,
  eight Express plus 72 Blog per lane. Cancellation contributes zero responses.
  Current captured input identities remain stable. R4/I4/C12 pass scoped checks.
- Read-only C++ review finds no scoped correctness blockers; final source hashes
  match retained bytes. Recovery was strengthened to validate the actual value,
  not only result shape. Whitespace checks pass.

Counts are a correctness oracle, not a performance measurement, speedup, universal
cancellation latency bound or full language/application acceptance. The historical
HTTP reset failure remains unattributed and open. No new Node comparison ran.

## Remaining acceptance and quantitative state

G remains one integration pass, one failed historical observation and six unproven;
B remains one open registered blocker; total remaining defects remain unknown.
P remains zero accepted and six unknown. All fixed-state deltas from the previous
checkpoint are zero; the overall signal remains RED and the full goal stays active.

Active transactional/write interruption, shutdown after proven physical query
entry, cancellation during finite native busy waits, and blocking extensions are
not established by this read fixture. Shutdown now requests all tokens before
joining, but its active-query race gate remains unproven. Full five-tier lifecycle,
GC/safepoints, semantic package/global/export identity, invalidation/fallback,
ordinary-owner retirement and equivalent startup/sustained performance remain.
