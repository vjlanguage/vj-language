# Final-goal audit: initializer terminal failure propagation

Date: 2026-10-17 Asia/Singapore. Scoped qualification complete. Overall RED.
The complete original objective remains active. No Node comparison was run.

## Confirmed failure and owning repair

Cohort: `docs/plan/evidence/initializer-failure-20261017T145615Z/`.
The retained producer052530c06c1882c6efe082cef1c1eb2001593482d331c244771f66f39403f0c7
executes a failing initializer and then main, exits0 and loses its diagnostic.
The prior discovery cohort retains identical-source evidence across source,
checked-program and AOT plus an earlier producer control. This is a lifecycle
error, not a semantic-checking failure or a newly caused regression.

The design preceded implementation in
`docs/design/vj-initializer-terminal-contract-2026-10-17.md`.
The scheduler correctly reports an individual job failure without making the
entire pump fail, preserving service request isolation. The initializer drive
incorrectly discarded FailureKind. It now completes only on its own submission,
captures that root's failure and diagnostic at notification, and returns failure
before subsequent initialization or main. Later pump work cannot replace the
captured diagnostic. Failed events replace successful completion publication.
The existing drive marks the session Faulted and retains normal close behavior.

A separate review finding identified diagnostic-allocation exceptions leaving
phase New. The final initializer-attempt guard requires no allocation and faults
on failed return or unwinding, committing only after full initialization and its
success event. It preserves the typed bad_alloc exception and prevents retrying
partial initialization. No second scheduler, runtime selector, compatibility
adapter, rollback transaction or host-effect implementation is introduced.
Effects performed before failure remain performed; subsequent effects are blocked.

Backend/automation benefit: failed startup cannot execute on partial globals.
Agent benefit: the failing initializer's diagnostic survives with its identity.
Placement is the existing product lifecycle owner. Complexity is local terminal
observation and an allocation-free state guard. Numeric speedup remains unknown.

## Regression quality and historical acquisitions

The initial C++ Pump-only test passed the old owner because that error already
made the pump return false. It is retained as a distinct control, not called a
failed baseline. The added Terminal Assert fixture has an independent main that
would return44; baseline-terminal fails the required absence of a product result.
The CLI baseline passes19 checks then fails globalFailure-source, preserving
later/main stdout. All unobserved checks remain explicitly unobserved.

The first ordinary repair passes Fast and CLI30. Review catches its exception-state
gap. The OOM regression uses the existing startup phase hook and existing test
allocator: arm only after a real long initializer error is observed inside a
scheduler turn. This targets failure handling, not a guessed allocation budget
before admission. Fused dispatch may already have copied the first diagnostic;
the test does not claim otherwise. baseline-exception first confirms bad_alloc
and one initializer begin, then fails because retry starts initialization again.
The original failing test binaries and both intermediate producer identities are
retained. Neither intermediate acquisition certifies the final generation.

The final C++ tests require both Pump and Terminal failure propagation, failed
session retry rejection and idempotent close. The deterministic OOM test also
requires the initialization-begin count remain one after execute/submit retries.
The Python gate uses five fixtures across check/source/program/AOT: normal plain
entry, dependency-before-root success ordering, entry Assert control, failed global
initializer with a later-effect sentinel, and failed dependency with root/main
effect sentinels. It requires exact stdout and full diagnostic matches. It retains
producer/checker/inputs, detects dependency drift, isolates VJ environment, disables
.env loading, kills/reaps timeout process groups and preserves launch failures.
C++ and Python review report no remaining scoped blockers.

## Original final conditions

| Condition | State | Evidence limit or missing acceptance |
|---|---|---|
| 1. Legacy ordinary-path retirement | Unproven | Root failure repair does not complete the transitive retirement audit. |
| 2. Express/Blog shared package/runtime | Scoped integration pass | Fresh source/program/AOT service acquisition validates240 responses. |
| 3. Five coordinated mechanisms | Unproven | Narrow promotion probes do not cover the full tier/fallback matrix. |
| 4. Packages/artifacts/invalidation | Unproven | Initializer cases cover a bounded part of the semantic/artifact matrix. |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Historical failure unresolved | This repair does not attribute the original reset acknowledgement observation. |
| 6. Source-cold/artifact startup | Unproven | Separate equivalent measurements absent. |
| 7. Throughput/p95/CPU/memory | Unproven | Six performance categories and Node ratios remain unknown. |
| 8. Complete current equivalent evidence | Unproven | Scoped evidence cannot replace complete final acceptance. |

No fixed denominator or final-condition count is improved by adding tests. The
initializer blocker is closed by the final qualification below. Shared .env work remains
independent. No remaining-duration or overall completion percentage is estimated.

## Completed checkpoint and closure

Final producer:
8502ddfc11afd03edfaa74164fa4e21b52b4695614ff0d31b6cd9dfd023a5767.
Retained bytes and installed compiler alias match. Fresh final Fast/Safe
prelude/product/database/GC/scheduler/cost-profile suites pass. The new initializer
CLI30 and existing import/prelude CLI78 pass. All seven initializer fixture files
match the baseline bytes. Source-authority10 and ordinary single-invocation
promotion6 pass. The product-owner guard passes; an old-generation Blog migration
package rejects before stdout. Native dependency18 evidence is retained only for
its unchanged declared build/tool scope, without claiming another fresh execution.

Fresh source/program/AOT services validate8 Express and72 Blog responses per lane,
240 total, including status/body/headers, database effects, background progress,
cancellation and shutdown. All87 declared Express/Blog input identities match the
prior cohort. Current C12 controls pass. These counts do not establish complete
workload/error/lifecycle equivalence.

A fresh failed-initializer trace acquisition records exit1, empty stdout, the
initializer failed event, and absence of initialization-complete/main-drive events.
The earlier trace postprocessor incorrectly assumed every record contained phase;
its original bytes remain trace-only with unknown exit metadata. A new correctly
parsed acquisition records its exit before interpretation; it supplies the accepted
trace result. Unknown data were not filled from expectations.

Close initializer-terminal-failure-propagation with the stated failure, ordering,
session-state and OOM regression scope. B moves2 to1. G remains one scoped pass,
one historical failed lifecycle condition and six unproven conditions. R4/I4/C12
have current passing evidence. P remains zero accepted and six unknown. The original
reset acknowledgement observation remains open and unattributed. Neither passing
retries nor this distinct fix closes it. Fixed denominators, remaining-duration
unknown and no overall completion percentage remain unchanged.
