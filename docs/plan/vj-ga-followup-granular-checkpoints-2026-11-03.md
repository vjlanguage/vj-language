# VJ Follow-up: Granular Checkpoints

Snapshot: 2026-11-03. Verified checkpoints: **8 / 35 = 22.86%**. Full optimization contracts closed: **0 / 7**.

The 35 equally counted checkpoints are a fixed control inventory, not equal units
of effort, GA readiness, elapsed time, performance benefit, or a completion-date
forecast. Completed scoped checks do not establish the broader contract. Keep
the denominator and pass criteria stable; mark missing or insufficient evidence
open. Preserve the reason and evidence whenever a status changes.

## Operational dashboard

| Measure | Current | Next measurable target | Evidence |
|---|---:|---:|---|
| Scoped checkpoints | 8/35 (22.86%) | 9/35 when one currently open checkpoint passes its stated criterion | [Snapshot](metrics/vj-followup-granular-checkpoints-20261103.json) |
| Fully accepted optimization contracts | 0/7 | 1/7 after the complete priority 1 contract passes | [Control plan](vj-ga-followup-progress-control-2026-11-03.md) |
| Service lanes in scoped candidate check | 3/3 | Full applicable correctness gate, separately inventoried | [Service result](evidence/x86-region-suspend-service-20261103-local/result.json) |
| HTTP cancellation scenarios observed | 9/9 scoped | Retain scenario pass and establish exact-request JIT execution in both source and program lanes | [Attribution](evidence/x86-region-suspend-http-cancellation-20261103-local/tier-attribution.json) |
| Source/program cancellation JIT lanes proven | 0/2 | 2/2, with request-bound raw execution evidence | [Attribution](evidence/x86-region-suspend-http-cancellation-20261103-local/tier-attribution.json) |

For each update, record the prior and new checkpoint counts, IDs changed,
evidence, failed runs, next measurable target, and the snapshot date. Do not
count a checkbox as passed for code changes or diagnostic output alone. Do not
change the 35-item denominator without recording the old and new inventories
and recalculating both snapshots. Calendar throughput and forecast require
multiple dated snapshots and remain unknown until observed.

| ID | Evidence checkpoint | Status | Evidence and remaining boundary |
|---|---|---|---|
| 1.1 | Recover and hash the named GA producer | Verified (scoped) | Hash authenticated; source provenance and original reports remain unverified. [Evidence](evidence/current-ga1-release-recovery-20261103-local/recovery.json) |
| 1.2 | Capture candidate tier cohort across service lanes | Verified (scoped) | Emulated x86 diagnostic; tier units cannot be directly combined. [Evidence](evidence/x86-region-suspend-tier-cohort-20261103-local/summary.json) |
| 1.3 | Attribute checked hot operations to exact safe eligibility or rejection owner | Open | Marginal opcode and function counts do not prove a joint owner. |
| 1.4 | Implement proven safe native expansion and preserve all boundaries | Open | Requires exact cause and invariants; no performance claim. |
| 1.5 | Pass complete gate and matched before/after tier and Node performance evidence | Open | Complete gate, comparable counters, native-target performance and CI remain missing. |
| 2.1 | Pass scoped source/program/AOT service response checks | Verified (scoped) | Three lanes, scoped VJ-only service; not complete correctness. [Evidence](evidence/x86-region-suspend-service-20261103-local/result.json) |
| 2.2 | Validate source dependency mutation and old/new artifact behavior | Verified (scoped) | Seven observations in one fixture; not concurrent invalidation. [Evidence](evidence/x86-region-suspend-promotion-invalidation-20261103-local/result.json) |
| 2.3 | Prove checked feedback trigger and asynchronous publication lifecycle | Open | Need exact producer lifecycle evidence. |
| 2.4 | Validate concurrency, invalidation, cancellation, fallback and deopt | Open | Nine scoped cancellation observations but missing target-request JIT coverage. [Evidence](evidence/x86-region-suspend-http-cancellation-20261103-local/acquisition/acceptance.json) |
| 2.5 | Pass full cross-lane result and side-effect gate and equivalent measurements | Open | Full gate and matched measurements are missing. |
| 3.1 | Capture trace observations in candidate workload cohort | Verified (scoped) | Observed trace does not prove complete requested workload coverage. [Evidence](evidence/x86-region-suspend-tier-cohort-20261103-local/summary.json) |
| 3.2 | Attribute missing worker, migration, Express and loop coverage | Open | Need reproducible owners, thresholds and exits. |
| 3.3 | Prove cancellation, invalidation and checked deopt | Open | Cancellation evidence is scoped; JIT coverage and complete trace contract remain open. [Evidence](evidence/x86-region-suspend-http-cancellation-20261103-local/acquisition/acceptance.json) |
| 3.4 | Implement safe specialization at proven hot owners | Open | No full item-level implementation acceptance established. |
| 3.5 | Measure compile time, hits, exits and matched benefit | Open | Native target comparison and CI remain missing. |
| 4.1 | Collect equivalent repeated native-target baseline | Open | Not established for current exact candidate. |
| 4.2 | Separate startup, promotion and steady-state measurements | Open | Comparable phase data missing. |
| 4.3 | Attribute scheduler, GC, effect or serialization bottleneck | Open | Current exact-producer causal evidence missing. |
| 4.4 | Implement and correctness-check owner-specific fix | Open | Depends on attribution. |
| 4.5 | Repeat measurements with percentiles, deviation, CI and Node ratio | Open | Requires full correctness gate and equivalent native workload. |
| 5.1 | Measure actual source-cold baseline | Open | Current producer and workload baseline missing. |
| 5.2 | Attribute parser, semantics, packages, artifact and runtime initialization | Open | Current exact-producer phase profile missing. |
| 5.3 | Implement and correctness-check identified startup fix | Open | Matched causal improvement not established. |
| 5.4 | Measure checked artifact, promoted and AOT startup separately | Open | Current-producer observations missing. |
| 5.5 | Repeat cold and steady-state measurements and compare | Open | No qualifying before/after and CI. |
| 6.1 | Identify unsupported completion inference | Verified (scoped) | Checked dispatch and native budget do not prove successful completion. [Evidence](evidence/x86-region-suspend-tier-cohort-20261103-local/completion-reporting-fix.json) |
| 6.2 | Report unknown and test checker aggregation | Verified (scoped) | 36 checker tests passed; runtime completion remains unknown. [Evidence](evidence/x86-region-suspend-tier-cohort-20261103-local/completion-reporting-fix.json) |
| 6.3 | Define runtime attempts, completions, fallback, deopt and exit semantics | Open | Exact event contract still requires full verification. |
| 6.4 | Implement and test exact runtime accounting across failure modes | Open | No independently verified completed-instruction counters. |
| 6.5 | Reconcile cross-lane aggregates with raw events | Open | Complete lifecycle and cross-lane reconciliation missing. |
| 7.1 | Run initial Python, Node and C++ parser smoke | Verified (scoped) | Limited fixtures passed; VJ worker and migration had separate failures. [Evidence](evidence/shared-env-parser-smoke-20261103-local/result.json) |
| 7.2 | Verify common parsing, precedence and diagnostics exhaustively | Open | Cross-language real-call contract not yet established. |
| 7.3 | Verify shell override and secret-safe diagnostics/evidence | Open | Complete caller and failure coverage missing. |
| 7.4 | Verify real VJ Express, Blog, worker and AOT paths | Open | Initial smoke reports partial failure and paths not reached. [Evidence](evidence/shared-env-parser-smoke-20261103-local/result.json) |
| 7.5 | Pass cross-language and cross-lane end-to-end regression | Open | No complete current-producer evidence. |

The authoritative full-contract requirements and reporting checklist remain in
[the control plan](vj-ga-followup-progress-control-2026-11-03.md). JSON values
are available in [the checkpoint snapshot](metrics/vj-followup-granular-checkpoints-20261103.json).
