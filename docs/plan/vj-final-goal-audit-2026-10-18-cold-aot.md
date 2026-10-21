# VJ final-goal audit: cold AOT and generated type lifetime

Observation: 2026-10-18 Asia/Singapore. Decision: RED. Full goal remains active.
Current producer: 419361a2db672454369ca7d43b89219bb44f24ced5be7446adcfc82a2c322c0b.
Cohort: docs/plan/evidence/owned-ssa-anchor-20261017T155931Z/.
This is a scoped engineering acceptance, not complete replacement correctness or
performance acceptance. No Node.js comparisons were run.

## Original requirements

| Final condition | State | Current evidence and remaining gap |
|---|---|---|
| 1. Legacy ordinary-path retirement | Unproven | Local owners replaced; exhaustive transitive retirement audit missing. |
| 2. Express/Blog unified package/runtime | Passed in declared integration scope | Fresh ordinary source/program/AOT service acquisition validates 240 responses with existing effect/lifecycle oracles and explicit source identities. |
| 3. Five coordinated mechanisms | Unproven | All four AOT entries now execute packaged optimized work cold; source/program JIT/trace remain observed. Complete transition/failure/fallback matrix missing. |
| 4. Semantic packages/artifacts/invalidation | Unproven | Current package authority/promotion/import checks pass; old producer artifact rejects. Full semantic/package/invalidation matrix missing. |
| 5. Lifecycle/cancellation/GC/effects/shutdown | Historical failed acquisition unresolved | Fresh C12 and maintained suites pass. Original missing reset acknowledgement remains unattributed; successful retries do not close it. |
| 6. Source-cold and artifact startup | Unproven | No accepted equivalent measurements. |
| 7. Throughput/p95/CPU/memory | Unproven | Every performance category remains unknown. |
| 8. Complete current equivalent evidence | Unproven | Current scoped evidence authenticated; full equivalence and complete acceptance evidence missing. |

G remains 1 scoped pass, 1 historical failure and 6 unproven. R4, I4 and C12 pass
for this declared current acquisition. P0 accepted/P6 unknown. B1 remains open.
None of these populations measures engineering effort or overall completion.

## Three corrections now qualified

1. Precompiled AOT cold admission. The old tier owner applied compilation hotness
   thresholds even when a package already carried native code. Separate existing
   code availability from feedback that pays for new compilation, retaining the
   post-initialization gate, policy restrictions, retirement, roots and cursor.
   Before/first-stage evidence and design:
   docs/plan/evidence/cold-aot-admission-20261017T154052Z/ and
   docs/design/vj-cold-aot-admission-2026-10-17.md.
   The maintained baseline fails at packaged->native_for_progress(0), before its
   later subcases. Do not claim those later subcases were baseline-observed.

2. Native indirect lazy site admission. The first implementation exposed a real
   callable Assert AOT SIGSEGV (-11). Its native helper entered indirect selection
   without the checked path's lazy call-site publication. Ensure the existing site
   at its use boundary; preserve rejected/unsupported/exception behavior and the
   same typed cursor. No Assert-specific path or second runtime was introduced.
   The preserved indirect-regression-delta.json records -11 to expected exit 1.
   The prior debugger timed out; no debugger stack is claimed. Final producer
   passes all 78 import/prelude CLI checks, including this regression.

3. Generated lowering type lifetime. The next full service acquisition failed
   building Blog migration with schemaBootstrap value14/root11/anchor1/storage0.
   Two control builds passed; replaying the captured command/environment for 24
   rounds reproduced the exact error once. This is not a reliability estimate.
   lower_impl persisted four stack Type addresses in deferred type_identities.
   Their lifetime ended before later scalar root derivation. Embed a noncopyable,
   nonmovable GeneratedTypes group in the existing LoweringContext, allocated
   before capture. The initializer signature points to its own Void member.
   The deterministic maintained test checks exact canonical keys/storage, delayed
   loop execution, retained lifetime and final release. The strict artifact anchor
   check is unchanged. Current captured-command replay passes 24/24 builds.
   Design and invariants:
   docs/design/vj-generated-lowering-type-lifetime-2026-10-18.md.

The third correction closes the newly registered program-build blocking observation.
The incomplete observation dashboard had B2; it now has B1. The preceding complete
compatible checkpoint had B1, so its fixed computed B delta is zero. The first two
corrections were not previously registered as separate open B rows; do not invent
an open count of four or claim three previously counted blockers disappeared.

## Current acceptance evidence

- fast.json and safe.json: guarded ReleaseFast/ReleaseSafe prelude, product,
  database, GC, scheduler and cost-profile suites pass. New generated-type and
  cold-AOT regression markers are present in both logs. Safe is a distinct build
  configuration; ordinary CLI acquisitions use the retained Fast producer.
- imports-command.json: 78 CLI checks pass. initializers-command.json: 30 pass.
  authority-command.json: 10 source/package checks pass. promotion-command.json:
  six promotion cases pass. owner.json passes. These do not enlarge G/R/I/C/P.
- services-final/acceptance.json: scoped pass, three lanes, 240 validated responses.
- services-diagnostic/acceptance.json: separate scoped pass, three lanes, 240
  validated responses; all 12 process summaries bind raw profile, trace, command
  and exit hashes/PIDs. No response or process is counted twice as a new entry.
- tier-coverage.json and cold-aot-execution-delta.json: all four AOT entries have
  positive rooted optimized checked-CFG counters without added warmup.
  Express is 1547, migration 1961, API 192111, worker 2202. These are execution/
  budget counters, not CPU machine instructions or performance; trace overlaps
  native/catalog counters and must not be added as independent work.
- application-input-delta.json: all 87 application sources/manifests match the
  previous full service generation. Producer and runtime source changes make
  previous runtime results historical, despite unchanged application inputs.
- old-package-rejection.json: old producer package exits 1, empty stdout, explicit
  incompatible producer diagnostic. This does not establish full invalidation.
- progress-tests and service-oracle-tests: 13 tests each pass. C++ owner/lifetime
  review has no actionable findings; reviewer ran no builds.

## Ownership and evidence limits

The new group is part of the existing compiler generation owner. It adds fixed
retained storage for four types; memory impact is unmeasured. Source-derived types
remain pinned by existing compilation ownership. Context publication is immutable;
no new runtime state, lock, selector, adapter, cache or global owner is added.
Allocation failure before publication unwinds private state. No admission check
was relaxed. Scheduling, cancellation, shutdown and deoptimization contracts are
unchanged and still require their complete goal-wide qualification.

The final producer and 13 supplemental source inputs are retained. Failed earlier
generations remain in the cold-AOT cohort and are not overwritten. Current source,
producer, service input and audit identities must match before reporting freshness.
Expected numeric improvement, all Node.js ratios, total remaining defects, duration
and overall completion percentage remain unknown. Next work is the original reset
acknowledgement attribution and the remaining complete correctness matrices.
