# Final-goal audit — GC coverage and cancellation requalification

Date: 2026-10-17 Asia/Singapore. Preserve all original conditions and fixed v1
indicator populations. A passing retry does not erase a failed acquisition.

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

## This checkpoint

Only `engine/cpp/tests/component_job_gc_test.cpp` changed in implementation sources.
The installed ordinary CLI remains SHA-256
`5753defe5fd4b29d3f4ef0d8c774c4b794fb899e17c1d4273c32e2cc4aac697d`.
The prior four product/database regression results remain scoped evidence for that
unchanged runtime producer and recipes; they are referenced by original paths,
not represented as new acquisitions.

The GC test's excluded legacy native macro concealed a stale binding API. The
replacement uses the unified execution-tier owner, actual native-phase observation,
returned-handle checks and collection/reclamation assertions for identity and caller.
The typed caller must cross a managed-call boundary and preserve roots with its
child active and returned. The native caller may use its admitted borrowed path;
no collection inside an active machine-code activation is claimed. The first new
fixture failed because its direct site required an explicit admitted target; the
corrected fixture uses the same admitted-call boundary as product scheduling.
Stable ReleaseSafe and ReleaseFast each pass all four cases. See
`vj-gc-tier-qualification-2026-10-17.md` and its retained failures.

Cohort: `docs/plan/evidence/lifecycle-qualification-20261016T231537Z/`.
`services/acceptance.json` is a failed acquisition: request admitted, database effect
parked, socket pending, reset issued, but no matched HTTP abort or native cancel
acknowledgement was observed within the existing five-second gate. API shutdown
later exits zero. The acquisition overlapped broad guarded compilation; contention
is context, not an attributed cause. No timeout was relaxed and no failure removed.
`services-idle/` and `services-final/` each pass the scoped source/program/AOT gate
with 237 validated responses. These retries do not prove reliability or repair.
The native-cancellation registry entry is reopened until attribution and repair,
followed by the same checks under controlled execution conditions, establish closure.

The independent frozen two-package global fixture passes source, program, AOT and
adjacent artifact execution with exact aliased mutable-state effects. Evidence:
`docs/plan/evidence/external-export-attribution-20261016T231451Z/acceptance.json`.
This does not prove logical global identity or exact external-export authentication.

## Quantitative disposition

The final-goal count remains one passed integration condition; condition 5 has a
failed observation and six conditions remain unproven. R remains 4/4 for its fixed
product/database population; the new GC cases are separate scoped evidence. I is
4/4 and the latest three-lane cancellation acquisition is 12/12, while B is one
reopened blocker because the earlier failure is unresolved. Therefore the overall
signal is RED. P remains zero accepted and six unknown. No completion percentage,
remaining-duration estimate, reliability probability or Node comparison is produced.

Sanitizers, complete five-tier GC, active-query/shutdown races, complete semantic
identity and quantitative acceptance remain unproven. The original goal is active.
