# GC execution-tier qualification checkpoint

Status: four scoped cases pass in ReleaseSafe and ReleaseFast; full lifecycle acceptance remains unproven.

## Confirmed coverage defect

The maintained GC recipe defines `VJ_CPP_COMPONENT_BASELINE`, while its test selected
native binding with `VJ_TEST_JOB_BASELINE`. No maintained Zig recipe defines the latter.
The excluded branch also passed a code catalog to a binding that now requires the
unified `ComponentExecutionTiers` owner. The declared synchronous caller was never
executed. A successful old GC run therefore proves neither native entry nor caller
result retention. This is a test-owner defect; no runtime corruption is asserted.

## Replacement check and invariants

Use the existing tier owner and its baseline policy, enable promotion, provide the
normal threshold feedback and execute the same checked identity/caller programs.
The maintained capability macro selects whether native cases exist; no new selector
or runtime path is added. An enabled diagnostic profile must observe a native phase
in native cases and none in typed-slot cases. A zero-valued test clock supplies no
performance evidence. The profile is heap allocated and its stream outlives it.

For each case, a dead string must be reclaimed before execution while the argument
remains reachable; the returned slot must contain the original live handle; the
returned frame must preserve it; and popping the frame must permit collection.
The typed caller must take ManagedCall; collection also runs with its child active
and returned. Native borrowed-call internals and active machine-code safepoints
remain untested. Both execution modes share checked tables, frames and root sources.

This core regression supports backend and automation correctness without adding
public APIs, compiler semantics, runtime ownership or another implementation tier.
It improves agent verification by rejecting mislabeled native coverage. Its cost is
four small isolated correctness cases and existing diagnostic accounting in tests.

## Evidence and limits

Acquisition: `docs/plan/evidence/lifecycle-qualification-20261016T231537Z/`.
Retain the prior test bytes, commands, output, source hashes and resulting executable
identities. Run the maintained ReleaseSafe and ReleaseFast gates. Source changes during
the initial acquisition make that build diagnostic only; a stable final run is needed.

The independent two-package mutable-global check passed ordinary source, explicit
program, AOT and adjacent-program paths with exact output. Its frozen fixture and
limits are in `docs/plan/evidence/external-export-attribution-20261016T231451Z/`.
It does not prove global logical identity or external export authentication.

Full five-tier GC, nested-call safepoints, scheduler native qualification, active-query
shutdown races, sanitizers, complete replacement correctness and all quantitative
performance categories remain open. Keep the original v1 indicator populations;
these added scoped cases do not promote G5 or create a completion percentage.

## Final acquisition results

Stable ReleaseSafe (`gc-safe-v3.*`) and ReleaseFast (`gc-fast-final.*`) each pass two
typed-slot and two actually entered native-baseline cases. The retained first new
fixture failed at call entry: the lazy direct site needed the explicit admitted
target. The corrected check follows the product's admitted-call boundary; no runtime
implementation changed. The earlier broad acquisition is diagnostic because its
source changed while it ran. Its archiver basename warnings returned exit zero and
were not counted as test failures. Full GC/host/lifecycle acceptance remains open.

Service requalification also found an unresolved reset acknowledgement failure;
see `vj-final-goal-audit-2026-10-17-gc.md`. Later passing acquisitions do not close it.
