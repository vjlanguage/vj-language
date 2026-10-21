# Final-goal acceptance audit — 2026-10-17

This audit retains the original eight conditions and fixed v1 populations. Counts
are evidence states, not engineering effort fractions or completion percentages.
The current ReleaseFast producer and 3,816 observed input identities are retained
under `docs/plan/evidence/execution-cancellation-scope-20261016T223918Z/`.

| Original final condition | Disposition | Current evidence and remaining limit |
|---|---|---|
| 1. Legacy architecture no longer owns the ordinary product path | Unproven | Current services use checked C++ execution; complete production-owner retirement has not been audited. |
| 2. Express and Blog use the unified package/runtime model | Passed for integration | Ordinary source, checked-program and AOT service paths pass the scoped application gate; source migration/API/worker/Express exit cleanly. This is integration, not full equivalence. |
| 3. Five coordinated mechanisms | Unproven | Scoped tier regressions pass; complete service promotion, invalidation and fallback coverage remains absent. |
| 4. Semantic packages, artifacts, promotion, fallback and invalidation | Unproven | Scoped checks exist; full package/global/export and cross-lifecycle acceptance remains absent. |
| 5. Lifecycle, cancellation, GC, host effects and shutdown | Failed | Blocked-effect cancellation now passes all three acquired lanes, but ReleaseSafe database storage-profile validation still fails and wider cancellation/shutdown races remain unproven. |
| 6. Source-cold and artifact startup independently pass | Unproven | No accepted equivalent quantitative cohort. |
| 7. Throughput, p95, CPU and memory independently pass | Unproven | All six performance categories and Node ratios remain unknown. |
| 8. Current reproducible equivalent evidence for every result | Unproven | This scoped acquisition is authenticated; complete equivalent final acceptance is absent. |

## Confirmed progress and closure boundary

The execution-owned cancellation design now binds Task creation to the currently
executing scheduler group, without adopting borrowed Tasks. The shared terminal
settlement boundary suppresses successful/rejected publication after cancellation,
including cancellation during native conversion. Native leases remain retained
until acknowledgement. Timer cancellation removes far-future entries.

The maintained ReleaseFast product/database tests pass. Focused tests cover owner
mismatch, exception restoration, borrowed Tasks, allocation-free group cancellation,
slot reuse, an actual queued async child, native acknowledgement and late-builder
cancellation, unrelated timers and database operations, and subsequent database
recovery. C++ and Python scoped reviews reported no blockers.

The ordinary Express/Blog gate validates 237 responses: 8 Express plus 71 Blog
responses independently in each of source/program/AOT. Each cancelled request
counts zero. Each lane observes admission, blocked database work, a pending socket,
then matching HTTP abort and native database cancellation after reset while the
external SQL lock remains held. Persisted-effect absence, recovery create/delete,
SQL integrity, worker completion and graceful process exits pass.

This closes only `native-cancellation-propagation` under its existing closure
criteria. It does not close condition 5 or establish exhaustive service correctness.
The independent ReleaseSafe WAL mismatch remains open: `wal-full-local` reports
`delete` with synchronization 2. Root-cause attribution is still required.

Evidence: `services/acceptance.json`, each lane's `blog/api/cancellation.json`,
`regression-before.*`, `regression-after.*`, `regression-isolation.*`, `safe.*`,
`producer-final.json`, and the design in
`docs/design/vj-execution-owned-cancellation-2026-10-17.md`.
No new Node comparison has run. No performance improvement is claimed.
