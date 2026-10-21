# Final-goal audit: cancellation during SQLite busy retries

Observation: 2026-10-18 Asia/Singapore. Overall RED; full goal remains active.
Producer: b963f5049285cc21c6beb085b317f5a2a0e69c5e312d7598e0f360aebd5e8f8b.
Cohort: docs/plan/evidence/sqlite-busy-cancel-20261017T172239Z/.
No Node.js comparison or performance acceptance was run.

## Original final conditions

| Condition | State | Remaining gap |
|---|---|---|
| 1. Legacy ordinary-path retirement | Unproven | Complete transitive ownership audit missing. |
| 2. Express/Blog shared package/runtime | Scoped integration pass | Fresh source/program/AOT services validate240 responses and effects; complete equivalence remains required. |
| 3. Five coordinated mechanisms | Unproven | Existing exact-budget five-tier fixtures pass; complete transitions/failure/quantum coverage missing. |
| 4. Packages/artifacts/promotion/invalidation | Unproven | Fresh CLI gates and previous producer rejection pass; complete semantic/invalidation matrices missing. |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Historical failed acquisition remains open | Current busy-wait cancellation/shutdown is repaired; original reset lacks ordering witnesses. |
| 6. Source-cold and artifact startup | Unproven | No accepted equivalent startup acquisition. |
| 7. Throughput/p95/CPU/memory | Unproven | Six independent values and Node ratios unknown. |
| 8. Complete current equivalent evidence | Unproven | Current declared scoped inputs authenticated; requirement-wide equivalent evidence missing. |

No original final condition is newly accepted. G8/R4/I4/C12/P6 remain fixed.
The current busy-wait defect was identified and corrected within this cohort;
no registered B2-to-B1 reduction is invented. Remaining effort, total defects,
delivery date and overall completion percentage stay unknown.

## Historical observation and confirmed current cause

Read the original request31/database58 trace and cancellation record again.
They contain no reset attempt timestamps or completion witness. The exact hashes
and absent fields are retained in historical-attribution-limit.json. That record
cannot uniquely distinguish an expired cancellation probe from lost propagation.
The historical failure remains open. Passing current acquisitions do not close it.

A distinct current cause is proven: CancellationScope installed only a SQLite VM
progress handler. Native lock retries/sleeps did not read the cancellation token.
A maintained ordinary service INSERT waits behind an external write reservation
under a configured30000ms busy budget. Its Task is cancelled, but physical work
fails to retire within the8s watchdog while contention remains held. Retain the
baseline source, executable and failed acquisition; this is liveness evidence,
not a latency measurement or attribution of the historical failure.

The [design](../design/vj-sqlite-busy-cancellation-2026-10-18.md) compares native
timeout reduction, cross-thread interrupt and scoped busy callbacks using official
SQLite APIs. It records lifetime, concurrency, failure, policy restoration and
acceptance before implementation.

## Implementation and verified boundaries

The existing worker scope installs a token-aware busy callback on its lease-owned
connection. It reads the same detached atomic as progress cancellation, performs
no connection re-entry/allocation/mutex operation and accumulates bounded native
sleeps up to the configured budget. Requested sleeps are at most10ms; this is a
cooperative observation interval, not a universal real-time bound. A single policy
installer preserves cancellation after temporary read-Yield zero-timeout changes.
Scope exit clears both callback references and restores native timeout before
lease reuse or cleanup. No raw SQLite handle crosses to the scheduler, new worker,
runtime, selector, queue or language API.

Final tests strengthen the initial statement-entry barrier with SQLite's public
trace/VFS interfaces. Only the selected statement arms an observer at its first
actual native busy sleep. Sleep and every lock/file method delegate to the original
VFS; cancellation occurs after the busy callback's pre-check. This observer exists
only in the maintained test fixture, adds no product hook and is unregistered only
after all fixture connections/workers close.

- INSERT under an external write lock and COMMIT under an external read transaction
  each pass scope cancellation and ordinary service shutdown: four scenarios.
- Physical work, lease, writer reservation/execution and cleanup all retire before
  external contention is released. Tasks remain Cancelled; close is idempotent.
  The cancelled row99 is absent; recovery sum50 or post-shutdown committed sum7 is
  checked after reopening. These are effect/resource checks, not response counts.
- An uncancelled37ms contention case accumulates at least37000 delegated sleep
  microseconds, rejects with a lock diagnostic, then recovers with sum50. Queue and
  wall-clock time cannot substitute for that sleep-budget assertion.
- Guarded Fast/Safe prelude/product/database/GC/scheduler/profile pass. Final extra
  resource assertions are recompiled and pass in resource-fast/resource-safe;
  all other production/suite bytes remain unchanged. The exact preceding complete
  suite fixture is reconstructed byte-for-byte against its captured input hash
  and retained in full-suite-test.cpp; suite-source-reuse.json binds the scope.
- Current import78, initializer30, authority10 and promotion6 pass. Fresh final
  ordinary services240, separate diagnostic services240 and computation9/42 pass
  after the last fixture assertion changes. All87 application inputs are unchanged.
- Final scoped C++ review has no findings. Current producer/compiler alias match;
  previous d60a producer package rejects before effects.30 supplemental source
  identities and all failed/intermediate acquisitions remain retained.

## Limits and next work

This finite scope does not prove arbitrary blocking extensions, all filesystem I/O,
every timeout/storage/transaction interleaving, or complete runtime equivalence.
It does not repair or uniquely explain the original reset acquisition. Existing
native/cursor/GC checks and real applications were requalified; no final condition
or performance metric passes merely because these new cases pass.

The next high-impact architecture check is an explicit inventory of the ordinary
CLI execution path and its transitive runtime owners against condition1. Keep
historical missing witnesses explicit while closing current demonstrable gaps.
Complete owner, language/package, tier/fallback and lifecycle qualification remains
required before Node comparisons. Source-cold, artifact, baseline, promoted, optional
AOT and steady-state acquisitions must remain separate. Performance and expected
numeric improvement remain unknown. Shared environment-file work is independent.
