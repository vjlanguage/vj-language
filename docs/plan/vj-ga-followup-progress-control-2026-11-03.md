# VJ GA Follow-up: Progress Control

Snapshot: 2026-11-03, Asia/Singapore. This is a control plan for the seven
user-requested follow-up optimization contracts, not a certification of the
v1.0.0-ga1 release or a replacement for product acceptance.

## Measurement rules

- The fixed denominator is seven optimization contracts. Each counts as one
  only when all of its requested implementation, safety, correctness, equivalent
  measurement, and evidence requirements pass. Closure = closed / 7 × 100.
- A failed, missing, stale, differently scoped, or unauthenticated result does
  not close a contract. Preserve partial results with their explicit denominator.
- This closure rate measures completed acceptance contracts; it is not a
  percentage of effort, calendar time, implemented code, or overall GA readiness.
  The historical 83.06% is a separate fixed engineering score tied to a missing
  producer and must not be used as current release readiness.
- The overall GA percentage and completion date remain unknown until a separate,
  fixed release acceptance inventory is authenticated for the same release
  producer, source, platform, workload, and evidence. Do not equate the seven
  follow-up contracts with the whole release.
- A Node performance result requires the complete applicable correctness gate
  first, equivalent workloads, native target runs, repeat measurements and
  confidence intervals. Emulated x86 runs are correctness diagnostics only.

Current closure: **0 / 7 = 0%**. This includes substantial partially completed
work; it is not a claim that implementation work is zero. The machine-readable
[snapshot](metrics/ga-readiness-evidence-audit-20261103.json) records the
current reasons and evidence.

The [35-checkpoint control table](vj-ga-followup-granular-checkpoints-2026-11-03.md) tracks scoped evidence within these contracts; its checkpoint ratio does not measure effort or overall GA readiness.

## Control table

| Priority | Contract | Closure | Verified partial result | Next control point | Remaining acceptance boundary |
|---|---|---:|---|---|---|
| 1 | Typed-slot to safe native baseline | 0/1 | Candidate three-lane service checks pass; checked dispatch and native budget use different units. [Attribution](evidence/x86-region-suspend-tier-cohort-20261103-local/checked-work-attribution.json) | Attribute exact checked operations and rejection owners with matching units; prove safe eligibility before modifying the native boundary. | Full correctness; checked fallback, type/root/effect/cancellation/deopt invariants; matched before/after tier ratios and performance evidence. |
| 2 | Feedback-driven source/program promotion | 0/1 | Three service lanes pass within scoped checks; one dependency-mutation fixture passed 7/7 observations. [Fixture](evidence/x86-region-suspend-promotion-invalidation-20261103-local/result.json) | Validate publication, concurrent invalidation, cancellation, and checked fallback against the exact candidate. | Prove common runtime, checked feedback trigger, asynchronous lifecycle and source/program/AOT result and side-effect parity across required workloads. |
| 3 | Trace specialization | 0/1 | Trace execution is observed in a candidate diagnostic cohort. [Cohort](evidence/x86-region-suspend-tier-cohort-20261103-local/summary.json) | Attribute trace absence and exit causes in worker, migration, Express and pure loops; test cancellation and invalidation. | Safe specialization and checked deopt, thresholds, compile time, hits, exit reasons and comparable benefit for representative workloads. |
| 4 | p95 latency and jitter | 0/1 | No qualifying current-producer native x86 p95 comparison has been established. | Capture equivalent, repeated native-target startup/promotion/steady-state profiles; identify the measured owner before changes. | Correctness-gated multi-round mean, p50/p95/p99, standard deviation and 95% CI; equivalent Node comparison and before/after regression assessment. |
| 5 | Source-cold startup | 0/1 | Historical component work is not a matched current-producer startup result. | Measure parser, checking, package loading, artifact creation and initialization separately in authenticated cold runs. | Separate source-cold, checked-artifact, promoted, AOT and steady-state measurements; no cached execution presented as source-cold. |
| 6 | Tier statistics | 0/1 | Unproved completed counts are now reported as unknown; trace completion has independent evidence. [Correction](evidence/x86-region-suspend-tier-cohort-20261103-local/completion-reporting-fix.json) | Specify and implement exact runtime event semantics and tests for attempted, executed, completed and exited work. | Auditable attempts, instructions, completed instructions, fallback, deopt, promotion and trace exits, consistent across lanes and failure modes. |
| 7 | Shared `.env` contract | 0/1 | Parser/smoke checks are partial. [Evidence](evidence/shared-env-parser-smoke-20261103-local/result.json) | Verify precedence, quoting, errors and secret redaction through the real four-language callers. | Equivalent Python/C++/Node/VJ semantics and diagnostics, plus real Express, Blog, worker and AOT paths. |

## Work sequence and reporting checkpoints

1. **Restore comparability.** Authenticate the exact GA artifact and source,
   recover or recreate missing baseline evidence with clearly identified
   workload and package revisions, and establish equivalent counting semantics.
   Missing provenance remains unknown rather than inferred.
2. **Priority 1.** Profile and attribute the checked execution owner. Study a
   mature relevant implementation, document invariants, implement only a
   proven-safe improvement, run correctness and equivalent before/after runs.
3. **Priority 2, then 3.** Validate the shared feedback-driven promotion
   lifecycle and trace safety against checked execution; retain workload and
   side-effect evidence for each lane.
4. **Priority 4, then 5.** Profile actual native-target latency and cold startup,
   make owner-specific changes, and run repeated equivalent measurements.
5. **Priority 6, then 7.** Finish event accounting and shared environment
   contracts, including real application callers and cross-lane validation.
6. **After every priority**, update the control table and snapshot only after
   inspecting evidence. Record modified files, root cause, decision, invariants,
   fallback/deopt boundaries, failures, commands/results, exact producer and
   workload revisions, before/after measurements, Node ratio and 95% CI when
   admissible, regression status, evidence paths, and unresolved issues.

The sequence is a priority order, not an assertion that all evidence acquisition
is strictly serial. A prerequisite or correctness defect discovered along the
way may be fixed at its owning boundary. Each item remains open until its own
full acceptance is established.

## Current progress observations

- Scoped service checks: **3/3 lanes**, each with 8 Express and 98 Blog
  responses, on the x86 candidate under emulation. This does not establish the
  complete correctness gate. [Result](evidence/x86-region-suspend-service-20261103-local/result.json)
- Dependency-mutation fixture: **7/7 observations** on that candidate. This does
  not establish concurrent invalidation or the full promotion contract.
- Candidate SHA-256: `7bc12427e222d512bb37c2f81fab1657cd107aa6d2b96814af8bcabc725bfbf7`.
  The recovered historical GA artifact has a different identity and unresolved
  source provenance; do not combine their numbers as a matched comparison.
- Calendar estimate: **unknown**. Establish it from measured throughput and
  remaining gate work after native-target access and baseline provenance are
  known; neither the 0/7 closure nor historical 83.06% supplies an ETA.
