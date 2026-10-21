# Final-goal audit — active transaction cancellation and shutdown

Date: 2026-10-17 Asia/Singapore. Original final conditions and fixed v1 populations
remain unchanged. Four new native lifecycle fixtures pass in both configurations;
they do not prove complete HTTP/process/five-tier shutdown acceptance.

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

## Implemented qualification

The prior token repair established physical read cancellation. This checkpoint
adds maintained ExecuteTransaction and QueryTransaction RETURNING cancellation
fixtures plus active transaction query/write service-close fixtures. Runtime and
build source bytes remain unchanged; only the maintained database test changes.
The ordinary producer retains SHA-256:
`9f9a0c738e51fa27295424328423b1235e50392b8d5f111402dff526b7c875ab`.

The write fixtures admit an active long statement and queued commit in one scope,
then an independent begin outside it. A SQLite scalar-function barrier proves
physical entry before cancellation. Both owned Tasks remain cancelled; collection
occurs while native work is outstanding with live managed database/task roots.
Independent begin survives and commits a new row after prior retirement. Exact
count2/sum50 proves retained committed7 and independent43; uncommitted9 and all
interrupted value1 rows are absent. Native callback count is 41 for each write path
in final Fast and Safe acquisitions, proving early termination of finite work.

For shutdown, SQL without a termination predicate cannot finish naturally between
entry observation and close. An eight-second condition-variable watchdog only
fails a hung test and cannot cancel or clean up SQL. Ordinary service close must
stop that work and join cleanup. Both query and write cases show cancelled Tasks,
no pending service work, native pool closed, zero leases/cleanup tasks/writer
reservations/execution intents, and no cleanup error. A separate SQLite connection
obtains an exclusive transaction and validates count1/sum7 with no1/9. A fresh
ordinary database host reopens and validates the same exact sum. Repeated close is
harmless. Final callback counts are 59 for query and45 for write in both modes;
these are diagnostics, not performance measurements or a general latency bound.

The initial fixture omitted a managed database GC root and failed later submission
with a stale shape5 reference. Read-only review identified the omission, diagnostic
execution confirmed it, and the corrected fixture explicitly retains the live
managed database handle. Native resource retention is not a managed heap root.
Those retained failures are test defects, not cancellation regressions or red/green
runtime repair evidence.

Contracts were recorded before implementation in
`docs/design/vj-active-write-qualification-2026-10-17.md` and
`docs/design/vj-active-shutdown-qualification-2026-10-17.md`. Placement is maintained
native product tests, with backend/automation rollback and agent repair value.
Complexity is test-only. No runtime adapter, selector, alternate owner, queue,
timeout tuning, public API or fallback was introduced.

## Current evidence

Cohort: `docs/plan/evidence/active-write-cancellation-20261017T000347Z/`.

- Stable final guarded Fast/Safe product/database: R4/4. Four new fixtures pass
  per configuration, for eight executions. These cases remain outside the fixed
  R denominator and do not inflate final-goal completion.
- Fresh ordinary source/program/AOT service acquisitions: 240 validated responses;
  eight Express plus72 Blog each. I4/C12 pass their scoped observations. Cancelled
  requests count zero; captured source identities remain stable.
- Final test bytes, unchanged runtime sources and unchanged binary identity are
  authenticated. Read-only C++ review reports no remaining scoped findings;
  whitespace checks pass. Prior evidence remains historical for its own cohort.

## Disposition and next architecture audit

G remains one integration pass, one unresolved failed historical observation and
six unproven. B remains one open registered blocker, with total remaining defects
unknown. P remains six unknown and zero accepted. The overall signal stays RED;
fixed-state deltas from the prior checkpoint are zero. No Node comparison ran.

The historical missing-HTTP-reset acknowledgement still lacks exact attribution.
Finite busy waits and blocking native extensions, complete service/process signal
shutdown, five-tier GC/safepoints/host effects, package/global/export identity,
invalidation/fallback and final equivalent performance remain unproven.

The next architecture audit must inventory ordinary command routing, remaining
production owners/selectors and all five coordinated tier entry/fallback boundaries.
It must distinguish code that still owns ordinary execution from retained historical
test/source evidence. This advances the original retirement and tier requirements;
it does not reactivate a retired queue or redefine completion around these fixtures.
