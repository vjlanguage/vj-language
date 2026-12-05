# VJ GA Evidence and Follow-up Progress Log

Snapshot date: 2026-11-13 (Asia/Singapore)

> **Historical snapshot.** This document preserves the GA accounting and
> optimization terminology used at that date. Its P1–P7 route is retired; it is
> not an active implementation queue. Use the [current module ledger](vj-ga-module-progress-2026-11-12.json)
> for score facts and the [runtime backend validation plan](vj-runtime-backend-validation-reset-2026-11-23.md)
> for active backend work.

## Overall modular progress

**341/341 acceptance modules accepted (100.00%).** This is a dated snapshot; use the [master module ledger](vj-ga-module-progress-2026-11-12.json) for current score facts. This snapshot's old wording that counted P1–P7 parent optimization contracts as one-point rows is superseded: they are status-only rollups, not atomic modules. Their former route is archived; active backend work follows the [runtime backend validation plan](vj-runtime-backend-validation-reset-2026-11-23.md).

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

The release-gate family subtotal is generated from the accepted gate module rows
and their recorded target/producer evidence. It does not establish that the
latest ARM64 macOS candidate passes those gates. The latest recorded candidate
(`4b64d974…c2db487`) has 15 unresolved gates and is **not ready for release**.
Candidate readiness is a release decision, not a progress score. The older
`rc.1` freeze snapshot and dated results below remain historical evidence.

The cumulative release-gate IDs are C01–C09, X01–X05, R01 and R04. Performance,
language scope and remaining release delivery gates remain unresolved. Linux correctness is
tracked only for the exact Linux producer and target; macOS ARM64 evidence does
not qualify Linux. Node.js performance comparisons are limited to native local
ARM64 and require the full same-candidate correctness gate first. Dated entries
preserve the scope and result as recorded at the time; consult the master ledger
for current module progress.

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

The source/program promotion oracle now requires promotion to be enabled, a
checked-feedback threshold observation (JIT or optimized), and native
optimized-tier publication. JIT-only, trace-only, and optimized publication
without checked feedback do not pass. All five predicate unit tests pass. The
retained source and checked-program lanes satisfy the predicate in both
provider-invalidation and promotion-invalidation suites; AOT initial-publication
traces are excluded from this feedback-trigger check. Their producer is the
ARM64 macOS Debug binary; this audit reuses retained integration output and is
not ReleaseFast performance or GA1 Linux x86_64 acceptance. P2 remains **0/1**,
and cumulative GA remains **69.23% (18/26)**. [Provider trace audit](evidence/native-arm64-p2-optimized-tier-oracle-20261109-local/payload/optimized-promotion-trace-audit.json) (unavailable) ·
[Promotion invalidation trace audit](evidence/native-arm64-p2-promotion-invalidation-optimized-tier-20261109-local/payload/optimized-promotion-trace-audit.json) (unavailable).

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
files. All 23 recovered Git blobs match the release manifest by size and
SHA-256, but only one matches the `v1.0.0-ga1` tag. Restoring the exact source
set at the resolver's `engine/stdlib/std` path let the GA1 binary authenticate
its semantic pack and complete the Express source process (exit 0) in the
emulated container. The retained tier profile is `vj-component-cost/v5`, which
the current checker rejects as an unsupported schema, so this adds no accepted
gate or performance result. P1 remains **0/1** and overall GA remains
**69.23% (18/26)**. [Scoped result](evidence/native-x86-p1-ga1-source-auth-reconstruction-20261109-local/result.json) (unavailable) ·
[Acquisition plan](evidence/native-x86-p1-ga1-source-auth-reconstruction-20261109-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-x86-p1-ga1-source-auth-reconstruction-20261109-local/evidence-files.sha256.json) (unavailable).

The exact GA1 profile probe then confirmed that a checker change cannot supply
the missing measurements. Its v5 profile records 12,351 checked instructions,
1,333 native runs and 1,333 native handoffs, but has no typed-slot or checked
dispatch opcode counters; native direct-eligibility and linear-rejection
opcode maps are empty. The service emitted 40 Express source completion events
and the harness retained 39 request records before failing on the unsupported
profile schema. Blog, program and AOT did not run, so this is not full
correctness acceptance. P1 stays **0/1** and cumulative GA stays **69.23%
(18/26)**. [Probe result](evidence/native-x86-p1-ga1-opcode-counter-probe-20261109-local/result.json) (unavailable) ·
[Raw profile](evidence/native-x86-p1-ga1-opcode-counter-probe-20261109-local/run-retry-002/source/express/cost.json) (unavailable) ·
[Probe analysis](evidence/native-x86-p1-ga1-opcode-counter-probe-20261109-local/analysis.md) (unavailable).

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

The source/program promotion integration predicate now requires both checked
feedback enablement and `native-optimized-published`; JIT-only or trace-only
publication does not satisfy it. The provider-mutation path passed in both
source and checked-program lanes, with stale source rejected before execution,
the prior program and AOT artifacts remaining immutable, and rebuilt AOT
reflecting the changed dependency. A separate dependency-mutation run passed
the same optimized-tier requirement and source fallback. These are scoped
ARM64 Debug correctness results for producer
`b2d27c88e34cdb061b03a0ba6e5e9d92f4726b170c05abc548b23cdf4ac62d5b`; they do
not establish ReleaseFast improvement, Node.js parity, or a latency benefit.
P2 remains **0/1** and cumulative GA remains **69.23% (18/26)**. [Provider
result and manifest](evidence/native-arm64-p2-optimized-tier-oracle-20261109-local/) ·
[Dependency invalidation result and manifest](evidence/native-arm64-p2-promotion-invalidation-optimized-tier-20261109-local/) (unavailable).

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

P6 is **1/1 accepted**. The root cause was schema interpretation: the retained
GA1 v5 cost profile has no `nativeTraceAttempts` or trace-exit fields, so zero
was an invalid default for unavailable data. The service correctness oracle now
keeps those fields unknown for v5 and labels the attempt unit as unavailable;
three focused regression tests passed for absent v5 counters, absent legacy
exits, and unknown fallback/deoptimization values. The existing guarded ARM64
macOS Debug `test-component-cost-profile` verification covers schema-v34 event
serialization, positive fallback/deoptimization events, and orphan handling.

The same-producer x86 GNU 2.31 ReleaseFast v34 reconciliation matched all 12
source/program/AOT service profiles across request, unattributed and evicted
trace events, exits, handoffs, deoptimization, fallback, per-tier opcode
attempts/completions, promotions and trace-exit reasons; no event ledger was
incomplete. The retained GA1 v5 cohort totals 10,777 trace instructions, so the
provided 9,940 value is not reproduced by that cohort and remains an older
unmatched baseline. This closes counter semantics and current cross-lane
reconciliation, without claiming GA release-gate or performance credit. The
cumulative GA total remains **69.23% (18/26)**; the three fully accepted
follow-up contracts are P4, P6 and P7 (**3/7**). [Reconciliation](evidence/native-x86-p6-counter-reconciliation-20261109-local/result.json) ·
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

The native x86 ReleaseFast candidate for the GA1 GNU 2.31 triple passed all 12 scoped source/program/AOT profiles (40 Express and 104 Blog responses per lane); canonical responses and all 16 Blog table states matched. In the v34 typedSlot `validated-opcode-dispatch` view, the 15 checked-dispatch steps in Express and Blog API were all `CALL_HOST`; migrations and workers had none. This sample provides no pure checked-dispatch candidate, but does not establish absence outside this workload. The unit is not a count of every interpreter instruction and is not comparable with legacy v5. No timing or Node.js comparison was acquired. P1 remains **0/1**, follow-up optimization **2/7**, and cumulative GA remains **69.23% (18/26)**. See the [result](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/result.json) (unavailable), [summary](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/summary.md) (unavailable), and [evidence manifest](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P2 exact-target optimized-tier execution

The native x86 GNU 2.31 profiles recorded request-attributed `optimizedFeedbackThreshold` events of 69/69/45 in source/program/AOT; process totals were 83/83/51, including explicitly unattributed 14/14/6. Request-attributed `nativePromotion` events were 212/203/136 and process totals 265/256/158. All 12 profiles reconcile with zero dropped or incomplete entries. Optimized-tier opcode completions were 75,666/76,989/155,248. This confirms exact-target feedback-threshold activity and execution, not a speedup. Candidate-owner memory-bound acceptance, matched uninstrumented performance and Node.js comparison remain open. P2 remains **0/1**; follow-up optimization **2/7**; cumulative GA **69.23% (18/26)**. See the [result](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/result.json) (unavailable) and [summary](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/summary.md) (unavailable).

### 2026-11-09 P3 exact-target trace work attribution

The 12 native x86 GNU 2.31 profiles report trace activity in every workload
family. The per-function rows show Blog API concentrated in
`authLoginRoutes::verifyAccessToken` (11,480 trace instructions in source and
program; 12,456 in AOT) and `httpPolicies::requestMetadata` (5,636/5,659/6,068).
Express recorded 54/90/108 completed trace instructions, migration 78 per lane,
and worker 10 per lane. Each worker lane had 20 trace attempts, split between
10 handoff and 10 continue exits, and one `traceAsyncResumeThreshold` event.

Across all four workloads, the process totals reconcile to 1,621/1,491/1,806
trace attempts and 25,871/26,267/31,051 completed instructions for
source/program/AOT. Exit codes map to `Handoff` (0), `Return` (2), and
`Continue` (7); per-lane counts are 111/1,410/100, 114/1,274/103, and
182/1,454/170, respectively. Request plus unattributed event accounting
reconciles for all 12 profiles with no drops or unresolved events; migration
and worker work correctly remains unattributed to an HTTP request. Trigger
counts were 37/33/22 at the 128-entry trace threshold, 15/15/13 at the
64-entry backedge threshold, and 9/9/8 at the 32-entry async-resume threshold.
The 35/35/28 trace compilations account for 20.230/12.997/11.398 ms in the
instrumented producer. These are work and compiler-time diagnostics, not a
latency benefit; this x86 target ran under emulation on the ARM64 host.

`publishWorker::runLoop` awaits database work, serializes the result and sleeps.
The planner admits nonallocating scalar and proven pure-string operations while
keeping allocating calls, host effects and async boundaries checked. Together,
these observations support the inference that worker trace work is limited by
how little pure computation exists inside its checked regions, rather than by
missing async-resume triggering. They do not justify tracing across await or
effect boundaries, and they do not establish a speedup; P3 remains **0/1**.
[Exact-target summary](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/summary.md) (unavailable) ·
[Worker profile](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/raw/service/source/blog/worker/cost.json) (unavailable) ·
[Trace admission rules](../../engine/cpp/include/vj/component_trace_plan.hpp).

### 2026-11-09 P2 candidate compiler worker-stack budget

Candidate preparation runs as one asynchronous compiler-pool task. The pool
owns pthread stacks, while `CandidateWork` owns a separate 64 MiB candidate
memory budget; when the original program's pool has no candidate memory owner,
the active worker's configured 8 MiB stack was outside that budget. Candidate
work now reserves one external worker stack against its own budget for the
task's lifetime. The stack-size constant also drives pthread configuration,
and same-owner pools avoid double charging. Reservation failure uses the
existing candidate allocation failure/retry path; checked execution remains
available. The source/program/AOT lifecycle and stack-reservation regression
tests passed in the guarded ARM64 macOS Debug component-product suite.

This accounts for the candidate task's worker stack, not allocator metadata or
all process memory. It adds no speedup evidence: before/after performance,
Node.js ratio and confidence intervals remain unknown. P2 remains **0/1**,
follow-up optimization remains **2/7**, and cumulative GA remains
**69.23% (18/26)**. [Evidence](evidence/native-arm64-p2-candidate-worker-stack-budget-20261109-local/result.json) (unavailable) ·
[Acquisition](evidence/native-arm64-p2-candidate-worker-stack-budget-20261109-local/acquisition-plan.json) (unavailable) ·
[Manifest](evidence/native-arm64-p2-candidate-worker-stack-budget-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P2 executable-pool precharge

The pooled AsmJit path previously created an OS mapping before reconciling its
`reserved_size` with the candidate budget. A failed reconciliation rolled the
mapping back but left a transient physical/virtual allocation above the limit.
AsmJit now accepts paired mapping reservation/release callbacks; its allocator
requests the exact block extent before `VirtMem` mapping and returns the charge
after unmapping. The direct-code owner uses those callbacks on pooled targets;
Linux x86-64 keeps its independent page-rounded precharge path. This preserves
the single pooled MAP_JIT model on Apple ARM64.

The guarded `scripts/maintenance/vj_build.sh test-component-product
-Dtarget=aarch64-macos.11.0...15.6-none -Doptimize=Debug` suite passed with exit
code 0. Its direct-code tests cover callback rejection before mapping, an
Apple ARM64 budget one byte below the first pool mapping, retained charge while
code is live, and charge release after retirement. `git diff --check` passed.

This closes the post-mapping overshoot for executable pool blocks, not all
candidate scratch or allocator metadata. No ReleaseFast matched-performance
or Node.js evidence was acquired, so P2 remains **0/1**, follow-up optimization
remains **2/7**, and cumulative GA remains **69.23% (18/26)**.

### 2026-11-09 P2 AsmJit allocator bookkeeping budget

The Linux x86-64 pooled AsmJit allocator allocated its implementation state
and per-block bit-vector records with `malloc`, outside the candidate memory
owner. These allocations now reserve candidate budget before `malloc` and
release it on failure or when the owning allocator/block is destroyed. The
direct-code test also exposed that returning the last allocation from an
incremental block did not mark the block empty, so `kImmediateRelease` retained
both the mapping and its bookkeeping charge. The allocator now marks that block
empty, allowing the existing immediate-release policy to reclaim both.

The guarded Linux x86-64 GNU 2.31 Debug `vj_cpp_direct_code_memory_test` and
the same test built and run on ARM64 macOS both passed mapping precharge,
bookkeeping charge/release and rejection, candidate budget,
execution-protection, publication-lifetime and unwind checks. ARM64 exercises
the pooled allocator through the production `Runtime`; Linux x86 tests the
AsmJit callback contract separately from its direct-mapping product path.
This is scoped allocator correctness evidence only. It does not qualify P2 or
establish a performance change: P2 remains **0/1**, follow-up optimization
remains **3/7**, and cumulative GA remains **69.23% (18/26)**. [Result](evidence/native-x86-p2-asmjit-bookkeeping-budget-20261109-local/result.json) (unavailable) ·
[Acquisition](evidence/native-x86-p2-asmjit-bookkeeping-budget-20261109-local/acquisition-plan.json) (unavailable). The guarded ARM64 macOS Debug component-product
suite also passed after these source changes; its scope does not include the
dedicated allocator regression scope. [ARM64 result](evidence/native-arm64-p2-asmjit-bookkeeping-build-20261109-local/result.json) (unavailable).

### 2026-11-09 P1 typed-slot/native operation-count disposition

Aggregation of the 12 native x86 GNU 2.31 v34 full-service profiles found five checked-dispatch steps in each source/program/AOT lane; all are opcode 13 (`CALL_HOST`). Native opcode completions were 194,639 / 192,272 / 186,335, giving same-producer checked-dispatch-to-native-completion count ratios of 0.002569% / 0.002600% / 0.002683%. Native direct fallbacks were zero. Handoffs were 847 `Terminator` and five `HostDeferred` per lane; the remaining checked work is at the host-effect boundary, not an identified pure opcode eligible for native expansion. No eligibility change is justified by this workload. These are operation-count ratios within v34, not comparable to GA1 v5 counters and not before/after performance results. P1 remains 0/1; cumulative GA remains 69.23% (18/26). [Analysis](evidence/native-x86-p1-v34-typed-slot-native-counts-20261109-local/analysis.json) (unavailable) · [Acquisition](evidence/native-x86-p1-v34-typed-slot-native-counts-20261109-local/acquisition-plan.json) (unavailable) · [Raw full-service evidence](evidence/native-x86-p1-ga1-matched-gnu231-full-service-20261109-local/evidence-files.sha256.json) (unavailable).

The retained per-profile `checkedHostCalls` maps further identify the five
dispatches: each lane has one `HttpServe` call in Express and one each of
`HttpServe`, `CryptoLoadSigningKey`, `CryptoLoadVerificationKey`, and
`FsCreateDirectoryAsync` in Blog API. All map to compiler-owned host identities
33, 58, 59, and 84; migrations and workers have none. This rules out a hidden
pure-opcode candidate in these sampled dispatches. Any P1 code change would
need to reduce checked host-boundary overhead while preserving those host
contracts and the checked fallback; these profiles alone do not establish a
safe implementation or measurable benefit.

### 2026-11-09 P1 native x86 typed-slot diagnostic root cause

The earlier zero-native candidate profile came from cross-building on ARM64
macOS, where the build selected `component_baseline_unavailable.cpp` instead
of the x86 native baseline owner. Rebuilding the candidate in the Linux x86_64
container selected `component_baseline_x86.cpp`. On a native Linux x86_64 host,
the candidate and retained GA1 producer each served 180 Express-shaped requests;
all three response hashes matched and both processes exited successfully. The
candidate recorded 1,093 native runs and zero direct fallbacks, with complete
request-event attribution. This resolves the execution-path diagnostic, not
P1 acceptance: the candidate is GNU 2.35 versus GA1 GNU 2.31, candidate and
baseline cost schemas are v34 and v5, and this replay lacks Blog/Node.js lanes,
repeated latency samples and confidence intervals. It establishes neither a
cross-version instruction ratio nor a speedup. P1 remains **0/1** and
cumulative GA remains **69.23% (18/26)**. [Diagnostic summary](evidence/native-x86-p1-ga1-native-typed-slot-diagnostic-20261109-local/diagnostic-summary.md) (unavailable) ·
[Acquisition record](evidence/native-x86-p1-ga1-native-typed-slot-diagnostic-20261109-local/acquisition-plan.json) (unavailable) ·
[Native replay result](evidence/native-x86-p1-ga1-native-typed-slot-diagnostic-20261109-local/native-run-result.json) (unavailable).

The follow-up build used the current source for the exact `x86_64-linux-gnu.2.31`
target and selected `component_baseline_x86.cpp`; this isolates the earlier
zero-native result to the missing direct cross-compiler selection on the ARM64
build host. The candidate published native code and matched the archived GA1
responses for all 180 requests. This confirmation ran in an emulated x86_64
container, so it adds no native-host performance evidence or GA credit. P1
remains **0/1** and cumulative GA remains **18/26 (69.23%)**. [Attempt 011](evidence/native-x86-p1-jit-exception-capture-20261109-local/attempt-011-summary.md) (unavailable).

Attempt 012 then ran a low-cost uninstrumented 10-round cohort on native Linux
x86_64 using the exact GA1 producer, current GNU 2.31 candidate, and Node.js
v24.14.1. All three routes returned identical response hashes. Candidate/GA1
paired p95 latency was 1.001x (95% CI 0.707–1.295) and throughput was 1.040x
(95% CI 0.909–1.170); both intervals cross 1.0, so this cohort establishes no
performance improvement. It is not the full Blog/API/program/AOT gate and adds
no P1 or GA credit. P1 remains **0/1** and cumulative GA remains
**18/26 (69.23%)**. [Summary](evidence/native-x86-p1-jit-exception-capture-20261109-local/attempt-012-summary.md) (unavailable) ·
[Raw result](evidence/native-x86-p1-jit-exception-capture-20261109-local/raw/attempt-012-success/native-run-result.json) (unavailable) ·
[Evidence manifest](evidence/native-x86-p1-jit-exception-capture-20261109-local/evidence-files.sha256.json) (unavailable).

Attempt 013 checked whether the exact GA1 producer could execute the already-
verified full current Blog/API workload. Its Express and migration processes
exited successfully, but Blog API dependency admission failed because
`httpPolicies.vj` imports `strings.allAsciiIn`, which the GA1-tag standard
library does not export. This is a source/stdlib contract mismatch, not a
staging failure; no adapter or substitute workload was used. The full GA1 vs
current Blog/API comparison therefore cannot produce valid performance data.
P1 remains **0/1**, and cumulative GA remains **18/26 (69.23%)**. [Preflight summary](evidence/native-x86-p1-ga1-full-service-preflight-20261109-local/summary.md) (unavailable) ·
[Raw output](evidence/native-x86-p1-ga1-full-service-preflight-20261109-local/raw/ga1-output.tar.gz) (unavailable) ·
[Result](evidence/native-x86-p1-ga1-full-service-preflight-20261109-local/result.json) (unavailable).

The remaining counter-comparison gap is now localized: GA1 v5 increments
`checkedInstructions` once per checked-loop quantum before checking whether the
cursor is at a block terminator; v34 `checkedDispatchSteps` increments only
after a validated opcode is selected, so terminator quanta are excluded. The
v5 execution record also lacks v34's per-tier native opcode completion counts.
Thus the existing receipts cannot yield the required typed-slot/native ratio
by simple aggregation. The workloads also differ: the retained GA1 v5 replay
validated 40 Express and 98 Blog responses per lane under x86 Linux emulation;
the current native-x86 profile validated 40 Express and 104 Blog responses.
The next comparable count must replay one identical request corpus and observe
opcode and terminator work under one shared definition on both source
revisions; latency must be measured separately without instrumentation.

The counter-comparison gap is closed for the retained 180-request Express
source fixture. The exact GA1 v5 producer recorded 33,805 checked-loop quanta;
the current GNU 2.31 ReleaseFast v35 candidate recorded 183 on the same checked
loop-budget boundary, a 0.541% candidate/baseline count ratio. The candidate
recorded one checked dispatch (`CALL_HOST`) and 23,595 native opcode
completions across baseline, JIT, optimized and trace tiers, with zero direct
fallbacks and zero deoptimizations. All route responses matched. The candidate
build manifest does not accept source provenance. GA1 v5 `nativeInstructions`
and candidate v35 `nativeOpcodeCompletions` have different semantics, so no
cross-version native-instruction ratio is claimed. This is a scoped counter
result, not a performance improvement: the uninstrumented quick cohort's p95
and throughput confidence intervals crossed 1.0. The full GA1 Blog API lane
still cannot admit the current package because its standard library lacks
`strings.allAsciiIn`; P1 remains **0/1** and GA remains **18/26 (69.23%)**.
[Same-fixture counter result](evidence/native-x86-p1-checked-counter-replay-20261109-local/result.json) (unavailable) ·
[Summary](evidence/native-x86-p1-checked-counter-replay-20261109-local/summary.md) (unavailable) ·
[Evidence manifest](evidence/native-x86-p1-checked-counter-replay-20261109-local/evidence-files.sha256.json) (unavailable).

### 2026-11-09 P7 shared `.env` worker-path verification

The VJ Blog worker integration passed in source, checked-program and AOT on the
ARM64 macOS Debug component-runtime binary. It confirmed explicit empty shell
values override `.env` defaults, the selected `--env-file` wins over a different
`VJ_ENV_FILE`, all three lanes produce matching worker/database effects, and
SQLite integrity remains `ok`. The Python/Node shared parser unit tests also
passed, including matching NUL and invalid-UTF-8 diagnostics. This is scoped
worker-path evidence; Express-shaped HTTP and full contract parity remain open,
and it adds no GA or optimization-contract credit. [Worker result](evidence/native-arm64-p7-shared-env-worker-20261109-local/result.json) (unavailable) ·
[Parser tests](../../tests/unit/test_shared_env_lookup.py) ·
[Worker integration](../../tests/integration/test_shared_env_worker.py).

### 2026-11-09 P2 serialized-image relocation scratch accounting

Candidate-owned serialized-image loading still allocated relocation patch
vectors through the default allocator. The x86 and ARM loaders now route patch
storage through the candidate memory owner; the ARM loader also reserves the
candidate budget while its temporary copied CFI rows are live. This closes two
specific requested-byte accounting gaps in image loading. The guarded ARM64
macOS Debug component-product suite passed. In the x86_64 Linux GNU 2.31
container, the direct-code memory test and 28-scenario native cursor matrix
passed, including serialized-image loading. The full component-product build
did not complete: Clang was killed while compiling the large
`component_product_session_test.cpp` under amd64 emulation. The x86 baseline
source compiled before that failure. These checks do not establish a complete
candidate peak bound, budget-rejection behavior for these exact temporary
tables, or a performance benefit. P2 remains open; this earlier image-accounting check predates the
ReleaseFast Node.js cohort recorded below, and no before/after ratio is
established. Cumulative GA remains **69.23% (18/26)**.


### 2026-11-09 P2 same-host ReleaseFast Node.js comparison

The exact-target current candidate completed a native x86_64 Linux ReleaseFast
public-read comparison against Node v24.14.1 on Ubuntu 26.04.1 / glibc 2.43.
Across ten paired rounds per lane (8,192 validated requests per round,
concurrency 16), source, checked-program and AOT throughput ratios were
**1.769 [95% CI 1.696–1.834]**, **1.682 [1.646–1.844]**, and
**1.688 [1.619–1.857]**. Their p95 latency ratios were **0.485 [0.445–0.546]**,
**0.495 [0.431–0.541]**, and **0.484 [0.430–0.506]**; server CPU per
validated response ratios were **0.545 [0.521–0.570]**, **0.569
[0.522–0.588]**, and **0.571 [0.519–0.600]**. All intervals exclude 1,
and the collector remained below its 85% single-core ceiling. Independent
replay validated 327,680 responses over all 40 rounds.

This is an absolute within-run comparison, not a before/after improvement
claim. Process peak RSS is not candidate-owner accounting, so the total
candidate-owned memory bound remains open. The host uses glibc 2.43 while the
qualified binary target is GNU 2.31. This evidence adds no gate credit: P2
remains **0/1**, follow-up optimization **3/7**, and cumulative GA
**18/26 (69.23%)**.

[Result](evidence/native-x86-p2-node-equivalent-cohort-20261109-local/result.json) (unavailable) ·
[Summary](evidence/native-x86-p2-node-equivalent-cohort-20261109-local/summary.md) (unavailable) ·
[Evidence manifest](evidence/native-x86-p2-node-equivalent-cohort-20261109-local/evidence-files.sha256.json) (unavailable).


### 2026-11-09 P2 AsmJit CodeHolder allocation ownership

The component compiler's `CodeHolder` arena allocated dynamic blocks directly
with `malloc/free`, while its machine-code section buffers used
`malloc/realloc/free`; both paths bypassed the candidate budget. The pinned
AsmJit arena now accepts owner-provided allocation callbacks, and component
CodeHolders route arena blocks plus section-buffer allocation, growth, and
release through `ComponentCandidateMemory`. Buffer growth charges the new
allocation before releasing the previous buffer, so quota checks include the
copy overlap. The change belongs at the pinned AsmJit allocation boundary and
the component CodeHolder owner, avoiding post-hoc estimates. The guarded
ARM64 macOS Debug build succeeded for AsmJit and the component emitter. Runtime
quota rejection and owner-release behavior were not exercised in this build;
remaining emitter result/staging vectors also need accounting. This closes
only the CodeHolder allocation paths and adds no GA credit. P2 remains **0/1**,
overall GA **18/26 (69.23%)**.

### 2026-11-10 P1 GA1 source-bound full-service replay

The exact GA1 Linux x86_64 producer and the retained native GNU 2.31 v34
candidate both pass source, program, and AOT service lanes against the same
frozen GA1 Blog source and standard library. Each producer completed 40 Express
and 104 Blog API responses per lane. Across 426 common validated response
records, canonical bodies and statuses match; all 16 Blog table summaries also
match across producers. A source-SHA-bound contract records GA1's admin-owned
post behavior while the current-source checker default still requires the
authenticated editor principal. This resolves the earlier source/runtime
contract mismatch without changing product behavior. No timing or Node.js
comparison ran, and GA1 v5 versus candidate v34 counter units remain
incomparable. P1 remains **0/1**, follow-up optimization remains **3/7**, and
cumulative GA remains **69.23% (18/26)**. [Result](evidence/native-x86-p1-ga1-source-bound-service-20261110-local/result.json) (unavailable) ·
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

### 2026-11-10 P1 exact-current-producer Node.js public-read cohort

The current-worktree x86_64 GNU 2.31 ReleaseFast producer completed the same-host source, checked-program, and AOT public-read lanes against Node v24.14.1. Ten paired rounds per lane each validated 8,192 responses; independent replay verified all 327,680 responses across 40 rounds. VJ/Node throughput ratios were **1.668x (95% CI 1.590–1.743)**, **1.587x (1.525–1.687)**, and **1.646x (1.569–1.754)**. The corresponding p95 latency ratios were **0.464x (0.433–0.488)**, **0.526x (0.466–0.550)**, and **0.470x (0.430–0.510)**. Conservative tick-adjusted server CPU/response ratios were **0.558x (0.531–0.588)**, **0.590x (0.550–0.615)**, and **0.571x (0.542–0.591)**. All intervals favor VJ; maximum observed client CPU stayed below the 85% ceiling.

This exact-producer comparison closes the previously missing Node.js screen only. It is not matched before/after tier evidence and does not establish the total candidate memory bound. P1 remains **0/1**, follow-up optimization **3/7**, and cumulative GA **69.23% (18/26)**. [Summary](evidence/native-x86-p1-current-candidate-node-equivalent-cohort-20261110-local/summary.md) (unavailable) · [Analysis](evidence/native-x86-p1-current-candidate-node-equivalent-cohort-20261110-local/analysis.json) (unavailable) · [Acquisition](evidence/native-x86-p1-current-candidate-node-equivalent-cohort-20261110-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-x86-p1-current-candidate-node-equivalent-cohort-20261110-local/evidence-files.sha256.json) (unavailable).

### 2026-11-10 P1 native x86 JIT failure root cause

The missing native baseline came from the producer build host. The failing no-LLVM x86_64 GNU 2.31 artifact (`7a51c91f…8e9676`) was cross-built on ARM64 macOS without an explicit target C++ compiler. `build/runtime.zig` selects the direct x86 emitter for no-LLVM builds on a Linux x86_64 build host or with `VJ_DIRECT_CXX_COMPILER`; otherwise, when LLVM is also unavailable, a Linux target links `component_baseline_unavailable.cpp`. The retained artifact contains that fallback's baseline and optimized-unavailable messages. Native Linux/amd64 producer `225abc6e…c0cf03b` selects the direct emitter and passed the same 180-request GA1 response replay, with 19 JIT publications and no failed-JIT phases. This fixes the producer-path root cause; it is not an optimization result. Counter units remain incomparable, so P1 stays **0/1** and GA stays **18/26 (69.23%)** with no gate credit. Follow-up optimization remains **3/7**. [Root-cause summary](evidence/native-x86-p1-jit-failure-root-cause-20261110-local/root-cause-summary.json) (unavailable) · [Source/build and replay evidence](evidence/native-x86-p1-jit-failure-root-cause-20261110-local/acquisition-plan.json) (unavailable) · [Replay output manifest](evidence/native-x86-p1-jit-failure-root-cause-20261110-local/raw/diagnostic-replay-20261110/root-cause-output-manifest.json) (unavailable).

### 2026-11-10 P1 common-unit tier-work comparison

The matched 180-request GA1 replay established a common execution-budget unit across the two profile schemas: GA1 `checkedInstructions` and candidate `checkedLoopSteps` both count one checked-loop quantum, including terminators; both `nativeInstructions` counters record consumed native execution budget. GA1 recorded **33,809 checked / 4,465 native** units (7.572:1). Exact producer `225abc6e…c0cf03b` recorded **183 checked / 25,546 native** units (0.00716:1), with identical route response hashes, no checked-native-call fallback and no deoptimization. The checked share declined from **88.33% to 0.71%**; combined budget units declined **32.78%**. This is tier-work evidence from a diagnostic replay, not an uninstrumented timing result. P1 remains **0/1** until exact-producer independent performance and remaining acceptance gates pass; cumulative GA remains **18/26 (69.23%)**. [Quantified comparison](evidence/native-x86-p1-jit-failure-root-cause-20261110-local/root-cause-summary.json) (unavailable) · [Profiles](evidence/native-x86-p1-jit-failure-root-cause-20261110-local/raw/diagnostic-replay-20261110/root-cause-output-manifest.json) (unavailable).

### 2026-11-10 P1 x86_64 Linux acceptance — current producer

The exact current producer `c8eef1a1812b5e1cea1bb40879e524373ce316a747e194c96731f691d73efa25` completed the P1 x86_64 GNU 2.31 scope. The matched Blog API profile uses the same frozen source/package payload for GA1 and candidate. `checkedInstructions` and `checkedLoopSteps` both count one checked-loop quantum; baseline instruction counts use the common `rootedTierInstructions` baseline field. Source typed-slot/native-baseline ratio fell **33.186→0.004668** and program **33.193→0.005200**. AOT baseline is not comparable because GA1 recorded zero baseline instructions. All-tier ratios are **7.393→0.002420**, **7.398→0.002596**, and **10.613→0.003052** for source/program/AOT.

Candidate Blog API has 719 checked-loop quanta, with four checked opcode dispatches, all `CALL_HOST`. No native eligibility reject, direct fallback, checked native-call fallback, or deoptimization was observed. Cross-producer correctness compared 426 common responses with zero status/body mismatches and equal semantic state in 16 database tables per lane. The current-producer ABBA measured throughput **2.064x (95% CI 1.862–2.289)**, p95 **0.519x (0.456–0.590)**, and CPU/response **0.482x (0.458–0.507)** versus GA1. The exact producer's Node v24.14.1 cohort passed independent replay of 327,680 responses; source/program/AOT throughput ratios were **1.668x / 1.587x / 1.646x**, with all p95 and CPU/response intervals favoring VJ.

P1 is accepted for this exact x86_64 Linux target only. No result transfers to ARM or another target. Follow-up optimization advances **3/7→4/7**; cumulative GA remains **18/26 (69.23%)** with no GA gate credit. No new acquisition was run for this reconciliation; existing failed attempts and raw evidence remain retained. Next target: priority 2 source/program optimized-promotion acceptance.

Evidence: [ratio reconciliation](evidence/native-x86-p1-tier-ratio-reconciliation-20261110-local/summary.md) (unavailable) · [machine-readable analysis](evidence/native-x86-p1-tier-ratio-reconciliation-20261110-local/analysis.json) (unavailable) · [manifest](evidence/native-x86-p1-tier-ratio-reconciliation-20261110-local/evidence-files.sha256.json) (unavailable).

### 2026-11-10 P2 emitter scratch allocation accounting

The emitter's retained CFI range used a default `std::vector`, so its capacity
could escape the candidate owner's quota while native code was being compiled.
`DirectFunctionRange::cfi` now uses `ComponentCandidateAllocator`; native and
serialized-image ranges receive the owning generation's memory resource. The
remaining emitter result/staging vectors in the ARM64 and x86 emitters also use
that allocator. The focused test charges a CFI entry at the exact quota and
rejects an entry above quota with no reservation left behind.

Validation: `scripts/maintenance/vj_build.sh test-component-product` passed on
the aarch64 macOS 27.2 Debug target, including direct-code allocation ownership,
serialized-image execution, native unwind, and component product checks. This
closes the emitter result/staging vector gap only. It does not prove a total
candidate memory bound, source/program/AOT equivalence, matched performance,
or P2 acceptance. The P2 full-result and side-effect gate remains open; follow-up
optimization remains **4/7**, and cumulative GA remains **18/26 (69.23%)**.

### 2026-11-10 P2 publication-lease allocation removal

`acquire_plan_publication_lease` heap-allocated a short-lived lock owner with
`new` on each candidate-root admission. That allocation was outside the
candidate memory owner and was unnecessary: the lease only protects the
synchronous admission transaction. It now returns an inline `std::optional`
lease, and the scheduler keeps that value in scope through root admission. The
existing lease test verifies that both generation invalidators remain blocked
until release and that stale or mismatched plans still reject before admission.

Validation: `scripts/maintenance/vj_build.sh test-component-product` passed on
the aarch64 macOS 27.2 Debug target, including the concurrent lease test and
candidate allocation accounting. `git diff --check` passed. This removes one
unbudgeted transient allocation per publication attempt; it is not a measured
latency result and does not establish the total candidate-memory bound. P2
remains **0/1**; follow-up optimization remains **4/7**, and cumulative GA
remains **18/26 (69.23%)**.

### 2026-11-10 P2 execution-tier worker stack ownership

The asynchronous JIT, baseline, and trace promotion paths used `std::async`,
which created per-promotion threads outside the candidate memory owner. They
now enqueue on the checked program's existing compiler pool. The pool's
8 MiB worker-stack reservations are charged to that program generation, and
each queued tier operation and completion state is candidate-allocated. A
work-kind tag preserves targeted candidate-worker allocation-failure
injection when tier jobs share the pool.

Validation: `scripts/maintenance/vj_build.sh test-component-product` passed on
the aarch64 macOS 27.2 Debug target. The suite exercised asynchronous JIT
publication, baseline lifetime and retry, trace publication/fallback, tier
retirement draining, and candidate-worker allocation recovery. This closes
the unaccounted per-promotion thread-stack path on the tested target; it does
not establish total candidate-memory boundedness, ReleaseFast performance,
or P2 acceptance. P2 remains **0/1**; follow-up optimization remains **4/7**,
and cumulative GA remains **18/26 (69.23%)**.

### 2026-11-10 P2 baseline catalog owner accounting

Candidate-owned `ComponentBaselineCode` objects and their fixed `Storage`
objects were still created with the global heap. The generation now charges
the catalog object and its shared control block, plus the `Storage` object and
its shared control block, to `ComponentCandidateMemory`; non-candidate programs
retain ordinary allocation. The unavailable-emitter fallback also matches the
member ownership type.
The ARM64 relocation regression checks that loading the catalog reserves
candidate bytes, the exact-quota compile rejection releases its temporary
reservation, a later compile succeeds, and destruction of the catalog returns
its retained reservation to the pre-load value.

Validation: `scripts/maintenance/vj_build.sh test-component-product` passed on
the aarch64 macOS 27.2 Debug target, including the new catalog lifetime
assertion and existing exact-quota retry behavior. Targeted C++20 syntax-only
compilation passed for the x86 emitter and unavailable-emitter fallback. This
closes the fixed baseline catalog-owner gap only; it does not prove a total
candidate-memory bound, source/program/AOT equivalence, matched performance,
or P2 acceptance.
P2 remains **0/1**; follow-up optimization remains **4/7**, and cumulative GA
remains **18/26 (69.23%)**.

The same component-product suite also passed under the guarded ARM64 macOS
ReleaseFast configuration (`aarch64-macos.11.0...15.6-none`) on the macOS 27.2
host. The run covered the new shared-pool tier jobs, candidate allocation
recovery, source/program optimized publication, and HTTP source/program/AOT
execution. This adds optimized-build correctness evidence only; no matched
before/after performance cohort or total candidate-memory bound was measured.
P2 remains **0/1**; follow-up optimization remains **4/7**, and cumulative GA
remains **18/26 (69.23%)**.

### 2026-11-10 P2 ARM64 public-read cost profile

The current ARM64 macOS ReleaseFast producer profiled the exact public-read lane workload (8,192 requests per lane, concurrency 16, 2-second promotion preload). Source/program each published one candidate and executed optimized-tier instructions in hot request functions, including `publicPostListRoutes::handlePosts` and `httpPolicies::applyApiPolicies`. This confirms that tier promotion reaches the measured path; it does not establish a latency improvement. The bounded request-tier event buffer dropped 16,132 entries, so per-request tier attribution is incomplete. Separately, per-function trace totals reconcile exactly with aggregate attempts, completed instructions, and exits in source/program/AOT; attempts equal exits and both orphan counters are zero, so the old 0-attempts/9,940-instructions baseline is not reproduced by this current-producer workload. Query-worker p95 was 0.038/0.028/0.024 ms in source/program/AOT across 128 samples; this subspan is not an end-to-end tail attribution. Instrumented timings are excluded from scoring. P2 remains **0/1**, optimization follow-up **4/7**, and overall GA remains **69.23% (18/26)**. The required matched uninstrumented ARM64 comparison and bounded total candidate-memory evidence remain open; x86_64 Linux is correctness-only. See [analysis](evidence/native-arm64-p2-currentproducer-public-read-cost-profile-20261110-local/analysis.md) (unavailable), [acquisition plan](evidence/native-arm64-p2-currentproducer-public-read-cost-profile-20261110-local/acquisition-plan.json) (unavailable), and [raw report](evidence/native-arm64-p2-currentproducer-public-read-cost-profile-20261110-local/products/report.json) (unavailable).

### 2026-11-10 P2 target-specific performance rule and allocation-path audit

For this optimization goal, x86_64 Linux runs establish correctness and resource-bound behavior only. Performance comparisons use ARM64 ReleaseFast producers against ARM64 references on the same target; no x86_64 timing is compared with ARM64. The existing ARM64 uninstrumented public-read cohort is a current-state baseline, not a before/after optimization comparison, so it earns no matched-performance credit.

The static audit followed candidate submission through checked-unit capture/linking, shared-value freezing, optimized republishing, candidate function-plan and closure-map construction, host-proof construction, and retained native-code/tier owners. Retained candidate containers and registered external resources in those paths use the promotion memory owner; source-generation cache allocations use that same persistent owner. Ordinary `std::string` construction remains on diagnostic/error paths and is outside the registered-byte counter, so this audit does not claim a process-wide allocation bound. The x86 lifetime run closes the registered 64 MiB owner-bound gate for its exercised source lane only; complete total-memory acceptance remains open.

Next acceptance is a same-target ARM64 ReleaseFast before/after measurement with a preserved ARM64 reference, plus the remaining allocation-path closure. The ARM64 baseline and historical x86 correctness evidence remain separate. P2 remains **0/1**, follow-up optimization **4/7**, and cumulative GA remains **18/26 (69.23%)**.

### 2026-11-10 P2 ARM64 uninstrumented public-read baseline

The current ARM64 macOS ReleaseFast producer completed ten same-host rounds
for each source, checked-program, AOT, and Node-equivalent public-read lane
(8,192 requests per round, concurrency 16, 2-second promotion preload). The
independent replay validated all 327,680 responses and 40 final database
states. Paired source/program throughput was 1.000x (95% CI 0.993–1.013) and
p95 was 0.995x (0.988–1.009); source/AOT throughput was 1.006x (0.995–1.016)
and p95 was 0.988x (0.976–1.004). These intervals include parity: this
workload does not establish an end-to-end promotion gain. All VJ lanes exceeded
the same-host Node-equivalent in this workload, but that is not a before/after
optimization result. The measurement narrows the P2 performance question; it
does not establish x86_64 Linux correctness or a matched ARM64 before/after
result, and does not prove the total candidate-memory bound. P2 remains **0/1**, follow-up optimization **4/7**, and
cumulative GA remains **18/26 (69.23%)**. [Analysis](evidence/native-arm64-currentproducer-public-read-unprofiled-20261110-local/analysis.md) (unavailable) ·
[Raw report](evidence/native-arm64-currentproducer-public-read-unprofiled-20261110-local/products/report.json) (unavailable) ·
[Acquisition plan](evidence/native-arm64-currentproducer-public-read-unprofiled-20261110-local/acquisition-plan.json) (unavailable) ·
[Evidence manifest](evidence/native-arm64-currentproducer-public-read-unprofiled-20261110-local/evidence-files.sha256.json) (unavailable).

### 2026-11-10 P2 ARM64 bounded request-tier attribution follow-up

A one-round instrumented public-read run on the exact ARM64 ReleaseFast producer
retained 196 request-tier events in each VJ lane under the fixed 256-entry
ledger, with zero dropped entries. Source and program both executed optimized-
tier instructions in the measured service workload. Async-JIT attribution had
zero dropped or pending tickets; 22 source and 23 program tickets published,
while 51 and 48 respectively settled as `no-profitable-version`. Trace attempts
and exits reconciled with zero orphan counters and zero deoptimization. The
earlier 16,132-event loss was caused by the larger diagnostic sample exceeding
this bounded telemetry ledger; a smaller diagnostic acquisition recovered full
attribution without changing the product or expanding the buffer.

The hottest named functions by instrumented process-lifetime exclusive CPU were
`publicPostListRoutes::handlePosts` (12.49 ms source; 12.27 ms program) and
`httpPolicies::applyApiPolicies` (10.42 ms source; 9.94 ms program). The measured
query parsing helpers together accounted for 0.292 ms in source and 0.276 ms in program,
so this sample does not justify a query-parser patch. Instrumented counters
include setup and warmup and are not latency evidence. Independent replay passed
all 384 response records. This diagnostic does not explain unprofiled
source/program parity, establish a promotion speedup, or prove the total
candidate-memory bound. No code change or GA credit; P2 remains **0/1**,
follow-up optimization **4/7**, and cumulative GA **18/26 (69.23%)**. See
[evidence analysis](evidence/native-arm64-p2-request-attribution-public-read-20261110-local/analysis.md) (unavailable),
[acquisition plan](evidence/native-arm64-p2-request-attribution-public-read-20261110-local/acquisition-plan.json) (unavailable),
[raw report](evidence/native-arm64-p2-request-attribution-public-read-20261110-local/products/profile-report.json) (unavailable),
and [evidence manifest](evidence/native-arm64-p2-request-attribution-public-read-20261110-local/evidence-files.sha256.json) (unavailable).

### 2026-11-10 Candidate deferred-body publication accounting

Candidate derivation materializes deferred bodies into a retained source
generation. That publication path now copies the body into the candidate
resource, charges temporary capture and capture-type rows there, and allocates
the immutable body snapshot and its table rows through the same owner. A nested
linked-source fixture verifies the published body and capture tables retain
the candidate allocator. The guarded ARM64 macOS Debug component-product suite
passed (exit 0). This closes the observed deferred-publication bypass only; it
does not establish a total candidate peak or a performance improvement. P2
remains **0/1**, follow-up optimization **4/7**, and cumulative GA
**18/26 (69.23%)**. The matched native x86_64 Linux comparison and complete
candidate-memory accounting are still required.

### 2026-11-10 Candidate owner accounting and current-node comparison

The candidate work owner now reserves its own object size against the 64 MiB
candidate limit and charges the dynamic error buffer, including its terminator,
before allocating it. Exception text is bounded by that buffer. The guarded
ARM64 macOS Debug `test-component-product` suite passed (exit 0). This closes
two identified accounting bypasses; the remaining candidate allocation path
has not yet been fully audited.

A current-producer x86_64 Linux public-read cohort used the current Node database
implementation and independently replayed all 327,680 responses. Program and
AOT passed paired throughput, p50/p95/p99 latency, and CPU comparisons against
Node; source passed throughput, p95/p99, and CPU, while its p50 95% interval
crossed parity (median ratio 0.896x, upper bound 1.010x). This is a current-run
Node comparison, not before/after attribution, and does not pass the full
performance gate. P2 remains **0/1**, follow-up optimization **4/7**, and
cumulative GA **18/26 (69.23%)**. See [candidate owner regression](evidence/native-arm64-p2-candidate-owner-error-budget-20261110-local/result.json) (unavailable),
[current-node cohort analysis](evidence/native-x86-p2-currentproducer-fresh-20261110-local/analysis-current-node-cohort.json) (unavailable),
[performance report](evidence/native-x86-p2-currentproducer-fresh-20261110-local/remote-results/performance-currentnode-p2/results-current-p1fixture-performance-currentnode.json) (unavailable),
and [response replay](evidence/native-x86-p2-currentproducer-fresh-20261110-local/remote-results/performance-currentnode-p2/results-current-p1fixture-replay-currentnode.json) (unavailable).

### 2026-11-10 x86_64 current-accounted producer evidence

The current candidate-accounting ReleaseFast producer was built for
`x86_64-linux.5.10...6.19-gnu.2.31` and identified on the native x86_64 runtime
host as SHA-256
`b4b68206b748297bda97e11857a7b8c6d9006d73c8f2b276f7bc71ab1c6548af`. Scoped
service correctness passed for source, checked-program, and AOT; each lane
validated 8 Express and 104 Blog responses, and cross-lane state plus canonical
response hashes matched across 16 tables.

The counterbalanced eight-block comparison against the prior producer replayed
65,536 validated responses. Its paired intervals cross parity for latency and
throughput; p99 and peak RSS trend higher. This is a screen, not evidence of a
material speedup or performance equivalence. The complete guarded
`install-vj-release` transaction is not claimed as completed for this producer.

P2 remains **0/1**, follow-up optimization **4/7**, and cumulative GA
**18/26 (69.23%)**. The blocking gate is still a bounded total candidate-memory
proof covering staging/scratch and all candidate-owned allocation paths, followed
by the full applicable ReleaseFast performance acceptance. See the
[acquisition plan](evidence/native-x86-p2-currentproducer-fresh-20261110-local/acquisition-plan.json) (unavailable),
[producer record](evidence/native-x86-p2-currentproducer-fresh-20261110-local/producer-result.json) (unavailable),
[ABBA analysis](evidence/native-x86-p2-currentproducer-fresh-20261110-local/analysis-current-accounted-abba-attempt04.json) (unavailable),
and [scoped correctness result](evidence/native-x86-p2-currentproducer-fresh-20261110-local/remote-results/correctness-current-accounted-20261110/acceptance.json) (unavailable).

The memory gate's remaining evidence gap is workload coverage and boundary
closure. Candidate work has a 64 MiB `ComponentCandidateMemory` quota and explicit
reservations for the candidate owner, compiler worker stack, and error buffer.
The runtime now exposes the completed-work high-water mark; the maintained
component-product regression recorded 8,452,312 bytes for its counter fixture.
The resource accounts requested PMR bytes and explicit external reservations;
its contract excludes allocator overhead and unregistered platform allocations.
The next step is to establish complete allocation-path coverage and capture the
peak for the required x86_64 ReleaseFast service workload. No GA credit is
claimed from the Debug fixture.

### 2026-11-10 Candidate-work high-water regression

The maintained component product session regression now reads the completed
asynchronous candidate-work high-water mark. On the local
`aarch64-macos.27.2...27.2-none` Debug target,
`scripts/maintenance/vj_build.sh test-component-product` passed (exit 0) and
reported `candidate_memory_peak_reserved_bytes=8452312`, below the 64 MiB quota.
This proves the measurement reaches the real runtime candidate-work path and
that the exercised attempt stays within its requested-allocation budget.

It is not the x86_64 Linux ReleaseFast GA1 service workload measurement, and the
metric still excludes allocator overhead and unregistered platform allocations.
P2 remains **0/1**; the next acceptance step is a complete path audit plus this
measurement on the required x86_64 service workload. See the
[measurement record](evidence/native-x86-p2-currentproducer-fresh-20261110-local/candidate-memory-runtime-test-20261110.json) (unavailable).

### 2026-11-10 P2 profile accounting boundary

Candidate cost profiles now serialize v36 memory counters, and the tier
coverage checker validates that candidate attempts are sampled, publications
have completed samples, and each measured peak is within its reported quota.
The targeted tier-checker and service-oracle suite passed 70 tests; the guarded
component cost-profile and request-tier-ledger targets also completed on the
local ARM64 macOS Debug target.

The path audit found a remaining owner boundary. Candidate preparation calls
`ensure_all_function_plans` and `ensure_all_call_sites` on the original
`CheckedComponentProgram`; their lazy publications allocate through the
original program's `candidate_memory_`, which can be absent on the ordinary
freeze path. The v36 high-water measures the new candidate owner only. The
required bound is therefore still unproven: `max_t(M_candidate(t) +
delta_M_original_caches(t)) <= 64 MiB`, while the current profile observes only
`M_candidate(t)`. This is the next root-cause fix: charge those lazy cache
publications to the promotion budget before allocation, or prevent promotion
from triggering uncharged cache growth. The local Debug fixture and profile
schema checks do not close that path; P2 remains **0/1**, follow-up optimization
**4/7**, and cumulative GA **18/26 (69.23%)**.

### 2026-11-10 Closure-map source-cache reduction

Candidate derivation no longer materializes every original deferred body or
prewarms every original function plan just to prove source-body identity. It
retains the source bodies already published at entry and accepts later
publication only when the source `BodyOrigin` matches the same canonical private
lowering job consumed by candidate capture. Closure-map preparation scans the
candidate closure callers, then materializes original bodies and call sites only
for those same function rows; unrelated original source bodies and plans stay
lazy. The map still snapshots exact body identities, and closure matching keeps
the original and candidate caller row equal. A saturating invalidation epoch
preserves proof retirement when a cached original plan is invalidated, without
forcing unrelated plans into existence. Both closure-map construction and
candidate derivation reject stale epochs: the closure map captures its epoch at
the locked finalization point, while candidate derivation captures it before
source-body capture and verifies it again after deriving. The focused closure
fixture demands the target plan before exercising invalidation and verifies
that a non-closure original function plan remains unmaterialized during map
construction. A linked-body regression also verifies that rejected derivation
does not publish an already-completed private lazy-body job into its source.

Validation passed with
`scripts/maintenance/vj_build.sh test-component-product` (exit 0) on the local
`aarch64-macos.27.2...27.2-none` Debug target. The exercised candidate owner
reported `candidate_memory_peak_reserved_bytes=8452216`. This reduces source
plan, call-site, and unrelated body-cache growth caused by promotion, but the
source-owned allocations for original closure callers remain outside that
candidate-only measurement. The total bound
`max_t(M_candidate(t) + delta_M_original_caches(t)) <= 64 MiB` remains unproven;
the required x86_64 Linux ReleaseFast service measurement has not been run.
P2 remains **0/1**, follow-up optimization **4/7**, and cumulative GA
**18/26 (69.23%)**.

### 2026-11-10 P2 native image output ownership

`ComponentBaselineCode::emit_image()` now allocates its function catalog,
machine-code buffers, CFI rows, and relocation rows through the program's
`ComponentCandidateMemory`. `load_image()` copies decoded/default-owned images
into candidate-owned storage before retaining them, so the delayed image and
the final executable allocation both remain within the same quota without a
size-based external reservation. The AArch64 emitter and x86 emitter use the
same ownership rule. The product-session regression checks the allocator owner
for every emitted image vector and verifies the measured owner balance through
load and destruction.

Validation passed with `scripts/maintenance/vj_build.sh` and
`scripts/maintenance/vj_build.sh test-component-product` on the local
`aarch64-macos.27.2...27.2-none` Debug target. The suite reported
`candidate_memory_peak_reserved_bytes=8452216`; the native-image owner check
passed. This closes image-container allocation accounting for the exercised
path only. Original-program closure-caller cache growth remains uncharged on
ordinary freeze owners, and the x86_64 Linux ReleaseFast workload peak has not
been acquired. P2 remains **0/1**, follow-up optimization **4/7**, and overall
GA remains **18/26 (69.23%)**.

### 2026-11-10 Promotion cache allocation ownership

Promotion now passes its persistent candidate-memory owner into lazy function
plan and call-site builders. Original-generation closure caches and the
candidate generation's closure caches therefore remain charged to the same
promotion budget after the closure map is destroyed; the temporary closure
index remains on the map-work allocation owner. The focused cold-generation
regression checks both cache allocator identities, verifies that the temporary
index owner is released, and confirms the promotion owner records cache
reservations.

Validation passed with
`scripts/maintenance/vj_build.sh test-component-product -- closure-map-owner-lifetime`
on the local `aarch64-macos.27.2...27.2-none` Debug target. The exercised
candidate owner reported `candidate_memory_peak_reserved_bytes=8452296`.
This closes the identified lazy-cache ownership gap for the exercised path; it
does not establish the complete candidate-plus-original high-water bound on
the required x86_64 Linux ReleaseFast service workload. P2 remains **0/1**,
follow-up optimization **4/7**, and overall GA remains **18/26 (69.23%)**.

### 2026-11-10 P2 native x86 candidate-memory workload measurement

The exact new x86_64 Linux GNU 2.31 ReleaseFast producer
`8a2377857eb10539520dfe7fd71aa1ae254880d9b04d83c942a30fcf7ad6f148` ran the
frozen GA1 public-read source-lane workload on native x86_64 Linux. Four rounds
validated 16,384 response bodies and headers against source fingerprint
`c442212df98101da354896a2c2f0a35d02856de6deab9dbf5f916b66e13732ff` and seed
`f43cfc556d2f048648bd95924b50ac3c6c2256d38dfeed2b61b532ed8b1352c1`; every
server exited cleanly and each read-only database remained byte-identical.

The instrumented candidate owner peaks were 42,089,102, 42,089,099,
42,089,099, and 42,089,099 bytes. The observed maximum is 62.718% of the
67,108,864-byte quota, with 25,019,762 bytes remaining. Each process completed
two candidate attempts: one published and one was rejected by the existing
`original source bodies changed during derivation` guard. The service workload
continued with validated checked execution and one published candidate per
round. Instrumented timings receive no performance credit.

This measures the accounted owner high-water for the exercised source lane; it
does not close the full allocation-path audit or the remaining ReleaseFast
performance acceptance. P2 remains **0/1**, follow-up optimization **4/7**, and
cumulative GA remains **18/26 (69.23%)**. Raw profiles and byte-verification
manifest: [runtime memory result](evidence/native-x86-p2-runtime-memory-20261110-local/runtime-memory-result.json) (unavailable).

The 42,089,102-byte value above is only the peak sampled when candidate work is
polled. The same promotion owner continues backing lazy native code and tier
caches after publication, so that sample is not a service-lifetime high-water
and is not accepted for the P2 bound. Runtime teardown now records the owner's
final monotonic peak without incrementing completed-attempt counts; the focused
cost-profile regression passes on the local ARM64 macOS Debug target. A fresh
native x86 run is required to validate the corrected lifetime sample and
service correctness. x86 timing remains excluded from performance comparisons;
any performance acceptance must compare ARM64 only with its ARM64 reference.
P2 remains **0/1**, follow-up optimization **4/7**, and GA remains **18/26
(69.23%)**.

### 2026-11-10 P2 final candidate-owner lifetime measurement

`ComponentJobRuntime` now retains the promotion-memory owner used by candidate
work and records its monotonic final peak at runtime teardown, after candidate
work stops and native host resources close. The profile update does not add a
second completed attempt. The focused `test-component-cost-profile` regression
passed on the local ARM64 macOS Debug target.

The updated x86_64 Linux GNU 2.31 ReleaseFast binary ran the same frozen GA1
public-read workload on native x86. Four rounds validated 16,384 response
bodies and headers; every read-only database remained unchanged and every
server exited with code 0. Final owner peaks were 58,093,295, 58,093,294,
58,093,295, and 58,093,292 bytes. The maximum is 86.566% of the 67,108,864-byte
quota, leaving 9,015,569 bytes. These final samples exceed the earlier
candidate-poll samples by about 16 MB, confirming that the old measurement
missed post-publication owner allocations. Detailed raw evidence and its
reproducible verifier are in [the lifetime acquisition](evidence/native-x86-p2-lifetime-refresh-20261110-local/runtime-memory-lifetime-result.json) (unavailable).

This closes the measured 64 MiB owner-bound gate for the exercised source lane,
but the complete allocation-path audit remains open. x86 results establish
correctness and resource accounting only. Performance acceptance remains a
same-target ARM64 ReleaseFast comparison against the ARM64 reference; no x86
performance value is compared with ARM64. P2 remains **0/1**, follow-up
optimization **4/7**, and cumulative GA remains **18/26 (69.23%)**.


### 2026-11-11 ARM64 matched diagnostic counters

A fresh native ARM64 ReleaseFast producer passed the retained GA1 source/program/AOT service workload: 40 Express responses and 104 Blog responses per lane, with cross-lane database state parity. The paired reference and current profiles use the same retained workload snapshot. Across twelve lane/workload cells, checked-loop budget quanta decreased from 154,333 to 98; the current profile attributes each total to per-function counters, and native instruction counts are recorded alongside them. The full per-cell values, profile hashes, producer identities, and unit definitions are in [the comparison evidence](evidence/native-arm64-p1-typedslot-comparable-profile-20261111-local/counter-comparison.json) (unavailable).

This is new diagnostic progress. The remaining Express dispatch profile mixes pure scalar/local opcodes with host/aggregate operations in mixed functions; available counters do not attribute each opcode to a function/site or explain residual checked execution, so no further native-eligibility change is justified yet. It does not establish elapsed-time improvement. The same 12 v36 profiles also reconcile trace attempts/exits, completed trace opcodes, per-function sums and aggregate tier counts, with zero orphan events; typed-slot completion counts remain unknown where absent. No benchmark timing was collected because a foreground Cursor extension host was sustaining one full CPU core. Checkpoint 1.5 remains open pending matched, repeated ARM64 wall-clock measurements with startup/promotion/steady-state separation, distributions, and Node ratios. x86 remains correctness-only. Canonical GA remains 18/26 (69.23%); scoped follow-up remains 20/35 (57.14%); fully accepted optimization contracts remain 3/7.


### 2026-11-11 ARM64 source/program promotion reachability

The current ARM64 ReleaseFast GA1 workload run observed optimized-tier attempts in all four workloads for source and program, with 470 and 489 optimized entries respectively; every workload recorded optimized-feedback threshold events, complete request-tier event attribution, and passing promotion-event reconciliation. AOT also observed optimized execution in all four workloads. Scoped responses and cross-lane database state passed in all three lanes. Raw per-cell counters and reconciliation state are in [the ARM64 profile comparison](evidence/native-arm64-p1-typedslot-comparable-profile-20261111-local/counter-comparison.json) (unavailable).

This closes a reachability/attribution gap for the current producer but does not establish a performance gain. The ARM64 wall-clock and Node comparisons remain unacquired because the host is still under sustained unrelated load. P2 stays **0/1 accepted**, fully accepted optimizations remain **3/7**, scoped checkpoints remain **20/35**, and canonical GA remains **18/26 (69.23%)**.


### 2026-11-11 ARM64 trace cohort coverage

Trace entries were observed in 10 of 12 lane/workload profiles: source/program/AOT migration, Blog API, and worker, plus AOT Express. Source and program Express produced no trace entries or trace feedback/backedge/async-resume threshold events. AOT recorded one `trace-async-resume-threshold` at the configured value 32, followed by one schedule attempt; request attribution places that event in request 34, and requests 35-40 each record three trace attempts and 18 completed opcodes in `httpRouter::dispatch`. Attempts, exits and completed-opcode totals reconcile in each profile; see the [comparison report](evidence/native-arm64-p1-typedslot-comparable-profile-20261111-local/counter-comparison.json) (unavailable). This identifies the observed AOT admission mechanism as async continuation feedback, not a fixture loop. The threshold is request-linked but not function-linked; why source/program did not reach it remains unresolved. This is not evidence of missing counter accounting or of a profitable specialization candidate. No measured benefit is established.


### 2026-11-11 ARM64 function-attributed promotion events

A fresh ARM64 ReleaseFast producer (`608c4cf4a4c195453cc80577580962fd5bbc8b085a4481d16943ecfe955c86f2`) passed the retained GA1 source/program/AOT service workload: 40 Express and 104 Blog responses per lane. All 12 v37 diagnostic profiles reconcile per-function and unattributed promotion events to process totals. In Express, `httpRouter::dispatch` (function 186) recorded the `traceAsyncResumeThreshold` event in program and AOT for request 34; source recorded none. The acquisition plan and profiles are in [the function-attribution evidence](evidence/native-arm64-p1-promotion-function-events-v37-20261111-local/result.json) (unavailable).

This resolves the function-ownership gap for the observed async-resume promotion and narrows the source/program/AOT difference to execution reaching that promotion in the measured request. It does not establish why source did not reach it, identify a profitable specialization, or demonstrate elapsed-time improvement. No performance timing was collected. The ARM64 performance gate remains open; x86 remains correctness-only. Canonical GA remains **18/26 (69.23%)**, scoped follow-up remains **20/35 (57.14%)**, fully accepted optimization contracts remain **3/7**, and P2 remains **0/1**.


### 2026-11-11 ARM64 async-resume observation reconciliation (v38)

A fresh ARM64 ReleaseFast producer (`7ce155c6379fc295740002b8114807a031d2e553b0f36f88030e9be8a111b803`) passed the retained GA1 source/program/AOT service workload: 40 Express and 104 Blog responses per lane, with cross-lane canonical responses and Blog database state matching. All 12 v38 profiles reconcile successful async-resume observations by function plus unattributed observations to process totals. In Express, `httpRouter::dispatch` (function 186) records 38 successful async resumes in each lane, above the nominal count of 32; the emitted threshold-event counts are source 0, program 0 and AOT 1 (request 34). The profile counter measures successful checked continuation completion; the threshold event additionally depends on tier-feedback acceptance. Thus the source/program difference is not explained by missing observation counts, while the specific feedback-eligibility condition remains unresolved. Details and preserved acquisition attempts are in the [v38 result](evidence/native-arm64-p1-async-resume-observations-v38-20261111-local/result.json) (unavailable) and [acquisition plan](evidence/native-arm64-p1-async-resume-observations-v38-20261111-local/acquisition-plan.json) (unavailable).

This is scoped diagnostic progress only: no timing or Node.js comparison was collected, no optimization checkpoint or GA credit changed, and x86 remains correctness-only. Canonical GA remains **18/26 (69.23%)**, scoped follow-up **20/35 (57.14%)**, fully accepted optimization contracts **3/7**, and P2 **0/1**. The next useful root-cause step is to attribute feedback acceptance/enablement for these same successful resumes; performance acceptance still requires an uncontended ARM64 host and repeated matched measurements.


### 2026-11-11 ARM64 async-resume tier-owner lifecycle root cause

A follow-up trace of the v38 result resolved the source/program threshold-event discrepancy at the owner-generation boundary. The process profile counts successful continuations across owners, but `ComponentExecutionTiers` keeps the threshold counter per owner. Source and program each published one optimized candidate; candidate publication creates a fresh tier owner with zeroed async-resume counters, inherits promotion enablement, and routes new scheduler roots to that owner. Their process-wide total of 38 therefore cannot be compared directly with one owner’s threshold of 32; the missing threshold event is consistent with observations split across original and candidate owners. AOT published no candidate and recorded its single threshold event in request 34. The exact source/program per-owner split was not retained and remains unknown. This corrects the earlier attribution gap without treating process totals as per-owner evidence. [v38 result](evidence/native-arm64-p1-async-resume-observations-v38-20261111-local/result.json) (unavailable) · [Runtime owner publication](../../engine/cpp/include/vj/component_job_runtime.hpp#L536).


### 2026-11-11 ARM64 async-resume tier-owner attribution (v39)

A fresh ARM64 ReleaseFast producer (`5833d88ed5809199336eaab0b4ac200e7c410f0166d318230defde138d66311a`) passed the retained GA1 source/program/AOT service workload: 40 Express and 104 Blog responses per lane, with cross-lane response and database state matching. All twelve v39 profiles reconcile per-function, unattributed, and per-owner async-resume counts to their process totals; owner drops are zero and the independent tier-coverage report passes. Express `httpRouter::dispatch` records 38 resumes in each lane. Source and program split those observations as owner 1:31 and owner 2:7, with zero threshold events; each published one candidate generation. AOT records owner 1:38, publishes no candidate, and emits one threshold event. This confirms that the process aggregate crosses 32 while neither source/program owner does.

The service normalizer now retains validated candidate-generation memory counters, the tier checker reconciles v36-v39 async JIT lifecycle events, and candidate-memory validation accepts pending work when its measured high-water remains within quota. These changes repair the diagnostic acceptance path; they do not change runtime promotion semantics. No wall-clock or Node.js comparison was collected, so this is not performance acceptance and earns no GA checkpoint credit. Canonical GA remains **18/26 (69.23%)**, scoped follow-up **20/35 (57.14%)**, fully accepted optimization contracts **3/7**, and P2 **0/1**. [v39 result](evidence/native-arm64-p1-async-resume-observations-v39-20261111-local/result.json) (unavailable) · [tier coverage](evidence/native-arm64-p1-async-resume-observations-v39-20261111-local/tier-coverage.json) (unavailable) · [acquisition plan](evidence/native-arm64-p1-async-resume-observations-v39-20261111-local/acquisition-plan.json) (unavailable).


### 2026-11-11 ARM64 checked-opcode/function attribution (v40)

A fresh ARM64 ReleaseFast producer (`aec27ac057902492edfe4d5004844c60b0ec13e8689fcc132dbffaab0ef4ace6`) passed the retained GA1 source/program/AOT service workload: 40 Express and 104 Blog responses per lane, with canonical responses and database state matching. All twelve v40 profiles passed service correctness and async-JIT lifecycle tier coverage. The service normalizer now retains a bounded function-by-opcode cross-tab and a function-by-checked-native-fallback-reason cross-tab; the verifier requires each to reconcile with its function or process totals and rejects any attribution drops. A follow-up schema omission in the tier-coverage async-JIT reconciler was fixed and covered by a v40 unit assertion.

In this measured cohort, source, program and AOT each recorded five typed-slot dispatches, all opcode 13 (`CALL_HOST`), across Express `http::serve` and Blog API host-effect helpers. No checked native-call fallback was observed. This leaves no pure checked operation in this cohort to widen into native-baseline execution; it does not identify a runtime optimization. The later ARM64 comparison is recorded below; P1 remains **0/1** with no GA checkpoint credit. Canonical GA remains **18/26 (69.23%)**, scoped follow-up **20/35 (57.14%)**, fully accepted optimization contracts **3/7**, and P2 **0/1**. x86 remains a correctness-only target. [v40 result](evidence/native-arm64-p1-checked-owner-attribution-v40-20261111-local/result.json) (unavailable) · [diagnostic attribution](evidence/native-arm64-p1-checked-owner-attribution-v40-20261111-local/diagnostic-attribution.json) (unavailable) · [tier coverage](evidence/native-arm64-p1-checked-owner-attribution-v40-20261111-local/tier-coverage.json) (unavailable) · [acquisition plan](evidence/native-arm64-p1-checked-owner-attribution-v40-20261111-local/acquisition-plan.json) (unavailable).

### 2026-11-11 ARM64 current-producer versus GA1 performance screen

The ARM64 ReleaseFast candidate (`aec27ac057902492edfe4d5004844c60b0ec13e8689fcc132dbffaab0ef4ace6`) and exact GA1 ARM64 ReleaseFast baseline (`46f1662681c0a8f40ea31231f1a9c1deabeca3e8c59c19b8b6b4228e6e7e3a7f`) completed a 16-block, eight-pair ABBA comparison on the same retained public-read GA1 snapshot, fixture, runner package and standard library. All 2,621,440 responses passed body/header validation and independent replay; normalized lane/round responses and fixture state matched across blocks. Confidence intervals use eight paired block means, averaging five rounds per block, with Student-t intervals on log ratios (df=7).

Candidate-over-GA1 geometric ratios (95% CI) were: source p50 **0.852 (0.830–0.874)**, p95 **0.599 (0.508–0.706)**, p99 **1.023 (0.865–1.210)**, throughput **1.401 (1.344–1.460)**, and CPU/response **0.746 (0.696–0.800)**; program p50 **0.843 (0.824–0.863)**, p95 **0.594 (0.552–0.639)**, p99 **1.017 (0.969–1.067)**, throughput **1.420 (1.401–1.440)**, CPU/response **0.741 (0.722–0.761)**; AOT p50 **1.023 (1.010–1.036)**, p95 **0.677 (0.632–0.726)**, p99 **1.159 (1.106–1.213)**, throughput **1.199 (1.182–1.218)**, CPU/response **0.840 (0.801–0.881)**. Thus source/program and AOT show lower p95, higher throughput, and lower CPU per response; AOT p50 and p99 regress in the primary comparison. Against interleaved Node v24.14.1 within each block, candidate source/program/AOT p95 ratios were **0.736 (0.686–0.789) / 0.740 (0.600–0.914) / 0.717 (0.645–0.797)**; p50 ratios were **1.132 / 1.133 / 1.139** with intervals above parity; throughput was **1.055 / 1.056 / 1.057** (only source excludes parity), and CPU/response was **0.725 / 0.726 / 0.723**. The GA1 baseline p95 ratios to Node were **1.257 / 1.277 / 1.084**, with throughput **0.734 / 0.725 / 0.858**. The Node-equivalent lane also serves as a host-drift control: its paired p95 ratios range from 0.554 to 1.674, and observed one-minute load ranged from 2.70 to 4.69. Exploratory multiplicative adjustment by this control leaves source/program gains on p50, p95, throughput and CPU/response, while AOT p50 and p99 become inconclusive; the adjustment is not causal evidence.

This is scoped end-to-end performance evidence, not typed-slot attribution: the v40 cohort observed only `CALL_HOST` dispatches and no checked native-call fallback. AOT tail regressions and host variation remain material. ARM64 P1 remains **0/1 accepted**, with no GA checkpoint credit; canonical GA remains **18/26 (69.23%)**. x86 performance was not measured or inferred. [Result](evidence/native-arm64-p1-aec-vs-ga1-abba-20261111-local/result.json) (unavailable) · [Comparison](evidence/native-arm64-p1-aec-vs-ga1-abba-20261111-local/comparison.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-aec-vs-ga1-abba-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p1-aec-vs-ga1-abba-20261111-local/evidence-files.sha256.json) (unavailable).

### 2026-11-11 ARM64 public-search tier attribution

The v40 correctness profile already exercised a successful `/api/search` request once; its diagnostic hot loop exercised the unrelated Express route. The ordinary `public-read` ABBA workload does not include search. A diagnostic-only follow-up now validates 33 `/api/search?q=Hello` responses per source, program and AOT lane. All three lanes passed with identical canonical responses and database state. `publicSearchRoutes::handleSearch` recorded tier instructions in source/program and optimized-tier instructions in AOT; each lane still recorded only four checked `CALL_HOST` dispatches and zero checked native-call fallbacks. This establishes that the real search handler ran, but the diagnostic does not attribute the ABBA gains to the P1 checked-native path and collects no performance score. ARM64 P1 remains **0/1 accepted** and canonical GA remains **18/26 (69.23%)**. [Result](evidence/native-arm64-p1-search-route-diagnostic-targeted-20261111-local/result.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-search-route-diagnostic-targeted-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p1-search-route-diagnostic-targeted-20261111-local/evidence-files.sha256.json) (unavailable).

An exact-route ARM64 P1 follow-up now profiles `GET /api/search?q=Quoted` for two correctness rounds per producer. The GA1 baseline and current candidate each passed eight lane-rounds (source, program, AOT, and Node-equivalent) and independent replay of 1,024 response records. In each current-candidate VJ process profile, the route produced three checked dispatch steps, all `CALL_HOST`; it recorded 780 async-resume observations with zero owner-attribution drops, unattributed observations, deoptimizations, native fallbacks, or orphan trace events. The highest rooted-tier instruction counts were in `publicSearchRoutes::handleSearch` and `httpPolicies::applyApiPolicies`. The baseline profile is v5 while the candidate is v40, so their counters are not directly comparable. This rules out a checked-opcode hot loop as the explanation visible in this route profile, but it does not identify the remaining latency cause or establish an improvement. Runtime profiling was enabled and no timing score was collected. ARM64 P1 remains **0/1 accepted**, canonical GA remains **18/26 (69.23%)**, scoped follow-up **20/35 (57.14%)**, fully accepted optimizations **3/7**, and P2 **0/1**; x86 remains correctness-only. [Analysis](evidence/native-arm64-p1-public-search-tier-profile-20261111-local/analysis.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-public-search-tier-profile-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p1-public-search-tier-profile-20261111-local/evidence-files.sha256.json) (unavailable).


### 2026-11-11 ARM64 public-read tier attribution

An exact `public-read` diagnostic now profiles `/health`, `/api/posts`, and `/api/metadata` for the GA1 baseline and current candidate on `aarch64-macos.27.2...27.2-none`. Each producer passed eight source/program/AOT/Node-equivalent lane-rounds and replay verification of 1,024 responses. Candidate v40 profiles recorded three checked dispatches (all `CALL_HOST`), three checked loop steps, and 960 async-resume observations per VJ process, with no attribution drops, orphan trace events, deoptimization, or native fallbacks. Checked attempts map to `crypto::loadSigningKey`, `crypto::loadVerificationKey`, and `http::serve`, not the public route handlers; the observed workload therefore offers no checked-op hot site for a native-baseline expansion. In both source and program lanes and rounds, `publicPostListRoutes::handlePosts` recorded optimized-tier native instructions (28,783 per source round; 13,248 and 13,389 in program). This confirms an optimized-tier observation for this workload, not broad coverage or a measured gain. `handlePosts`, `httpPolicies::applyApiPolicies`, and `publicHealthRoutes::healthResponse` led compiled-tier instruction counts; these are not typed-slot work or CPU time. Baseline v5 counters are not directly comparable with candidate v40. Source inspection confirms the post-list handler constructs 12 fields per returned row, while API policies inspect headers and compose response headers; neither observation proves a runtime cost. No timing was collected and no code change is justified from this profile. ARM64 P1 remains **0/1 accepted**; canonical GA remains **18/26 (69.23%)**, scoped follow-up **20/35 (57.14%)**, fully accepted optimizations **3/7**, and P2 **0/1**. x86 remains correctness-only. [Analysis](evidence/native-arm64-p1-public-read-tier-profile-20261111-local/analysis.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-public-read-tier-profile-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p1-public-read-tier-profile-20261111-local/evidence-files.sha256.json) (unavailable).

### 2026-11-11 ARM64 current-producer service CPU attribution

The exact ARM64 macOS 27.2 ReleaseFast candidate `aec27ac057902492edfe4d5004844c60b0ec13e8689fcc132dbffaab0ef4ace6` passed the retained GA1 Express and Blog service correctness workload in source, program and AOT lanes: 40 Express and 136 Blog responses per lane, canonical responses and normalized database state matched. Twelve instrumented profiles retain component-tier, SQLite and unsampled exclusive scheduler-function CPU attribution. Each Blog API lane reports 330 SQLite statement runs, 534 full-scan steps and 144 sorts; the source profile attributes more SQLite phase CPU than program/AOT, but these instrumented phase totals overlap function timing and are not elapsed-time comparisons. Function attribution ranks `httpPolicies::applyApiPolicies` and route handlers among the Blog API owners; it does not separate VJ runtime cost from application, database or instrumentation effects. Express reached `httpRouter::dispatch` feedback/native-promotion events in source and program while recording no trace attempts in those lanes; AOT recorded trace attempts. This is reachability evidence for that workload, not a promotion-performance comparison.

The exact same GA1 service package was then profiled on both producers with the same runner and 40 Express plus 136 Blog responses per lane. Within each lane, across the four workload cells, the checked-loop counter share fell from **18.474% to 0.001281%** in source and **0.001370%** in program; AOT fell from **0.18315% to 0.001414%**. The reference v5 `checkedInstructions` and candidate v40 `checkedLoopSteps` are compared as checked-loop budget quanta including terminators, not elapsed-time values. In every current-candidate cell, `checkedDispatchSteps` matched `checkedLoopSteps`; the five remaining source/program/AOT dispatches were all `CALL_HOST`. Separately, the exact candidate has matched ARM64 GA1 ABBA public-read timing and Node-control evidence. The exact aec27 producer has now passed the complete VJ correctness prerequisite. The matched measurements still do not attribute latency gains to native-baseline execution: the candidate cohort has only five checked CALL_HOST dispatches, and AOT p50/p99 regress against GA1. Checkpoint 1.5 remains open; no checkpoint or GA credit is added. ARM64 P1 remains **0/1 accepted**, canonical GA **18/26 (69.23%)**, scoped follow-up **20/35 (57.14%)**, accepted optimization contracts **3/7**, and P2 **0/1**. x86 remains correctness-only. [Matched counter comparison](evidence/native-arm64-p1-aec27-service-function-profile-20261111-local/matched-counter-comparison.json) (unavailable) · [ABBA comparison](evidence/native-arm64-p1-aec-vs-ga1-abba-20261111-local/comparison.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-aec27-service-function-profile-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p1-aec27-service-function-profile-20261111-local/evidence-files.sha256.json) (unavailable).

### 2026-11-11 ARM64 stale-candidate cancellation

Candidate derivation now observes both the component's plan-invalidation epoch and a dedicated source-body-publication epoch at its existing cancellation checkpoints. The separate body epoch covers a published lazy body that predates any component plan; the broader retry epoch is deliberately excluded because ordinary plan publication advances it without changing source bodies. If either relevant generation changes while background derivation is running, the worker stops and discards the partial candidate. The candidate retains its immutable program owner for the predicate lifetime; explicit runtime shutdown still uses the same cancellation flag. A deterministic `ComponentJobRuntime` regression queues candidate work behind occupied compiler workers, publishes a previously materialized lazy source body, verifies that only the body/retry epochs advance, then confirms cancellation and checked fallback result `42`. The full `test-component-product` gate passed for both Debug and ReleaseFast on the exact `aarch64-macos.27.2...27.2-none` target. The ReleaseFast product SHA-256 is `6ef4b370d783240e853538bd2013ffe90fde9116ec40544c1ed1d22fc1f25335`; its `CPP-BUILD.json` receipt SHA-256 is `8d67d4f3385ed1c6c92359280f76b79819e25681e4a7bc1e5b20583e7aaf8b92`. This reduces wasted candidate work on a reachable invalidation path; it does not establish a latency or memory-bound improvement. P2 remains **0/1**, accepted optimization contracts **3/7**, scoped checkpoints **20/35 (57.14%)**, and canonical GA **18/26 (69.23%)**. x86 remains correctness-only.

Candidate retries cancelled by source-body publication now wait one second before retrying; epoch changes during that interval cannot bypass the coalescing window. The exact ARM64 ReleaseFast GA1 service profile passed the same 40 Express and 136 Blog responses per lane across source, program and AOT. Source Blog API candidate work fell from 74 submissions / 73 cancellations on the uncapped v41 producer to 2 submissions / 1 cancellation on v42, with one successful publication; the aec27 reference recorded 7 / 6. Blog migration fell to one attempt. Canonical response hashes and normalized database effects match across all lanes. The ARM64 Debug `test-component-product` gate, including retry cooldown and source-publication cancellation coverage, passed; v42 itself was built ReleaseFast and passed the scoped service workload. This accepts the retry-amplification correction, not a performance improvement: P1 remains **0/1**, canonical GA **18/26 (69.23%)**, scoped follow-up **20/35 (57.14%)**, accepted optimization contracts **3/7**, and P2 **0/1**. x86 remains correctness-only. [Analysis](evidence/native-arm64-p1-aec-v42-stale-source-retry-profile-20261111-local/analysis.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-aec-v42-stale-source-retry-profile-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p1-aec-v42-stale-source-retry-profile-20261111-local/evidence-files.sha256.json) (unavailable).

### 2026-11-11 ARM64 v42 current-producer ABBA

The v42 ARM64 ReleaseFast producer (`9e9e1c628abb627963dfff68fce5b668986c81cc206979477dde85257ee4bc42`) was compared with the exact GA1 ARM64 ReleaseFast producer (`46f1662681c0a8f40ea31231f1a9c1deabeca3e8c59c19b8b6b4228e6e7e3a7f`) using the same retained public-read package, fixture, runner, standard library, 16-block counterbalanced order, and eight paired block means as the prior aec27 acquisition. All 2,621,440 responses passed body/header validation and independent replay; normalized lane/round responses and fixture states matched across blocks. The 1 GiB acquisition budget was satisfied at 595,573,827 bytes.

| Lane | p50 | p95 | p99 | Throughput | CPU per response |
|---|---:|---:|---:|---:|---:|
| Source | 0.848 (0.805–0.893) | 0.579 (0.479–0.701) | 0.976 (0.758–1.256) | 1.409 (1.347–1.473) | 0.735 (0.694–0.779) |
| Program | 0.854 (0.841–0.868) | 0.598 (0.536–0.667) | 1.001 (0.915–1.095) | 1.412 (1.377–1.448) | 0.743 (0.702–0.786) |
| AOT | 1.030 (1.011–1.049) | 0.701 (0.628–0.783) | 1.181 (1.090–1.280) | 1.185 (1.157–1.215) | 0.850 (0.814–0.888) |

Cells show candidate/GA1 geometric ratios with paired 95% confidence intervals; latency and CPU below 1 and throughput above 1 favor the candidate. Against the interleaved Node v24.14.1 lane, candidate VJ/Node p50 ratios were 1.186–1.191, p95 0.771–0.773, p99 0.708–0.735, throughput 1.024–1.030 (intervals include parity), and CPU per response 0.730–0.738. The service comparison shows source/program median and tail improvements against GA1, while AOT p50 and p99 regress. It does not isolate the incremental v42 retry-coalescing effect, nor attribute the end-to-end gains to typed-slot native-baseline execution; the matched profile's remaining checked dispatches are host-effect-boundary `CALL_HOST` operations. This is scoped ARM64 evidence only: P1 remains **0/1**, accepted optimization contracts **3/7**, scoped follow-up **21/35 (60.00%)**, and canonical GA **18/26 (69.23%)**. x86 remains correctness-only. [Result](evidence/native-arm64-p1-aec-v42-stale-source-retry-abba-20261111-local/result.json) (unavailable) · [Comparison](evidence/native-arm64-p1-aec-v42-stale-source-retry-abba-20261111-local/comparison.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-aec-v42-stale-source-retry-abba-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p1-aec-v42-stale-source-retry-abba-20261111-local/evidence-files.sha256.json) (unavailable).

### 2026-11-11 ARM64 P4 request-correlation counter-check

The fbbb ARM64 ReleaseFast producer's concurrency-16 public-read correctness diagnostic joined all 1,728 VJ responses one-to-one to HTTP and request-stage records; all 2,304 responses passed validation. Program `/api/posts` handler tails covaried with scheduler-advance CPU, native argument-transfer CPU, and database owner-accept delay in this instrumented diagnostic, but the existing uninstrumented same-producer ABBA does not reproduce a stable program-only tail: program mean round-P95 exceeded source in only 2 of 8 paired phases and was lower in 6. No runtime change is justified by the diagnostic association. P4 remains open: both uninstrumented acquisitions show strong host-busy/P95 association, so the next attribution step is a qualified low-contention ARM64 run using the same producer, fixture, workload, and response checks. This diagnostic changes no checkpoint count: scoped follow-up remains **21/35 (60.00%)**, accepted optimization contracts **3/7**, and canonical GA **18/26 (69.23%)**; x86 remains correctness-only. [Correlation analysis](evidence/native-arm64-p4-request-correlation-concurrency16-windowed-20261111-local/request-correlation-concurrency16-analysis.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p4-request-correlation-concurrency16-windowed-20261111-local/acquisition-plan.json) (unavailable) · [First ABBA](evidence/native-arm64-p4-phase-currentproducer-target271-20261111-local/route-tail-analysis.json) (unavailable) · [Replica 2](evidence/native-arm64-p4-phase-currentproducer-target271-20261111-replica2-local/replication-comparison.json) (unavailable).


### 2026-11-11 ARM64 P1 v42 complete VJ correctness prerequisite

The exact v42 ARM64 ReleaseFast producer `9e9e1c628abb627963dfff68fce5b668986c81cc206979477dde85257ee4bc42` passed the complete VJ correctness prerequisite across all 14 required roles. The gate binds the producer, build receipt, 4,154-entry source inventory, frozen verifier set, owner receipts, input snapshots, and clean process retirement. Its status is `passed-vj-complete-prerequisite`; Node comparisons were not run, and three cross-runtime replacement scopes remain outside this prerequisite. [Gate](evidence/native-arm64-complete-prereq-v42-20261111-local/complete-correctness-gate.json) (unavailable) · [Acquisition plan](evidence/native-arm64-complete-prereq-v42-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-complete-prereq-v42-20261111-local/assembled/manifest.json) (unavailable).

This resolves the exact-v42 correctness prerequisite only. P1 remains **0/1** and checkpoint 1.5 remains open: the matched profile has five remaining checked dispatches, all `CALL_HOST`, so current end-to-end evidence does not isolate the typed-slot native-baseline effect. Scoped checkpoints remain **21/35 (60.00%)**, accepted optimization contracts **3/7**, and canonical GA **18/26 (69.23%)**. x86_64 remains correctness-only.


### 2026-11-11 ARM64 v42 candidate-memory pressure screen

The automatic-promotion path audit confirms that `ComponentJobRuntime` obtains one promotion memory owner and passes it through candidate derivation and closure-map construction. Captured tables, storage linking, initialization order, candidate closure caches and the retained closure map use that owner; original-generation lazy closure caches also use `original->promotion_memory_owner()`, which is the same owner for this runtime path. It also found and fixed a reachable escape in `CheckedProgramTablesCodec::encode_impl`: its sorted host-identity map copies now use the supplied scratch resource, so candidate unit encoding charges them to the promotion owner. The v42 ARM64 ReleaseFast profile therefore measures the combined candidate and original promotion-owned allocation peak for all eight source/program workload cells. All eight are within the 67,108,864-byte quota; the maximum is 66,739,102 bytes for source `blog/api`, leaving 369,762 bytes (0.551%). These counters cover requested bytes routed through `ComponentCandidateMemory` and registered external reservations, not allocator overhead, unregistered platform allocations or total process RSS. The source audit and existing profile do not alone close P2. [Profile analysis](evidence/native-arm64-p1-aec-v42-stale-source-retry-profile-20261111-local/analysis.json) (unavailable) · [Memory accounting owner](../../engine/cpp/include/vj/component_candidate_memory.hpp) · [Derivation and closure path](../../engine/cpp/include/vj/checked_optimized_generation.hpp) · [Candidate unit codec](../../engine/cpp/include/vj/checked_program_tables_codec.hpp).

P2 remains **0/1**. The owner-sharing path is traced, and the codec's reachable host-map scratch now follows that owner. Continue the transitive audit through the remaining freeze/admission path; reuse the existing v42 profile unless a reachable, material unregistered allocation is found. x86 evidence remains correctness/resource-accounting only and is not used for ARM64 performance comparison. Scoped checkpoints remain **21/35 (60.00%)**, accepted optimization contracts **3/7**, and canonical GA **18/26 (69.23%)**.

### 2026-11-11 ARM64 candidate type-table decode ownership

The remaining storage-unit admission path contained another reachable uncharged stage: `CheckedTypeGraphCodec` materialized its top-level rows and nested PMR fields on the default resource, while `CheckedProgramTablesCodec::Reader` copied serialized literals, function names and source paths through temporary `std::string` objects. The decoder now returns views into the encoded input for those transient reads and constructs the admitted type graph, node fields and graph rows with the supplied `ComponentCandidateMemory`. The focused `test-checked-storage-candidate-accounting` regression passed on `aarch64-macos.27.2.1...27.2.1-none` in Debug; it checks nested type-node allocator ownership, candidate string ownership, wire parity and rollback/release behavior. The exact ARM64 ReleaseFast build also completed, but this source change requires a new candidate-memory workload profile before the prior v42 high-water numbers can qualify it. P2 remains **0/1** and no GA credit is added; canonical GA remains **18/26 (69.23%)**, scoped checkpoints **21/35 (60.00%)**, and accepted optimization contracts **3/7**. x86 remains correctness-only.

### 2026-11-11 ARM64 type-table decode candidate-memory profile

The current ARM64 ReleaseFast producer (`8a6bf686fc5ad0a144ce73482f0c0d48ba2e28ad191a5f54f4db5969067aae58`; build receipt `b9d92cf5d3613344d682a574fe57cdfc809d627007559dc7c76356cffb3fea64`) repeated the retained GA1 workload after candidate-owned type-table decoding. Source, program and AOT each passed 40 Express and 136 Blog responses; canonical response hashes and normalized database state matched across lanes. All eight source/program candidate-memory profiles remained within the 67,108,864-byte quota:

| Lane | Express | Blog API | Migration | Worker |
|---|---:|---:|---:|---:|
| Source | 62,280,547 | 59,029,239 | 12,092,148 | 63,417,241 |
| Program | 62,202,983 | 61,776,817 | 12,422,581 | 63,087,684 |

The maximum is **63,417,241 bytes** for source `blog/worker`, leaving **3,691,623 bytes** (5.50%). The prior v42 maximum was 66,739,102 bytes and also met quota; this current producer includes multiple source changes, so the difference is not attributed solely to type-table decoding. The source trace confirms candidate ownership from derivation through capture, storage-unit decode, type-graph allocation and freeze/admission; persisted artifact decode is a separate path. These counters include requested bytes routed through `ComponentCandidateMemory` and registered external reservations, not allocator overhead, unregistered platform allocations or process RSS.

This closes the newly identified decode-path measurement only. P2 remains **0/1** pending its full allocation audit and workload/lifecycle gates; no optimization-contract or GA credit changes. The acquisition plan, source snapshot manifest, all 12 profiles, logs, analysis and checksummed manifest are retained in [the ARM64 P2 profile](evidence/native-arm64-p2-typegraph-decode-memory-profile-20261111-local/acquisition-plan.json) (unavailable). ARM64 ReleaseFast is the only performance target here; x86 remains correctness-only.

### 2026-11-11 ARM64 candidate type-graph comparison scratch accounting

The candidate closure linker compares relocated function and parameter types through `CheckedTypeGraph::relocatable_equivalent`. Both structural comparison methods used an ordinary `std::unordered_set` for visited node pairs, so this temporary memory escaped the candidate quota. Their visited-pair sets now use the graph's PMR resource, and the comparison methods allow allocation-budget exceptions to reach the candidate task boundary. The focused ARM64 Debug `test-checked-storage-candidate-accounting` regression passed; it verifies both comparison methods raise the candidate owner's observed peak and reject an over-budget comparison without retaining a failed allocation.

The rebuilt ARM64 ReleaseFast producer (`b979765ec68aa90387840b20f1412099c31b2f3bd839dba06e42aac8806775b2`; receipt `a8fe7639f04ec66d53877ec4ac67bf9bb6fb1f507620cff693afe974bfdd960b`) passed the retained GA1 source/program/AOT correctness workload: 40 Express and 136 Blog responses per lane, with canonical response hashes and normalized database state matching. All eight source/program candidate-memory profiles remained within the 67,108,864-byte quota:

| Lane | Express | Blog API | Migration | Worker |
|---|---:|---:|---:|---:|
| Source | 62,280,547 | 59,029,239 | 12,092,148 | 63,417,241 |
| Program | 62,202,983 | 61,776,817 | 12,422,581 | 63,087,684 |

The maximum remains **63,417,241 bytes** for source `blog/worker`, leaving **3,691,623 bytes** (5.50%). This is a fresh producer profile, not a controlled comparison isolating the scratch-set change. Evidence totals 56,686,275 bytes against its 134,217,728-byte budget; all 714 listed files verify against the retained SHA-256 manifest, and the run process group retired normally. These counters cover requested bytes routed through `ComponentCandidateMemory` and registered external reservations, not allocator overhead, unregistered platform allocations or process RSS. No performance score was collected. P2 remains **0/1** pending the remaining transitive allocation audit and workload/lifecycle gates; canonical GA remains **18/26 (69.23%)**, scoped follow-up **21/35 (60.00%)**, and accepted optimization contracts **3/7**. x86 remains correctness-only. [Analysis](evidence/native-arm64-p2-typegraph-comparison-memory-profile-20261111-local/analysis.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p2-typegraph-comparison-memory-profile-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p2-typegraph-comparison-memory-profile-20261111-local/evidence-files.sha256.json) (unavailable).

The next bounded source audit covered closure linking and final CFG/type admission. `CheckedProgramTablesLinker::link_closure` routes its package maps and linker workspaces through the candidate resource; the nested table linker and type-graph linker do likewise when a candidate owner is supplied. `validate_program_metadata` and `admit_cfg_type_transfers` select that owner as scratch, while admitted rows use it as retained storage. The ordinary allocator branch is used only when these APIs run without a candidate owner. Persisted storage-unit decoding is a separate input-loading path, and the deferred-body publication helper has no implementation caller in the audited path. No additional reachable uncharged container was found in this slice, so no code change or new profile was warranted. The remaining transitive audit and P2 workload/lifecycle gates are still open; counts remain P2 **0/1**, canonical GA **18/26 (69.23%)**, scoped follow-up **21/35 (60.00%)**, and accepted optimization contracts **3/7**.

The following freeze slice in `CheckedComponentProgram::build` also keeps retained body snapshots, signature rows, call-site indices/maps and the deferred plan/call-site builder payloads on `ComponentCandidateMemory`. The type-erased builders use `ComponentCandidateFunction`, whose model and control block are allocated through the candidate allocator; error `std::string` construction is diagnostic output rather than retained candidate state. No additional reachable large default-allocator payload was found in this slice. P2 remains **0/1**; this source audit adds no memory-profile or acceptance credit.

The asynchronous promotion boundary also retains candidate state through the same owner: the queued task node, completion state, operation closure and `CandidateWork` control block use `ComponentCandidateFunction` or `component_candidate_make_shared`; candidate worker stack and the bounded error buffer use registered external reservations. `stop_candidate_work` requests cancellation and consumes the completion before releasing the work state, while the compiler-pool task keeps its captures alive until the worker returns. The existing candidate lifecycle regression covers queued cancellation after source-body publication, stop/retry behavior, allocation pressure and checked execution afterward; it was not rerun during this source review. No additional uncharged candidate allocation or actionable lifecycle defect was found in this slice. This does not close the remaining P2 workload, coverage or quantitative gates, and changes no acceptance count.

The ARM64 emitter's retained and temporary native-code allocations also use the candidate owner. `CandidateCodeHolder` charges every AsmJit arena allocation and reallocation through an external reservation; `DirectCodeMemory` charges executable mappings and auxiliary unwind storage, while function ranges, relocation plans and retained versions use candidate allocators. Ordinary `std::string` allocations in this path are limited to error text and optional profile phase names; they are not retained candidate code state and remain outside the byte counter. This closes the emitter/code-mapping slice of the static owner audit only. It does not turn the 64 MiB per-generation quota into a process RSS bound, nor explain the observed RSS increase; no code or performance claim changes.

### 2026-11-11 ARM64 async-resume feedback across candidate generations

Source/program Express profiling showed 38 checked await resumes split across two tier owners (31/7) without reaching the per-owner threshold of 32. Candidate generations copied the predecessor's async-resume count once, so later resumes from admitted predecessor frames did not continue contributing to the live generation. `ComponentExecutionTiers` now shares a weak latest-generation link across the replacement lineage and forwards late feedback after validating the exact closure map; the forwarding state does not keep retired generations alive. The ARM64 ReleaseFast scoped diagnostic passed for source, program and AOT. For Express `httpRouter::dispatch` (function 186), source recorded 30/8 owner observations and one threshold event, program 31/7 and one event, and AOT 38 and one event; owner-attribution drops were zero. Each lane validated 40 Express and 136 Blog responses, and canonical response and database-state comparisons matched. The component-product Debug gate also passed. No performance timings or Node comparison were collected, so this is not performance or GA checkpoint credit. Canonical GA remains **18/26 (69.23%)**, scoped follow-up **21/35 (60.00%)**, accepted optimization contracts **3/7**, and P1 remains **0/1**; x86 remains correctness-only. [Result](evidence/native-arm64-p1-async-resume-generation-forwarding-v40-20261111-local/result.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-async-resume-generation-forwarding-v40-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p1-async-resume-generation-forwarding-v40-20261111-local/evidence-files.sha256.json) (unavailable).

The replacement-lineage forwarding slot is now allocated with `ComponentCandidateMemory`, so its shared state and control block are charged to the candidate quota. ARM64 Debug `test-checked-storage-candidate-accounting` and `test-component-product` passed, and the ARM64 ReleaseFast build succeeded. A post-change ReleaseFast source/program profile validated 40 Express and 136 Blog responses per lane; canonical responses and normalized database state matched. All eight candidate-memory peaks remained below the 67,108,864-byte quota:

| Lane | Express | Blog API | Migration | Worker |
|---|---:|---:|---:|---:|
| Source | 62,280,563 | 59,029,255 | 10,457,661 | 63,417,257 |
| Program | 62,202,999 | 61,744,457 | 12,422,581 | 63,087,700 |

The maximum is **63,417,257 bytes**, leaving **3,691,607 bytes** (5.50%). It is 16 bytes above the preceding profile's maximum; this is the measured profile delta, not a timing result. The acquisition retained 466 files totaling 29,874,103 bytes under its 134,217,728-byte budget, and every file matched the sealed manifest. Source migration and source API each recorded one failed candidate-generation attempt; both raw profiles report `optimized candidate cancelled` as the last failure. Candidate preparation is canceled when its plan or source-body epoch is invalidated, but this profile does not identify which epoch changed. The API's async-JIT attribution separately lists settled `no-profitable-version` failures for functions 181 and 338; those belong to a different counter and do not explain the candidate-generation cancellation. Instrumented metrics are unknown and no performance score was collected. P2 remains **0/1**, accepted optimization contracts **3/7**, and canonical GA **18/26 (69.23%)**; x86 remains correctness-only. [Result](evidence/native-arm64-p2-lineage-owner-profile-20261111-local/memory-summary.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p2-lineage-owner-profile-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p2-lineage-owner-profile-20261111-local/evidence-files.sha256.json) (unavailable).

### 2026-11-11 ARM64 typed-slot and long-lived worker trace audit

In the same source/program Blog and Express workloads, checked dispatch totals were five per lane: four Blog API and one Express; Blog migration and worker recorded zero. Every residual dispatch was opcode 13 (`CALL_HOST`), so these inputs identify no non-host typed-slot hotspot that would justify widening native-baseline eligibility. This is a workload-bounded result, not a claim about unmeasured workloads. [Source API](evidence/native-arm64-p2-lineage-owner-profile-20261111-local/profiles/source/blog/api/tier-observations.json) (unavailable) · [Source Express](evidence/native-arm64-p2-lineage-owner-profile-20261111-local/profiles/source/express/tier-observations.json) (unavailable) · [Program API](evidence/native-arm64-p2-lineage-owner-profile-20261111-local/profiles/program/blog/api/tier-observations.json) (unavailable) · [Program Express](evidence/native-arm64-p2-lineage-owner-profile-20261111-local/profiles/program/express/tier-observations.json) (unavailable).

The Blog worker trace gap has a concrete owner-boundary cause. `publishWorker::runLoop` recorded 41 async-resume observations and crossed the 32-observation trace threshold; a trace plan was built and published at about 10.084 seconds, yet both source and program profiles recorded zero trace attempts. The scheduler changes its current generation for new jobs, while each existing slot retains its pinned `job_generation`; late async-resume heat is forwarded to the latest tier owner. A long-lived worker therefore feeds and compiles trace in the successor owner while its active continuation remains bound to the earlier owner. This explains the observed publish-without-execution case. The existing `ClosureMap` proves compatible closure creation sites and storage, not equivalence of a suspended frame's value layout or operation ownership, so it is insufficient by itself to rebind this continuation. Safe continuation rebinding at the await boundary is not implemented or validated; do not count this trace publication as coverage or performance credit. [Source worker observations](evidence/native-arm64-p2-lineage-owner-profile-20261111-local/profiles/source/blog/worker/tier-observations.json) (unavailable) · [Source worker trace](evidence/native-arm64-p2-lineage-owner-profile-20261111-local/profiles/source/blog/worker/trace.jsonl) (unavailable) · [Program worker observations](evidence/native-arm64-p2-lineage-owner-profile-20261111-local/profiles/program/blog/worker/tier-observations.json) (unavailable).

### 2026-11-11 ARM64 pinned-owner async trace feedback

The owner-boundary fix records each async resume on a still-promotable pinned tier owner before forwarding it to the successor. Existing frames can therefore use traces compiled from their own checked program and plans; new jobs continue to receive successor feedback. This avoids rebinding suspended-frame storage, closures, or operations. The candidate-lineage regression now requires both owners to cross their threshold independently. ARM64 Debug `test-component-product` passed, and `make release` built the ARM64 ReleaseFast producer (`05469ba476c6b3951c488c1d54bfe22f6c4782914fac113aebd50e47806c4d07`).

The equivalent source/program Blog worker profile changed `publishWorker::runLoop` (function 11) from 0 trace attempts and 0 trace instructions in each lane to 18 attempts, 18 exits and 9 trace instructions, and `publishWorker::runOnce` (function 13) from 0 attempts and 0 trace instructions to 41 attempts, 41 exits and 43 trace instructions. Both functions had the same 41 and 63 async resumes, respectively, before and after. All 59 exits per lane were normal `Return` (11), `Await` (39) or `Continue` (9) exits; 52 trace instructions completed. The source/program service diagnostic passed 40 Express and 136 Blog responses per lane, and canonical responses plus normalized database state matched. This restores execution coverage for the previously published-but-unused traces; it does not establish a speedup. No performance metrics, Node ratio or confidence interval were collected. The sealed evidence is [the result](evidence/native-arm64-p2-async-trace-pinned-owner-20261111-local/result.json) (unavailable), [acquisition plan](evidence/native-arm64-p2-async-trace-pinned-owner-20261111-local/acquisition-plan.json) (unavailable) and [file manifest](evidence/native-arm64-p2-async-trace-pinned-owner-20261111-local/evidence-files.sha256.json) (unavailable). No optimization contract closes from this diagnostic; canonical GA remains **18/26 (69.23%)**, scoped follow-up **21/35 (60.00%)**, accepted optimization contracts **3/7**, and P3 remains **0/1**. x86 remains correctness-only.

The standalone ARM64 ReleaseFast worker lifecycle gate now also passes in source, checked-program and AOT lanes after each lane published and executed a trace, waited five seconds, and exited 0 after SIGTERM without forced kill. Source/program recorded 21 attempts, 23 completed instructions and 21 exits; AOT recorded 20/40/20. Exit reasons reconciled, orphan counts were zero, and the producer SHA was `05469ba476c6b3951c488c1d54bfe22f6c4782914fac113aebd50e47806c4d07`. The first attempt exposed a stale checker predicate: it waited only for `cpp.component-tier.trace-published`, while the producer emitted `cpp.component-tier.trace-published.function.total`; the checker now accepts both the base phase and function-attributed phases. The failed raw attempt is retained. This closes the standalone execution/cancellation check for these lanes only; invalidation fallback and measured benefit remain open, so P3 stays **0/1**, canonical GA **18/26 (69.23%)**, scoped follow-up **21/35 (60.00%)**, and accepted optimization contracts **3/7**. x86 remains correctness-only. [Result](evidence/native-arm64-p2-async-trace-standalone-cancel-20261111-local/result.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p2-async-trace-standalone-cancel-20261111-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p2-async-trace-standalone-cancel-20261111-local/evidence-files.sha256.json) (unavailable).

### 2026-11-11 ARM64 automatic candidate-generation path audit

The current product path does run whole-program candidate promotion: `ComponentProductSession` enables native promotion after initialization, the optimized-feedback threshold marks non-AOT tiers hot, and each `ComponentJobPump::pump` services candidate work. `ComponentJobRuntime` then derives a complete checked generation, prepares closure and host proofs, and publishes replacement tiers and job operations. The candidate shares the existing shape/value authority and runtime heap/reference/root owners; it does rebuild checked-program metadata. Older statements in the design history that whole-program candidate publication was disabled predate this current path and do not describe the present product flow.

The retained ARM64 ReleaseFast source/Blog/API profile recorded two candidate attempts: one canceled and one published. The observed candidate reservation peak was **66,751,486 bytes** against **67,108,864 bytes** (99.47%); the raw profile attributes the cancellation to `optimized candidate cancelled`, without identifying whether the plan or source-body epoch changed. This establishes that the near-quota derivation is reachable in a representative product workload, not that it caused the process-RSS increase or improved performance. It adds no P1, P2, GA, or optimization-contract credit. The next useful measurement is per-attempt phase and outcome attribution for this exact ARM64 lane before changing admission or generation semantics. [Cost profile](evidence/native-arm64-p1-typedslot-function-opcode-20261111-local/current-candidate/source/blog/api/cost.json) (unavailable) · [Producer and workload acquisition](evidence/native-arm64-p1-typedslot-function-opcode-20261111-local/acquisition-plan.json) (unavailable).

### 2026-11-12 ARM64 candidate-generation owner allocation boundary

`ComponentCandidateMemory::create_child_owner` previously allocated the child owner and its `shared_ptr` control block on the global heap, then registered only the child object size against the parent quota. The allocation could therefore occur before the promotion owner had enough reserved capacity. The child is now created with `std::allocate_shared` using an allocator backed by the parent promotion owner, so the object and control block are both charged before allocation. The focused ARM64 Debug `component-candidate-memory` module passed its saturated-parent rejection and release-accounting checks; the isolated component-product module `candidate_generation_clone_accounts_tables_and_cleanup_rows` passed as well.

The exact ARM64 macOS ReleaseFast producer (`c7e53e8ee1a4ac13aacd4c5e87ecf9a0b4089998666c089287844f587702e7f6`, target `aarch64-macos.27.2.1...27.2.1-none`) passed the retained source/program/AOT service workload: 40 Express and 136 Blog responses per lane, with canonical responses and normalized database state matching. All eight source/program candidate-memory peaks stayed below the **67,108,864-byte** quota:

| Lane | Express | Blog API | Migration | Worker |
|---|---:|---:|---:|---:|
| Source | 62,280,707 | 59,029,399 | 10,457,805 | 63,417,401 |
| Program | 62,203,143 | 61,776,977 | 12,422,725 | 63,087,844 |

The maximum was **63,417,401 bytes**, leaving **3,691,463 bytes** (5.50%). This is bounded requested-allocation accounting through `ComponentCandidateMemory` and registered external reservations; it is not a process-RSS bound or performance result. Evidence retained **56,507,542 bytes** under its **134,217,728-byte** budget, and every listed file verified against the sealed manifest. This closes the child-owner allocation boundary and refreshes its candidate-memory workload profile only. P2 remains **0/1** pending full workload/error/input equivalence, active-query cancellation and shutdown races, five-tier coverage and invalidation, and quantitative acceptance; no GA credit is added. x86 remains correctness-only. [Analysis](evidence/native-arm64-p2-child-owner-memory-profile-20261112-local/analysis.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p2-child-owner-memory-profile-20261112-local/acquisition-plan.json) (unavailable) · [Evidence manifest](evidence/native-arm64-p2-child-owner-memory-profile-20261112-local/evidence-files.sha256.json) (unavailable).

### 2026-11-12 GA module isolation and ARM64 typed-slot denominator reconciliation

The GA runner has 15 independently selectable acceptance modules. Each module owns its input fingerprint, receipt, ephemeral-port declarations and evidence location; execution no longer keeps a second module-ID map for port or evidence routing. Each invocation uses private HOME/TMP/cache paths and module-specific evidence, and serializes only duplicate runs of that same module. The exact ARM64 ReleaseFast producer currently has **15/15** current receipts; `tests.unit.test_ga_module_runner` verifies all modules' private paths, declared ports and evidence locations. This module count is separate from cumulative release qualification and does not close P1.

For exact producer `c7e53e8ee1a4ac13aacd4c5e87ecf9a0b4089998666c089287844f587702e7f6`, the retained 12 cost profiles provide a comparable logical-opcode denominator: typed-slot `validated-opcode-dispatches` divided by native `logical-vj-opcode-attempts`. Source is **5/80,995 baseline attempts (0.006173%)** and **5/322,607 across native tiers (0.001550%)**; program is **5/78,884 (0.006338%)** and **5/293,384 (0.001704%)**; AOT is **5/38 baseline attempts (13.157895%)** and **5/285,719 across native tiers (0.001750%)**. The AOT baseline-only ratio is dominated by its small denominator. These are logical VJ opcode counts, not machine-code instructions, CPU time, or an optimization delta; the service workload's five typed-slot operations per lane are all `CALL_HOST`, so no pure checked operation was found to justify widening baseline eligibility. P1 remains **0/1** pending a safe candidate and matched before/after performance evidence. [Analysis](evidence/native-arm64-p1-currentproducer-tier-attribution-c7-20261112-local/analysis.json) (unavailable).

The tier coverage check exposed a normalizer defect: v42 raw cost profiles carried `maxOwnerReservedBytesAfterAttempt`, but normalized `tier-observations.json` omitted it because the retention branch only recognized v41. The normalizer now retains the field for both schemas; 57 service-correctness oracle tests pass. Existing archived observations are unchanged, so this source fix does not retroactively validate the failed aggregate.

### 2026-11-12 VJBlog GA module closure and producer isolation

The isolated VJBlog GA catalog now has **41/41** current receipts for ARM64
ReleaseFast producer `ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456`.
The final service-equivalence module consumed the six accepted source/program/AOT
Express and Blog workload receipts, confirmed equal canonical response hashes,
and confirmed equal semantic Blog database state across all three lanes. It did
not rerun those workloads or measure performance. Individual module selection
now consumes the caller-selected producer without rebuilding it; only the full
`--all` entrypoint owns producer construction. This prevents a single isolated
module from mutating the shared producer used by other receipts. Module
acceptance is separate from the canonical GA ledger: canonical GA remains
**18/26 (69.23%)**, P2 remains **0/1**, and x86 remains correctness-only.
[Final module result](evidence/vjblog-ga-modules/runs/aarch64-macos.27.2.1...27.2.1-none--ReleaseFast-llvm-static-none-macos-compiler-9ed78112344009d0/ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456/20261111T221429-828688000-service-correctness-equivalence/result.json).

### 2026-11-12 GA module Python dependency ownership

The module fingerprint previously included each Python checker owner but not
its transitive local imports. A change to a helper such as
scripts/build/release/stage_cpp_runtime.py could therefore leave service
correctness receipts current. Python checker owners now fingerprint their
local import closure. The runner unit suite passed **41/41** tests. This
invalidated only the six service workload/lane receipts and their dependent
equivalence receipt; the other 34 modules stayed current. All seven affected
modules passed again on ARM64 macOS ReleaseFast producer
ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456, restoring
the module ledger to **41/41**. This repairs module-receipt ownership and
revalidates those scoped service checks; canonical GA remains
**18/26 (69.23%)**, P1 and P2 remain open, and no performance credit is added.

The same service-module audit found that six isolated HTTP lanes started their
own runtime and database but did not declare their server port to the runner.
Consequently, those services could bypass the runner's cross-process port
lease. The six modules now declare `BENCHMARK_PORT` or `VJBLOG_PORT`, and the
service checker consumes the leased value; standalone invocations still use
the checker's existing free-port path. The runner rejects lease declarations
without a fingerprinted owner. Unit tests cover lease consumption, invalid
values and standalone fallback. All six service lanes and their dependent
cross-lane equivalence module passed again on producer
`ad174b6c51fcaf5e99cd00116450a1d4170a9b14de465c8d6045bd5352e15456`, restoring
the catalog to **41/41**. This fixes test isolation, not the performance
optimization contract: P1 remains **0/1**, canonical GA remains
**18/26 (69.23%)**, and no performance credit is added.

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

### 2026-11-12 ARM64 Debug active database cancellation modules

The isolated `component-database-service` test modules `active_query_cancellation`
and `active_database_shutdown` both passed through the guarded ARM64 Debug build
for `aarch64-macos.27.2.1...27.2.1-none`. Query cancellation stopped the active
SQLite callback after 52 calls (below the one-million-call bound), retired the
task as cancelled, and reused the connection for `SELECT 42`. Shutdown retired
the active query and write after 59 and 45 callbacks respectively, released the
database lease and exclusive file lock, and preserved only the committed row.
Each invocation reported its own isolated module increment (`+1/1`). This
verifies the database owner's physical cancellation and shutdown cleanup in
Debug; it does not close P2's current-producer service-lane acceptance or add
performance/GA credit. Commands:

```sh
VJ_GA_TEST_MODULE=active_query_cancellation scripts/maintenance/vj_build.sh test-component-database-module
VJ_GA_TEST_MODULE=active_database_shutdown scripts/maintenance/vj_build.sh test-component-database-module
```

### 2026-11-12 ARM64 current-producer attribution and P2 lifecycle modules

The exact `ad174b6c…2e15456` ARM64 ReleaseFast Express/source profile passed all
40 response checks. Its sole checked dispatch was `http::serve` / opcode 13
`CALL_HOST`, identity `std.http.HttpServe`; the same producer's Blog API source,
program and AOT profiles each attributed all four checked dispatches to
`CALL_HOST`. Owner-drop counters were zero. These service samples therefore
contain no pure checked opcode candidate for widening native-baseline
eligibility; the host effects remain checked. The profile uses different
counter units from the historical 880,090 typed-slot figure and adds no P1
optimization credit. [Express analysis](evidence/native-arm64-p1-ad174-express-tier-attribution-20261112-local/analysis.json) (unavailable) ·
[Acquisition](evidence/native-arm64-p1-ad174-express-tier-attribution-20261112-local/acquisition-plan.json) (unavailable).

Two isolated ARM64 Debug P2 modules passed: lazy-body publication cancelled
the stale candidate while checked execution returned 42; the candidate
publication/invalidation/retry/stop fixture preserved checked result 73 and
recorded an 8,454,792-byte fixture peak. Each test module reported `+1/1`.
These are lifecycle correctness increments, not optimization-contract or
performance credit. P2 remains **0/1** pending complete service equivalence,
full tier/invalidation coverage and matched quantitative acceptance. [Module
analysis](evidence/native-arm64-p2-candidate-lifecycle-modules-20261112-local/analysis.json) ·
[Acquisition](evidence/native-arm64-p2-candidate-lifecycle-modules-20261112-local/acquisition-plan.json).

### 2026-11-12 ARM64 P1 isolated route-attribution modules

Two independent ARM64 ReleaseFast AOT diagnostic modules passed: `GET /api/posts` and `GET /api/metadata`. Each owns a separate evidence root, private producer-matched database and route-only workload; each validated 150 profiled requests after 20 warmups for both exact-target GA1 and `ad174`, with canonical response parity and database integrity. Each diagnostic leaf contributes **+1/1**, for **2/2** route-attribution modules.

The current producer attributes the largest route owner to `publicPostListRoutes::handlePosts` (17.989 ms over the captured request batch) and `publicFeedRoutes::handleMetadata` (8.186 ms). Both routes also share `httpPolicies::applyApiPolicies` (7.818/7.530 ms). Source inspection ties the route owners to the paginated joined post query/JSON response and six site-setting reads/JSON response; the shared owner performs request metadata, policy checks, rate limiting, dispatch and response policy work. These are aggregate current-producer CPU owners, not per-request p99 attribution. GA1 schema v5 lacks function-exclusive timing, so no cross-version function ratio is valid. This narrows the investigation but does not prove the cause of the AOT p99 tail or close P1: diagnostic modules **2/2**, P1 **0/1**, optimization contracts **3/7**, follow-up checkpoints **21/35 (60.00%)**, VJBlog modules **44/44**, canonical GA **18/26 (69.23%)**. x86 performance remains excluded. The next isolated module is request-correlated AOT route-p99 CPU attribution; the two completed route modules will not be rerun. [Analysis](evidence/native-arm64-p1-route-function-timing-modules-20261112-local/analysis.json) · [Posts receipt](evidence/native-arm64-p1-route-function-timing-modules-20261112-local/posts/module-receipt.json) · [Metadata receipt](evidence/native-arm64-p1-route-function-timing-modules-20261112-local/metadata/module-receipt.json).

### 2026-11-12 ARM64 P1 request/tier correlation modules

Two read-only ARM64 AOT modules passed: the `posts` and `metadata` response records were joined in request order to their matching per-request tier-event sequences. Each module owns a separate evidence root and adds **+1** to the shared module score, bringing isolated P1 diagnostic leaf modules to **4/4**. No service or profile was rerun. In the 150-request diagnostic samples, posts p50/p95/p99 were 0.509/0.563/0.625 ms; metadata were 0.336/0.398/0.538 ms. These instrumented values are diagnostic only. P95-tail tier patterns differed between the two routes, and no p95-tail event deoptimized. The only repeated optimized-feedback threshold is a counter/epoch update for AOT; it does not schedule JIT compilation, so it does not support a synchronous compile-pause explanation.

This narrows the P1 cause search but does not identify the p99 owner: tier events have no per-function CPU, and the function profiles aggregate CPU across requests. Next is one isolated request-level CPU/stack attribution module on the matched ARM64 AOT tail. Official progress is unchanged: P1 **0/1**, optimization contracts **3/7**, follow-up checkpoints **21/35 (60.00%)** with 14 modules pending, VJBlog GA modules **44/44**, canonical release gates **18/26 (69.23%)**. x86 performance remains excluded. [Correlation index](evidence/native-arm64-p1-route-request-tier-correlation-20261112-local/analysis.json) · [Function-owner analysis](evidence/native-arm64-p1-route-function-timing-modules-20261112-local/analysis.json).

### 2026-11-12 isolated ARM64 `/api/posts` request-span module

The current ARM64 ReleaseFast candidate passed the isolated `/api/posts` diagnostic module with 150/150 one-to-one request-ID/span matches, stable route responses, private database integrity, and a verified evidence manifest. Its measured p95 HTTP phases were 0.001 ms admission, 0.134 ms handler response, and 0.000 ms response write; the client p95 was 0.402 ms. These instrumented timings are attribution evidence only, not a performance comparison or P1 acceptance. This atomic module adds **+1**: P1 diagnostic children are **6/8**, and the single overall ledger is **104/128 (81.25%)**. The independent `/api/metadata` span module and P1 CPU/stack attribution remain pending; P1 remains open. [Posts result](evidence/native-arm64-p1-posts-request-level-http-spans-20261112-r3-local/result.json) · [Acquisition plan](evidence/native-arm64-p1-posts-request-level-http-spans-20261112-r3-local/acquisition-plan.json).

### 2026-11-12 isolated ARM64 `/api/metadata` request-span module

The current ARM64 ReleaseFast candidate passed a separate `/api/metadata` module with 150/150 one-to-one request-ID/span matches, stable route responses, private database integrity, and a verified evidence manifest. Measured p95 HTTP phases were 0.000 ms admission, 0.080 ms handler response, and 0.000 ms response write; client p95 was 0.307 ms. These instrumented timings are diagnostic only. This isolated module adds **+1**: P1 diagnostic children are **7/8**, and the shared score is **106/128 (82.81%)**. Only the separate request-level CPU/stack attribution diagnostic remains pending in this P1 family; the parent P1 performance contract remains open. [Metadata result](evidence/native-arm64-p1-metadata-request-level-http-spans-20261112-r3-local/result.json) · [Acquisition plan](evidence/native-arm64-p1-metadata-request-level-http-spans-20261112-r3-local/acquisition-plan.json).

### 2026-11-12 unified GA module score

The single overall progress source is [the master module ledger](vj-ga-module-progress-2026-11-12.json): **109/135 acceptance modules accepted (80.74%)**. It includes 44 VJBlog modules, 35 follow-up checkpoints, 26 release-gate modules, 23 P1/P2 diagnostic and lifecycle modules, and seven top-level optimization-contract modules. Each unique module contributes exactly one point after its own acceptance evidence is retained. All score families are represented as module rows in this catalog; family totals are views of the single score, not parallel scoring systems. Parent P1/P2 closure states remain status-only rollups and add no points.

The 18 accepted release-gate modules retain their recorded cumulative target and producer scope; the latest frozen ARM64 candidate remains not ready with 15 unresolved gates. The 14 remaining follow-up checkpoint modules and eight unaccepted release-gate modules are registered separately. Native ARM64 remains the only performance-qualification target; x86 remains correctness-only.

The P1 diagnostic family contributes **7/8** points; only request-level AOT CPU/stack attribution remains pending. The P2 diagnostic and lifecycle families contribute the remaining 15 points. The previously recorded concurrency-one module retained 16 ARM64 ReleaseFast ABBA blocks and independently replayed 2,621,440 responses; response and fixture parity passed. Its AOT p99 ratio was 0.989 (95% CI 0.763–1.282); route ratios for metadata, posts and health were 0.762 (0.535–1.085), 1.132 (0.796–1.609) and 1.046 (0.765–1.429). All intervals cross parity. This is consistent with load-sensitive tails relative to concurrency 16 but does not prove causation or identify the route-level CPU owner. P1 remains open until the parent performance contract passes. [Analysis](evidence/native-arm64-p1-public-read-concurrency1-abba-20261112-local/analysis.json) · [Receipt](evidence/native-arm64-p1-public-read-concurrency1-abba-20261112-local/module-receipt.json).


### 2026-11-12 ARM64 P1 AOT generated-code stack attribution module

The isolated `/api/posts` ARM64 AOT sample passed the registered diagnostic module. During the four-second process sample, 21,898 validated HTTP 200 requests completed with stable response content and private database integrity. Same-PID direct-code ranges uniquely mapped 296 generated-code sample IPs to VJ functions (101 ranges; zero ambiguous IPs). The leading inclusive frame counts are `httpPolicies::applyApiPolicies` (519), `publicPostListRoutes::handlePosts` (446), and `httpPolicies::requestMetadata` (322). They identify candidate owners for focused investigation, not exclusive CPU or per-request p99 cost. This module added **+1** to the then-current score: P1 diagnostic children **8/8**, shared module score **106/128 (82.81%)**, with 22 modules remaining at that point. The P1 parent performance contract remains open. The raw acquisition's aggregate status remains failed only because its multi-route digest aggregator expected an unrun metadata cell; the isolated posts cell and its evidence remain intact. Exact C++ producer source provenance is not established. [Receipt](evidence/native-arm64-p1-request-level-aot-cpu-stack-attribution-20261112-local/module-receipt.json) · [Analysis](evidence/native-arm64-p1-request-level-aot-cpu-stack-attribution-20261112-local/analysis.json) · [Raw isolated acquisition](evidence/native-arm64-p1-aot-posts-code-range-symbolization-20261112-r1-local/ad174-posts-symbolized-r1/result.json) (unavailable).

### 2026-11-12 unified module-score catalog update

The seven top-level optimization contracts are now explicit one-point modules in the master ledger, alongside VJBlog, follow-up checkpoint, release-gate and P1/P2 diagnostic/lifecycle modules. Three contracts are accepted (P4, P6, P7); P1, P2, P3 and P5 remain pending. This adds the previously unscored contract boundary to the denominator: the unified score is **109/135 (80.74%)**, with 26 modules pending. This is a scoring-catalog correction, not a loss of accepted work. The follow-up checkpoint family remains **21/35**, and release-gate evidence remains target/producer scoped. Both score checkers pass.

### 2026-11-12 optimized republish owner-transfer module

The isolated ARM64 Debug `artifact_checks_optimized_unit_derivation` module passed after optimized republication was changed to transfer the already-admitted function graph and type facts from its private intermediate owner into the final baseline publication. The module verified candidate-owner retention, bounded admission (11,751 peak reserved bytes in this fixture; peak-minus-one rejected with full release), optimized artifact round-trip, result `101`, and rejection of mismatched execution-layout policy. This adds **+1** scoped correctness point: the P1 diagnostic family is **9/9**, and the unified ledger is **110/136 (80.88%)**. This fixture does not measure workload-scale memory reduction; P1 remains open pending matched ARM64 performance and memory acceptance. [Module receipt](evidence/ga-modules/p1-optimized-republish-owner-transfer/module-receipt.json).

### 2026-11-12 P2 shared-budget and owner-local memory attribution

The candidate profile previously exposed the shared generation-budget high-water as `peakReservedBytes` and the child owner only after work retired. That did not distinguish parent/source allocations from the candidate owner's own peak, so their difference could not be interpreted as temporary candidate memory. The v43 profile now records both high-waters; tier validation enforces `ownerPeakReservedBytes <= peakReservedBytes`, and service normalization preserves both. An isolated ARM64 Debug module passed with a 40-byte parent allocation and 60-byte child allocation: the shared-budget peak exceeded the child-local peak, and the child reservation returned to zero after release. This adds **+1** diagnostic point: **111/137 (81.02%)**. It corrects attribution only; no workload-memory reduction or P2 performance closure is claimed. [Module receipt](evidence/ga-modules/p2-candidate-memory-owner-peak-attribution/module-receipt.json).


### 2026-11-12 P2 intermediate canonical-freeze RSS module

The redundant intermediate canonical component freeze and body materialization were removed after an exact-target ARM64 ReleaseFast B-A-A-B comparison. The elision was guarded by `canonical->execution_admitted()`; the canonical source had already been admitted, and the final component freeze still validates the resulting frame limits and runtime plans. All four runs passed the source/program Blog correctness workload and canonical cross-lane response and normalized database-state comparison. For the fully observed matched service processes, mean sampled peaks fell from 165,024 to 161,824 KiB (source API), 40,528 to 39,688 KiB (source worker), 117,888 to 114,696 KiB (program API), and 33,432 to 32,608 KiB (program worker). Migration sampling was incomplete and excluded. Rebuilding the retained A source produced the exact acquisition SHA `5a7ab8aff92e0e3e4ebc3ac3a258fd6605cba8e7dd4fbacdccf0f1a96ec35970`. This adds **+1** unique module: the unified ledger is **112/138 (81.16%)**. P2 remains open because its parent contract also requires invalidation, cancellation, resource bounds and matched performance evidence; this module does not claim latency or throughput improvement. [Module receipt](evidence/ga-modules/p2-intermediate-canonical-freeze-rss/module-receipt.json) · [ABBA comparison](evidence/native-arm64-p2-canonical-elision-rss-abba-20261112-local/comparison.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p2-canonical-elision-rss-abba-20261112-local/acquisition-plan.json) (unavailable).


### 2026-11-12 current-producer P1 Express host-effect attribution

The exact ARM64 ReleaseFast producer `5a7ab8aff92e0e3e4ebc3ac3a258fd6605cba8e7dd4fbacdccf0f1a96ec35970` passed 40 Express response validations in each source/program lane with matching canonical responses. The source profile recorded nine checked dispatch steps (five `LOAD_LOCAL`, then one each `STORE_LOCAL`, `FUNCTION_ID`, `CALL_DIRECT` and `CALL_HOST`); the program profile recorded one checked `CALL_HOST`. In both lanes, the only checked host call was module 10 ordinal 33, event drops were zero, and the native handoff was `CALL_HOST` with `HostDeferred` reason 10. The host callback completed 121 operations and deferred two in each lane. The residual is the real async host-effect boundary; checked execution continues to own the uncommitted effect, cancellation and cursor semantics. No wider eligibility change is supported by this profile. This adds **+1** scoped P1 attribution module: unified progress **113/139 (81.29%)**. The parent P1 contract remains open pending matched native performance, memory and Node evidence. [Module receipt](evidence/ga-modules/p1-current-express-host-effect-fallback/module-receipt.json) · [Analysis](evidence/native-arm64-p1-current-a-profile-express-20261112-local/analysis.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p1-current-a-profile-express-20261112-local/acquisition-plan.json) (unavailable).


### 2026-11-12 P2 candidate phase-timing attribution module

The exact ARM64 ReleaseFast producer passed all 12 isolated source/program/AOT × Express/Blog workload correctness cells, with canonical responses and normalized database state matching across lanes. Candidate phase accounting reconciled nine submitted attempts into seven publications and two cancellations; completed-worker, owner-observation and end-to-end samples matched, including cancellation exits. This adds **+1** diagnostic module to the unified score: **115/141 (81.56%)**, with 26 modules remaining. The source Blog API cell recorded a 74.498 ms maximum derivation and a 917.403 ms maximum owner-observation interval; the current polling path only observes completed work when the owner next enters `ComponentJobPump::pump()`. Attribution does not yet establish which owner-side operation accounts for that interval, so no performance gain is claimed. The next P2 step is to isolate that owner-poll gap and its request impact before changing scheduling. The parent P2 contract remains open. [Module receipt](evidence/ga-modules/p2-candidate-phase-timing-attribution/module-receipt.json) · [Analysis](evidence/native-arm64-p2-promotion-phase-profile-20261112-r2-local/analysis.json) (unavailable) · [Acquisition plan](evidence/native-arm64-p2-promotion-phase-profile-20261112-r2-local/acquisition-plan.json) (unavailable).
