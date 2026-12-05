# VJ GA Progress Dashboard

> **Historical dashboard snapshot.** Use the [canonical module ledger](vj-ga-module-progress-2026-11-12.json)
> for current atomic-module scores. Optimization-contract/P1–P7 passages below
> are historical and are not an active runtime roadmap; new backend work is
> tracked in the [runtime backend validation plan](vj-runtime-backend-validation-reset-2026-11-23.md).

## Overall modular progress

**341/341 acceptance modules accepted (100.00%).**
The [master module ledger](vj-ga-module-progress-2026-11-12.json) records
one point per accepted atomic module. The former P1–P7 rollups are status-only
history; their raw experiment trees were purged. New backend work is tracked in
the [runtime backend validation plan](vj-runtime-backend-validation-reset-2026-11-23.md).

<!-- GA-MODULE-FAMILIES:BEGIN -->
| Module family | Accepted modules | Share of family |
|---|---:|---:|
| Follow-up checkpoint | **35/35** | 100.00% |
| GA test isolation | **3/3** | 100.00% |
| P1 diagnostic | **31/31** | 100.00% |
| P1 native ratio | **4/4** | 100.00% |
| P1 performance measurement | **1/1** | 100.00% |
| P2 cancellation and drain | **11/11** | 100.00% |
| P2 candidate derivation attribution | **3/3** | 100.00% |
| P2 candidate phase attribution | **29/29** | 100.00% |
| P2 candidate root cause | **17/17** | 100.00% |
| P2 cross lane equivalence | **6/6** | 100.00% |
| P2 database lifecycle | **4/4** | 100.00% |
| P2 diagnostic | **25/25** | 100.00% |
| P2 lifecycle | **21/21** | 100.00% |
| P2 memory attribution | **1/1** | 100.00% |
| P2 memory bound | **3/3** | 100.00% |
| P2 memory reduction | **1/1** | 100.00% |
| P2 performance measurement | **28/28** | 100.00% |
| P2 promotion timing | **3/3** | 100.00% |
| P2 route correctness | **3/3** | 100.00% |
| P2 type transfer reuse | **1/1** | 100.00% |
| P2 wake callback correctness | **8/8** | 100.00% |
| P2 warmed JIT | **2/2** | 100.00% |
| P3 cross-lane equivalence | **1/1** | 100.00% |
| P3 trace admission | **8/8** | 100.00% |
| P3 trace coverage | **5/5** | 100.00% |
| P3 trace dispatch correctness | **1/1** | 100.00% |
| P3 trace lifecycle | **6/6** | 100.00% |
| P5 semantic pack index | **3/3** | 100.00% |
| P5 source-cold correctness | **3/3** | 100.00% |
| P5 source-cold measurement | **5/5** | 100.00% |
| Release gate | **25/25** | 100.00% |
| VJBlog acceptance | **44/44** | 100.00% |
<!-- GA-MODULE-FAMILIES:END -->

Release qualification requires evidence from the same frozen candidate.
Performance qualification uses native ARM64. Intel validation covers basic
correctness in Docker.

## Historical checkpoints

### Scoped P2 post-warmup performance module

**p2-canonical-freeze-postwarmup-performance-abba** passed scoped measurement acceptance on native ARM64 ReleaseFast with four B-A-A-B runs, response replay and paired confidence intervals. The A/B p95 ratios for source/program/AOT were 1.0319, 1.0173 and 1.0209; the throughput ratios were 0.9937, 0.9934 and 0.9948. Every 95% interval overlaps 1, so this does not establish a latency or throughput gain. It adds one unique measurement-module point; promotion-event latency and the parent P2 optimization contract remain pending. [Module receipt](evidence/ga-modules/p2-canonical-freeze-postwarmup-performance-abba/module-receipt.json) · [ABBA comparison](evidence/native-arm64-p2-canonical-elision-promotion-latency-abba-20261112-r1-local/comparison.json) (unavailable).

### Latest scoped P2 owner-wakeup lifecycle module

**p2-candidate-completion-owner-wakeup** passed as an isolated ARM64 Debug
component-product test. An asynchronous candidate completed while the owner loop
was otherwise idle; the completion notification woke the loop, which observed
and published the candidate before the two-second fallback timer. This adds one
correctness/lifecycle point. It is not a latency benchmark or P2 contract closure.
[Module receipt](evidence/ga-modules/p2-candidate-completion-owner-wakeup/module-receipt.json).

### Latest scoped P1 Express host-effect attribution module

**p1-current-express-host-effect-fallback** passed on ARM64 ReleaseFast producer `5a7ab8aff92e0e3e4ebc3ac3a258fd6605cba8e7dd4fbacdccf0f1a96ec35970`: 40 Express responses validated in each source/program lane, with matching canonical responses. Each lane recorded exactly one checked `CALL_HOST` at host module 10 ordinal 33 and one native `HostDeferred` handoff; source had nine total checked dispatch steps, program one. This confirms the remaining dispatch is the host-effect/cancellation boundary; checked fallback remains required. The module adds one point; P1 performance closure remains pending. No latency, throughput, Node ratio or confidence interval was measured. [Module receipt](evidence/ga-modules/p1-current-express-host-effect-fallback/module-receipt.json) · [Attribution](evidence/native-arm64-p1-current-a-profile-express-20261112-local/analysis.json) (unavailable).

### Latest scoped P1 typed-slot service-attribution module

**p1-current-typed-slot-service-attribution** passed the exact ARM64 ReleaseFast
producer `fbbb4e04af92ce5c20f7d05ffae846b9cac5c5a00adfc7da63022ea349f3b445`:
12 correctness cells passed across source, checked-program and AOT lanes for
Express, Blog API, migration and worker. The 23 checked dispatches reconcile to
15 host-effect calls and eight source-Express closure opcodes before native
baseline execution. This adds one diagnostic point only; no before/after
reduction, performance gain, Node ratio or P1 contract closure was measured.
[Module receipt](evidence/ga-modules/p1-current-typed-slot-service-attribution/module-receipt.json)
· [Attribution](evidence/native-arm64-p1-typedslot-function-opcode-20261111-local/function-opcode-attribution.json) (unavailable).

### Latest scoped P2 memory-reduction module

**p2-intermediate-canonical-freeze-rss** passed on ARM64 ReleaseFast producer `5a7ab8aff92e0e3e4ebc3ac3a258fd6605cba8e7dd4fbacdccf0f1a96ec35970`. In repeated B-A-A-B source/program Blog runs, sampled peak RSS means decreased for all fully observed service roles: source API 165,024 to 161,824 KiB (−1.94%); source worker 40,528 to 39,688 KiB (−2.07%); program API 117,888 to 114,696 KiB (−2.71%); program worker 33,432 to 32,608 KiB (−2.46%). Every run passed scoped correctness and canonical response/database parity. Migration sampling was incomplete and excluded. The 50 ms sampled peaks are not true high-water marks; no latency, throughput, confidence interval or Node ratio was collected. This adds one unique point; the parent P2 service/performance contract remains pending. [Module receipt](evidence/ga-modules/p2-intermediate-canonical-freeze-rss/module-receipt.json) · [ABBA comparison](evidence/native-arm64-p2-canonical-elision-rss-abba-20261112-local/comparison.json) (unavailable).

The dated notes below preserve the score and evidence visible at each historical
checkpoint. Their family fractions are not additional overall scores. The only
current GA percentage is the one-point-per-module value at the top of this
dashboard.

## Isolated VJBlog GA module acceptance

**44/44 modules passed** for ARM64 ReleaseFast producer
`ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456`.
Each module has its own source/owner fingerprint, receipt, scratch state and
evidence. The final module compared the six accepted Express/Blog source,
program and AOT receipts: canonical response hashes and semantic Blog database
state matched across lanes. It reused existing workload evidence and collected
no performance measurements. Individual module commands consume an explicit or
currently selected producer without rebuilding; only the full `--all` entrypoint
builds the producer.

This is the VJBlog family subtotal within the master module score. P1 and P2
remain open.

## Release qualification

The release-gate family subtotal remains **18/26 accepted modules**. Those
modules are included in the master score using their recorded cumulative
target/producer evidence. The count matches the [canonical ledger](vj-ga-cumulative-verified-progress-20261103.json),
last updated 2026-11-08; it does not qualify the latest frozen candidate.

The latest recorded ARM64 macOS candidate (`4b64d974…c2db487`) has 15 unresolved
gates and is **not ready for release**. Candidate qualification is a release
readiness status, separate from the cumulative module score. The older `rc.1`
freeze snapshot is retained as historical evidence. Release
requires all applicable gates to pass on the exact release artifacts and
declared targets.

| Measure | Latest value | Interpretation |
|---|---:|---|
| P2 owner/shared-budget attribution | **1/1** | Isolated ARM64 Debug accounting module; no P2 performance-contract closure |
| P2 post-warmup performance measurement | **1/1** | Scoped measurement passed; no confirmed latency or throughput gain; parent P2 remains open
| P2 intermediate-freeze workload RSS | **1/1** | Scoped ARM64 ReleaseFast source/program Blog RSS module; parent P2 contract remains pending |
| P1 current-producer Express attribution | **1/1** | Exact ARM64 source/program host-effect fallback profile; no P1 performance-contract closure |
| Isolated VJBlog GA modules | **44/44** | Completed family subtotal; included in overall modules |
| Cumulative verified release gates | **18/26** | Included as individually identified modules; evidence remains target/producer scoped |
| Latest ARM64 macOS candidate | **15 unresolved gates** | Producer `4b64d974…c2db487`; release qualification only |
| Scoped follow-up checkpoints | **21/35** | 14 open checkpoints are separate modules; included in overall modules | [Current ledger](vj-ga-followup-granular-checkpoints-2026-11-03.md) · [Remaining module contract](vj-ga-remaining-modular-acceptance-2026-11-12.md) |
| Former optimization-contract view | **3/7 (historical)** | P1–P7 rollups are not atomic score modules or an active roadmap; see the [archive](archive/optimization-p1-p7/README.md) |
| Linux ARM64 C09 gate | **4/4 — passed** | GC roots, cancellation, checked fallback and deoptimization pass on producer `945a5641…` |
| Cumulative X05 Blog concurrency | **passed** | 262,144 response validations on producer `585d8f54…`; frozen candidate remains unqualified |
| Superseded legacy four-axis score | 83.06% (archived) | Historical fixed-workstream average; superseded by the module ledger and contributes no points |
| Release decision | **Not ready** | 15 gates on the latest recorded macOS candidate remain unresolved |

The cumulative gate IDs are C01–C09, X01–X05, R01, R04, L01 and D01. Performance,
language scope and remaining release delivery gates remain unresolved. Linux correctness is
tracked only for the exact Linux producer and target; macOS ARM64 evidence does
not qualify Linux. x86_64 Linux evidence is correctness-only; its performance measurements do not qualify ARM64. The former P1–P7 optimization route is retired. Current backend work follows the [runtime backend validation plan](vj-runtime-backend-validation-reset-2026-11-23.md). Other targets remain separate and require their own evidence.

The 2026-11-10 follow-up ledger is **20/35 checkpoints (57.14%)** after excluding x86 performance acceptance. The earlier x86 correctness, eligibility and boundary evidence remains retained; ARM64 P1 remains 0/1, P2 remains 0/1, and cumulative GA coverage remains 18/26 (69.23%).

The 2026-11-11 P1 `safeRequestId` ARM64 acquisition passed its correctness smoke on the exact ReleaseFast producer: baseline and candidate each completed the public-read route checks with request-ID echo and response validation. Performance timing was deferred because the predeclared host-admission rule was not met; the visible Cursor extension-host process alone consumed about one CPU core. This is setup/correctness evidence only: P1 remains 0/1, the follow-up checkpoint ledger remains 20/35, and cumulative GA remains 18/26 (69.23%). No x86 performance result is used.

The 2026-11-11 ARM64 request-ID correctness follow-up also matched baseline and candidate across six cases each: a valid 36-byte ID, empty ID with correlation fallback, disallowed ASCII with and without correlation fallback, and the 128/129-byte boundary. All 12 responses had equal status/body/application headers; both read-only database copies retained the seed digest. This closes only the selected behavior check; P1 remains **0/1**, follow-up remains **20/35 checkpoints and 3/7 contracts**, and GA remains **18/26 (69.23%)**. Timing was not collected. [Result](evidence/native-arm64-p1-safe-request-id-abba-20261110-local/request-id-invalid-correctness-20261111-local/result.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-safe-request-id-abba-20261110-local/request-id-invalid-correctness-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p1-safe-request-id-abba-20261110-local/request-id-invalid-correctness-20261111-local/evidence-files.sha256.json) (unavailable).

Priority 1 upload correctness prerequisite (v255) passed for the retained ARM64
RC1 candidate/baseline pair. Each producer passed 8 Express and 98 Blog source
responses; all 97 Blog API request records matched on status, route, response
length and canonical response hash. Both validated the 400 malformed-upload and
201 successful-upload paths, including stored-file bytes and media database
effects; semantic database digests matched. These producers are RC1, not the
current GA1 producer with SHA-256
`837224c9bb40e267913558f6919c95056f72d620306c0a5c52a22e3ea2cee272`. No performance was
measured, so P1 remains 0/1 and this adds no GA gate receipt. See the [v255 result](evidence/native-arm64-p1-bytes-inline-upload-correctness-v255-20261108-local/result.json) (unavailable)
and [SHA256 manifest](evidence/native-arm64-p1-bytes-inline-upload-correctness-v255-20261108-local/evidence-files.sha256.json) (unavailable).

The same ARM64 candidate `ef2ea266…78f86af` passed source, program and AOT
service checks with coordinated tiers and GC stress. Each lane validated 8
Express and 102 Blog responses; canonical responses and semantic database
states matched. This is scoped candidate correctness, not a matched performance
result, full correctness gate or Linux qualification. P1 remains open and
overall GA remains 18/26. [Verification](evidence/native-arm64-p1-bytes-inline-3lane-gc-20261108-local/verification.json) (unavailable).

The matching baseline also passed the three-lane coordinated-tier and GC-stress
service run. For each lane, 7 Express and 101 Blog canonical API responses
and the semantic database state matched the candidate. Five Blog request input
hashes differ in each lane, and generated metadata identities differ, so this
does not prove byte-identical workload equivalence. P1 remains open.
[Comparison](evidence/native-arm64-p1-bytes-baseline-3lane-gc-20261108-local/verification.json) (unavailable).

All five differing request hashes in each lane belong to refresh or logout
requests whose pinned fixture constructs bodies from runtime-generated refresh
tokens. Raw bodies were not retained, so that attribution is an inference.
The successful upload request body hash matched between producers in all three
lanes. [Input attribution](evidence/native-arm64-p1-input-difference-attribution-20261108-local/verification.json) (unavailable).

Two standard-library package builds with the same ARM64 producer and output
root produced different bytes: 19,755 differing positions in the program and
16 in the semantic pack. Each program includes its own generated temporary
entry path. That proves same-producer byte nondeterminism and one changing
input, but not that the path explains every difference. This is not a P1
performance result. [Reproduction](evidence/native-arm64-stdlib-same-producer-rebuild-20261108-local/verification.json) (unavailable).

With a fixed generated entry, two builds by the same producer were byte-identical
for both the program and semantic pack. A baseline/candidate fixed-entry run
still differed: their program artifacts retained different standard-library path
prefixes 382 times, despite a common explicit `VJ_STDLIB_PATH`. The prefix
length difference matches the artifact length difference, but replacing the
prefix bytes alone does not make the artifacts equal. [Same-producer control](evidence/native-arm64-stdlib-fixed-entry-20261108-local/verification.json) (unavailable),
[pair attribution](evidence/native-arm64-stdlib-pair-fixed-entry-20261108-local/path-attribution.json) (unavailable).

Installed semantic-pack auto-discovery caused the retained producer to import
its old source identities while building into a different output root. The
semantic loader now bypasses installed-pack discovery in package-production
mode, and the builder clears inherited package output settings. The old
producer reproduced source contamination; the rebuilt Debug producer passed
the same two-installation regression, and an ordinary bytes fixture exited 42
with semantic-pack loading observed. Four package-builder unit tests passed.
With auto-discovery disabled and one
entry/source root, the baseline and candidate program bodies after the
88-byte producer/integrity header are byte-identical. Semantic packs still
have distinct bytes in two fields. This is scoped provenance and functional
evidence, not a latency result or P1 closure. [Owner regression](evidence/native-arm64-stdlib-packaging-owner-fix-20261108-local/verification.json) (unavailable),
[body comparison](evidence/native-arm64-stdlib-pair-no-installed-20261108-local/payload-attribution.json) (unavailable).

The owner-boundary fix also passed a guarded native ARM64 ReleaseFast rebuild
and the real two-installation source-isolation regression on producer
`fe9d6ae3…93303ce`. An ordinary bytes fixture exited 42 with installed semantic
pack loading observed. This adds ReleaseFast correctness evidence, not a P1
performance result or Linux qualification. [Verification](evidence/native-arm64-stdlib-packaging-owner-releasefast-20261108-local/verification.json) (unavailable).

That ReleaseFast producer also passed source, program and AOT Express/Blog
service checks with coordinated tiers and GC stress. Each lane validated 8
Express and 102 Blog responses; 7 Express and 101 Blog canonical API responses
and semantic database state matched the previous candidate, while five
refresh/logout input hashes differed. This adds scoped correctness evidence,
not performance acceptance. [Service comparison](evidence/native-arm64-stdlib-owner-releasefast-service-20261108-local/verification.json) (unavailable).

The exact candidate producer with a newly rebuilt package passed source,
program and AOT Express/Blog service checks with coordinated tiers and GC
stress. Each lane validated 8 Express and 102 Blog responses. Compared with
the prior candidate package, 7 Express and 101 Blog canonical responses and
semantic database state matched per lane; five refresh/logout request input
hashes differed. Source Blog startup observed semantic-pack loading. This is
scoped correctness, not a P1 performance or Linux qualification.
[Verification](evidence/native-arm64-stdlib-package-service-20261108-local/verification.json) (unavailable).

The v255 acquisition plan and summary transcribe the candidate hash incorrectly.
The v254 producer record and v255's independently captured before/after
[identities](evidence/native-arm64-p1-bytes-inline-upload-correctness-v255-20261108-local/candidate/identities.json) (unavailable)
identify it as `ef2ea26602e32f0f1d3389ed40a5c49185c7030a418ab5c43d784f9f9efb86af`.
The retained candidate matches that hash. The original v255 records remain
unchanged; use the captured identities for producer attribution.

The compiler-pool recovery change passed the ARM64 component product suite and
the dedicated worker-creation failure regression. ReleaseFast producer
`60582da234e498fc7bf2a324882dcdb3a033864fec2257d7f067a23cda3ece48`
passed scoped source/program/AOT service checks with GC stress. In separate
fault cohorts, each source and program service process received one `EAGAIN`
at the component compiler-pool worker callsite; all responses and database
effects matched the same-producer control. Program Blog API and worker each
recorded both a candidate failure and a candidate publication; aggregate
counters alone do not establish their event order. The AOT processes passed
but did not create a compiler worker, so no AOT fault was injected. No latency
or Node.js comparison was acquired, and P2 remains open. [Control](evidence/native-arm64-p2-pool-recovery-service-20261108-123905-local/result.json) (unavailable)
· [Source fault cohort](evidence/native-arm64-p2-pthread-fault-service-20261108-124146-local/result.json) (unavailable)
· [Program/AOT fault cohort](evidence/native-arm64-p2-pthread-fault-program-aot-20261108-124410-local/result.json) (unavailable).

The same focused compiler-pool failure-and-recovery regression passed on
`x86_64-linux.5.10...6.19-gnu.2.31` in a Linux amd64 container emulated on
Apple Silicon (Debug, LLVM disabled). The build shared the host build lock and
used separate x86 target caches. This confirms the scoped Linux regression;
it does not establish native x86 performance or complete P2 acceptance. The
initial container invocation exited 143 because its guard had PID 1 as its
parent; an init process and persistent shell provided the required parent.
See the [test result](evidence/x86-emulated-p2-pool-recovery-init-20261108-125403-local/result.json) (unavailable)
and [verification](evidence/x86-emulated-p2-pool-recovery-init-20261108-125403-local/verification.json) (unavailable).

The broader `test-component-product` suite also passed on the same emulated
Linux x86_64 target with Debug, LLVM disabled and the x86 direct baseline
enabled. It includes the compiler-pool recovery and native cursor test steps.
The complete suite initially exceeded a 4 GiB container limit, including with
one build job; it passed with one job and an 8 GiB limit. This is scoped test
evidence, not native performance or release qualification. Overall GA remains
18/26 and P1/P2 remain open. See the [result](evidence/x86-emulated-component-product-8g-20261108-130814-local/result.json) (unavailable)
and [verification](evidence/x86-emulated-component-product-8g-20261108-130814-local/verification.json) (unavailable).

Current x86 Linux Debug producer `8c073b4ac5a530da980632a257a147e9caa4abfe083d9a971095b5a2356ab875`
passed scoped source, checked-program and AOT service correctness in the
emulated container with coordinated tiers and GC stress. Each lane validated
40 Express and 98 Blog responses; canonical response records and semantic state
across 16 database tables matched. Diagnostic optimized-instruction totals were
30,348 source, 29,750 program and 184,419 AOT. These counts are not a
performance comparison. P1/P2 remain open and overall GA remains 18/26. See the
[result](evidence/x86-emulated-current-service-20261108-131744-local/result.json) (unavailable)
and [verification](evidence/x86-emulated-current-service-20261108-131744-local/verification.json) (unavailable).

An x86 emulated fault cohort injected `EAGAIN` at the exact compiler-pool
worker entry in each source and program service process. Source observed later
worker creation in all four workloads; program observed it for Blog API and
worker, but not before Express or migration exited. AOT did not invoke the
intercepted worker. All three lanes passed scoped service checks; canonical
responses and 16-table database states matched the same-producer control.
Five Blog API request input hashes differed between runs, so that comparison
does not establish identical request bytes. P2 remains open. See the
[fault verification](evidence/x86-emulated-p2-pthread-fault-20261108-132135-local/verification.json) (unavailable).

The current emulated x86 Debug producer `e1ebe670…ed811f7f` passed
coordinated-tier and GC-stress service checks across source, program and AOT;
each validated 40 Express and 102 Blog responses, with canonical responses
and semantic database states matching. Optimized opcode completions and trace
attempts were observed in Express, migration, Blog API and worker on all
three lanes. This is scoped execution evidence, not automatic-promotion timing,
native x86 performance or P2 closure. [Verification](evidence/x86-emulated-stdlib-owner-service-20261108-local/verification.json) (unavailable).

With no explicit baseline or mid-tier environment settings, the same emulated
x86 Debug producer passed source and program service checks with diagnostic
collection and requested GC stress. Blog API and worker each recorded one
candidate submission and publication per lane; Express and migration each
recorded a submission but no publication before exit. Optimized opcode
completions were observed in all four workloads, without attribution linking
them to the published candidates. Cross-lane canonical responses and database
states matched. P2 and native performance acceptance remain open; cumulative
GA coverage remains 18/26. [Verification](evidence/x86-emulated-p2-default-promotion-20261108-local/verification.json) (unavailable).

The same traces show the first JIT feedback threshold before the first native
optimized publication within each source/program workload process. Timestamp
order alone does not identify the function or attribute executions to a
published candidate. [Event order](evidence/x86-emulated-p2-default-promotion-20261108-local/feedback-publication-order.json) (unavailable).

The component scheduler fixture now checks the pinned original plan, the
published candidate plan and the replacement plan after invalidation. Its
native ARM64 Debug executable passed, with retained standard output and exact
source and executable identities. The guarded build was interrupted after
cache growth exceeded its declared budget; the executable was run directly.
This does not identify candidate execution in a real service or close P2.
[Verification](evidence/native-arm64-p2-generation-plan-ownership-20261108-local/verification.json) (unavailable).
The guarded ARM64 Debug component-product chain subsequently completed with
exit code 0 using the same test executable, including the source/program/AOT
bytes GC regression. Automatic cache pruning was disabled and net target
storage growth was 841,204 KiB within the 2 GiB resumption budget. This does
not close P2 or establish a performance result. [Guarded verification](evidence/native-arm64-p2-generation-guarded-resume-20261108-local/verification.json) (unavailable).
The same plan-ownership assertions and component-product chain also passed on
the isolated x86_64 Linux Debug target under ARM64 emulation. Source/program/AOT
bytes conversion with GC stress passed in that run. This is target-specific
correctness evidence, not native x86 performance or release qualification.
[x86 verification](evidence/x86-emulated-p2-generation-plan-ownership-20261108-local/verification.json) (unavailable).

The November 7 ARM64 ReleaseFast public-read run after the automatic-pump
binding fix completed three correctness lanes on producer
`18aa66457110a12a76a475d2535fa0839d5401ed85cd4a350752b1fa53e7e0ad`.
Source, checked-program and AOT each validated 512 response bodies and
headers. The acquisition records performance as not acquired, so this adds
scoped correctness evidence only; it does not close P2 or add a GA gate.
[Receipt](evidence/native-arm64-p2-auto-pump-missing-binding-fix-20261107-local/receipt/receipt.json) (unavailable)
· [Run report](evidence/native-arm64-p2-auto-pump-missing-binding-fix-20261107-local/payload/report.json) (unavailable).

The exact GA1 Linux x86_64 producer runs in the available linux/amd64
container, but its released semantic standard-library package is rejected by
that producer before the first service request. The release manifest's 23
standard-library source identities match only one file in either available
source snapshot. The probe retained both failed service attempts and archive
identities; no authentication bypass, opcode attribution or performance
measurement was used. This is an artifact provenance blocker, not a container
or CPU limitation. P1 remains 0/1 and cumulative GA remains 18/26.
[Analysis](evidence/native-x86-p1-ga1-opcode-counter-probe-20261109-local/analysis.md) (unavailable)
· [Acquisition record](evidence/native-x86-p1-ga1-opcode-counter-probe-20261109-local/acquisition-plan.json) (unavailable).

The trace budget regression now requires a positive budget-exit count rather
than only parsing it. The native ARM64 Debug component suite passed with one
budget exit, checked continuation and the expected result. This closes the
specific test assertion gap; it does not complete P3. [Test evidence](evidence/native-arm64-trace-budget-assert-20261108-133137-local/verification.json) (unavailable).

An ordered program fault cohort recorded the component compiler-pool worker
entry returning `EAGAIN`, followed in the same process by successful worker
creation after 1004.089 ms for Blog API and 1000.696 ms for the worker. Each
then recorded one candidate publication; candidate-event timestamps were not
captured. Express and migration recorded the injected failure without a later
worker creation in their observed runs. Responses and database state matched
the same-producer control. These intervals describe the retry cooldown, not a
performance comparison. [Ordered fault evidence](evidence/native-arm64-p2-pthread-fault-order-20261108-124704-local/result.json) (unavailable).

The corresponding source cohort recorded one failed compiler-worker creation
followed by successful creation in each of the four service processes, with
first-success intervals of 0.335–1.974 ms. Responses and database state matched
the source control. Candidate failure counts were zero, and the precise caller
of the failed creation was not captured. These diagnostic intervals are not
service latency measurements. [Source order evidence](evidence/native-arm64-p2-pthread-fault-order-source-20261108-124836-local/result.json) (unavailable).

The 2026-11-08 05:28:50 +08:00 ABBA preflight observed 1.542 cores of relevant foreground load, above the <1-core admission threshold; timing remains deferred. See the [preflight capture](evidence/native-arm64-p1-bytes-inline-upload-correctness-v255-20261108-local/p1-host-load-preflight.json) (unavailable).

The preceding scoped async-filesystem-inline ABBA measured 16 sessions and 4,352 validated uploads. Candidate/baseline p95 ratio was 1.0049 (95% CI 0.9185–1.0995); throughput ratio was 0.9745 (95% CI 0.9468–1.0031). Both intervals include parity, so this experiment demonstrated no benefit and leaves P1 open. It does not measure the later `BytesFromString` candidate. See the [ABBA result](evidence/native-arm64-p1-async-fs-inline-ab250-20261108-local/result.json) (unavailable).

The v254 upload workload reaches the candidate operation: each valid PNG passes through `validateUpload`, which calls `bytes.fromString("PNG")` once before `storeUpload`. The v250 ABBA therefore cannot substitute for the v254 measurement because it tested a different inline-host admission change. See [`mediaMutationRoutes.vj`](../../vjblog/src/api/mediaMutationRoutes.vj#L185).

A four-block, 16-session upload ABBA diagnostic ran under foreground load above
the predeclared one-core admission threshold. All 4,352 uploads including
warmups, stored files and database checks passed. Candidate/baseline p95 ratio
was 1.082 (95% CI 0.926–1.264); throughput ratio was 0.940 (95% CI
0.886–0.997). Two foreground-load samples were 1.111 and 1.173 cores. The p95
interval includes parity; the throughput result is unfavorable, but this
diagnostic does not qualify the formal P1 gate or establish causation under
the observed load and differing generated metadata. No Node.js comparison
was acquired. P1 and overall GA remain unchanged. [Diagnostic result](evidence/native-arm64-p1-inline-loaded-abba-20261108-133901-local/verification.json) (unavailable).

Two subsequent loaded-host ABBA repetitions added eight blocks and 32 fresh
sessions; all 8,704 uploads including warmups, media files and SQLite checks
passed. The pooled candidate/baseline p95 ratio was 1.053 (95% CI 0.932–1.190)
and throughput ratio 0.951 (95% CI 0.915–0.988). Twenty-eight selected
foreground-load samples averaged 1.134 cores. This repeats the unfavorable
throughput direction but does not satisfy formal host admission or isolate the
different generated stdlib metadata; it is diagnostic, not a P1 acceptance or
causal regression verdict. [Replication](evidence/native-arm64-p1-inline-loaded-repeat-20261108-134050-local/verification.json) (unavailable).

An A/A control with the exact same baseline binary and installed stdlib on both
arms ran eight blocks and validated 8,704 uploads including warmups. Its pooled
throughput A/B ratio was 0.974 (95% CI 0.914–1.038); one four-block repeat was
0.954 despite identical producers. A similarly sized imbalance can therefore
occur without a code difference. The separate A/A and A/B cohorts do not prove
the cause of the A/B difference, and neither satisfies formal host admission.
[A/A control](evidence/native-arm64-p1-upload-aa-control-20261108-134453-local/verification.json) (unavailable).

An interleaved design paired eight A/B blocks with eight same-binary A/A blocks,
alternating condition order; 64 sessions validated 17,408 uploads including
warmups. The A/A-adjusted candidate/baseline p95 ratio was 1.192 (95% CI
0.948–1.499), and throughput ratio was 0.909 (95% CI 0.781–1.058). Both
intervals include parity. The loaded-host study and differing generated stdlib
metadata preclude formal acceptance and causal attribution. [Interleaved
diagnostic](evidence/native-arm64-p1-interleaved-aa-ab-20261108-134628-local/verification.json).

One same-binary control session contained an 862.5 ms request, accounting for
most of that session's elapsed request time; the sampled host data cannot
attribute its cause. An instrumented follow-up matched client and server spans
for 32,000 measured uploads, but did not reproduce a request above 100 ms. Its
four requests above 10 ms spent nearly all observed time in the server handler
span, which does not distinguish scheduler, filesystem or database delays.
These diagnostics do not replace the full-sample result or qualify P1.
[Outlier analysis](evidence/native-arm64-p1-aa-outlier-attribution-20261108-134833-local/result.json) (unavailable)
· [Request correlation](evidence/native-arm64-p1-upload-request-attribution-20261108-134855-local/verification.json) (unavailable).

An additional bounded instrumented cohort joined all 1,600 measured upload
requests to transport and database profiles with no dropped request entries.
Database queue and worker p95 were 0.027 ms and 0.337 ms; scheduler advance
thread CPU p95 was 0.841 ms. The scopes overlap and instrumentation perturbs
timing. A separate function-CPU cohort validated 864 uploads and identified
`createMedia`, `lookupAuthenticatedUser`, and `storeUpload` as leading
process-wide function scopes. Neither observation establishes a latency cause
or P1 benefit. [Request/DB correlation](evidence/native-arm64-p1-upload-database-correlation-20261108-135321-local/verification.json) (unavailable)
· [Function attribution](evidence/native-arm64-p1-upload-function-cpu-20261108-135421-local/verification.json) (unavailable).

An instrumented four-process upload cohort sampled the exact baseline and
candidate server PIDs and validated 16,448 uploads including warmups, files and
database integrity. All samples include fsync, open, write and unlink stacks,
as well as worker and event-loop waits. Top-of-stack fsync sample counts were
129 and 116 for candidate processes, and 118 and 127 for baseline processes.
These counts aggregate threads and cannot explain the throughput difference or
establish request-latency shares. The durability contract remains unchanged.
[Sample evidence](evidence/native-arm64-p1-upload-cpu-attribution-20261108-134204-local/verification.json) (unavailable).

The paired P1 diagnostic source-service runs observed one `std.bytes`
`BytesFromString` checked dispatch in the baseline and zero in the candidate;
Blog API checked dispatch steps were 11 and 10 respectively. Both runs passed
their scoped service checks and matched canonical responses and database state.
These steps are not opcode counts or elapsed time. The producers' generated
`stdlib.vjp` and `stdlib.vjsi` hashes also differ, limiting causal attribution;
five Blog request input hashes differed between runs. P1 remains open pending
matched timing and target qualification. [Diagnostic evidence](evidence/native-arm64-p1-bytes-inline-tier-compare-20261108-132530-local/verification.json) (unavailable).

The retained v33 cost profiles also contain native opcode counts: 171,997
attempts for the baseline and 172,433 for the candidate, with per-tier counts
reconciled. The `null` checked opcode-attempt field in the original summary
does not mean native opcode attempts are absent. Checked dispatch steps and
native opcode attempts have different accounting boundaries, so these counts
do not establish a typed-slot/native instruction ratio or causal benefit.
[Counter recovery](evidence/native-arm64-p1-native-opcode-counter-recovery-20261108-local/verification.json) (unavailable).

The retained P1 producer pair also ran the same 128-iteration bytes fixture
with GC stress. The baseline performed 384 `BytesFromString` checked host
calls; the inline candidate performed 384 inline calls, and both returned 42.
The current ReleaseFast producer passed source, program and AOT with empty and
multibyte strings retained across an `await`; each lane recorded 384 inline
conversions and returned 42. This synthetic regression does not establish a
workload speedup or Linux qualification. [Evidence](evidence/native-arm64-p1-bytes-inline-gc-20261108-local/verification.json) (unavailable),
[test](../../tests/integration/test_bytes_inline_gc.py).

The bytes/GC test is now part of the native `test-component-product` graph
and has a focused `test-component-bytes-inline-gc` entry. The guarded ARM64
ReleaseFast entry passed on producer `fe9d6ae3…93303ce`; this preserves the
regression check without claiming performance or a new GA gate.
[Build gate](evidence/native-arm64-p1-bytes-inline-gc-build-gate-20261108-local/verification.json) (unavailable).

The same guarded entry passed in the emulated Linux x86_64 Debug container on
the current producer `e1ebe670…ed811f7f`. Its three-lane bytes/GC regression
and separate old-package source-isolation regression both passed. This does
not substitute for native x86 performance or qualify the published GA1
producer. [Verification](evidence/x86-emulated-p1-bytes-inline-gc-build-gate-20261108-local/verification.json) (unavailable).

The same bytes/GC regression passed source, program and AOT on the retained
Linux x86_64 Debug producer `8c073b4a…35ab875` in an emulated container. Each
lane returned 42 with 384 inline conversions and no checked conversion. This
is emulated correctness evidence; native x86 performance and exact GA1
qualification remain open. [Verification](evidence/x86-emulated-p1-bytes-inline-gc-20261108-local/verification.json) (unavailable).

In that candidate cohort the remaining ten Blog API checked dispatches are one
HTTP serve, two key loads and seven asynchronous filesystem operations; Express
has one HTTP serve, while migration and worker have none. These are aggregate
checked-dispatch observations rather than an opcode or CPU profile. Their
effect boundaries must remain intact. [Identity attribution](evidence/native-arm64-p1-dispatch-boundaries-20261108-132949-local/result.json) (unavailable).

The two standard-library checked artifacts have byte-identical transfer,
layout, execution and empty native sections. Their tables, linked and storage
sections differ, and their entry paths identify different experiment worktrees
and generated temporary directories. This narrows the difference but does not
prove that paths account for every changed metadata byte. [Section comparison](evidence/native-arm64-p1-stdlib-section-comparison-20261108-132823-local/result.json) (unavailable).

The exact GA1 producer is the published Linux x86_64 asset (`837224c9…e272`, target `x86_64-linux.5.10...6.19-gnu.2.31`). The v226 GA1 P1 record is only a same-producer instruction-share baseline derived from the legacy audit; its source-build provenance is not accepted and it has no before/after optimization comparison. ARM64 macOS RC1 v250/v254 results are candidate-specific and cannot qualify the GA1 Linux target. See the [GA1 asset recovery](evidence/ga1-release-asset-recovery-20261106-local/result.json) (unavailable) and [v226 P1 baseline](evidence/p1-ga1-typed-slot-native-instruction-share-v226-20261106-local/result.json) (unavailable).

The November 9 native-x86 replay ran the exact GA1 producer and the current-source GNU 2.31 candidate against 180 Express-shaped responses each; both exited successfully and all three response hashes matched. The profile counters still cannot support a typed-slot/native ratio: GA1 v5 counts checked-loop entries, while candidate v34 counts validated opcode dispatches. The sampled current-source service profiles attribute the remaining checked dispatches to HTTP, crypto-key and filesystem host effects. These must stay behind their checked owners; no safe pure checked hotspot was identified, so P1 has no justified eligibility expansion from this workload. This resolves the current attribution question, not P1 acceptance: the complete Blog/database/program/AOT gate, an isolated optimization with comparable before/after counters, and the required Node.js comparison remain outstanding. Overall GA remains **69.23% (18/26)**. [Native replay](evidence/native-x86-p1-ga1-matched-gnu231-20261109-local/native-host-replay/result.json) (unavailable) · [Current-source attribution](evidence/native-x86-p1-v34-typed-slot-native-counts-20261109-local/analysis.json) (unavailable).

The GA1 tag source increments its checked counter at the start of each loop
iteration, including terminator-only iterations; current source increments
after an actual operation is obtained and validated. The counts are therefore
not directly comparable. The GA1 executable's source provenance and the
historical 880,090 aggregate lineage remain unverified, so the tag-source
finding is not attributed to that binary. [Counter semantics](evidence/p1-ga1-checked-counter-semantics-20261108-135159-local/result.json) (unavailable).

The local Mac and its Docker daemon are ARM64. A separate native Linux x86_64 host is now available for diagnostics; its current ReleaseFast target is glibc 2.35, while GA1 is pinned to glibc 2.31. The corrected request-ID source-lane ABBA is native x86 evidence for that current producer only. It does not qualify the GA1 P1 target or replace typed-slot/native-baseline attribution, matched tier evidence, and the Node.js comparison.

The November 9 source-only request-ID ABBA used the x86_64 Linux ReleaseFast
producer `0f0414325807af4ca5ef7ecafcc3c730a16b1da7450ec01d2516a40267a45859`
on the same two-vCPU host. The candidate replaces the per-scalar
`substring`/`indexOf` allowlist loop with the existing `allAsciiIn` intrinsic,
after rejecting empty and over-128-byte IDs. Across 163,840 validated
responses, each condition had ten measured rounds. At concurrency 16, p50,
p95 and p99 means ± sample SD changed from 9.426 ± 0.707, 17.618 ± 3.430
and 29.474 ± 6.447 ms to 7.820 ± 0.452, 12.373 ± 2.207 and 26.760 ±
3.624 ms. The p95 change was −29.77%, with a 95% confidence interval for
the difference of −7.988 to −2.501 ms; throughput rose 21.18% and CPU per
response fell 20.91%. At concurrency 1, p50/p95/p99 changed from
0.875/1.388/2.723 ms to 0.772/1.517/3.115 ms; p95 rose 9.29%, but its
interval (−0.311 to +0.569 ms) includes no change, and p99 also rose. This
low-concurrency tail is not attributable to request-ID scanning: the largest
candidate responses waited about 34–37 ms for headers, while body reads and
validation were below 0.2 ms; one request also spent 34 ms in client write.
The run collected no server request-span or component profile, so scheduler,
transport and host scheduling remain unresolved owners. Do not tune this
source check to explain those tail events. The ABBA is a measured source-path
improvement under concurrent load, not a typed-slot/native-baseline reduction. The
producer comes from a dirty current worktree, runs on glibc 2.39 rather than
the GA1 runtime's glibc 2.31, and has no Node.js comparison because the full
replacement correctness gate is false. It adds no GA/P1 acceptance credit.
[Acquisition](evidence/native-x86-p1-safe-request-id-ga231-abba-fixed-publish-20261109-local/acquisition-plan.json) (unavailable)
· [Analysis](evidence/native-x86-p1-safe-request-id-ga231-abba-fixed-publish-20261109-local/analysis.json) (unavailable).

The earlier v65 P4 diagnostic snapshot verified request-ID propagation into
async database timing records. It is superseded by the v69/v70 P4 optimization
stage below; its historical values (follow-up 1/7 and P4 0/1) are not current.
The v65 evidence remains available at
[evidence/native-arm64-p4-request-correlated-db-stages-v65-20261105-local/result.json](evidence/native-arm64-p4-request-correlated-db-stages-v65-20261105-local/result.json) (unavailable).

This round, the Linux ARM64 ReleaseFast producer passed both
`test-early-baseline-initializer` and the complete `test-component-native-cursor`
suite (exit 0, producer SHA-256 `945a564124ea90b812420bad27615806d6496e53913391afab1d992ec2cea241`).
Together they cover all four C09 dimensions, so cumulative verified gate coverage
advances monotonically from **11/26** to **12/26 (46.15%)**. The latest macOS
candidate has 11/26 gates passing; Linux correctness evidence does not qualify
that candidate. No Linux performance or Node.js comparison was run. See
the [C09 result](evidence/aarch64-linux-arm64-deoptimization-matrix-20261103-local/result.json) (unavailable).

Priority 1 profiling also ran natively on ARM64 with the retained owner-corrected
GA1 workload inputs. The source identity hashes match across 121 common app and
stdlib files; all three lanes passed 40 Express and 98 Blog responses. The current
producer recorded 12 typed-slot instructions per lane, all `CALL_HOST` (opcode 13),
and no native direct eligibility rejects; hot pure helpers were observed in trace.
The GA1 producer profile recorded 973,004 typed-slot instructions with the older
v5 schema on emulated x86_64 Linux. Checked opcode dispatches and native consumed
budget units differ even inside v21: native handoffs refund a charged unit, and
native branches, conditional branches and suspends consume units while returns
do not. These counts are not a valid before/after ratio. Priority 1 remains open;
this profile does not change the 46.15% cumulative gate total. A separate
`--baseline-tier-only` replay also passed the same responses, but JIT, optimized,
and trace work remained observable, so it did not isolate baseline behavior. See
the [ARM64 profile result](evidence/native-arm64-ga1-workload-current-runtime-profile-20261103-local/profile-summary.json) (unavailable)
and [counter-unit audit](evidence/native-arm64-ga1-workload-current-runtime-profile-20261103-local/analysis.md) (unavailable).

Machine-readable counts, producer identities, and inventory hashes are in the
[cumulative ledger](vj-ga-cumulative-verified-progress-20261103.json). The
[progress control plan](vj-ga-followup-progress-control-2026-11-03.md) defines
the monotonic update rule.

### Native opcode attempt accounting

The native emitter now records opcode attempts in the same unit as checked
opcode dispatches. Profile-enabled runs expose aggregate and per-function
`nativeOpcodeAttempts`; terminator budget work stays in `nativeInstructions`,
and ARM64 batched operations add their admitted opcode count explicitly. Schema
v22 added the aggregate count; v23 adds mutually exclusive baseline, JIT,
optimized, and trace attribution whose sum is checked against the aggregate.
The Linux ARM64 counter-unit checks and native ARM64 profile serialization and
cursor regression commands passed.

The exact latest macOS ARM64 candidate (`4b64d974…c2db487`) was replayed on the
retained owner-corrected workload with GC stress. Source, program, and AOT each
passed 40 Express-shaped HTTP and 98 Blog responses. Each lane recorded 12
checked typed-slot instructions, all opcode 13 (`CALL_HOST`). Its v21 profile
has no native opcode-attempt denominator, so the candidate's typed-slot/native
baseline ratio remains unknown; rooted entry counts and consumed budget are not
substitutes. No direct, machine, or linear eligibility rejections were recorded
in these service profiles. See the [candidate diagnosis](evidence/native-arm64-ga-candidate-4b64-tier-diagnostic-20261103-local/candidate-tier-analysis.md) (unavailable).

A separate v23 diagnostic producer on the same workload source tree reported 97,920 / 97,912 /
38 native baseline opcode attempts for source/program/AOT and 12 typed-slot
instructions per lane. Its producer differs from the release candidate, so these
values are not merged. The v22/v23 counter totals happen to match across 12 app/lane pairs, but the
input archive and sampled Blog API response hashes differ; no neutrality or
before/after inference is made. The exact GA1 producer also has a retained v5 reprofile (973,004 typed-slot observations), but its input archive and at least one Blog API response body hash differ, and its schema lacks native opcode attempts; it is not an equivalent before/after ratio. Neither current-candidate profile demonstrates an execution optimization. The v23 producer is `v1.0.0-rc.1`,
not a GA release artifact. Full replacement correctness, latency, and startup
acceptance remain open. This work does not close an optimization contract or
advance cumulative verified gate coverage. The one canonical overall GA progress
remains **46.15% (12/26)**; the latest macOS ARM64 candidate remains **11/26 gates
passed**, and release remains not ready. See the [v23 profile result](evidence/native-arm64-v22-service-profile-20261103-local/v23-profile-result.json) (unavailable)
and [analysis](evidence/native-arm64-v22-service-profile-20261103-local/v23-analysis.md) (unavailable).

### Trace specialization attribution

The latest native ARM64 candidate records successful trace publications and
trace attempts in all 12 source/program/AOT workload pairs. Blog API dominates
entry counts (7,049 source/program; 2,531 AOT); Express records 18, migration
30, and worker 59 per lane. All observed exits are normal `Return`, `Await`, or
`Continue`; orphan exits/completions and deoptimization are zero. Successful
asynchronous publication durations are 0.033–0.205 ms from worker start through
publication, excluding queue delay. No speedup is inferred from these counts or
durations. Trace remains one of the seven open follow-up contracts (0/7 closed)
because representative hot-loop coverage, cancellation/invalidation, complete
failure timing, and matched performance benefit remain unproved. `nativeTraceAttempts`
is the recorded post-publication trace-entry count; it is distinct from completed
instructions and exit outcomes. The native ARM64 `test-component-product` suite
passed, covering trace scheduling/drain, allocation retry, checked-loop budget
recovery, accounting, and publication retirement; active service cancellation
and deoptimization behavior remain unproved. See the [trace diagnosis](evidence/native-arm64-ga-candidate-4b64-tier-diagnostic-20261103-local/trace-analysis.md) (unavailable)
and [retained test result](evidence/trace-lifecycle-test-20261103-local/result.json) (unavailable).

The canonical cumulative overall GA progress remains **46.15% (12/26)**; the
latest macOS ARM64 candidate remains **11/26 gates passed**. This attribution
adds no gate receipt and does not change either count.

### Workload-state comparability improvement

The Blog migration seeds public post timestamps from `CURRENT_TIMESTAMP`, and
those fields are returned by the API. The checker now pins only the initial
seed timestamps after migration and verifies the expected published/scheduled
records before starting the API process; all request, response, side-effect,
lifecycle, tier, and GC-stress checks remain active. Native ARM64 source,
program, and AOT replays each passed 40 Express and 98 Blog response checks.
Across lanes, Express hashes match for all 39 shared responses; Blog API body
hash differences decreased from 48 to 12 among 97 common requests. Remaining
differences are runtime-generated outputs and are retained, not masked. This
improves workload state reproducibility, not performance. See the [analysis](evidence/native-arm64-blog-seed-normalization-20261103-local/analysis.md) (unavailable)
and [machine result](evidence/native-arm64-blog-seed-normalization-20261103-local/result.json) (unavailable).

A v23 diagnostic producer on the same normalized workload adds a same-unit opcode-attempt denominator for exploratory tier attribution: typed-slot instructions/native opcode attempts are 12/265,926 in source, 12/265,926 in program, and 12/226,868 in AOT. Attempts are summed from the four mutually exclusive `nativeOpcodeAttemptsByTier` cost-profile counters; tier entry attempts are a different field. All typed-slot observations are `CALL_HOST`; no hot pure opcode was found to justify widening native baseline eligibility. The v23 binary differs from the exact release candidate, so these ratios are diagnostic-only and do not establish a before/after improvement. See the [profile analysis](evidence/native-arm64-v23-normalized-workload-profile-20261103-local/analysis.md) (unavailable) and [machine result](evidence/native-arm64-v23-normalized-workload-profile-20261103-local/result.json) (unavailable).

The canonical cumulative overall GA progress remains **46.15%
(12/26)**; the latest macOS ARM64 candidate remains **11/26 gates passed**.
This harness fixture change adds no GA gate receipt.

### Source/program optimized tier observation

The exact macOS candidate's service diagnostic recorded optimized-tier activity
in all lanes: source and program each had 189 attempts and 31,867 instructions;
AOT had 2,058 attempts and 189,605 instructions. The native ARM64 guarded
`test-component-product` suite exited 0; it includes checked-feedback promotion
through synchronous and asynchronous JIT publication, stale-plan retry, and
attached async-root cancellation cases. This proves scoped implementation and
test coverage, not full live lifecycle correctness or speedup. Concurrent
invalidation and active HTTP cancellation/shutdown remain open. The new native ARM64 source/program/AOT replay passed 40 Express and 98 Blog
responses per lane. All 39 Express business-response raw hashes and all 97 Blog
canonical hashes match. Twelve Blog raw hashes differ only in token/timestamp
values and exact runtime paths (`media.storage_path`, `preview_url`,
`database.url`); unmodified response oracles still validate them, including
lane-local DB URL, uploaded bytes/path, and preview-path checks. Ordinary
business URLs remain part of canonical comparison. Privacy-preserving state
digests match across all 16 Blog database tables, including refresh-token
lifecycle counts. Evidence contains no response bodies, runtime databases, or
shared env files. This verifies scoped response and final-state equivalence. Shutdown during an
active request, concurrent invalidation/fallback interleavings, full acceptance,
and performance remain open. No
Node comparison ran. See the [final cross-lane
result](evidence/native-arm64-cross-lane-response-final-20261103-local/result.json)
and [analysis](evidence/native-arm64-cross-lane-response-final-20261103-local/analysis.md) (unavailable).
This adds no GA gate receipt.

### Active computation cancellation, shutdown and trace evidence

The native ARM64 computation-cancellation verifier passed all nine source/program/AOT × cancel/drainAbort/drainComplete scenarios with 42 validated responses and clean exits. Request-specific attribution confirms optimized-tier execution during source/program cancellation (65,536 rooted optimized instructions each) and AOT cancellation (65,436 borrowed optimized instructions). SIGTERM during active computation passed both drain-abort and drain-complete behavior. The prior verifier incorrectly required JIT-tier counts; it now requires optimized-tier counts for the canceled request and reports JIT separately.

A trace was threshold-triggered at the 64-backedge limit and published in every scenario. Attempts/exits reconciled, zero orphan exits/completions were recorded, and exit reasons are retained. The roughly 0.09 ms threshold-to-publication interval is wall latency, not compiler CPU time. Performance benefit and equivalent before/after timings remain unknown. See the [active shutdown result](evidence/native-arm64-active-shutdown-cancellation-qualified-20261103-local/result.json) (unavailable) and [analysis](evidence/native-arm64-active-shutdown-cancellation-qualified-20261103-local/analysis.md) (unavailable).

The single cumulative overall GA progress remains **46.15% (12/26)**; this lifecycle evidence adds no GA gate receipt. P2/P3 remain open pending complete invalidation/fallback and measured performance acceptance.


The single cumulative GA progress remains **46.15% (12/26)**; this source/program/AOT correctness and side-effect evidence adds no GA gate receipt. The seven follow-up optimization contracts remain **0/7 closed**.


### Priority 1 typed-slot owner attribution

The v23 normalized source/program/AOT service profiles now resolve the 12 checked typed-slot observations by workload and function: 11 are in Blog API upload/filesystem helpers, one is Express `http::serve`, and migration/worker have zero. Every observation is opcode 13 (`CALL_HOST`); there are no native eligibility rejects or direct/indirect fallback events. Per-workload shares remain below 0.014% in this diagnostic cohort. This provides no safe recurring pure operation to expand into native baseline and does not qualify the exact v21 release candidate, whose native opcode denominator is unknown. No runtime eligibility change was made. See the [attribution](evidence/native-arm64-v23-normalized-workload-profile-20261103-local/typed-slot-owner-attribution.json) (unavailable). The single cumulative GA progress remains **46.15% (12/26)**.


### Priority 2 product-suite revalidation

The guarded native ARM64 `test-component-product` command exited 0 after current-worktree changes. The suite includes checked-feedback optimized publication through synchronous and asynchronous source/program JIT, stale-plan retry, attached async-root cancellation, and broader product correctness tests. Reproducible command, source manifest, exact test executable hash, and full stdout are in the [acquisition](evidence/native-arm64-source-program-promotion-test-20261103-local/result.json) (unavailable). This remains scoped product evidence: live concurrent HTTP invalidation/fallback and measured performance benefit are open. It adds no GA gate receipt; the single cumulative GA progress remains **46.15% (12/26)**.

#### Request-tier retention and source/program optimized cancellation, 2026-11-04

Root cause: the 256-entry request-tier ledger retained completed requests indefinitely, so 64 successful warmups made later request attribution incomplete. The ledger now retires completed-request rows after response completion, retains abort snapshots, and marks abandoned work or actual bounded-capacity overflow incomplete. The strict completeness assertion remains in force. A second verification correction targets the optimized HTTP handler `work`, which owns the optimized long-loop instructions, while the 16-warmup JIT baseline still attributes the loop to `total`.

On final native ARM64 Debug producer `69f46f00e31773898b53efd6b30a2aba10fe817c982081382eea736d630fe9b8`, the real HTTP fixture and exact checked-program artifact passed both source/program lanes. At 16 warmups, each exact canceled request had **65,432 completed borrowed JIT instructions** and zero optimized instructions. At 64 warmups, each lane had **65,701 aggregate optimized instructions**, with **65,483 rooted optimized instructions completed before abort** on the exact `work` request. Attribution remained `incomplete=false`; 68 prior attributed requests were retired and the canceled request snapshot remained retained. Each lane validated 67 responses and its expected work side effects.

The same producer passed the VJ-only 9-scenario source/program/AOT cancel, drain-abort, and drain-complete matrix: 42 validated responses, all three lanes had request-scoped promoted cancellation work, and AOT cancellation recorded 65,436 borrowed optimized instructions. Full replacement correctness remains false for that acquisition. The guarded `test-component-request-tier-ledger` and full `test-component-product` suite both exited 0; the latter emitted 76 pass markers (20,166 bytes captured). No runtime tier thresholds changed. This proves scoped optimized-tier reach and attribution retention, not latency or throughput improvement. Node comparison and performance CI remain unmeasured. Evidence, exact producer/workload/artifact hashes, commands, and suite exit status are in [the attribution retention acquisition](evidence/native-arm64-request-tier-attribution-retention-20261104-local/acquisition-plan.json) (unavailable). It adds no GA gate receipt: canonical overall GA progress remains **46.15% (12/26)**, and the follow-up acceptance contracts remain **0/7**.

#### Optimized HTTP generation invalidation, 2026-11-04

The ARM64 Debug product-session regression now exercises a checked-feedback
promotion before an HTTP generation switch. Eighty warmup requests returned
status 200 with matching response bodies and valid Content-Length. The handler's
checked helper recorded borrowed tier instructions `[baseline=132, JIT=124,
optimized=64]`. Generation replacement occurred after request 81 was admitted;
that pinned old-generation request returned status 200 through checked fallback
after retirement, and the replacement generation returned status 201 with the
same validated body. The full product suite passed (exit 0). A first test attempt
failed because the retained-generation handle kept the cost profile open; the
test now releases that owner before reading the profile. The compiled test binary
was removed by guarded cache cleanup after completion, so its binary hash is
unknown; the exact working-tree source manifest and related runtime producer
identity are recorded in the [acquisition](evidence/native-arm64-http-optimized-invalidation-20261104-local/acquisition-plan.json) (unavailable).

This is one checked-table HTTP product-session lifecycle proof. It does not prove
production source/package loading, service side-effect parity across
source/program/AOT, or a latency benefit. It earns no GA gate receipt; P2 remains
0/1. Canonical GA progress stays **46.15% (12/26)**, latest macOS candidate
qualification **11/26**, and follow-up acceptance **0/7**.


### Pure trace helper attribution

Manifest-pinned source review confirms that current Blog API traces already include pure bounded request-ID validation, JSON field scans, and string slicing. In source/program, `safeRequestId` records 14,115 completed trace instructions per lane, `objectText` 9,364, `objectInteger` 5,880, and string `sliceScalars`/`substring` 3,068/3,064. The same exact producer reports only 18 Express, 30 migration, and 59 worker trace entries per lane, so these workload inputs generate little trace work outside Blog API. This is an attribution result, not a performance result; no eligibility or threshold changed. The checked trace builder remains responsible for type/effect/root proofs. See the [function and source hash record](evidence/native-arm64-ga-candidate-4b64-tier-diagnostic-20261103-local/pure-helper-trace-attribution.json) (unavailable). Priority 3 remains open pending longer representative pure-loop and worker/Express profiles, complete trace failure/queue/cancellation/invalidation evidence, and matched benefit measurements. Overall GA progress remains **46.15% (12/26)**.


### Priority 4 current-candidate latency baseline

The native ARM64 VJ-only source-path acquisition completed 10 rounds × 4,096 individually validated responses (concurrency 16) after 2,048 validated warmup requests. On producer 4b64d97464018d556b271308d922a77390c60530f9b947626f0283dce2cdb487 (v1.0.0-rc.1, not GA1), client-observed p95 averaged **2.635 ms** (round SD 0.577; 95% CI **[2.222, 3.048] ms**); p50 averaged 1.166 ms and p99 4.331 ms. Readiness averaged 86.580 ms (95% CI [84.989, 88.170]); it is not source-cold. Warmup/promotion duration remains unmeasured.

Client p95 is concentrated before response headers. In a separate instrumented two-round diagnostic, sampled server request-span p95 was 2.192/2.272 ms and handler-response p95 2.191/2.271 ms; admission and response-write p95 were at or below 0.001 ms. This points to VJ handler execution as the measured owner; scheduler, host/database work and response materialization are not yet separated. All 40,960 unprofiled and 2,048 profiled responses passed status/header/body checks; fixture DB hashes stayed unchanged and all 12 processes exited cleanly. No Node.js app or comparator ran.

This is an exploratory baseline on a diagnostic RC1 producer, not GA1, not before/after, and carries no performance credit. Node ratio, improvement and regression are unknown. See [machine result](evidence/native-arm64-current-candidate-steady-p95-20261103-local/result.json) (unavailable) and [root-cause analysis](evidence/native-arm64-current-candidate-steady-p95-20261103-local/analysis.md) (unavailable). It adds no GA gate receipt: canonical progress stays **46.15% (12/26)**, latest macOS candidate **11/26**, follow-up contracts **0/7**, release not ready.

### P3 — real worker trace execution and cancellation

The exact macOS ARM64 ReleaseFast candidate `4b64d97464018d556b271308d922a77390c60530f9b947626f0283dce2cdb487`
ran the actual VJ Blog worker in source, program, and AOT lanes. Each lane
published a trace, executed it during a 5-second post-publication window, then
received SIGTERM and exited with status 0 without forced kill. The worker checker
was hardened to require positive trace execution, attempts equal exits and exit
reason totals, zero orphan counters, and clean shutdown. Source/program recorded
21 attempts, 23 completed instructions, and 21 exits (Return 6, Await 15); AOT
recorded 20/40/20 (Return 5, Await 15). The configured feedback threshold is 128
backedges; this run did not retain a distinct threshold-crossing event. Trace
compile-to-publication durations were 0.088/0.154/0.162 ms in the final run; trace queue delay is
unknown. The previous ~20.2-second profile showed 59 attempts per lane and
52/52/96 completed instructions; differing durations mean this is not a
controlled before/after rate. No deopt occurred; cancellation is verified, but
side-effect parity and speedup are unknown. No runtime change or Node.js
comparison was made. P3 remains 0/1 pending HTTP and pure-compute invalidation,
checked fallback/deopt causes, and matched benefit measurement after the complete
correctness gate. See [the verified acquisition result](evidence/native-arm64-worker-hot-trace-cancellation-20261104-final-local/result.json) (unavailable),
[the earlier run](evidence/native-arm64-worker-hot-trace-cancellation-20261104-local/result.json) (unavailable),
and [raw traces and cost profiles](evidence/native-arm64-worker-hot-trace-cancellation-20261104-final-local/run/) (unavailable).

Canonical cumulative GA progress remains **46.15% (12/26)**; latest macOS ARM64
candidate qualification remains **11/26**; follow-up acceptance remains **0/7**;
release is not ready.


## 2026-11-04 progress display rule

The single overall GA percentage remains **46.15% (12/26 cumulative verified gates)**.
Candidate qualification is reported only as remaining gate counts and release decision;
it is not a second overall percentage. Linux ARM64 C09 remains target-specific and
does not qualify the macOS release candidate. Follow-up optimization closure remains
0/7; no Node.js performance comparison was run.

Priority 2 v26 evidence confirms feedback-driven optimized execution in source and
checked-program lanes across Express, Blog API, migration, and worker; source,
program, and AOT response/database results match, and dependency invalidation
passed. The ReleaseFast product suite exited 0. Full replacement correctness and
equivalent before/after performance acceptance remain open. See the [P2 summary](evidence/native-arm64-p2-v26-source-program-promotion-20261104-local/promotion-summary.json) (unavailable).


## P3 same-producer trace cancellation — 2026-11-04

On the same v26 native ARM64 ReleaseFast producer, source/program/AOT Blog worker
runs all published and executed traces, the 1-second run reconciled 4 attempts and 4 exits with 2 committed trace instructions each; a 5-second extension reached 20 attempts, 20 exits, and 10 completed trace instructions in each lane. All exited cleanly after SIGTERM. The longer-window Blog DB projections matched across all 16 tables and had SQLite integrity `ok`. Trigger threshold, runtime trace failure/invalidation deopt to checked execution, and performance benefit remain unproven. The ARM64 trace-array ABI test separately passed cursor, helper handoff, and budget boundaries, but not full checked-owner resumption. P3 remains open. See the [P3 fallback ABI result](evidence/native-arm64-p3-v26-trace-array-fallback-test-20261104-local/result.json) (unavailable) and [P3 result](evidence/native-arm64-p3-v26-trace-cancel-20261104-local/result.json) (unavailable).

The single overall GA progress remains **46.15% (12/26 cumulative verified gates)**;
latest candidate qualification remains not ready with 15 unresolved gates. No second
overall percentage is displayed. Follow-up optimization closure remains 0/7.

### P2 — same-producer ReleaseFast Blog generation-retirement race (2026-11-04)

The real Blog API generation-retirement scenario passed in source, checked-program, and AOT on the same native macOS ARM64 ReleaseFast producer `6d7511ee3105b1babfc12daafd048891f41b9e0057e3f72fc2223a9f5fcd27f4`. The program and AOT artifacts were rebuilt by that producer from the same `vjblog/api.vj` source hash. In each lane, 80 health warmups validated; the authenticated POST admitted to the old generation completed with HTTP 201 and a complete validated body after optimized dispatch was disabled; and the replacement generation returned a matching health response. All three sanitized 16-table database projections passed SQLite integrity, each contained exactly one test post and revision, and their semantic-state hashes matched (`0d65db7d...`). Raw databases were removed after retaining sanitized counts and hashes.

This closes the same-producer three-lane race check for this Blog workload. Broader failure/cancellation correlation and full P2 optimization acceptance remain open. No performance or Node.js comparison was run. Evidence: [ReleaseFast result](../evidence/native-arm64-p2-source-generation-invalidation-20261104-local/releasefast-result.json) (unavailable), [acquisition record](../evidence/native-arm64-p2-source-generation-invalidation-20261104-local/acquisition-plan.json) (unavailable), and [three-lane database effects](../evidence/native-arm64-p2-source-generation-invalidation-20261104-local/three-lane-database-effects.json) (unavailable). P2 remains **0/1 accepted**; no GA gate is credited. The single canonical overall GA progress remains **46.15% (12/26)**, follow-up optimization acceptance remains **0/7**, and release is not ready.


### Latest P2 phase — current-producer Blog generation race (2026-11-04)

The same scoped macOS ARM64 ReleaseFast producer (`585d8f542f6257f69151a67d3074967bbca65db11fa55638042d35dc5d002f93`) passed source, checked-program, and AOT Blog generation-retirement races. Each lane validated 80 warmups and the old-generation authenticated write after optimized dispatch retirement, then validated replacement health parity. Isolated database integrity passed in all lanes; each had one test post and revision, and the sanitized semantic-state hash matched across 16 tables. The harness explicitly enables promotion, so it does not itself establish the automatic feedback trigger. This remains scoped P2 evidence and adds no gate credit: P2 **0/1**, optimization contracts **0/7**, overall GA **50.00% (13/26)**, frozen candidate **15 unresolved gates**, release not ready. No performance or Node.js comparison ran. [Evidence](evidence/native-arm64-p2-current-producer-blog-source-generation-race-20261104-local/result.json) (unavailable).


## Latest P4 request-correlated database queue profile and matched baseline v67/v68

Current ARM64 macOS ReleaseFast producer `6843545292e5c8d282950fc2aa182bc3eb813c5d163bda6ff7de2728cbd7ba6c`; 30 instrumented VJ-only rounds yielded 7,680/7,680 joins between validated response request IDs, HTTP transport IDs and database ledger entries. Mean per-round queue/client-latency correlation was 0.939 source, 0.931 checked-program and 0.931 AOT. Queue-stage p95 means were 3.963/3.865/2.734 ms; worker execution p95 was 0.025–0.029 ms. A same-producer uninstrumented 30-round cohort independently replayed 245,760 responses and measured p95 means 2.149/2.164/2.627 ms with 95% CIs [2.127,2.170]/[2.108,2.220]/[2.603,2.651]. Diagnostics inflated p95 2.02–2.97x and are excluded from performance scoring. This narrows P4 to pre-worker database delay; verify owner dispatch versus worker saturation and study the bounded queue/connection invariants before code changes. No Node.js performance comparison. P4 remains 0/1; canonical overall progress remains 13/26 = **50.00%**; frozen macOS candidate 11/26 with 15 unresolved; follow-up acceptance 1/7; release not ready. See `evidence/native-arm64-p4-currentproducer-request-db-correlation-v67-20261105-local/` and `evidence/native-arm64-p4-currentproducer-uninstrumented-public-read-v68-20261105-local/`.


## 2026-11-05 update: P4 database queue p95 optimization

P4 is now **1/1 accepted** for its scoped p95 target; follow-up optimization acceptance advances from **1/7 to 2/7**. The fixed worker/connection pool increased from 4/4 to 8/8. A counterbalanced 4-block ABBA experiment (10 paired rounds per lane and producer, 245,760 independently replayed responses each) measured source/program/AOT p95 reductions of 38.73% [95% CI 38.33-39.12%], 39.23% [37.49-40.97%], and 55.44% [53.77-57.10%]. The material tradeoff is p50 +29.94%, +30.78%, and +31.42%, respectively; source/program end RSS rose 0.82%/1.18%. Throughput and CPU per response did not regress. Debug DB and full component product suites passed.

**Overall GA remains 50.00% (13/26 verified gates)**; frozen macOS candidate remains 11/26 with 15 unresolved, and release is not ready. This scoped producer does not add cumulative gate credit. Node.js performance ratio is unknown; no Node.js server comparison ran. See [P4 result](evidence/native-arm64-p4-db-workers-4-vs-8-abba-v69-20261105-local/result.json), [analysis](evidence/native-arm64-p4-db-workers-4-vs-8-abba-v69-20261105-local/analysis.json), and [post-change request correlation](evidence/native-arm64-p4-db-workers-8-postchange-request-correlation-v70-20261105-local/analysis.json) (unavailable).


## 2026-11-05 P1 current-producer eligibility refresh v71

The exact ARM64 8-worker producer passed scoped tier/correctness diagnostics for Express-shaped HTTP, Blog API, migration and worker across source/program/AOT (12 observations, GC stress, 40 Express + 98 Blog responses per lane, 16 semantic DB tables matched). The profile recorded 36 typed-slot checked dispatches, all `CallHost` with `HostDeferred` scheduler handoff; typed-slot opcode attempts/completions remain unknown. Native direct-eligibility declines, fallback and deoptimization were zero. The 0.009151% typed-slot/native committed-opcode figure is a count proxy, not a performance share. No eligible operation is identified for safe native-baseline expansion, so P1 remains **0/1 open**.

Overall progress remains **50.00% (13/26)**; follow-up acceptance **2/7**; frozen candidate **11/26 with 15 unresolved**; release is not ready. Performance and Node.js ratios are unknown; no Node.js performance comparison ran. See [v71 summary](evidence/native-arm64-p1-current-8worker-tier-profile-v71-20261105-local/summary.json) (unavailable), [comparison](evidence/native-arm64-p1-current-8worker-tier-profile-v71-20261105-local/comparison.json) (unavailable), [tier audit](evidence/native-arm64-p1-current-8worker-tier-profile-v71-20261105-local/service-run/tier-coverage.json) (unavailable), and [evidence manifest](evidence/native-arm64-p1-current-8worker-tier-profile-v71-20261105-local/evidence-files.sha256.json) (unavailable).


## 2026-11-05 P2 current 8-worker threshold ABBA v72

A current-source ARM64 ReleaseFast comparison isolated `optimized_promotion_threshold` 64 vs 48 on the same 8-worker producer source revision `544aa9a080e627c1afa60073fd5e70310614a2dd`. Threshold 64 producer SHA256: `39e400750054f494b74a0887fd9ba8cff284cbd4c9e2f03fc9bff0e5daaaba8d`; threshold 48 producer SHA256: `02fc1a9257fa790134e3ea7d3e10d0f1b27eebd7564e9c5fac6e31f768621d88`. Threshold-64 scoped correctness passed source/program/AOT with coordinated tiers and GC stress (40 Express and 98 Blog responses per lane; canonical response and all 16 semantic DB tables matched). Eight counterbalanced reports validated and independently replayed **983,040 responses**.

Instrumentation showed more optimized execution at threshold 48 in source (7,992→14,042 successful native opcode commits) and checked-program (7,833→14,042) across Express, Blog API, migration and worker. This is a count diagnostic, not elapsed-time share. The matched p95 result did not establish improvement: source initial-load ratio 1.013 [95% CI 0.975–1.053], source post-warmup 0.995 [0.910–1.088], program initial-load 1.002 [0.994–1.011], program post-warmup 1.050 [0.996–1.108], AOT initial-load 0.997 [0.989–1.006], and AOT post-warmup 1.000 [0.917–1.090]. CIs are threshold48/64 paired geometric ratios; every interval crosses 1.0. Program post-warmup still allows up to a 10.8% regression. **P2 remains 0/1 accepted**; no performance benefit is claimed.

No persistent source edit was made in this phase. The temporary threshold-64 change was restored byte-for-byte; guarded ReleaseFast rebuild returned the default ARM64 producer to SHA256 `02fc1a9257fa790134e3ea7d3e10d0f1b27eebd7564e9c5fac6e31f768621d88`. No Node.js server comparison ran; its performance ratio remains unknown. Overall GA progress remains **50.00% (13/26)**; frozen macOS candidate **11/26 with 15 unresolved**; follow-up contracts **2/7**; release is not ready. Evidence: [result](evidence/native-arm64-p2-threshold-64-vs-48-current-8worker-abba-v72-20261105-local/result.json) (unavailable), [analysis](evidence/native-arm64-p2-threshold-64-vs-48-current-8worker-abba-v72-20261105-local/analysis.json) (unavailable), [acquisition plan](evidence/native-arm64-p2-threshold-64-vs-48-current-8worker-abba-v72-20261105-local/acquisition-plan.json) (unavailable), and [evidence manifest](evidence/native-arm64-p2-threshold-64-vs-48-current-8worker-abba-v72-20261105-local/evidence-files.sha256.json) (unavailable).


## 2026-11-05 verified update: P4 worker-count tuning closed without adoption

The native macOS ARM64 ReleaseFast 6/8/8/6 ABBA run completed 5 rounds per lane per block at 8,192 validated requests per round. All 491,520 responses replayed successfully; all measured VJ servers exited cleanly; service correctness passed for both worker configurations across source/program/AOT with GC stress. Source p95 was 1.456 ms at 6 workers and 1.375 ms at 8 (ratio 1.058, paired 95% CI 1.012–1.105); source p99 also worsened (ratio 1.030, CI 1.005–1.055). Program and AOT p95 intervals cross 1.0. The tested tuning change is rejected and the production build remains at 8 workers. Node.js comparison did not run. No GA gate credit is added: overall remains **50.00% (13/26)**, follow-up **2/7**, frozen macOS candidate **11/26 with 15 unresolved**, release not ready. See [v103 evidence](evidence/native-arm64-p4-db-workers-6-vs-8-abba-v103-20261105-local/result.json) (unavailable).


## 2026-11-05 verified update: P1 profile refreshed on current producer

Current 8-worker macOS ARM64 ReleaseFast profile v104 passed scoped source/program/AOT service correctness and GC stress across Express, Blog API, migration, and worker. The 36 typed-slot observations are all `CallHost` checked dispatches with `HostDeferred` scheduler handoff; migration/worker have no typed-slot observation. Typed-slot opcode attempts/completions remain unknown. No direct-native eligibility attempt, fallback, or deoptimization was observed, and there is no safe pure operation to widen from these records. P1 stays **0/1 accepted**; no code change or GA credit. Overall remains **50.00% (13/26)**, follow-up **2/7**, frozen macOS candidate **11/26 with 15 unresolved**, release not ready. Performance and Node.js ratios remain unknown; no Node.js server ran. Evidence: [v104 result](evidence/native-arm64-p1-current-8worker-tier-profile-v104-20261105-local/result.json) (unavailable).

## 2026-11-05 P2 candidate Function snapshot accounting v105

The optimized-to-baseline snapshot now charges its outer Function rows and deep-copied graphs to the destination candidate owner. A guarded ARM64 macOS Debug component-product run passed (exit 0); the snapshot fixture measured 4,001 B peak/retained and released to zero, and a zero-byte budget rejected transactionally. The separate candidate derivation remained 45,746 B peak / 42,798 B retained. This adds one measured owner slice but does not bound all temporary or platform allocations and is not a demonstrated memory or latency reduction. ReleaseFast and Node.js comparisons remain unknown. Overall GA remains **50.00% (13/26)**; optimization closure **2/7**; P2 **0/1**; macOS candidate **11/26 with 15 unresolved**; release not ready. Evidence: [v105 result](evidence/native-arm64-p2-function-snapshot-accounting-v105-20261105-local/result.json) (unavailable), [acquisition plan](evidence/native-arm64-p2-function-snapshot-accounting-v105-20261105-local/acquisition-plan.json) (unavailable), and [file manifest](evidence/native-arm64-p2-function-snapshot-accounting-v105-20261105-local/evidence-files.sha256.json) (unavailable).

## 2026-11-05 P2 checked-admission scratch accounting v106

CFG topology, dominance, borrow, capture, program-body, and local-initialization scratch now uses the candidate owner. The full guarded ARM64 macOS Debug component-product suite passed (exit 0), including direct candidate admission peak-minus-one rejection with zero-byte unwind. The direct fixture measured **5,353 B peak / 4,001 B retained**; the separate snapshot fixture measured **4,001 B peak**; derivation remained **45,746 B peak / 42,798 B retained**. This closes specific default-allocation gaps without claiming a total peak or a performance improvement. Remaining compiler/platform owners, ReleaseFast comparison, Node.js ratio and 95% CI remain open. Overall GA remains **50.00% (13/26)**; optimization closure **2/7**; P2 **0/1**; candidate **11/26 with 15 unresolved**; release not ready. Evidence: [v106 result](evidence/native-arm64-p2-checked-admission-scratch-v106-20261105-local/result.json) (unavailable), [plan](evidence/native-arm64-p2-checked-admission-scratch-v106-20261105-local/acquisition-plan.json) (unavailable), and [manifest](evidence/native-arm64-p2-checked-admission-scratch-v106-20261105-local/evidence-files.sha256.json) (unavailable).


## Latest verified update (2026-11-05 P2 metadata scratch v107)

Candidate checked-program metadata validation now allocates both global-binding and initializer uniqueness sets through the checked-admission scratch resource. The full guarded ARM64 macOS Debug component-product suite passed (exit 0). A direct fixture with populated sets measured 168 B peak; a 167 B budget rejected and unwound to zero. The broader checked-admission probe remained 5,353 B peak / 4,001 B retained and candidate derivation remained 45,746 B peak / 42,798 B retained, so this proves quota coverage for the selected metadata scratch, not a reduction or total process bound. Debug test binary SHA256 is d38654d18ea1cdc83d370133d52673a609f6363ff84c3a2784523ac25553134f. ReleaseFast producer, Node.js ratio and 95% CI remain unknown. P2 stays 0/1; optimization acceptance 2/7; canonical GA 50.00% (13/26); macOS candidate 11/26 with 15 unresolved; release not ready. Evidence: [v107 result](evidence/native-arm64-p2-metadata-owner-v107-20261105-local/result.json) (unavailable), [acquisition plan](evidence/native-arm64-p2-metadata-owner-v107-20261105-local/acquisition-plan.json) (unavailable), and [SHA256 manifest](evidence/native-arm64-p2-metadata-owner-v107-20261105-local/evidence-files.sha256.json) (unavailable).


## Latest verified update (2026-11-05 P2 type graph remap budget v113)

Persistent type graph remap directories and rows now use the candidate allocator; published mappings retain their allocator owner, while nested-storage mappings are cloned into the new generation. Full guarded ARM64 Debug product regression passed. The two-input link/admission/canonicalization/remap fixture measured **7,392 B peak**; a **7,391 B** budget rejected and released all reservations. v111 measured 2,996 B for its narrower linker-owned scope, so the values are not an equivalent before/after comparison. Diagnostic strings and upstream allocator overhead remain outside accounting. ReleaseFast producer, performance ratio, Node.js ratio and 95% CI remain unknown. P2 **0/1**; optimization contracts **2/7**; overall GA **50.00% (13/26)**; macOS candidate **11/26 with 15 unresolved**; release not ready. [v113 result](evidence/native-arm64-p2-type-graph-link-remaps-budget-v113-20261105-local/result.json) (unavailable) · [SHA256 manifest](evidence/native-arm64-p2-type-graph-link-remaps-budget-v113-20261105-local/evidence-files.sha256.json) (unavailable).

## Previous verified update (2026-11-05 P2 type graph admission scratch v112)

Type graph admission and canonical partition-refinement containers now use the graph's candidate resource, including declaration/application indexes, validation sets, cycle traversal, labels, groups, predecessors, queues and split partitions. The full guarded ARM64 Debug component-product suite passed, including peak-minus-one link rejection and zero-reservation unwind. Its positive peak was printed but the exact byte line was truncated, so v112 records bytes as **unknown**. Returned remap vectors and diagnostic strings remain uncharged; a complete candidate peak bound is still open. ReleaseFast producer, before/after performance, Node.js ratio and 95% CI remain unknown. P2 **0/1**; optimization contracts **2/7**; overall GA **50.00% (13/26)**; macOS candidate **11/26 with 15 unresolved**; release not ready. [v112 result](evidence/native-arm64-p2-type-graph-admission-scratch-v112-20261105-local/result.json) (unavailable) · [SHA256 manifest](evidence/native-arm64-p2-type-graph-admission-scratch-v112-20261105-local/evidence-files.sha256.json) (unavailable).

## Previous verified update (2026-11-05 P2 type graph linking budget v111)

Candidate `CheckedProgramTablesLinker` now passes its shared budget owner through `CheckedTypeGraphLinker`; linked nodes, roots and stable nominal-key indexing are charged, then ownership transfers directly into `CheckedTypeGraph`. The guarded ARM64 Debug component-product suite passed. The two-input fixture measured **2,996 B peak**, and 2,995 B rejected with reservations unwound to zero. This covers linker-owned allocations in the fixture only: `finish_admission()` / `canonicalize()` scratch and returned remap vectors remain uncharged. ReleaseFast producer, before/after performance, Node.js ratio and 95% CI remain unknown. P2 **0/1**; optimization contracts **2/7**; overall GA **50.00% (13/26)**; macOS candidate **11/26 with 15 unresolved**; release not ready. [v111 result](evidence/native-arm64-p2-type-graph-link-candidate-budget-v111-20261105-local/result.json) (unavailable) · [SHA256 manifest](evidence/native-arm64-p2-type-graph-link-candidate-budget-v111-20261105-local/evidence-files.sha256.json) (unavailable).

## Previous verified update (2026-11-05 P2 canonical layout scratch v110)

Canonical aggregate-layout partition-refinement scratch now uses the checked candidate PMR resource. The guarded ARM64 macOS Debug component-product suite passed (exit 0). An array-bearing type-graph fixture measured **4,648 B** for complete layout capture; peak-minus-one admission returned failure and unwound to zero. The integrated candidate admission report remained **5,353 B peak / 4,001 B retained**, with derivation at **45,746 B / 42,798 B**. Prior scratch bytes were untracked, so no memory reduction or complete total bound is claimed. Debug test binary SHA256: `ae88b2dc1e0a7a6521321b8351d5c6d37e912ceabcddecf0ad291e038b97fc5c`. ReleaseFast producer, Node.js ratio, and 95% CI remain unknown. P2 is **0/1**; follow-up optimization **2/7**; canonical GA **50.00% (13/26)**; macOS candidate **11/26 with 15 unresolved**; release not ready. Evidence: [v110 result](evidence/native-arm64-p2-canonical-layout-candidate-scratch-v110-20261105-local/result.json) (unavailable), [acquisition plan](evidence/native-arm64-p2-canonical-layout-candidate-scratch-v110-20261105-local/acquisition-plan.json) (unavailable), [source manifest](evidence/native-arm64-p2-canonical-layout-candidate-scratch-v110-20261105-local/source-input-manifest.json) (unavailable), and [SHA256 manifest](evidence/native-arm64-p2-canonical-layout-candidate-scratch-v110-20261105-local/evidence-files.sha256.json) (unavailable).


### Latest P2 evidence — remap allocator-owner lifetime v114 (2026-11-05)

The guarded ARM64 macOS Debug component-product suite passed (exit 0). A retained type graph remap preserved its candidate memory owner after linker destruction, accounted for **104 B**, and returned the reservation to zero when released. The combined link/admission/canonicalization/remap peak stayed **7,392 B**; the peak-minus-one rejection/unwind assertion passed. This closes a lifetime test for one allocation owner only; it does not prove complete process allocation coverage or a performance gain. The guarded build removed its test executable, so test binary SHA256 is unavailable. ReleaseFast producer, Node.js ratio and 95% CI remain unknown. Overall progress remains **50.00% (13/26)**, follow-up acceptance **2/7**, P2 **0/1**, frozen macOS candidate **11/26 with 15 unresolved**, release not ready. [v114 result](evidence/native-arm64-p2-remap-owner-lifetime-v114-20261105-local/result.json) (unavailable) and [evidence manifest](evidence/native-arm64-p2-remap-owner-lifetime-v114-20261105-local/evidence-files.sha256.json) (unavailable).


### Latest verified P2 candidate republish metadata owner stage — 2026-11-05 v115

Optimized republish rebuilt linked metadata with the source generation's candidate owner. When that owner was null, PMR metadata allocations went to the default resource and escaped the current candidate quota. The rebuild now binds metadata to the current candidate memory; ordinary republish without candidate memory is unchanged. The guarded ARM64 macOS Debug component-product suite passed (exit 0). The candidate owner identity assertion passed, the whole republish fixture charged **8,924 B** peak (not metadata-only), and an **8,923 B** quota rejected with reservation rollback to zero. Releasing the candidate returned its reservation to zero. This closes one tracked allocation owner; other untracked allocators remain, and no memory reduction or performance benefit is claimed. Producer/test-binary SHA256, ReleaseFast measurements, Node.js ratio and 95% CI remain unknown. Overall GA remains **50.00% (13/26)**; optimization acceptance **2/7**; P2 **0/1**; macOS candidate **11/26 with 15 unresolved**; release not ready. [v115 result](../evidence/native-arm64-p2-republish-metadata-owner-v115-20261105-local/result.json) (unavailable) and [SHA256 manifest](../evidence/native-arm64-p2-republish-metadata-owner-v115-20261105-local/evidence-files.sha256.json) (unavailable).


### Latest verified P2 retained storage provenance owner stage — 2026-11-05 v116

Optimized republish's retained `StorageSource` and relocation-base row arrays now use the current `ComponentCandidateMemory`; ordinary publication still uses the allocator's standard-heap fallback when no candidate owner is supplied. The guarded ARM64 macOS Debug component-product suite passed (exit 0) on a retained one-leaf module-initialization closure. The owner assertions passed, the complete candidate republish fixture measured **42,352 B** peak, and a **42,351 B** budget rejected with reservation rollback to zero. Candidate destruction also returned reservations to zero, and the linked product's existing result/module-initialization checks passed. This charges retained row arrays, not all staging: caller-side standard vectors and nested `global_map` payloads remain untracked, so no total peak or performance gain is claimed. Producer/test-binary SHA256, ReleaseFast result, Node.js ratio and 95% CI remain unknown. Overall GA remains **50.00% (13/26)**; follow-up optimization **2/7**; P2 **0/1**; macOS candidate **11/26 with 15 unresolved**; release not ready. [v116 result](../evidence/native-arm64-p2-republish-storage-provenance-v116-20261105-local/result.json) (unavailable) and [SHA256 manifest](../evidence/native-arm64-p2-republish-storage-provenance-v116-20261105-local/evidence-files.sha256.json) (unavailable).


### Latest verified P2 retained global-map owner stage — 2026-11-05 v117

The retained relocation-base rows previously copied `global_map` shared pointers from the old generation. Candidate republish now deep-copies each map into the new generation's `ComponentCandidateMemory`; linker temporary/global map rows and shared payloads use allocator-aware types, with the normal allocator fallback retained when no candidate owner exists. The guarded ARM64 macOS Debug component-product suite passed (exit 0), including module-initialization result parity, candidate owner assertions, and peak-minus-one rejection/unwind. The equivalent v116 fixture measured **42,352 B**; v117 measured **42,448 B**, charging an additional **96 B** for the retained map copy. This is quota coverage, not a performance gain. Producer/test-binary SHA256, ReleaseFast, Node.js ratio and 95% CI remain unknown. Caller-side staging and other STL scratch owners remain untracked. Overall GA remains **50.00% (13/26)**; follow-up optimization **2/7**; P2 **0/1**; macOS candidate **11/26 with 15 unresolved**; release not ready. [v117 result](../evidence/native-arm64-p2-republish-global-map-owner-v117-20261105-local/result.json) (unavailable) and [SHA256 manifest](../evidence/native-arm64-p2-republish-global-map-owner-v117-20261105-local/evidence-files.sha256.json) (unavailable).


### Latest verified P2 republish staging stage — 2026-11-05 v118

The optimized republish path now borrows its retained storage-source and relocation-base rows as `std::span` during synchronous publication, removing its temporary ordinary-vector snapshots. The generation publisher copies retained rows/maps into candidate-owned storage and retains no borrowed view. ARM64 macOS Debug `test-component-product` passed (exit 0); candidate fixture peak **42,448 B**, peak-minus-one rejected, rollback to zero, module initialization/result parity passed. Exact ordinary-heap bytes avoided are unmeasured. No performance claim, ReleaseFast result, Node.js ratio, or 95% CI is available. This is a scoped P2 ownership improvement; P2 remains **0/1 accepted**, optimization contracts **2/7**, canonical overall GA progress **50.00% (13/26)**, macOS candidate **11/26 with 15 unresolved**, and release is not ready. Evidence: `docs/plan/evidence/native-arm64-p2-republish-span-staging-v118-20261105-local/`.


### Latest verified P2 linked-storage staging owner stage — 2026-11-05 v119

`publish_linked_storage` now allocates staged relocation-base rows and flattened nested-provenance source/base rows through `ComponentCandidateMemory`. The existing shared input owner remains alive for the synchronous call; spans are borrowed only until the internal publisher has copied rows into the new generation. The guarded ARM64 macOS Debug component-product suite passed (exit 0). The module-graph link fixture measured **28,712 B** candidate peak; a deterministic **1 B** candidate budget rejected and unwound to zero, and module-initialization/result checks passed. First attempt evidence is retained: its peak-minus-one rejection assertion was not deterministic across repeat calls; the final 1 B failure-injection check passed. The old standard-vector bytes were unmeasured, so this is quota coverage, not a memory reduction or speedup. Producer/test-binary SHA256, ReleaseFast result, Node.js ratio and 95% CI remain unknown. Other STL/hash/scratch owners remain. Overall GA remains **50.00% (13/26)**; follow-up optimization **2/7**; P2 **0/1**; macOS candidate **11/26 with 15 unresolved**; release not ready. [v119 result](../evidence/native-arm64-p2-linked-storage-provenance-owner-v119-20261105-local/result.json) (unavailable) and [SHA256 manifest](../evidence/native-arm64-p2-linked-storage-provenance-owner-v119-20261105-local/evidence-files.sha256.json) (unavailable).


### Latest verified P2 linked publication index-owner step — 2026-11-05 v123

`publish_linked_storage` now routes its binding-order vector, initializer-availability set, and function-slot map through the candidate PMR resource. `CheckedLinkedProgramMetadata` and its shared control block are also allocated with `component_candidate_make_shared`, retaining the candidate owner for the PMR fields. The guarded native ARM64 macOS Debug component-product suite passed (exit 0), including module initialization, artifact, allocation recovery, and source/program synchronous and asynchronous optimized publication. Linked-storage candidate peak changed from **28,712 B** to **29,240 B** (**+528 B charged**); optimized republish remained **43,608 B**. This is quota accounting, not a measured memory or performance reduction. C++ review found no actionable issue. P2 remains **0/1**; other standard/platform owners and the full peak bound remain open. The ReleaseFast producer, Node.js ratio, performance confidence interval, and speedup are unknown; Node.js was not run. Overall GA remains **50.00% (13/26)**; optimization acceptance **2/7**; macOS candidate **11/26 with 15 unresolved**; release not ready. Source revision `544aa9a080e627c1afa60073fd5e70310614a2dd`; changed header SHA256 `251d592c3b740ed190203dbc56241ed2a9068c2029fc5c76c2420f50743d1ac3`. [v123 result](evidence/native-arm64-p2-link-publication-index-owners-v123-20261105-local/result.json) (unavailable), [acquisition plan](evidence/native-arm64-p2-link-publication-index-owners-v123-20261105-local/acquisition-plan.json) (unavailable), and [SHA256 manifest](evidence/native-arm64-p2-link-publication-index-owners-v123-20261105-local/evidence-files.sha256.json) (unavailable).


### Latest verified P2 retained program owner step — 2026-11-05 v124

`publish_tables_internal` now allocates the retained `CheckedSourceProgram` and deferred-body registry shared owners through `component_candidate_make_shared`. This covers those objects and shared control blocks only; the registry's internal maps/providers and other program-owned dynamic data still use standard owners. The guarded native ARM64 macOS Debug component-product suite passed (exit 0), including module initialization, artifact, allocation recovery, and source/program synchronous and asynchronous optimized publication. Linked-storage remained **29,240 B**; optimized republish rose from **43,608 B** to **46,384 B** (**+2,776 B charged**); the optimized-republish metadata fixture rose from **8,924 B** to **12,556 B** (**+3,632 B charged**). This is candidate accounting, not a memory or speedup claim. C++ review found no actionable issue. P2 remains **0/1**. ReleaseFast producer SHA, Node.js ratio, performance confidence interval, and speedup remain unknown; Node.js was not run. Overall GA remains **50.00% (13/26)**; optimization acceptance **2/7**; macOS candidate **11/26 with 15 unresolved**; release not ready. Source revision `544aa9a080e627c1afa60073fd5e70310614a2dd`; changed header SHA256 `7dde66fe9c80e7180dc41ccadd5e7c2e29a6f1fffb99bb0212374130bc417f79`. [v124 result](evidence/native-arm64-p2-retained-program-owner-v124-20261105-local/result.json) (unavailable), [acquisition plan](evidence/native-arm64-p2-retained-program-owner-v124-20261105-local/acquisition-plan.json) (unavailable), and [SHA256 manifest](evidence/native-arm64-p2-retained-program-owner-v124-20261105-local/evidence-files.sha256.json) (unavailable).


### Latest verified P2 deferred-body registry owner step — 2026-11-05 v125

The deferred-body registry now keeps its generation, in-flight job, published-body, and lowerer indexes in PMR maps backed by the candidate resource. Lowerer targets and in-flight job shared owners also use candidate allocation; standalone callable construction retains the ordinary-allocator path when no candidate owner is supplied. Promise shared state and diagnostic strings remain standard allocations. The guarded native ARM64 macOS Debug component-product suite passed (exit 0). A focused registry fixture measured **656 B** peak requested bytes, returned its reservation to zero at registry destruction, and rejected registration under a zero-byte budget with no reservation left. Source/program optimized synchronous and asynchronous publication, module initialization, artifacts, and allocation recovery passed. Linked-storage remained **29,240 B**; optimized-republish rose from **46,384 B** to **46,664 B** (**+280 B charged**); the metadata fixture stayed **12,556 B**. This is candidate accounting coverage, not a memory or speedup claim. C++ review found no actionable issue. P2 remains **0/1** because other standard allocations and the total candidate peak remain open. ReleaseFast producer SHA, Node.js ratio and performance CI are unknown; Node.js was not run. Overall GA remains **50.00% (13/26)**; follow-up optimization **2/7**; macOS candidate **11/26 with 15 unresolved**; release not ready. Source revision `544aa9a080e627c1afa60073fd5e70310614a2dd`; registry header SHA256 `f15095a8f5a467b407b9ef6145d5e35622c00bf55a5af62bb3d84c295e8143de`. [v125 result](evidence/native-arm64-p2-deferred-body-registry-candidate-alloc-v125-20261105-local/result.json) (unavailable), [acquisition plan](evidence/native-arm64-p2-deferred-body-registry-candidate-alloc-v125-20261105-local/acquisition-plan.json) (unavailable), and [SHA256 manifest](evidence/native-arm64-p2-deferred-body-registry-candidate-alloc-v125-20261105-local/evidence-files.sha256.json) (unavailable).


### Latest verified P2 registry promise-state owner step — 2026-11-05 v126

`std::promise<Result>` in the deferred-body registry now uses `ComponentCandidateAllocator<std::byte>` for its shared future state. A focused libc++ probe verified that the allocation is charged and returned on destruction. The guarded native ARM64 macOS Debug component-product suite passed (exit 0), including candidate registry ownership, source/program synchronous and asynchronous publication, invalidation, and allocation recovery. Registry fixture peak rose from **656 B** to **928 B** (**+272 B charged**), then returned to zero on destruction. Linked-storage stayed **29,240 B**, optimized-republish **46,664 B**, and the metadata fixture **12,556 B**. This is selected shared-state accounting only; diagnostic strings and other standard owners remain. C++ review found no actionable issue. P2 remains **0/1**. ReleaseFast producer SHA, Node.js ratio and performance CI are unknown; Node.js was not run. Overall GA remains **50.00% (13/26)**; follow-up optimization **2/7**; macOS candidate **11/26 with 15 unresolved**; release not ready. Source revision `544aa9a080e627c1afa60073fd5e70310614a2dd`; registry header SHA256 `b2ecd65cab4f9c7a7aaf8efa71a9cac687a476336abe249bb706dc032ff86aa1`. [v126 result](evidence/native-arm64-p2-registry-promise-state-owner-v126-20261105-local/result.json) (unavailable), [acquisition plan](evidence/native-arm64-p2-registry-promise-state-owner-v126-20261105-local/acquisition-plan.json) (unavailable), and [SHA256 manifest](evidence/native-arm64-p2-registry-promise-state-owner-v126-20261105-local/evidence-files.sha256.json) (unavailable).


### Latest verified P2 stage — 2026-11-05 v127

Fixed the missing candidate owner propagation from `publish_linked_storage` into `publish_tables_internal`. ARM64 macOS Debug component-product suite passed. The real linked source fixture now charges **17,464 B** for publication plus **392 B** when retaining a deferred job; same-function calls coalesce and source destruction releases all candidate reservations. This is allocation-boundary coverage, not a performance result. Overall GA stays **50.00% (13/26)**; the local stage does not close a release gate. Follow-up optimizations remain **2/7**, P2 acceptance **0/1**, frozen macOS candidate **11/26** with 15 unresolved, release not ready. Evidence: `docs/plan/evidence/native-arm64-p2-source-program-deferred-jobs-owner-v127-20261105-local/`.


### Latest promotion attribution evidence — 2026-11-05 v128

Read-only reanalysis of the retained v120 workload separated VJ and collector CPU. External retained process CPU was **2.34–2.37x** higher in block 2; host busy was up **6.5–8.3 points**, p95 up **25–27%**, and throughput down **5.1–5.8%** across matched phase classes. This is a host-load confound signal, not a causal runtime result. Thermal state and most system processes were not captured. No performance or Node.js comparison ran. Overall GA remains **50.00% (13/26)**; follow-up optimizations **2/7**; macOS candidate **11/26 with 15 unresolved**; release not ready. Evidence: `docs/plan/evidence/native-arm64-p2-promotion-external-process-attribution-v128-20261105-local/`.


### Host-state preflight — 2026-11-05 v129

The ARM64 host recorded **87.89 CPU seconds** across **10 logical CPUs** in 20 seconds (about **4.38 cores**), with load average rising **8.44 → 11.77**. No thermal/performance warning was recorded. Defer p95 acquisition until external load subsides. Overall GA stays **50.00% (13/26)**; follow-up optimizations **2/7**; macOS candidate **11/26 with 15 unresolved**; release not ready. Evidence: `docs/plan/evidence/native-arm64-p2-promotion-host-preflight-v129-20261105-local/`.
# 2026-11-08 upload authorization validation

The Blog upload route uses the existing authorization-only boundary. Source,
program and AOT service checks each passed 102 Blog responses, including
missing and forged tokens, inactive users, and stale authorization versions;
database states and canonical responses matched across lanes. A four-block
paired macOS ARM64 diagnostic observed a candidate/baseline p95 ratio of
1.036 (95% CI 0.825–1.300) and throughput ratio of 1.042 (95% CI
0.895–1.213), so it does not establish an improvement for this candidate. P1
remains open; the earlier scoped P4 acceptance is unchanged. Overall GA
remains 18/26. [Correctness](evidence/native-arm64-upload-auth-lanes-v2-20261108-local/service/acceptance.json) (unavailable),
[paired diagnostic](evidence/native-arm64-upload-auth-abba-20261108-local/verification.json) (unavailable).

Four instrumented candidate sessions validated 864 uploads. Summed
process-wide attributed CPU in `authenticate`/`lookupAuthenticatedUser` was
148.1 ms in the retained baseline, while `authorize`/`lookupAuthorizedUser`
accounted for 93.7 ms in the candidate. These are separate instrumented
acquisitions, not paired latency measurements; the ABBA interval above remains
inconclusive. [CPU attribution](evidence/native-arm64-upload-auth-cpu-v2-20261108-local/verification.json) (unavailable).

The current complete-correctness checker expects the expanded 102-response
Blog cohort; earlier 98-response reports remain historical evidence and do not
qualify this expanded check. The checker and its service-evidence tests pass
with the updated population. This does not alter the cumulative gate ledger.

## 2026-11-08 P1 safeRequestId root-cause profile — v258

The archived per-character `substring`/`indexOf` loop in `safeRequestId` is a
real application hot path. On one native ARM64 ReleaseFast producer, the
current `byteLen`/`allAsciiIn` body reduced function-attributed exclusive
diagnostic CPU from 487/592/705 µs to 86/81/92 µs across source/program/AOT;
candidate and baseline service correctness and canonical parity passed. These
instrumented values are diagnostic only and are excluded from performance
scoring.

The x86 ABBA originally associated with v258 is superseded and invalid for this
candidate: its harness sent neither `X-Request-ID` nor `X-Correlation-ID`, so
empty input returned before the changed validation path. The old timing values
are retained as historical evidence but do not measure `safeRequestId`. The
corrected native x86 source-lane ABBA and its exact request-ID verification are
recorded in the v261 entry below. It shows a candidate benefit for this source
path but does not close the typed-slot-to-native-baseline P1 contract. Overall
GA remains **69.23% (18/26)**. [ARM64 profile](evidence/native-arm64-p1-safe-request-id-causal-profile-v258-20261108-local/analysis.json) (unavailable) ·
[corrected native-x86 ABBA](evidence/native-x86-p1-safe-request-id-input-abba-20261108-local/source-abba-analysis-corrected.json) (unavailable) ·
[acquisition plan](evidence/native-x86-p1-safe-request-id-input-abba-20261108-local/acquisition-plan.json) (unavailable).

## 2026-11-08 P2 authenticated admin-read JSON-parse diagnostic — v259

The access-token path parses each decoded JWT header and payload once after a
`json.isValid` pre-scan. Removing those scans reduced parser calls from four to
two per valid token, but the matched ARM64 ReleaseFast admin-read ABBA found no
stable service benefit: source/program/AOT p95 candidate/baseline ratios were
1.013 [95% CI 0.971–1.036], 0.996 [0.988–1.004], and 1.002 [0.992–1.012]. CPU
per response and throughput intervals also include parity. All 196,608
responses replayed and paired response bodies/statuses matched. The product
optimization is not retained; a malformed-header JWT rejection regression
case remains. This does not identify the service p95 bottleneck or close P2.
Overall GA remains **69.23% (18/26)**. [Analysis](evidence/native-arm64-p2-jwt-json-single-parse-20261108-local/payload/analysis.json) (unavailable) ·
[Summary](evidence/native-arm64-p2-jwt-json-single-parse-20261108-local/summary.md) (unavailable) ·
[SHA256 manifest](evidence/native-arm64-p2-jwt-json-single-parse-20261108-local/evidence-files.sha256.json) (unavailable).


### P2 readiness-poll synchronization comparison — 2026-11-08 v261

A same-current-source native ARM64 ReleaseFast ABBA compared the existing mutex-protected readiness poll with atomic release/acquire status publication. All four blocks passed receipt and response replay validation (491,520 responses). Source/program/AOT p95 candidate/control ratios were 0.9842 (95% CI 0.9125–1.0559), 0.9869 (0.9798–0.9939), and 0.9541 (0.8837–1.0246); program throughput was 1.0160 (1.0106–1.0215). This establishes a small program-lane benefit for the identified readiness-poll cost, while source/AOT results include parity. It does not close the full P2 contract or qualify Linux x86_64 performance. P2 remains 0/1 and cumulative GA remains **69.23% (18/26)**. [Analysis](evidence/native-arm64-p2-readiness-atomic-abba-20261108-local/analysis.md) (unavailable) · [Comparison](evidence/native-arm64-p2-readiness-atomic-abba-20261108-local/comparison.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p2-readiness-atomic-abba-20261108-local/evidence-files.sha256.json) (unavailable).

### P1 Linux x86 ReleaseFast target correctness — 2026-11-08

The current worktree's Linux x86_64 ReleaseFast producer (`d854ac6a…04094f5e`) passed `test-component-product` on a repeated run in the existing amd64 container, with LLVM 18.1.3 and target `x86_64-linux.5.10...6.19-gnu.2.31`. The initial run had one asynchronous-tier counter assertion failure; the same binary passed the isolated test and the repeated full suite, while the initial failure profile was not retained. Its trigger remains unknown. This advances target correctness coverage only; Docker remains emulated on ARM64, so native x86 performance and GA1 P1 acceptance remain open. Overall GA remains **69.23% (18/26)**. [Analysis](evidence/x86-emulated-p2-readiness-releasefast-20261108-local/analysis.md) (unavailable) · [Verification](evidence/x86-emulated-p2-readiness-releasefast-20261108-local/verification.json) (unavailable) · [Evidence manifest](evidence/x86-emulated-p2-readiness-releasefast-20261108-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P2 source/program optimized-tier service verification

The retained GA1 workload-tier diagnostic records optimized-tier execution in
source and checked-program lanes: 107,168 and 106,583 completed instructions,
respectively, with four request-promotion profiles reconciled per lane and no
recorded fallback, deoptimization, or unresolved profile. All 39 Express and
97 Blog API responses per lane validated. Cross-lane Express request and
response digests matched exactly. Blog API method, path, status, validation,
and canonical response digests matched across all lanes; its five request-body
and twelve raw response digest differences are token-bearing refresh traffic
canonicalized under the recorded policy. All three Blog databases passed
integrity checks and shared the same semantic-state digest across 16 tables.

This confirms scoped source/program optimized-tier service execution and
cross-lane semantic parity for the retained diagnostic, not a performance
improvement: the x86 target ran under emulation on an ARM64 host. It does not
qualify the native x86 ReleaseFast baseline or close P2/P1 acceptance. P2
remains **0/1**, follow-up optimization remains **2/7**, and cumulative GA
remains **69.23% (18/26)**. [Verification](evidence/native-x86-direct-ga1-workload-tiers-20261107-local/service-equivalence-verification.json) (unavailable) ·
[Acquisition](evidence/native-x86-direct-ga1-workload-tiers-20261107-local/acquisition-plan.json) (unavailable) ·
[Tier counters](evidence/native-x86-direct-ga1-workload-tiers-20261107-local/tier-check-stdout.txt) (unavailable).

### 2026-11-09 P1 typed-slot handoff root-cause review

The retained current-producer profile attributes all 36 typed-slot observations
to `CALL_HOST` with `HostDeferred`; it contains no hot pure typed-slot opcode to
admit. The x86 baseline emitter routes `CALL_HOST` through the checked operation
owner and reports a scheduler handoff when that owner defers the host effect.
Changing that handoff into direct native execution would cross the existing
host-effect boundary, not safely widen native eligibility. No code change is
justified by these profiles. The missing GA1 standard-library source path has
since been reconstructed from the release tag, but the retained GA1 profile
uses a legacy schema that the current checker rejects. No native x86 performance
comparison or accepted typed-slot profile was obtained; P1 stays **0/1** and
overall GA stays **69.23% (18/26)**. [Current-producer profile](evidence/native-arm64-p1-current-8worker-tier-profile-v104-20261105-local/result.json) (unavailable) ·
[x86 checked-operation handoff](../../engine/cpp/src/component_baseline_x86.cpp#L800).


### 2026-11-09 P1 safeRequestId tier-counter follow-up

Read-only aggregation of the 12 matched baseline/candidate process profiles for
the ARM64 v258 safeRequestId cohort found native opcode attempts fell from
643,986 to 557,964 (13.36%). By lane, attempts changed from 221,640 to 189,353
for source, 215,086 to 187,681 for program, and 207,260 to 180,930 for AOT.
The typedSlot counter rose from 15 to 89 checked-dispatch steps; these use a
different unit from native opcode attempts and do not show that the hot path
moved into native execution. This is diagnostic evidence for this ARM64
producer, not the GA1 Linux x86_64 target or a P1 acceptance result. P1 remains
**0/1** and overall GA remains **69.23% (18/26)**. [Aggregation and input
manifest](evidence/native-arm64-p1-typed-slot-share-followup-v258-20261109-local/result.json) ·
[Evidence hash](evidence/native-arm64-p1-typed-slot-share-followup-v258-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P1 GA1 semantic-pack source-root recovery

The exact GA1 producer's `CPP-BUILD.json` declares 23 standard-library source
files. All 23 byte hashes match `v1.0.0-ga1:engine/stdlib/std`; the prior
recovered package tree placed sources under `stdlib/std`, while the semantic
pack resolver expects `engine/stdlib/std`. An immutable package snapshot with
the release-tag sources at that path let the exact GA1 binary complete the
Express source process (exit 0) in the emulated container. The retained tier
profile is `vj-component-cost/v5`, which the current checker rejects as an
unsupported schema, so this adds no accepted gate or performance result. P1
remains **0/1** and overall GA remains **69.23% (18/26)**. [Scoped result](evidence/native-x86-p1-ga1-source-auth-reconstruction-20261109-local/result.json) (unavailable) ·
[Acquisition plan](evidence/native-x86-p1-ga1-source-auth-reconstruction-20261109-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-x86-p1-ga1-source-auth-reconstruction-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P2 source/program promotion lifecycle regression suite

The guarded ARM64 macOS Debug `test-component-product` suite passed on the
current worktree (test binary SHA256
`2014de4a2b8b5ea246da0da12fc0f475187c20e0e332efc0e299c4a8a9152af8`). It
exercised checked-feedback promotion through both synchronous and asynchronous
JIT publication, stale-plan retry, old-generation retirement, optimized
dispatch invalidation, checked-result preservation, and the HTTP checked
program re-entry path. This confirms the source/program lifecycle in the
current Debug build; it does not supply ReleaseFast before/after performance,
Node.js ratio, or GA1 Linux x86 evidence. P2 remains **0/1**, follow-up
optimization remains **2/7**, and cumulative GA remains **69.23% (18/26)**.
[Verification](evidence/native-arm64-p2-promotion-component-product-20261109-local/verification.json) (unavailable) ·
[Feedback threshold and optimized gate](../../engine/cpp/include/vj/component_execution_tiers.hpp#L1326) ·
[Dispatch selection](../../engine/cpp/include/vj/component_job_frames.hpp#L4695).

### 2026-11-09 P3 worker trace-coverage root cause

The retained GA1 trace profile shows 46–79 completed trace opcodes across the
worker lanes and 45–61 across migration, while Blog API accounts for most
completed trace work. In `v1.0.0-ga1:vjblog/src/services/publishWorker.vj`,
`runLoop` awaits `runOnce` on each iteration; `runOnce` in turn awaits database
open, execute, and close. The current trace
planner excludes direct calls and boundary/effectful or allocating operations,
so it captures safe regions around scheduler and host-effect boundaries rather
than one trace spanning the async loop. Crossing those boundaries requires
preserving checked async-frame, scheduler, and host-effect ownership. The profile
records only the broad `Handoff` exit code, so it cannot attribute individual
handoff subtypes. This establishes the structural coverage limit, not a
performance gain; P3 remains **0/1** and overall GA remains **69.23% (18/26)**.
[Attribution](evidence/native-x86-direct-ga1-workload-tiers-20261107-local/trace-coverage-attribution-20261109.json) (unavailable) ·
[Trace admission rules](../../engine/cpp/include/vj/component_trace_plan.hpp#L150).

### 2026-11-09 P6 trace-counter serialization regression

The guarded ARM64 macOS Debug `test-component-cost-profile` target passed on
the current worktree. It verifies schema-v34 serialization, keeps unattributed
trace callbacks in process totals, and preserves unmatched completions and
exits as orphan events instead of synthesizing attempts. This confirms the
current counter invariant; it does not authenticate the historical aggregate
that reported zero attempts with 9,940 trace instructions or establish service
fallback/deoptimization coverage. The later exact-producer reconciliation
matched request, unattributed and evicted events across all 12 service profiles,
including deoptimization, fallback, opcode and trace-exit counters; P6 is
**1/1 accepted**. It adds no overall GA gate or performance credit, so GA remains
**69.23% (18/26)** and the fully accepted optimization contracts are P4, P6 and
P7 (**3/7**). [Reconciliation](evidence/native-x86-p6-counter-reconciliation-20261109-local/result.json) ·
[Verification](evidence/native-arm64-p6-counter-serialization-test-20261109-local/verification.json) ·
[Counter implementation](../../engine/cpp/include/vj/component_cost_profile.hpp#L1038) ·
[Regression test](../../engine/cpp/tests/component_cost_profile_test.cpp#L196) (unavailable).

## 2026-11-08 P1 safeRequestId request-input root cause and corrected native x86 diagnostic — v262

The previous x86 ABBA sent no request ID, so `safeRequestId` rejected empty input before the changed scan. Those timing results are invalid for this candidate. The corrected harness sends a unique valid 36-byte ASCII `X-Request-ID`, requires exact response echo, and independently matched all **163,840/163,840** response fingerprints to the supplied inputs. Baseline and candidate snapshots differ only in `httpPolicies.vj`.

The native x86_64 source-lane ABBA used the current ReleaseFast glibc 2.35 producer on a 2-vCPU Linux host. Candidate p50 fell **17.1%** at concurrency 1 (paired 95% CI −0.249 to −0.080 ms) and **18.0%** at concurrency 16 (−2.508 to −0.996 ms). At concurrency 16, p95 fell **38.3%**, throughput rose **23.1%**, and CPU per response fell **24.4%** with paired intervals excluding parity. Concurrency 1 p95, throughput and CPU intervals include parity. This confirms improvement for the exercised application path, not the formal P1 contract; the target is not the GA1 glibc 2.31 artifact, typed-slot native-baseline eligibility remains unproved, and no Node.js comparison ran. P1 remains 0/1; overall GA stays **69.23% (18/26)** and follow-up optimization remains **2/7**. Evidence: [corrected analysis](evidence/native-x86-p1-safe-request-id-input-abba-20261108-local/source-abba-analysis-corrected.json) (unavailable) · [acquisition plan](evidence/native-x86-p1-safe-request-id-input-abba-20261108-local/acquisition-plan.json) (unavailable) · [raw evidence SHA256](evidence/native-x86-p1-safe-request-id-input-abba-20261108-local/evidence-files.sha256.json) (unavailable).


### 2026-11-09 P1 matched GNU 2.31 native x86 diagnostic

The current-source ReleaseFast candidate was rebuilt in an isolated target-specific worktree for `x86_64-linux.5.10...6.19-gnu.2.31`; `readelf` reports no required GLIBC symbol newer than 2.30. On the native x86_64 Linux runner, the exact GA1 binary and candidate each served 180 Express-shaped requests, produced identical hashes for all three responses, and exited successfully. All 261 transferred source/package/binary inputs were hash-verified.

The candidate profile contains 25,506 native instructions, 1,093 native runs, one checked `CALL_HOST` step, no direct native fallbacks, and complete request-event attribution with zero dropped entries. GA1 remains `vj-component-cost/v5` and the candidate is v34; their counter semantics are incompatible, so this does not provide a valid typed-slot/native comparison. This is not the full Blog/database/source-program-AOT correctness gate or an uninstrumented latency comparison. The matched build resolves the previous target ABI mismatch, but it does not qualify candidate source provenance or formal release status. P1 remains **0/1** and overall GA remains **69.23% (18/26)**. Evidence: [diagnostic result](evidence/native-x86-p1-ga1-matched-gnu231-20261109-local/native-host-replay/result.json) (unavailable) · [summary](evidence/native-x86-p1-ga1-matched-gnu231-20261109-local/native-host-replay/summary.md) (unavailable) · [acquisition plan](evidence/native-x86-p1-ga1-matched-gnu231-20261109-local/native-host-replay/acquisition-plan.json) (unavailable) · [raw evidence manifest](evidence/native-x86-p1-ga1-matched-gnu231-20261109-local/native-host-replay/evidence-manifest.json) (unavailable).

### 2026-11-09 P1 exact-target full-service diagnostic

The native x86 ReleaseFast candidate for the GA1 GNU 2.31 triple passed all 12 scoped source/program/AOT profiles (40 Express and 104 Blog responses per lane); canonical responses and all 16 Blog table states matched. The current v34 producer showed only `CALL_HOST` in 15 sampled checked dispatches, so the real-service cohort still yields no safe pure typed-slot promotion candidate. No timing or Node.js comparison was acquired. This closes the target/workload diagnostic gap, not P1 acceptance: P1 remains **0/1**, follow-up optimization **2/7**, and cumulative GA remains **69.23% (18/26)**. See the [result](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/result.json) (unavailable), [summary](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/summary.md) (unavailable), and [evidence manifest](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P2 exact-target optimized-tier execution

The native x86 GNU 2.31 profiles recorded request-attributed optimized-feedback-threshold events of 69/69/45 in source/program/AOT; process totals were 83/83/51, including explicitly unattributed 14/14/6. Request-attributed native-promotion events were 212/203/136 and process totals 265/256/158. All 12 profiles reconciled with zero dropped or incomplete entries. Optimized-tier opcode completions were 75,666/76,989/155,248. This confirms exact-target feedback-threshold activity and execution, not a speedup. Candidate-owner memory-bound acceptance, matched uninstrumented performance and Node.js comparison remain open. P2 remains **0/1**; follow-up optimization **2/7**; cumulative GA **69.23% (18/26)**. See the [result](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/result.json) (unavailable) and [summary](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/summary.md) (unavailable).

The exact GA1 P1 producer probe recovered all 23 standard-library inputs
matching the release build manifest and passed semantic-pack authentication.
The Express source lane emitted 40 completion events, but the checker stopped
on the producer's legacy `vj-component-cost/v5` schema after retaining 39
request records. The raw profile has no typed-slot or checked-dispatch opcode
counters and no native direct-eligibility/rejection opcode entries; Blog,
program and AOT did not run. This confirms that this published producer cannot
supply the per-opcode evidence needed for P1, and is not a correctness pass or
performance result. P1 remains **0/1** and cumulative GA remains **69.23%
(18/26)**. [Probe result](evidence/native-x86-p1-ga1-opcode-counter-probe-20261109-local/result.json) (unavailable) ·
[Analysis](evidence/native-x86-p1-ga1-opcode-counter-probe-20261109-local/analysis.md) (unavailable) ·
[Raw profile](evidence/native-x86-p1-ga1-opcode-counter-probe-20261109-local/run-retry-002/source/express/cost.json) (unavailable).

The exact-target trace profiles record activity across Express, Blog API,
migration and worker, with Blog API dominating. In source/program/AOT,
`authLoginRoutes::verifyAccessToken` records 11,480/11,480/12,456
per-function trace instructions; worker records 10 per lane over 20 attempts
and has one async-resume threshold event. The worker loop is mostly database,
serialization and sleep/await boundaries, so the evidence points to little
pure work available inside the current checked trace regions. This does not
support crossing host-effect or async boundaries, and is not a measured speedup.
P3 remains **0/1** and GA remains **69.23% (18/26)**. [Worker profile](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/raw/service/source/blog/worker/cost.json) (unavailable) ·
[Trace admission rules](../../engine/cpp/include/vj/component_trace_plan.hpp).

The P2 candidate task's active compiler worker stack is now reserved against
the task's 64 MiB candidate budget when the original program's pool has a
different memory owner. The configured stack size and budget charge share one
constant, and the reservation is released with task retirement. The guarded
ARM64 macOS Debug component-product suite passed, including source/program
promotion and stack-reservation lifetime coverage. This does not account for
allocator metadata or establish a complete total-process bound, performance
gain, or Node.js comparison. P2 remains **0/1** and overall GA remains
**69.23% (18/26)**. The guarded ARM64 macOS ReleaseFast component-product suite also passed, establishing configuration-specific regression coverage but no performance or total-memory acceptance. [Debug evidence](evidence/native-arm64-p2-candidate-worker-stack-budget-20261109-local/result.json) (unavailable) · [ReleaseFast verification](evidence/native-arm64-p2-candidate-worker-stack-budget-20261109-local/releasefast-verification.json) (unavailable).

### 2026-11-09 P1 typed-slot/native operation-count disposition

Aggregation of the 12 native x86 GNU 2.31 v34 full-service profiles found five checked-dispatch steps in each source/program/AOT lane; all are opcode 13 (`CALL_HOST`). Native opcode completions were 194,639 / 192,272 / 186,335, giving same-producer checked-dispatch-to-native-completion count ratios of 0.002569% / 0.002600% / 0.002683%. Native direct fallbacks were zero. Handoffs were 847 `Terminator` and five `HostDeferred` per lane; the remaining checked work is at the host-effect boundary, not an identified pure opcode eligible for native expansion. No eligibility change is justified by this workload. These are operation-count ratios within v34, not comparable to GA1 v5 counters and not before/after performance results. P1 remains 0/1; cumulative GA remains 69.23% (18/26). [Analysis](evidence/native-x86-p1-v34-typed-slot-native-counts-20261109-local/analysis.json) (unavailable) · [Acquisition](evidence/native-x86-p1-v34-typed-slot-native-counts-20261109-local/acquisition-plan.json) (unavailable) · [Raw full-service evidence](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P2 candidate cancellation ownership regression

`CandidateWork` no longer stores `std::stop_source`, which created an
unaccounted libc++ stop-state allocation outside the candidate quota. Candidate
preparation now reads the task owner's atomic cancellation state through a
non-owning view; ordinary callers retain `std::stop_token` support. The guarded
ARM64 macOS ReleaseFast component-product suite passed on producer
`db76d3ab…67867968` (test binary `a716e0c4…fb3d5227`). This is scoped
correctness evidence only: the full candidate-memory bound and equivalent
performance comparison remain open. P2 remains **0/1**, and cumulative GA
remains **69.23% (18/26)**. [Result](evidence/native-arm64-p2-candidate-cancellation-releasefast-20261109-local/result.json) (unavailable) ·
[Acquisition](evidence/native-arm64-p2-candidate-cancellation-releasefast-20261109-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-p2-candidate-cancellation-releasefast-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P2 deferred-body trace allocation accounting

Candidate materialization formats per-function deferred-body trace labels.
Those labels previously used default-allocator `std::string` and
`std::to_string` temporaries. They now use the candidate allocator, with
function IDs formatted into a fixed stack buffer; emitted phase labels retain
their prior text and order. The guarded ARM64 macOS ReleaseFast
component-product suite passed on producer
`85e5a7bd…8f4550e23` (test binary `7706a60f…3065086c`). This closes one
identified temporary allocation path, not the complete candidate-memory
bound or P2 performance acceptance. P2 remains **0/1**, and cumulative GA
remains **69.23% (18/26)**. [Result](evidence/native-arm64-p2-deferred-trace-accounting-releasefast-20261109-local/result.json) (unavailable) ·
[Acquisition](evidence/native-arm64-p2-deferred-trace-accounting-releasefast-20261109-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-p2-deferred-trace-accounting-releasefast-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P2 static candidate profile labels

The optional candidate-build profiler previously assembled four fixed
freeze/restore phase labels through `std::string`; these labels exceed
libc++'s inline string capacity. The callbacks now select the corresponding
static literal, preserving phase spelling, order, and measured duration. The
guarded ARM64 macOS ReleaseFast component-product suite passed on producer
`55b4eda5…067fad27` (test binary `5e6a2cdc…c7cfece`). This closes one profiled
candidate temporary allocation source only. It does not establish the full
candidate-memory bound or performance acceptance. P2 remains **0/1**, and
cumulative GA remains **69.23% (18/26)**. [Result](evidence/native-arm64-p2-static-profile-labels-releasefast-20261109-local/result.json) (unavailable) ·
[Acquisition](evidence/native-arm64-p2-static-profile-labels-releasefast-20261109-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-p2-static-profile-labels-releasefast-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P2 candidate profile allocation closure

Candidate-build profiling no longer constructs temporary `std::string`
objects to rewrite restore phase names, format the function count, or format
each linked function owner label. These labels use exact static phase names
and bounded stack formatting; the deferred-body trace labels use candidate
memory. Event bytes, order, decimal values, and lowercase owner digest format
are preserved. The guarded ARM64 macOS ReleaseFast component-product suite
passed on producer `f3c94c96…7c2511e40` (test binary
`065249ac…f9b1ab9`). This closes identified profiling and trace-label
temporaries only. Full candidate-memory and performance acceptance remain
open; P2 remains **0/1**, and cumulative GA remains **69.23% (18/26)**.
[Result](evidence/native-arm64-p2-candidate-profile-labels-releasefast-20261109-local/result.json) (unavailable) ·
[Acquisition](evidence/native-arm64-p2-candidate-profile-labels-releasefast-20261109-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-p2-candidate-profile-labels-releasefast-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P2 native x86 readiness atomic ABBA

The matched x86_64 GNU 2.31 ReleaseFast control/candidate ABBA completed with
491,520 validated responses across source/program/AOT and four counterbalanced
blocks. All 15 lane/round groups passed response and database parity; all four
receipts passed and no server required forced shutdown. The candidate/control
p95 ratios were 0.986 (95% CI 0.928–1.045) for source, 1.323 (0.896–1.749)
for program, and 1.237 (0.773–1.701) for AOT. These intervals include parity;
program and AOT are too wide to establish an effect. This closes the native-x86
matched-response replay, not the P2 performance gate. Candidate memory bounds
and the equivalent Node.js comparison remain open. P2 remains **0/1** and
overall GA remains **69.23% (18/26)**. [Comparison](evidence/native-x86-p2-readiness-atomic-abba-20261109-local/comparison.json) (unavailable) ·
[Acquisition](evidence/native-x86-p2-readiness-atomic-abba-20261109-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-x86-p2-readiness-atomic-abba-20261109-local/evidence-files.sha256.json) (unavailable).

The raw post-warmup rounds contain six p95 samples at or above 20 ms among 60
(source/program/AOT: 0/2/4), split across both baseline and candidate blocks.
Observed host busy stayed around 75–80%; process CPU deltas expose one external
`xray-linux-amd6` CPU-second in one elevated round and no external CPU-seconds
in the other five at one-second accounting granularity. This does not identify
the cause of the tail spikes, so no runtime change or sample exclusion is
justified. The same acquisition explicitly contains no Node.js cohort. See the
[tail-spike attribution](evidence/native-x86-p2-readiness-atomic-abba-20261109-local/tail-outlier-attribution.json) (unavailable).

### 2026-11-09 P5 catalogue-dedup startup replay

The prior ARM64 host preflight rejected a 10-logical-CPU machine whenever
visible background work exceeded one absolute core, even when utilization was
low relative to capacity and load was falling. A new acquisition uses a
capacity-normalized ceiling of 25% while preserving the stable-load and clear
thermal-status checks. On the admitted host, 10 baseline and 10 candidate
source-execution launches completed after excluded warmups. Normalized startup
output and the project database-state summaries matched; all 22 databases
passed integrity checks. Candidate/control process-startup ratio was 0.994
(95% CI 0.985–1.003), so this cohort does not establish an improvement. OS file
cache control and the Node.js comparison remain outstanding; P5 is not accepted
and cumulative GA remains **69.23% (18/26)**. [Result](evidence/native-arm64-p5-catalogue-dedup-replay-20261109-local/replay-03/result.json) (unavailable) ·
[Acquisition](evidence/native-arm64-p5-catalogue-dedup-replay-20261109-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-p5-catalogue-dedup-replay-20261109-local/evidence-files.sha256.json) (unavailable).


### 2026-11-09 P7 current ARM64 shared-environment contract

The current ARM64 ReleaseFast producer initially rejected even `std.io` source
execution because its installed `stdlib/stdlib.vjp` and `.vjsi` came from a
different producer. The install owner rebuilt both packages with the exact
consuming executable. The full shared-environment checker then passed Python,
Node.js, C++ and VJ loading; Express-shaped HTTP; VJ Blog migration/API; worker
source/program/AOT; precedence, malformed-input diagnostics and secret
redaction. P7 is accepted for this scoped producer, raising follow-up contracts
to **3/7**. This does not add an overall GA gate; cumulative coverage remains
**69.23% (18/26)**, and other targets remain unqualified. [Result](evidence/native-arm64-shared-env-current-20261109-local/result.json) (unavailable) ·
[Acquisition](evidence/native-arm64-shared-env-current-20261109-local/acquisition-plan.json) (unavailable) ·
[Package rebuild](evidence/native-arm64-shared-env-current-20261109-local/package-rebuild-result.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-shared-env-current-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 GA1 Blog author assertion contract mismatch

The exact GA1 source/program/AOT correctness replay resolved the semantic-pack
source-root issue and passed Express, then stopped at Blog API request 20. The
response predicate passed (HTTP 201 with a numeric post ID), but the checker
expected the authenticated editor ID 9001 as `posts.author_id`; the retained
diagnostic query observed admin ID 1. The application route is byte-identical
to `v1.0.0-ga1` and explicitly selects the admin user as author for created
posts. The failure therefore identifies a mismatch between the current checker
contract and the tagged application behavior, not a VJ runtime failure. No
checker or product code was changed, no performance was measured, and no GA
gate credit is added. Overall GA remains **69.23% (18/26)**; follow-up
optimization contracts remain **3/7**. [Diagnosis](evidence/native-x86-ga1-current-workload-correctness-20261109-local/diagnosis.json) (unavailable) ·
[Acquisition](evidence/native-x86-ga1-current-workload-correctness-20261109-local/acquisition-plan.json) (unavailable).

### 2026-11-09 P1 cross-version typed-slot counter boundary

The retained exact-GA1 v5 replay reports typed-slot counts of 342,345 in
source, 342,345 in program, and 288,314 in AOT for its owner-corrected
historical workload snapshot. The current native x86 GNU 2.31 v34 cohort
reports five validated-opcode dispatches per lane, all `CALL_HOST`, with no
native direct fallbacks. These counters have different units and the workload
identities differ, so no typed-slot reduction ratio is valid. The v34 sample
contains no pure checked hotspot that justifies widening native eligibility;
P1 remains **0/1** and cumulative GA remains **69.23% (18/26)**. [Unit
boundary analysis](evidence/native-x86-p1-v34-typed-slot-native-counts-20261109-local/typed-slot-unit-boundary.json) ·
[GA1 v5 source](evidence/current-ga1-correctness-replay-20261103-local/ga-owner-corrected-v5-tiers-20261103/summary.json) (unavailable) ·
[v34 profile analysis](evidence/native-x86-p1-v34-typed-slot-native-counts-20261109-local/analysis.json) (unavailable).

### 2026-11-10 P1 GA1 source-bound full-service replay

The exact GA1 producer and retained native-x86 GNU 2.31 v34 candidate both
passed source, program, and AOT service lanes against the same frozen GA1 Blog
source and standard library. Each completed 40 Express and 104 Blog API
responses per lane; 426 common validated response records had identical
canonical bodies and statuses, and all 16 Blog table summaries matched.
The checker now accepts GA1's historical author behavior only when the
recorded GA1 route SHA matches; its default current-source contract remains
unchanged. This removes the source/runtime mismatch from the correctness
diagnostic, but supplies no timing, Node.js comparison, or performance claim.
GA1 v5 and candidate v34 counter units remain incomparable. P1 remains
**0/1**, follow-up optimization **3/7**, and cumulative GA **69.23% (18/26)**.
[Result](evidence/native-x86-p1-ga1-source-bound-service-20261110-local/result.json) (unavailable) ·
[Acquisition](evidence/native-x86-p1-ga1-source-bound-service-20261110-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-x86-p1-ga1-source-bound-service-20261110-local/evidence-files.sha256.json) (unavailable).

### 2026-11-10 P1 native x86 request-ID performance screen

The native x86 GNU 2.31 source-lane ABBA compared the exact GA1 producer with
the v34 candidate on the frozen GA1 Blog source, GA1 stdlib and 16-table seed,
using the 36-byte valid request-ID path. Eight ABBA blocks completed with
65,536 validated responses. Candidate/GA1 paired ratios were throughput
**1.938x (95% CI 1.679–2.237)**, request p95 **0.605x (0.376–0.975)**, and
server CPU per validated response **0.527x (0.435–0.638)**. The screening
intervals exclude parity. Candidate peak RSS was **1.71x** GA1.

This remains P1 screening rather than acceptance: the v34 package differs from
the current checkout in 18 C++ files, and the Node.js lane was unavailable.
P1 remains **0/1**, follow-up optimization **3/7**, and cumulative GA
**69.23% (18/26)**. Next qualification requires a current-worktree producer
and the remaining P1 comparison. [Summary](evidence/native-x86-p1-ga1-safe-request-id-abba-20261110-local/summary.md) (unavailable) ·
[Analysis](evidence/native-x86-p1-ga1-safe-request-id-abba-20261110-local/analysis.json) (unavailable) ·
[Acquisition](evidence/native-x86-p1-ga1-safe-request-id-abba-20261110-local/acquisition-plan.json) (unavailable) ·
[Raw evidence manifest](evidence/native-x86-p1-ga1-safe-request-id-abba-20261110-local/evidence-files.sha256.json) (unavailable).

### 2026-11-10 P1 exact-current-producer Node.js cohort

The exact current-worktree x86_64 GNU 2.31 ReleaseFast producer beat Node v24.14.1 in all source, checked-program and AOT public-read lanes. Across ten rounds per lane and 327,680 independently replay-validated responses, throughput ratios were **1.668x / 1.587x / 1.646x**; p95 latency ratios were **0.464x / 0.526x / 0.470x**; and conservative tick-adjusted CPU/response ratios were **0.558x / 0.590x / 0.571x**, with 95% intervals favoring VJ. This is a current-producer Node screen, not matched before/after tier evidence or total candidate memory acceptance. P1 remains **0/1**, follow-up optimization **3/7**, and cumulative GA remains **18/26 (69.23%)**. See the [cohort summary](evidence/native-x86-p1-current-candidate-node-equivalent-cohort-20261110-local/summary.md) (unavailable), [analysis](evidence/native-x86-p1-current-candidate-node-equivalent-cohort-20261110-local/analysis.json) (unavailable), [acquisition plan](evidence/native-x86-p1-current-candidate-node-equivalent-cohort-20261110-local/acquisition-plan.json) (unavailable), and [evidence manifest](evidence/native-x86-p1-current-candidate-node-equivalent-cohort-20261110-local/evidence-files.sha256.json) (unavailable).

### 2026-11-10 P1 native x86 JIT failure root cause

The missing native baseline came from the producer build host. The failing no-LLVM x86_64 GNU 2.31 artifact (`7a51c91f…8e9676`) was cross-built on ARM64 macOS without an explicit target C++ compiler. `build/runtime.zig` selects the direct x86 emitter for no-LLVM builds on a Linux x86_64 build host or with `VJ_DIRECT_CXX_COMPILER`; otherwise, when LLVM is also unavailable, a Linux target links `component_baseline_unavailable.cpp`. The retained artifact contains that fallback's baseline and optimized-unavailable messages. Native Linux/amd64 producer `225abc6e…c0cf03b` selects the direct emitter and passed the same 180-request GA1 response replay, with 19 JIT publications and no failed-JIT phases. This fixes the producer-path root cause; it is not an optimization result. Counter units remain incomparable, so P1 stays **0/1** and GA stays **18/26 (69.23%)** with no gate credit. Follow-up optimization remains **3/7**. [Root-cause summary](evidence/native-x86-p1-jit-failure-root-cause-20261110-local/root-cause-summary.json) (unavailable) · [Source/build and replay evidence](evidence/native-x86-p1-jit-failure-root-cause-20261110-local/acquisition-plan.json) (unavailable) · [Replay output manifest](evidence/native-x86-p1-jit-failure-root-cause-20261110-local/raw/diagnostic-replay-20261110/root-cause-output-manifest.json) (unavailable).

### 2026-11-10 P1 common-unit tier-work comparison

The matched 180-request GA1 replay established a common execution-budget unit across the two profile schemas: GA1 `checkedInstructions` and candidate `checkedLoopSteps` both count one checked-loop quantum, including terminators; both `nativeInstructions` counters record consumed native execution budget. GA1 recorded **33,809 checked / 4,465 native** units (7.572:1). Exact producer `225abc6e…c0cf03b` recorded **183 checked / 25,546 native** units (0.00716:1), with identical route response hashes, no checked-native-call fallback and no deoptimization. The checked share declined from **88.33% to 0.71%**; combined budget units declined **32.78%**. This is tier-work evidence from a diagnostic replay, not an uninstrumented timing result. P1 remains **0/1** until exact-producer independent performance and remaining acceptance gates pass; cumulative GA remains **18/26 (69.23%)**. [Quantified comparison](evidence/native-x86-p1-jit-failure-root-cause-20261110-local/root-cause-summary.json) (unavailable) · [Profiles](evidence/native-x86-p1-jit-failure-root-cause-20261110-local/raw/diagnostic-replay-20261110/root-cause-output-manifest.json) (unavailable).

### 2026-11-10 P2 ARM64 ReleaseFast block-paired workload

The current ARM64 ReleaseFast candidate and same-source mutex-polling control
completed eight counterbalanced ABBA/BAAB blocks on the public-read workload.
All 1,310,720 responses passed body, header, and shutdown validation; all 20
lane-round response signatures matched across blocks. Statistics use four
adjacent block pairs, with each block mean aggregating five rounds. Program
p50 was 0.981x control (95% block-paired interval 0.971–0.992), while program
p95 was 0.946x (0.847–1.044); source and AOT p95 intervals also cross 1.0.
The block-9 control tail-latency spike is retained. This is a modest median
improvement signal, not evidence of a stable tail-latency gain or P2
performance acceptance. P2 remains **0/1**, follow-up optimization remains
**3/7**, and cumulative GA remains **18/26 (69.23%)**. [Comparison](evidence/native-arm64-p2-currentproducer-releasefast-abba-20261110-local/comparison.json) (unavailable) ·
[Acquisition](evidence/native-arm64-p2-currentproducer-releasefast-abba-20261110-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-p2-currentproducer-releasefast-abba-20261110-local/evidence-manifest.json) (unavailable).

### 2026-11-10 P2 ARM64 ReleaseFast extended block-paired workload

Eight additional counterbalanced ARM64 blocks were appended to the prior
same-producer comparison. Across all 16 blocks, **2,621,440 responses** passed
independent replay and all 20 lane-round response signatures matched. Eight
paired block estimates per lane narrow the interval: program p50 is **0.990x**
control (95% CI **0.981–0.999**), while source and AOT p50 are also about 1%
lower. Tail latency remains inconclusive: program p95 is **0.981x**
(**0.929–1.034**); source and AOT p95 intervals also cross parity. Throughput
intervals cross parity in the VJ lanes. This confirms a small median signal,
not a stable tail-latency or throughput gain. P2 remains **0/1**, follow-up
optimization remains **4/7**, and cumulative GA remains **18/26 (69.23%)**.
No x86 performance comparison is used. [Combined comparison](evidence/native-arm64-p2-currentproducer-releasefast-abba-extended-20261110-local/comparison.json) (unavailable) ·
[Acquisition](evidence/native-arm64-p2-currentproducer-releasefast-abba-extended-20261110-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-p2-currentproducer-releasefast-abba-extended-20261110-local/evidence-manifest.json) (unavailable).


### 2026-11-10 ARM64 source/program optimized-tier attribution

A bounded 120-request correctness acquisition retained all 244 request events per
VJ lane and complete async JIT ticket attribution for the exact ARM64 ReleaseFast
candidate and same-source control. Source and program both executed optimized-tier
instructions on both producers; the candidate recorded 40,574 source and 39,031
program optimized opcode attempts. All 480 responses per producer replayed, the
normalized application responses matched across source/program/AOT/Node-equivalent,
and all eight final database archives were byte-identical with stable row counts.
This is instrumented tier/correctness evidence, not a timing comparison or promotion
benefit result. P2 remains **0/1**, follow-up optimization remains **4/7**, and
cumulative GA remains **18/26 (69.23%)** with no credit. x86 is correctness/resource
evidence only. [Summary](evidence/native-arm64-source-program-promotion-tier-profile-bounded-20261110-local/tier_profile_summary.json) (unavailable) ·
[Acquisition plan](evidence/native-arm64-source-program-promotion-tier-profile-bounded-20261110-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-source-program-promotion-tier-profile-bounded-20261110-local/evidence-manifest.json) (unavailable).


### 2026-11-10 P1 ARM64 typed-slot boundary attribution

On the current ARM64 ReleaseFast public-read profile, each source/program/AOT
lane recorded three checked dispatches. All three are `CALL_HOST` and exit with
`HostDeferred`: `std.http.HttpServe`, `std.crypto.CryptoLoadSigningKey`, and
`std.crypto.CryptoLoadVerificationKey`. Candidate checked/native-completed-op
event ratios are **0.0014691%** source, **0.0014812%** program, and **0.0015058%**
AOT; these are dynamic instruction-event ratios, not time shares. This workload
has no safe pure-op baseline expansion target. P1 remains **0/1**; no GA credit.
x86 remains correctness/resource-only. [Attribution](evidence/native-arm64-source-program-promotion-tier-profile-bounded-20261110-local/tier_profile_summary.json) (unavailable).

### 2026-11-10 P1 ARM64 cross-workload checked-dispatch follow-up

The exact current ARM64 ReleaseFast producer completed twelve instrumented
Express, Blog API, migration and worker profiles across source/program/AOT;
432 responses and database-state parity passed. The evidence manifest was
verified for the retained profile and attribution files. Checked-dispatch
counts were 13/5/5 by lane. Source Express contributed nine: five
`LOAD_LOCAL`, one `STORE_LOCAL`, one `FUNCTION_ID`, one `CALL_DIRECT` and one
`CALL_HOST`. The eight non-host dispatches occurred in one callback checked
attempt; that callback also recorded 312 native opcode commits. Program and
AOT checks were all `CALL_HOST`; migration and worker had none. This identifies
a small checked callback-entry path, not a measured hot-path opportunity or
performance gain. P1 remains **0/1** and no GA credit is added. [Attribution](evidence/native-arm64-p3-currentproducer-function-timing-20261110-local/trace-attribution-summary.json) (unavailable) ·
[Acquisition and identities](evidence/native-arm64-p3-currentproducer-function-timing-20261110-local/acquisition-plan.json) (unavailable) ·
[Verified profile manifest](evidence/native-arm64-p3-currentproducer-function-timing-20261110-local/evidence-manifest.json) (unavailable).

### 2026-11-10 ARM64 promotion invalidation correctness

The current ARM64 ReleaseFast producer passed all seven expected source,
program, and AOT outputs. Source/program/AOT v1 published optimized code;
after changing an imported dependency, source v2 and rebuilt AOT v2 returned
`BAD`, while the serialized v1 program and AOT continued returning `ONE`.
This confirms scoped generation invalidation and artifact immutability for this
workload. It is correctness and tier-lifecycle evidence only: no timing,
typed-slot attribution, or P2 acceptance. P2 remains **0/1**, follow-up
optimization remains **4/7**, and cumulative GA remains **18/26 (69.23%)**.
[Acquisition plan](evidence/native-arm64-promotion-invalidation-currentproducer-20261110-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-promotion-invalidation-currentproducer-20261110-local/evidence-manifest.json) (unavailable).

### 2026-11-10 P3 current ARM64 producer trace attribution

The exact current ARM64 ReleaseFast producer passed 12 source/program/AOT
function profiles and 432 validated responses; response and database parity
passed. The largest trace is in `authLoginRoutes::verifyAccessToken`, which
combines base64url decoding, JSON parsing, signature verification and claim
checks. `httpPolicies::applyApiPolicies` has more exclusive CPU but crosses
request policy, routing and rate-limit boundaries. No isolated safe trace
candidate is established, so no runtime change was made. P3 remains **0/1**,
follow-up optimization **4/7**, and cumulative GA **18/26 (69.23%)**. [Attribution](evidence/native-arm64-p3-currentproducer-function-timing-20261110-local/trace-attribution-summary.json) (unavailable) ·
[Acquisition plan](evidence/native-arm64-p3-currentproducer-function-timing-20261110-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-p3-currentproducer-function-timing-20261110-local/evidence-manifest.json) (unavailable).

### 2026-11-10 ARM64 P2 p95 sensitivity

Across the eight paired blocks, source/program/AOT p95 ratio medians are
0.995 / 0.990 / 0.990, with median absolute deviations of 0.008 / 0.009 /
0.008. All three lanes have their lowest p95 ratio in the same baseline-control/
candidate pair; observed host busy time is 43.80% in the control block and
39.68% in the candidate block. The shared pair makes host/order influence
plausible but does not prove causation. No block was excluded and no stable
p95 improvement is claimed. P2 remains 0/1.
[Sensitivity](evidence/native-arm64-p2-currentproducer-releasefast-abba-extended-20261110-local/p95-jitter-sensitivity.json) (unavailable).

### 2026-11-10 ARM64 current-source versus GA1 performance

The current-source ARM64 ReleaseFast producer `cd9b9cf1…628b0691` was
compared with the v1.0.0-ga1 ARM64 ReleaseFast producer
`46f16626…7e7e3a7f` on the same GA1 public-read workload. All sixteen
counterbalanced blocks and eight paired estimates completed; 2,621,440
responses passed independent replay and cross-block response parity. Source,
program and AOT p95 ratios were **0.531** (95% CI 0.439–0.622), **0.556**
(0.493–0.619) and **0.639** (0.552–0.726); throughput ratios were **1.506**,
**1.492** and **1.272**, with intervals excluding parity in all three lanes.
The Node-equivalent control intervals cross parity. This is a scoped current-
source versus GA1 timing comparison, not P1/P2 acceptance or a release gate;
those remain open, and cumulative GA remains **18/26 (69.23%)**. A separate
candidate with a frozen-capture type mismatch was excluded from performance
acceptance. [Comparison](evidence/native-arm64-ga1-cd9-releasefast-abba-20261110-local/comparison.json) (unavailable) ·
[Acquisition plan](evidence/native-arm64-ga1-cd9-releasefast-abba-20261110-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-ga1-cd9-releasefast-abba-20261110-local/evidence-files.sha256.json) (unavailable).

### 2026-11-11 ARM64 GA1 public-search route performance diagnostic

A separate 16-block ARM64 ReleaseFast comparison exercised the fixed unauthenticated
`GET /api/search?q=Quoted` route against the GA1 producer and the current candidate.
All 2,621,440 measured responses passed body/header validation and independent replay;
fixture database state was unchanged across each lane-round. Eight adjacent producer
pairs used alternating order and five rounds per block. Relative to GA1, source/program/AOT
p50 ratios were **0.664** (95% CI 0.658–0.670), **0.650** (0.644–0.656), and **0.875**
(0.857–0.894); p95 ratios were **0.727** (0.618–0.856), **0.677** (0.631–0.726), and
**0.843** (0.800–0.888). Throughput ratios were **1.533**, **1.577**, and **1.191**,
with paired intervals excluding parity. The tradeoff is worse source p99 (**1.191**,
1.027–1.382) and AOT p99 (**1.371**, 1.220–1.541); program p99 is inconclusive
(**1.092**, 0.994–1.199). The Node-equivalent control intervals include parity. Same-candidate-block
VJ/Node p95 ratios were **0.645** (95% CI 0.532–0.782) source, **0.606**
(0.481–0.762) program, and **0.603** (0.513–0.708) AOT; throughput ratios
were **1.467** (95% CI 1.371–1.569), **1.481** (1.365–1.606), and **1.472**
(1.366–1.587), with intervals excluding parity.
VJ beats Node on this route, although candidate source/AOT p99 regress against
GA1. This route-specific timing does not establish the typed checked native-op attribution
required for P1 and is not the x86 performance result; x86 remains correctness-only.
P1 remains **0/1** and cumulative GA remains **18/26 (69.23%)**. [Comparison](evidence/native-arm64-p1-public-search-abba-20261111-local/comparison.json) (unavailable) ·
[Acquisition plan](evidence/native-arm64-p1-public-search-abba-20261111-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-p1-public-search-abba-20261111-local/evidence-manifest.json) (unavailable).

### 2026-11-11 ARM64 public-search p99 sensitivity

The eight paired VJ p99 ratios were normalized by the same-pair Node-equivalent
p99 ratio. The adjusted source/program/AOT ratios are **1.077** (95% CI
0.860–1.348), **0.987** (0.736–1.323), and **1.240** (0.884–1.739); all
intervals cross parity. This observational sensitivity check shows the raw
source/AOT p99 regressions are not robust to the producer-independent control,
but does not prove host load caused them because Node and VJ may respond
differently to contention. No runtime change is justified by this result. P1
and P2 remain open; cumulative GA remains **18/26 (69.23%)**. [Analysis](evidence/native-arm64-p1-public-search-p99-node-sensitivity-20261111-local/analysis.json) (unavailable) ·
[Plan and source identity](evidence/native-arm64-p1-public-search-p99-node-sensitivity-20261111-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-p1-public-search-p99-node-sensitivity-20261111-local/evidence-manifest.json) (unavailable).

### 2026-11-11 ARM64 exact-producer complete VJ correctness prerequisite

The exact `aec27ac057902492edfe4d5004844c60b0ec13e8689fcc132dbffaab0ef4ace6` ARM64 ReleaseFast producer passed the complete VJ-only prerequisite on 2026-11-11. Source, program and AOT each validated 40 Express and 136 Blog responses; all 75 Blog cases across 42 routes matched; worker (18 cases), HTTP drain (9 cases), computation cancellation, cleanup, host-effect failure, package invalidation/cycle rejection and provider invalidation passed. Acquisition receipts revalidated against the frozen checker inputs, and the 370,335,574-byte generation remained below its 640-MiB cap. The formal report is [the complete-correctness gate](evidence/native-arm64-complete-prereq-aec27-final-20261111-local/complete-correctness-gate.json) (unavailable); this VJ prerequisite is separate from the three still-open cross-runtime scopes in the full replacement gate.

This resolves the exact-candidate correctness prerequisite but does not close P1. The matched public-read ARM64 ABBA measured source/program p50 ratios of 0.852/0.843 and p95 ratios of 0.599/0.594, while AOT p50/p99 regressed to 1.023/1.159. The matched tier profile's five remaining checked dispatches are all `CALL_HOST`, so it does not identify a safe pure checked operation or attribute the end-to-end gains to the native-baseline change. P1 remains **0/1**, follow-up checkpoints **20/35 (57.14%)**, accepted optimization contracts **3/7**, and canonical GA **18/26 (69.23%)**. x86 performance remains excluded. Next measurable target remains P2's combined bounded-memory and equivalent ReleaseFast performance acceptance. [Gate report](evidence/native-arm64-complete-prereq-aec27-final-20261111-local/complete-correctness-gate.json) (unavailable) · [Matched counters](evidence/native-arm64-p1-aec27-service-function-profile-20261111-local/matched-counter-comparison.json) (unavailable) · [ABBA comparison](evidence/native-arm64-p1-aec-vs-ga1-abba-20261111-local/comparison.json) (unavailable).

The latest scoped optimization update (2026-11-11) verifies follow-up checkpoint **2.5**, moving the fixed follow-up inventory to **21/35 (60.00%)**. Exact v42 ARM64 ReleaseFast source/program/AOT results and database effects passed across Express, Blog API, migration and worker. A matched public-read ABBA passed response replay and parity for 2,621,440 responses; source/program p95 improved against GA1 with paired 95% intervals excluding parity, while AOT p50/p99 regressed. This is not a full P1/P2 or GA gate: accepted optimization contracts remain **3/7**, P1 **0/1**, P2 **0/1**, and cumulative GA remains **18/26 (69.23%)**. [Checkpoint ledger](vj-ga-followup-granular-checkpoints-2026-11-03.md) · [ABBA comparison](evidence/native-arm64-p1-aec-v42-stale-source-retry-abba-20261111-local/comparison.json) (unavailable).

### 2026-11-12 ARM64 P2 cancellation and drain module

The exact ARM64 ReleaseFast producer `ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456` passed nine independently selectable cancellation/drain modules: source, checked-program and AOT each passed cancellation, aborted-drain and completed-drain. Each module has its own acquisition plan, source identities, process directory, result and receipt; the nine modules validated 42 responses and complete request-tier attribution. This detects continued work after cancellation, incorrect active shutdown draining, lane divergence and missing request attribution; it does not measure performance or run Node. The producer manifest is not formally release-accepted and lacks accepted source provenance, so P2 remains **0/1** and no canonical GA gate closes. Official counts remain accepted optimization contracts **3/7**, follow-up checkpoints **21/35 (60.00%)**, and cumulative GA **18/26 (69.23%)**; x86 remains correctness-only. [Module index](evidence/native-arm64-p2-cancel-modules-ad174-20261112-local.json) · [Prior full matrix](evidence/native-arm64-p2-http-cancel-ad174-20261112-local/acceptance.json) (unavailable).

### 2026-11-12 VJBlog GA module port isolation

The 41-module VJBlog GA acceptance suite now holds cross-process TCP port leases for each module that starts a listener. This fixes the probe-close-start race that could assign one port to two concurrently invoked modules. The targeted runner unit tests passed, then `make check-vjblog-ga` reran the 14 modules whose port or runner contract changed and reused 27 still-current receipts. All **41/41** modules are accepted for ARM64 ReleaseFast producer `ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456`. Each changed module contributed one `+1`; the other 27 were not rerun. This is VJBlog module progress only: canonical GA remains **18/26 (69.23%)**, P1 and P2 remain open. [Module isolation contract](vjblog-ga-modular-acceptance.md) · [Runner tests](../../tests/unit/test_ga_module_runner.py).

### 2026-11-12 ARM64 warmed-request JIT lane modules

The warmed-request acquisition now selects exactly one lane per invocation.
Source and checked-program each ran in a separate process and evidence root,
with their own input identity, byte budget, completion state and retained
request/trace records. Both modules passed for ARM64 ReleaseFast producer
`ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456`; the
read-only replay also passed for these two lanes plus the existing nine
cancellation/drain scenario modules. This establishes request-bound JIT work
before abort for both lanes: two independent module increments, **2/2**. Each
lane now has an acquisition-owned receipt
under the shared evidence root, and both receipts replay successfully. It is a
correctness prerequisite only: P2 remains
**0/1**, canonical GA remains **18/26 (69.23%)**, and x86 remains
correctness-only. [Source module](evidence/native-arm64-p2-warmed-modules-ad174-20261112-local/computation-warmed-jit-source/result.json) ·
[Source receipt](evidence/native-arm64-p2-warmed-modules-ad174-20261112-local/.receipts/computation-warmed-jit-source/receipt.json) ·
[Program module](evidence/native-arm64-p2-warmed-modules-ad174-20261112-local/computation-warmed-jit-program/result.json) ·
[Program receipt](evidence/native-arm64-p2-warmed-modules-ad174-20261112-local/.receipts/computation-warmed-jit-program/receipt.json) ·
[Nine-scenario cancellation matrix](evidence/native-arm64-p2-http-cancel-ad174-20261112-local/acceptance.json) (unavailable).


### 2026-11-12 ARM64 ad174 versus exact-target GA1 service ABBA

The current ARM64 ReleaseFast producer `ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456` was compared with exact-target GA1 producer `cb35a6e7076372c74008e8e1f41355e23f27bb04587a6a8ba51908a97b091bd8` on the same frozen v246 public-read package, fixture, and aarch64-macos.27.2.1 ReleaseFast target. Sixteen isolated counterbalanced blocks passed response validation and independent replay, totaling 2,621,440 validated responses. Source and checked-program p95 ratios were 0.5649 and 0.5596; their p50/p99 and throughput intervals also favored the candidate. AOT p95 was 0.6552 and throughput 1.1894, while p50 was 1.0160 and p99 was 1.1159; these intervals exclude parity and are retained as regressions.

Post-hoc route attribution localizes the AOT p99 tail to `/api/posts` (1.7599 ratio; 95% CI 1.7197–1.8011) and `/api/metadata` (1.7195; 1.6851–1.7546), despite faster route p95. Those handlers are unchanged in the shared v246 package: the posts route performs a paginated window-count query and serializes the page; metadata runs settings subqueries and serializes the result. The evidence identifies workload trigger paths, not the internal runtime function responsible; per-function elapsed-time attribution remains the next diagnostic. This broad producer comparison does not isolate the typed-slot change, so P1 remains 0/1. Canonical GA remains 18/26 (69.23%); no release gate was closed. x86 remains correctness-only. [Result](evidence/native-arm64-p1-ad174-ga1-same-target-abba-20261112-local/result.json) (unavailable) · [Comparison](evidence/native-arm64-p1-ad174-ga1-same-target-abba-20261112-local/comparison.json) (unavailable) · [AOT route analysis](evidence/native-arm64-p1-ad174-ga1-same-target-abba-20261112-local/aot-tail-by-path.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-ad174-ga1-same-target-abba-20261112-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p1-ad174-ga1-same-target-abba-20261112-local/evidence-files.sha256.json) (unavailable).

### 2026-11-12 GA module dependency receipt invalidation

The VJBlog module runner now includes prerequisite fingerprints transitively in
dependent module identities and refuses to count or reuse a dependent receipt
while any prerequisite receipt is stale or missing. The previous ordering could
reuse the cross-lane equivalence receipt before checking its six source/program/AOT
service receipts, allowing a stale equivalence pass to survive an input change or
failed prerequisite rerun. The runner unit suite passed **38/38** tests, including
regressions for dependency fingerprint propagation, stale dependent receipts, and
dependency-gated scheduling. The affected ARM64 ReleaseFast equivalence module
was rerun and passed response and Blog database parity for producer
`ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456`, contributing
its own **+1** and restoring VJBlog GA modules to **41/41**. Canonical GA remains
**18/26 (69.23%)**; this acceptance does not close P1 or P2.
[Receipt](evidence/vjblog-ga-modules/receipts/aarch64-macos.27.2.1...27.2.1-none--ReleaseFast-llvm-static-none-macos-compiler-9ed78112344009d0/ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456/2e2e8b1953b779b293d92123850553b1ca519d8fa4617ac7e762a68967ad0a99/service-correctness-equivalence.json) · [Module isolation contract](vjblog-ga-modular-acceptance.md).

### 2026-11-12 Remaining follow-up acceptance modularization

The 14 still-open scoped follow-up checkpoints now each have a unique module ID, assigned evidence root, target rule, and one-point acceptance boundary. The registry check passed and reconciled the module set with the authoritative 35-checkpoint ledger: **21/35 (60.00%)**, with 14 modules pending. The VJBlog, follow-up, release-gate, P1 diagnostic and P2 lifecycle counts are family views within one score; contract closure remains status-only. No benchmark or runtime acceptance was claimed by this catalog change. [Module contract](vj-ga-remaining-modular-acceptance-2026-11-12.md) · [Registry](vj-ga-remaining-modules-2026-11-12.json) · [Registry check](../../scripts/checks/product/check_vj_ga_remaining_modules.py).

### 2026-11-12 ARM64 P1 isolated route-attribution modules

Two independent ARM64 ReleaseFast AOT diagnostic modules passed: `GET /api/posts` and `GET /api/metadata`. Each owns a separate evidence root, private producer-matched database and route-only workload; each validated 150 profiled requests after 20 warmups for both exact-target GA1 and `ad174`, with canonical response parity and database integrity. Each diagnostic leaf contributes **+1** to the shared module score, for **2/2** route-attribution modules.

The current producer attributes the largest route owner to `publicPostListRoutes::handlePosts` (17.989 ms over the captured request batch) and `publicFeedRoutes::handleMetadata` (8.186 ms). Both routes also share `httpPolicies::applyApiPolicies` (7.818/7.530 ms). Source inspection ties the route owners to the paginated joined post query/JSON response and six site-setting reads/JSON response; the shared owner performs request metadata, policy checks, rate limiting, dispatch and response policy work. These are aggregate current-producer CPU owners, not per-request p99 attribution. GA1 schema v5 lacks function-exclusive timing, so no cross-version function ratio is valid. This narrows the investigation but does not prove the cause of the AOT p99 tail or close P1: diagnostic modules **2/2**, P1 contract remains open, optimization contracts **3/7** (status-only), follow-up modules **21/35**, VJBlog modules **44/44**, shared score **103/126 (81.75%)**. x86 performance remains excluded. The next isolated module is request-correlated AOT route-p99 CPU attribution; the two completed route modules will not be rerun. [Analysis](evidence/native-arm64-p1-route-function-timing-modules-20261112-local/analysis.json) · [Posts receipt](evidence/native-arm64-p1-route-function-timing-modules-20261112-local/posts/module-receipt.json) · [Metadata receipt](evidence/native-arm64-p1-route-function-timing-modules-20261112-local/metadata/module-receipt.json).

### 2026-11-12 ARM64 P1 request/tier correlation modules

Two read-only ARM64 AOT modules passed: the `posts` and `metadata` response records were joined in request order to their matching per-request tier-event sequences. Each module owns a separate evidence root and adds **+1** to the shared module score, bringing isolated P1 diagnostic leaf modules to **4/4**. No service or profile was rerun. In the 150-request diagnostic samples, posts p50/p95/p99 were 0.509/0.563/0.625 ms; metadata were 0.336/0.398/0.538 ms. These instrumented values are diagnostic only. P95-tail tier patterns differed between the two routes, and no p95-tail event deoptimized. The only repeated optimized-feedback threshold is a counter/epoch update for AOT; it does not schedule JIT compilation, so it does not support a synchronous compile-pause explanation.

This narrows the P1 cause search but does not identify the p99 owner: tier events have no per-function CPU, and the function profiles aggregate CPU across requests. The isolated `/api/posts` and `/api/metadata` HTTP-span modules are accepted; request-level CPU/stack attribution remains pending. The posts diagnostic measured 150/150 request-correlated spans on the current ARM64 candidate, with p95 handler time 0.134 ms; metadata measured 150/150, with p95 handler time 0.080 ms. Profiling overhead prevents a performance comparison. P1 remains open; optimization contracts **3/7** are status-only, follow-up modules **21/35** with 14 pending, VJBlog modules **44/44**, release-gate modules **18/26**, and the shared score is **106/128 (82.81%)**. x86 performance remains excluded. [Posts result](evidence/native-arm64-p1-posts-request-level-http-spans-20261112-r3-local/result.json) · [Metadata result](evidence/native-arm64-p1-metadata-request-level-http-spans-20261112-r3-local/result.json) · [Correlation index](evidence/native-arm64-p1-route-request-tier-correlation-20261112-local/analysis.json) · [Function-owner analysis](evidence/native-arm64-p1-route-function-timing-modules-20261112-local/analysis.json).


## 2026-11-12 P1 ARM64 AOT stack-attribution diagnostic

The registered route-scoped CPU-stack module passed on the exact ARM64 ReleaseFast candidate. A four-second sample overlapped 21,898 validated HTTP 200 `/api/posts` requests; all 101 same-process generated-code ranges were read, with 296 sampled generated-code IPs uniquely attributed to VJ functions and no ambiguous mappings. Seven unmatched unknown-binary addresses were outside the recorded generated-code ranges. This adds **+1** to the shared ledger: **106/128 (82.81%)**; P1 diagnostic children are **8/8**. Counts are inclusive sampled frames, not self-time; the result does not provide request-ID-level CPU duration, identify a p99 function owner, or close P1 performance acceptance. The acquisition plan's aggregate status remains failed because its cross-route digest check requires a metadata cell absent from this intentionally posts-only acquisition; the isolated cell is accepted independently, and the original failure record is retained. [Module receipt](evidence/native-arm64-p1-request-level-aot-cpu-stack-attribution-20261112-local/module-receipt.json) · [Analysis](evidence/native-arm64-p1-request-level-aot-cpu-stack-attribution-20261112-local/analysis.json).

### 2026-11-12 unified module-score catalog update

The seven top-level optimization contracts are now explicit one-point modules in the master ledger, alongside VJBlog, follow-up checkpoint, release-gate and P1/P2 diagnostic/lifecycle modules. Three contracts are accepted (P4, P6, P7); P1, P2, P3 and P5 remain pending. This adds the previously unscored contract boundary to the denominator: the unified score is **109/135 (80.74%)**, with 26 modules pending. This is a scoring-catalog correction, not a loss of accepted work. The follow-up checkpoint family remains **21/35**, and release-gate evidence remains target/producer scoped. Both score checkers pass.

### 2026-11-12 optimized republish owner-transfer module

The isolated ARM64 Debug `artifact_checks_optimized_unit_derivation` module passed after optimized republication transferred its admitted function graph and type facts from the private intermediate owner into the final baseline publication. It verified owner retention, bounded admission and full release on rejection, optimized artifact round-trip, result `101`, and mismatched-layout rejection. This adds **+1** scoped correctness point: P1 diagnostic modules **9/9** and the shared ledger **110/136 (80.88%)**. It does not measure workload-scale memory reduction; P1 remains open for matched ARM64 performance and memory acceptance. [Module receipt](evidence/ga-modules/p1-optimized-republish-owner-transfer/module-receipt.json).

### 2026-11-12 P2 shared-budget and owner-local memory attribution

The v43 candidate profile now reports the shared generation-budget peak separately from the child owner's local peak. An isolated ARM64 Debug module verified a 40-byte parent allocation and a 60-byte child allocation, then confirmed that the child's reservation returned to zero after release. It adds **+1** to the shared ledger: **111/137 (81.02%)**. This accepts metric attribution only; it does not establish workload-memory reduction or close the P2 performance contract. [Module receipt](evidence/ga-modules/p2-candidate-memory-owner-peak-attribution/module-receipt.json).


### 2026-11-12 P2 candidate owner-loop wake root-cause rerun

The exact native ARM64 ReleaseFast producer `4c0ba94a0cb837d92deea3d0f17c4cea392564b01aef2ba29b4bc39675a7d729` passed all 12 source/program/AOT × Express/Blog correctness cells against the same retained v246 package snapshot as the pre-fix run. Candidate outcomes reconciled at 9 submitted, 7 published and 2 failed or cancelled in both runs. The maximum instrumented `ownerObservation` phase fell from 917.403 ms to 4.147 ms; maximum candidate end-to-end time fell from 1002.805 ms to 86.311 ms. Candidate derivation maximum remained 74.498 ms before and 74.813 ms after, isolating the gain to owner-loop observation rather than compilation. This supports the condition-variable-without-owner-loop-wakeup root cause. The source Blog API cohort has two samples, and these instrumented timings are not request p95 or an uninstrumented performance score. The existing owner-wakeup lifecycle module remains the single +1; this rerun adds no duplicate point. The shared catalog remains 117 accepted of 143 (81.82%), and the parent P2 optimization contract remains open. [Comparison](evidence/native-arm64-p2-owner-wakeup-profile-20261112-r1-local/analysis.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p2-owner-wakeup-profile-20261112-r1-local/acquisition-plan.json) (unavailable) · [Module receipt](evidence/ga-modules/p2-candidate-completion-owner-wakeup/module-receipt.json).
