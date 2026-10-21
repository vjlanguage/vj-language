# Final-goal audit — cancellation probe lifetime

Date: 2026-10-17 Asia/Singapore. The original final conditions and fixed v1
populations remain unchanged. This checkpoint improves qualification; it does
not claim that the historical cancellation failure is fully attributed.

| Original final condition | Disposition | Current evidence and remaining limit |
|---|---|---|
| 1. Legacy architecture no longer owns ordinary execution | Unproven | Current services use checked C++ execution; complete production-owner retirement has not been audited. |
| 2. Express and Blog use the unified package/runtime model | Passed for integration | Express and Blog migration/API/worker pass ordinary source integration; scoped source/program/AOT service gates pass. Full application equivalence remains unproven. |
| 3. Five coordinated mechanisms | Unproven | Scoped tier tests pass; complete service promotion, invalidation and fallback qualification remains absent. |
| 4. Packages, artifacts, promotion, fallback and invalidation | Unproven | Scoped tests pass; full package/global/export and cross-lifecycle evidence remains absent. |
| 5. Lifecycle, cancellation, GC, host effects and shutdown | Failed observation; reopened | One current-producer source service acquisition lacks HTTP abort and native cancellation acknowledgement after reset. Later three-lane passes do not attribute or repair that failure. Four GC root cases have new scoped evidence; full lifecycle qualification remains open. |
| 6. Source-cold and artifact startup independently pass | Unproven | No accepted equivalent quantitative acquisition. |
| 7. Throughput, p95, CPU and memory independently pass | Unproven | All six performance categories and Node ratios remain unknown. |
| 8. Current equivalent evidence for every result | Unproven | Current scoped acquisitions are authenticated; final equivalent evidence is incomplete. |

## Confirmed probe defect and implemented boundary

A controlled 200ms observer pause after the socket-pending check and before reset
reproduces the missing-abort failure. The client can already peek an HTTP 500
response before reset; a sampled server owner is idle in kevent. A parked event
records history, not proof of pending request lifetime at a later reset. SQLite's
configured busy budget is unchanged. The historical original failure has a similar
trace shape, but no reset timestamp or response-publication witness. Its exact
cause remains unknown and its registered blocker remains open.

The ordinary HTTP coordinator now reports successful response publication and
abort callback entry through existing opt-in diagnostic tracing. Successful
publication includes error responses; it means neither client validation nor
network delivery. Existing cancellation acknowledgements retain their meaning.
The correctness acquisition records client reset bounds and recognizes only a
same-request, well-typed raw completion strictly before reset begins as an expired
probe. Such a probe still fails the service gate and counts zero responses; its
abort/native-cancel nodes remain unknown. No retry, timeout extension, busy-budget
change, runtime selector or alternative owner is added.

## Fresh scoped evidence

Cohort: `docs/plan/evidence/http-reset-attribution-20261016T232918Z/`.
New ordinary producer SHA-256:
`0c56158ea26431bbb56be347ab8e5b118ff10b1ffa0b53c0afb0756826c84780`.
Prior producers and all their measurements remain historical.

- Stable guarded ReleaseFast install/product/database and ReleaseSafe product/
  database: passed, yielding R4/4 for fresh recipes.
- Fresh ordinary source/program/AOT services: 237 validated responses; cancelled
  requests count zero. Current identities remain stable.
- Exact HTTP terminal coverage: 240 admitted requests, 237 response publications
  and three cancellation acknowledgements, with disjoint terminal IDs. This is
  lifecycle observation coverage, not a performance metric or reliability rate.
- Observer-pause negative: remains nonpassing, retaining raw completion-before-
  reset proof; four cancellation nodes are passed/passed/unknown/unknown.
- Eight service-oracle and nine progress-reader tests pass; two new regression
  cases protect probe ordering and evidence classification. C++/Python reviews
  report no remaining scoped blockers. Git diff whitespace checks pass.

Six ordinary and six externally CPU-contended source rounds on the old producer
passed the unchanged scoped workload. They failed to reproduce the original
observation and are retained as diagnostic history, not proof of repair.

## Quantitative disposition and remaining work

G remains one passed integration condition, one failed historical observation and
six unproven conditions. Fresh R4/4, I4/4 and C12/12 do not compensate for the one
unresolved registered blocker. The overall signal remains RED; P remains zero
accepted and six unknown. Fixed-state deltas from the prior checkpoint are zero.
Do not invent a completion percentage, remaining duration or Node ratio.

Full original failure attribution, complete five-tier GC/host effects/cancellation/
shutdown, global/export identity, ordinary owner retirement and equivalent startup/
steady-state performance remain unproven. The full goal remains active. No new
Node comparison ran.
