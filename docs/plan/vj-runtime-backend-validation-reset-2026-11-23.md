# Runtime Backend Validation Reset

Date: 2026-11-23
Current status (R432): the sole ledger is **29/29 (100%)**. V3-05 passed the frozen native ARM64 VJBlog comparison in ten isolated triplets using the R289 C++ control, R429 Rust interpreter, and R431 Rust Cranelift. See the [acquisition summary](evidence/runtime-backend-validation/vjblog-rust-cpp-final-triplets-arm64-20261201-r432/acquisition/summary.json) and [receipt audit](evidence/runtime-backend-validation/vjblog-rust-cpp-final-triplets-arm64-20261201-r432/audit.json).

R352 was the historical full Rust/C++ ARM64 comparison before R432. Interpreter ratios (median, paired-bootstrap 95% CI) were throughput **1.3873×** [1.3729, 1.3974], startup **0.7911×** [0.7709, 0.7998], p95 **0.7772×** [0.7596, 0.8194], CPU/response **1.4093×** [1.3905, 1.4174], and peak RSS **0.4060×** [0.4035, 0.4072]. Cranelift ratios were throughput **1.1577×** [1.1469, 1.1658], startup **1.0525×** [1.0317, 1.0813], p95 **0.9896×** [0.9431, 1.0362], CPU/response **1.5302×** [1.4866, 1.5415], and peak RSS **0.6276×** [0.6150, 0.6298]. Both Rust lanes exceed the CPU/response limit; Cranelift also exceeds startup and has inconclusive p95 parity. The contrast—higher throughput and lower RSS alongside materially higher CPU per validated response in both Rust lanes—shows that throughput alone cannot establish resource parity; the shared Rust service/runtime work is the next profiling scope, not a proven single-function root cause. R292's 16.50% causal CPU reduction remains retained but does not override R352. See the [R352 result](evidence/runtime-backend-validation/vjblog-rust-native-sweep-formal-arm64-20261130-r352/result.md) and [R293 formal result](evidence/runtime-backend-validation/vjblog-rust-native-sweep-budget-formal-arm64-20261130-r293/result.md).

### V3-05 Cranelift startup focus

Cranelift source-lane startup is the selected optimization target. The R352
workload, producer controls, isolation protocol, and all five formal bounds
continue to govern acceptance. Use exact pre-effect validation and preserve
the readiness definition.

The R352 ten-pair startup data gives a planning sensitivity bound. Subtracting
a fixed 9 ms from each Cranelift startup sample and reapplying the original
bootstrap gives an upper bound of 1.00450. Subtracting 10 ms gives 0.99597.
These are counterfactual values, not measurements of a candidate. The
R318 diagnostic local callable loop cost of 3.129 ms would be too small by
itself under the same calculation even if eliminated entirely. Its 15.871 ms
CFG liveness phase is large enough to investigate.

The native session computes all-function liveness before entry dispatch.
Execution-state construction separately computes suspension liveness using
the same solver on functions with a suspend terminator. Attribute their
overlap on the current source lane before selecting reuse or a denser live-set
representation. Session construction creates the interpreter before
`NativeBaselineSession::run_application` opens its native startup trace.
The R318 `native.cfg_liveness` interval therefore excludes the earlier
suspension pass. Time that pass at session construction and report the
number of named and closure bodies containing suspend terminators alongside
the all-function count. The cache-restore path also validates suspension
liveness, but R352 uses an unseeded source lane. Isolate that cache path from
this attribution.

R355 replayed the exact R352 ARM64 Cranelift release producer with the
source startup trace enabled. The native all-function liveness phase took
14.913 ms in one diagnostic process. All 16 response bodies and headers,
database state, and graceful shutdown passed. The phase is present in the
release producer and is large enough to investigate against the 10 ms
sensitivity. This measurement does not quantify the earlier suspension
pass or establish a candidate improvement. See the [R355 trace](evidence/runtime-backend-validation/vjblog-cranelift-source-startup-attribution-arm64-20261130-r355/acquisition/trace-01/trace-summary.json).

R356 measured 9.360 ms for the first pass over 197 suspension-containing
bodies and 15.383 ms for the later all-function pass in the same isolated
ARM64 diagnostic process. All 16 response bodies and headers, database
state, and graceful shutdown passed. Removing only the first pass falls
below the 10 ms planning target at this observation. Select an optimization
that also reduces solver cost across the remaining CFG bodies, while
preserving spills, safepoint roots and validation. See the
[R356 trace](evidence/runtime-backend-validation/vjblog-cranelift-suspension-liveness-startup-arm64-20261130-r356/acquisition/trace-01/trace-summary.json).

R357 replaces hash-based CFG live sets with packed words indexed by checked
SSA and local IDs. Five independent ARM64 correctness selections passed:
continuation live-out, loop ownership, closure capture across suspension,
published safepoint roots, and native/interpreter agreement across a host
safepoint. The Cranelift release candidate built successfully. Source manifest
comparison reports changes in both CFG liveness and native values relative
to R352, so the R352 Rust binaries are unsuitable as exact parent controls
for this candidate. Build the two parent producers with current native values
and the preserved hash-set solver for the regression comparison.
See the [R357 architecture and verification record](evidence/runtime-backend-validation/vjblog-cranelift-dense-liveness-arm64-20261130-r357/architecture-plan.md).

R357 rebuilt both Rust backends from one isolated source snapshot with the
parent and candidate variants of the solver. The acquisition verified the
single-file source delta and used the same resource observer as R352.
The [matched acquisition contract](evidence/runtime-backend-validation/vjblog-cranelift-dense-liveness-arm64-20261130-r357/causal-screen/acquisition-plan.md)
defines ten alternating pairs per backend and the parent-relative guardrails.
Formal startup acceptance remains open pending the matched results.

R357 Cranelift completed all ten parent pairs with 81,920 replayed measured
responses. Startup improved to 0.9011× parent (95% CI [0.8670, 0.9296]).
The throughput lower bound was 0.8813 and the upper bounds were 1.0242
for p95, 1.0279 for CPU per response, and 1.0122 for peak RSS. These miss
the parent guardrails. The interpreter completed all ten separate pairs
with 81,920 replayed responses. CPU and RSS met their parent guardrails;
throughput, startup, and p95 did not. The packed solver was withdrawn
and the archived parent source restored. No formal C++ comparison was
run for this candidate. The next startup candidate should reuse the
overlapping suspension analysis in the native session while retaining
the original solver, ownership annotation, and interpreter path.
See the [Cranelift matched summary](evidence/runtime-backend-validation/vjblog-cranelift-dense-liveness-arm64-20261130-r357/causal-screen/acquisition-native-baseline/summary.json).
See also the [interpreter matched summary](evidence/runtime-backend-validation/vjblog-cranelift-dense-liveness-arm64-20261130-r357/causal-screen/acquisition-specialized-interpreter/summary.json).

R358 removes the duplicated startup pass for the first Cranelift entry.
After host linking, session construction computes full liveness once,
projects suspension records into the runtime state, and transfers the full
result to the first compilation owner. The original interpreter constructor
and CFG solver remain in use. Three isolated ARM64 differential modules
passed: suspension/resume/error recovery, native string roots across a host
safepoint, and callable record roots through suspension and collection.
See the [R358 design and evidence](evidence/runtime-backend-validation/vjblog-cranelift-shared-session-liveness-arm64-20261130-r358/architecture-plan.md).

R358 completed ten matched ARM64 pairs and replayed all 81,920 measured
responses. Startup was 0.9269× parent [0.8941, 0.9362]. Throughput, p95,
and CPU intervals crossed parity. Peak RSS was 1.0405× [1.0363, 1.0509].
In all ten pairs the candidate's RSS was already higher at readiness
(median +18.18 MiB, range +17.31 to +19.31 MiB). The load-end median RSS
delta was +1.22 MiB, while the cumulative peak delta was +5.72 MiB.
This localizes the first observed memory increase to startup but does not
identify the responsible allocation. Withdraw the candidate and retain
the archived results. A subsequent design should preserve demand timing
and establish the lifetime of temporary liveness results before changing
ownership again. See the [R358 matched summary](evidence/runtime-backend-validation/vjblog-cranelift-shared-session-liveness-arm64-20261130-r358/causal-screen/acquisition-native-baseline/summary.json).

R359 computes shared liveness at the original native preflight boundary.
Only the suspension projection is installed in runtime state, immediately
before publishing the first compilation owner. The full result moves to
that owner with its original lifetime. Independent ARM64 modules passed
suspend/resume and error recovery, callable-record collection, and
rejection of a reachable unsupported template before execution.
Ten matched release pairs replayed 81,920 measured responses. Startup was
0.9007× parent [0.8706, 0.9211]. The peak RSS upper bound fell from
1.0509 in R358 to 1.0046 in R359 but still missed the frozen 1.00 bound.
Throughput, p95, and CPU intervals also crossed parity. The candidate's
readiness RSS was higher in every pair (median +15.72 MiB), while its
load-end RSS was lower in every pair (median −5.14 MiB). Process snapshots
identify a startup footprint difference but do not attribute it to a
particular allocation. Pair 3 also recorded unequal whole-run external
CPU capacity shares (8.53% candidate and 23.73% parent). Retain all pairs
under the frozen protocol. Withdraw the candidate and restore the parent
source. The next diagnostic should attribute liveness, frame-layout and
first compilation allocations up to readiness before choosing another fix.
See the [R359 matched summary](evidence/runtime-backend-validation/vjblog-cranelift-deferred-session-liveness-arm64-20261130-r359/causal-screen/acquisition-native-baseline/summary.json).

R360 added identical Darwin RSS high-water probes to isolated snapshots of
the R359 parent and candidate. Both ARM64 processes validated 16 responses,
preserved the database, and shut down gracefully. The candidate entered
native dispatch below the parent's prior peak at entry lookup (86.52 vs
94.91 MiB), crossed it by full CFG liveness completion (96.77 vs 94.91 MiB),
and reached entry dispatch at 96.84 vs 94.91 MiB. Frame layout through
dispatch added only 0.08 MiB to the candidate high-water mark. These two
diagnostic processes report cumulative peaks, whereas R359's +15.72 MiB
readiness difference is instantaneous RSS. The readings cannot be
subtracted to infer allocation bytes. The next acquisition should measure
both current and peak RSS at dispatch, native entry compilation
completion, and the first valid health response in the same process.
See the [parent trace](evidence/runtime-backend-validation/vjblog-cranelift-startup-rss-attribution-arm64-20261130-r360/acquisition/parent/trace-summary.json)
and [candidate trace](evidence/runtime-backend-validation/vjblog-cranelift-startup-rss-attribution-arm64-20261130-r360/acquisition/candidate/trace-summary.json).

R361 reproduced the readiness RSS difference in two isolated processes.
The candidate was already +8.31 MiB at entry lookup and +15.75 MiB at
dispatch, close to its +15.58 MiB at the first valid health response.
This places the divergence before machine-code compilation. The first
body hook did not emit, so the acquisition is partial. The native catalog
checkpoint did emit for both processes and is recorded separately.
See the [R361 result](evidence/runtime-backend-validation/vjblog-cranelift-readiness-rss-attribution-arm64-20261130-r361/result.md).

R362 collected identical RSS and malloc zone counters at each preflight
phase in isolated parent and candidate processes. Both validated 16
responses, preserved the database, and exited normally. At prepare
completion, candidate minus parent was +12.97 MiB RSS, −0.26 MiB live
malloc, and 0 MiB malloc capacity. At liveness completion it was
+20.20 MiB RSS, −0.23 MiB live malloc, and +4 MiB malloc capacity.
Liveness added about 11.9 MiB of live malloc in each process. This rules
out a larger live malloc result at the recorded checkpoint as the
explanation for the RSS difference. Analyze differences in resident
pages or transient allocator reuse before changing liveness ownership
again. See the [parent trace](evidence/runtime-backend-validation/vjblog-cranelift-preflight-allocator-attribution-arm64-20261130-r362/acquisition/parent/trace-summary.json)
and [candidate trace](evidence/runtime-backend-validation/vjblog-cranelift-preflight-allocator-attribution-arm64-20261130-r362/acquisition/candidate/trace-summary.json).

R363 targets transient allocation in the shared CFG solver. It joins
successor liveness directly into scratch sets, applies the same phi masks
and edge operands, and reuses the input and output workspace across block
visits. It also removes the duplicated worklist implementation. Analysis
timing boundaries and published spill and root records are preserved.
The isolated correctness modules and matched ARM64 release producers
passed their prerequisites: all four correctness modules passed and all
four release producers built. The matched source audit verified 423
staged files and confirmed the solver is the sole variant difference.
The two backend comparisons run serially under the shared lease. See the
[R363 design](evidence/runtime-backend-validation/vjblog-cfg-liveness-reused-workspace-arm64-20261130-r363/architecture-plan.md).

R363 completed ten matched pairs per Rust backend. In Cranelift the
startup ratio was 1.0214× [0.9820, 1.0349] and peak RSS was 1.0221×
[1.0096, 1.0403]. In the interpreter startup was 1.0212×
[0.9999, 1.0463] and peak RSS was 1.0155× [1.0071, 1.0190].
The solver candidate was withdrawn. See the [Cranelift summary](evidence/runtime-backend-validation/vjblog-cfg-liveness-reused-workspace-arm64-20261130-r363/causal-screen/acquisition-native-baseline/summary.json)
and [interpreter summary](evidence/runtime-backend-validation/vjblog-cfg-liveness-reused-workspace-arm64-20261130-r363/causal-screen/acquisition-specialized-interpreter/summary.json).

The next startup boundary is cold checked-artifact publication. The exact
R352 release producer in R355 spent 32.655 ms after CFG lowering and
before runtime entry. Its isolated cache contains the published artifact.
This is a source-lane cache miss followed by a publication, not a cache
hit. Attribute manifest construction and identity rechecks, portable CFG
construction and shape validation, envelope encoding, and filesystem
publication before changing the implementation. Preserve the default
cache policy and the original measured workload. See the
[R355 trace](evidence/runtime-backend-validation/vjblog-cranelift-source-startup-attribution-arm64-20261130-r355/acquisition/trace-01/trace-summary.json).

R364 completed one isolated ARM64 cold-source diagnostic. Publication
consumed 48.664 ms: input manifest 1.345 ms, first identity check
2.668 ms, portable CFG construction and validation 9.700 ms, encoding
12.611 ms, final identity check 2.900 ms, and file publication 19.442 ms.
The artifact was present, all 16 response bodies and headers passed,
database state was preserved, and shutdown was graceful. This diagnostic
identifies file publication and encoding as the longest observed phases.
Split the file time at write, sync and rename before changing durability
or moving work across readiness. See the [R364 trace](evidence/runtime-backend-validation/vjblog-cranelift-cold-artifact-publication-arm64-20261130-r364/acquisition/cold-source/trace-summary.json).

R365 splits cold publication into 0.144 ms for path and open, 0.536 ms
for writes, 9.123 ms for file sync, and 0.123 ms for rename. Encoding
took 11.872 ms and portable CFG construction and validation took 9.493 ms.
The isolated ARM64 process wrote one artifact, validated all 16
responses, preserved the database, and exited cleanly. The reported sync
cost is one diagnostic observation and is smaller than the R352 10 ms
planning target. Prefer reducing redundant artifact construction and
encoding work while preserving cache validation and publication ordering.
See the [R365 trace](evidence/runtime-backend-validation/vjblog-cranelift-cold-artifact-io-arm64-20261130-r365/acquisition/cold-source/trace-summary.json).

R366 encoded the format-11 payload directly into the envelope buffer.
Three isolated ARM64 correctness modules passed: envelope rejection,
restoration with fresh type IDs, and warm artifact execution. Both
matched cold-source diagnostic runs validated 16 responses and produced
8,072,478-byte artifacts. Encoding moved from 11.860 to 11.652 ms and
publication from 33.513 to 33.985 ms. The diagnostic reduction of
0.208 ms in encoding is below the startup sensitivity target. Restore
the parent implementation and retain the traces. The next design
should address portable construction and serialization together, or
an independently owned publication path with a tested completion
contract. See the [R366 acquisition](evidence/runtime-backend-validation/vjblog-cfg-artifact-single-buffer-arm64-20261130-r366/acquisition-plan.md).

R367 measured 1.533 ms to build the portable structures and 7.900 ms
for shape validation, out of 36.016 ms for cold publication. The
isolated ARM64 process validated all 16 responses, preserved database
state, wrote one artifact, and shut down normally. Borrowing data in
the writer could only remove part of the 1.533 ms construction cost.
Do not target structure copying as the primary startup fix. Keep full
validation on external artifact reads. Consider a bounded publication
owner only after specifying input identity, normal and error shutdown,
and resource lifetimes. See the [R367 trace](evidence/runtime-backend-validation/vjblog-cfg-artifact-build-attribution-arm64-20261130-r367/acquisition/cold-source/trace-summary.json).

R368 overlaps cold artifact publication and Cranelift startup in a
scoped worker. The worker uses the existing validation, sync and atomic
rename sequence. The run scope joins it on return. The cold-to-warm
artifact test, stale and truncated input rejection, and native rejection
before execution passed independently on ARM64. Both matched release
producers built. Parent comparison confirms completed publication and
checks startup, throughput, p95, CPU and RSS under the original workload.
See the [R368 acquisition plan](evidence/runtime-backend-validation/vjblog-cranelift-scoped-artifact-publication-arm64-20261130-r368/causal-screen/acquisition-plan.md).

R368 completed ten exact-parent pairs and replayed 81,920 measured
responses. All twenty processes published their cache files. Startup was
0.7488× parent [0.7270, 0.7653], but peak RSS was 1.0172×
[1.0064, 1.0371]. Throughput, p95 and CPU intervals crossed their
guardrails. At readiness the candidate's paired median instantaneous
RSS delta was +19.02 MiB and its peak delta was +11.63 MiB; at load
end they were −2.09 MiB and +3.02 MiB respectively. The early increase
places the memory tradeoff in startup overlap. It does not attribute
individual pages. Withdraw the candidate. The next candidate should
test overlapping only the durable file completion after releasing
temporary CFG and encoding buffers, with the same input publication
checks. See the [R368 summary](evidence/runtime-backend-validation/vjblog-cranelift-scoped-artifact-publication-arm64-20261130-r368/causal-screen/acquisition-native-baseline/summary.json).

R369 completes portable construction, encoding, input checks and file
writes before starting the runtime. The scoped worker handles only sync
and rename on the owned file. On return, the scope joins the worker and
the pending artifact releases any remaining temporary path. The
[R369 comparison contract](evidence/runtime-backend-validation/vjblog-cranelift-scoped-artifact-sync-arm64-20261130-r369/causal-screen/acquisition-plan.md)
requires a published artifact and no temporary files per process, along
with the same correctness and performance bounds as R368.

R369 completed all ten matched ARM64 pairs with 81,920 replayed responses,
twenty published artifacts, and no remaining temporary files. Startup was
0.9425× parent [0.8913, 0.9537] and peak RSS was 0.9791×
[0.9740, 0.9848]. Throughput, p95, and CPU intervals crossed their
guardrails. The candidate was withdrawn and the archived parent restored.
The file-only scope resolves the observed RSS regression from R368
under this comparison, but the smaller startup gain and indeterminate
load metrics leave it unqualified. Do not overlap full artifact
materialization with startup again. Target removal of cold publication
work while preserving read validation and cache durability.
See the [R369 matched summary](evidence/runtime-backend-validation/vjblog-cranelift-scoped-artifact-sync-arm64-20261130-r369/causal-screen/acquisition-native-baseline/summary.json).

R369 remains the experimental parent. Preserve its measured startup and
RSS gains while investigating the unresolved load guardrails. The original
V3-05 acceptance contract still determines production qualification.

R370 uses ownership-transfer facts from immutable checked source lowering
when writing a portable artifact. The external reader continues to
recompute them. Both cold-source diagnostic processes passed all 16
response checks and published equal-size artifacts. Portable construction
and validation fell from 9.770 to 3.727 ms. Overall publication moved from
32.887 to 31.893 ms with different file-sync costs, so the pair does not
establish an end-to-end performance improvement. The candidate receipt's
codec field refers to the parent source. The archived
`inputs/cfg_artifact-candidate.rs` is the candidate build input. See the
[R370 evidence contract](evidence/runtime-backend-validation/vjblog-cfg-artifact-source-proof-arm64-20261130-r370/acquisition-plan.md).

R371 stacks the R370 source evidence on the R369 file-completion worker
in an isolated source snapshot. Compare it with R369 to attribute the
incremental effect. The original synchronous parent and frozen C++
producer remain the comparisons for overall qualification. See the
[R371 staged experiment](evidence/runtime-backend-validation/vjblog-cranelift-stacked-cache-startup-arm64-20261130-r371/architecture-plan.md).

R371 completed ten exact-parent pairs. All 81,920 measured responses replayed
successfully, all twenty cache files published, and no temporary files
remained. Startup was 0.9482× R369 [0.9043, 0.9857]. The other four
intervals crossed their guardrails. Retain R371 as the experimental
continuation of R369. Pair 3 recorded 15,789 vs 9,438 requests per second
and external CPU capacity shares of 12.76% vs 21.83%. Keep every pair and
the frozen guardrails. Measure the host-side variation with identical
producers before interpreting another small load difference as causal.
See the [R371 matched summary](evidence/runtime-backend-validation/vjblog-cranelift-stacked-cache-startup-arm64-20261130-r371/causal-screen/acquisition-native-baseline/summary.json).

Qualify one metric at a time against its original C++ bound. Once a metric
passes, freeze that producer as the control for the next isolated change
and check the previously qualified metrics again. A parent-relative gain
can advance the experimental line. Only the original combined V3-05 gate
awards the remaining point.

R372 ran both labels with the identical R371 binary in ten serial pairs.
All 81,920 responses replayed. Every interval crossed parity, including
throughput [0.9663, 1.0368], p95 [0.8759, 1.0492], CPU per response
[0.9594, 1.0238], and peak RSS [0.9916, 1.0098]. The median absolute
external CPU capacity share difference was 1.80 percentage points across
pairs, compared with 4.49 in R371. This establishes observed variation
with identical code and does not recalibrate acceptance. Use the retained
R371 producer for the next startup comparison against the frozen C++
control. See the [R372 summary](evidence/runtime-backend-validation/vjblog-cranelift-identical-producer-variation-arm64-20261130-r372/causal-screen/acquisition-identical/summary.json).

R373 qualifies the Cranelift startup metric against the frozen C++ producer
used by R352. Ten isolated ARM64 pairs replayed 81,920 responses, preserved
the database, and shut down cleanly. Startup was 0.9636× C++
[0.9196, 0.9851], passing the 1.00 upper bound. Throughput and peak RSS
also met their bounds in this capture. CPU per response was 1.5552×
[1.4888, 1.5831]; p95 was 0.9712× [0.9352, 1.0210]. Freeze the R371
Cranelift binary (SHA-256
`064c5dd710abcdeda323ef3dca42ed21546c0a0e4c64127d53def1fadbacbf3a`)
as the control for the next isolated CPU-per-response change. Recheck
startup against the same C++ producer and preserve the other qualified
metrics. V3-05 requires the combined gate for both Rust backends and
remains open. See the [R373 summary](evidence/runtime-backend-validation/vjblog-cranelift-cpp-startup-gate-arm64-20261130-r373/causal-screen/acquisition-startup/summary.json).

R374 acquired three isolated measured-phase profiles of the exact
startup-qualified R371 producer. Each validated 65,536 warmup and 65,536
measured responses, preserved the seed, and shut down cleanly. Across
the three call graphs, inclusive native heap materialization counts
were 200, 210, and 167; array append counts were 119, 114, and 102;
and sweep-at-helper counts were 115, 85, and 95. These stack counts
can overlap and do not measure exclusive CPU cost. Filesystem metadata
samples include both health-route directory checks and SQLite pager
checks, so do not attribute them to a single owner. Use the scoped
typed native-value validation boundary to separate necessary returned
values from materialization performed only for checking. Preserve
the R371 startup producer and the original performance gates.
See the [R374 profiles](evidence/runtime-backend-validation/vjblog-cranelift-qualified-startup-request-profile-arm64-20261130-r374/summary.json).

R375 starts from the startup-qualified R371 snapshot. Typed native-array
append first checks whether the new heap operand is a live native
record with the exact checked type. In that case the stored handle
suffices. The array owner still validates the destination and capacity,
and the helper retains its original GC roots. The existing decode path
serves runtime arrays and all other element representations. Keep this
change isolated to the append boundary and compare it with the exact
R371 source parent before accepting a CPU result. See the
[R375 design](evidence/runtime-backend-validation/vjblog-native-array-nominal-validation-arm64-20261130-r375/architecture-plan.md).
The ten ARM64 pairs completed with the required response and cleanup
checks. Candidate/parent CPU per response was 0.9793 (95% CI
[0.9715, 1.0060]), and peak RSS was 1.0042 [1.0011, 1.0102].
The candidate remains available as an isolated experiment. R371 remains
the startup-qualified parent for the next CPU experiment. See the
[R375 measurements](evidence/runtime-backend-validation/vjblog-native-array-nominal-validation-arm64-20261130-r375/causal-screen/acquisition-native-baseline/summary.json).

Caller attribution of the three R374 profiles assigns 48, 56, and 49
outermost heap-decode samples to native enum construction, compared with
28, 36, and 23 to native array append. These counts locate the decode
boundary and do not estimate removable CPU cost. The enum constructor
materializes heap payloads for both validation and storage because the
native enum owner currently stores `RuntimeValue` payloads. A candidate
at this boundary must account for payload retention across collection,
projection by the native consumer, and materialization at interpreter
or host boundaries. Use the same R371 parent in the next isolated CPU
comparison.

The same call graphs assign 99/118/116 samples to enum construction,
10/17/18 to payload projection, and 20/11/17 to tag lookup (outermost
matching frame per helper). The construction path is the primary target.
Native array append and native struct assignment return replacement
handles, so an enum can retain an existing aggregate handle as a value
snapshot. The enum slot must own typed payload edges, debit and retire
its payload quota once, and expose those edges to the existing mark
queue. Native projection can return the checked stored word directly.
At a runtime-value boundary, materialize using the stored payload type
and the same decoder used by other native aggregates. Preserve the
existing representation for enums received from the interpreter or host;
those slots already own runtime values.

Before measurement, independently verify payload access after collection,
payload snapshot behavior across array and record updates, and enum
conversion at a runtime boundary. Use the R375 workload, lease, pair
count, and confidence rules against R371 for the CPU screen. The
candidate earns the existing V3-05 point only through formal parity.

R376 retains typed words in native enum slots and preserves record and
array snapshots. The repaired candidate passed the VJBlog replay and
cleanup checks across ten ARM64 pairs against R371. CPU per response
rose 3.57% (ratio 1.0357, 95% CI [1.0294, 1.0643]), throughput fell
9.71%, and p95 rose 6.10%. Peak RSS fell 1.13% (ratio 0.9887, 95% CI
[0.9752, 0.9964]). Retain the candidate as the isolated RSS result and
use R371 for the next CPU comparison. This adds no V3-05 point. See the
[R376 measurements](evidence/runtime-backend-validation/vjblog-native-enum-payload-owner-arm64-20261130-r376/causal-screen/acquisition-native-baseline-repair/summary.json).

Exclusive leaf attribution of the R374 profiles assigns 139, 174, and
158 observations to SipHash writes. String concatenation through the
intern table accounts for 28, 28, and 30 of those observations; host
result interning accounts for 10, 13, and 13. Native struct insertion
accounts for 13, 11, and 12. No single hash caller explains request CPU
parity. The existing R107 direct string insertion comparison already
tested removing concatenation-result interning. The separate checked
struct layout lookup remains a candidate for a program-owned index:
it hashes a TypeId whose arena and dense index are already available.
Preserve the arena check and distinguish immutable layout lookup from
recursive struct-support memoization. Validate the change against R371
before attributing request CPU savings.

R377 borrows checked struct layouts from the TypeStore instead of
scanning and cloning the source layouts. Ten isolated ARM64 pairs
against R371 measured CPU per response at 0.9896 (95% CI
[0.8736, 0.9931]) and p95 at 0.9553 [0.4750, 0.9892]. The local
throughput, startup and RSS intervals cross parity. Retain R377 on
the experimental line and measure the exact binary against the frozen
C++ startup gate. See the [R377 causal screen](evidence/runtime-backend-validation/vjblog-native-borrowed-struct-layout-arm64-20261130-r377/causal-screen/acquisition-native-baseline/summary.json).

The exact R377 binary then completed ten ARM64 pairs against the frozen
R289 C++ component. Startup passed at 0.9303 (95% CI [0.9055, 0.9869]).
The other measured bounds pass for throughput, p95 and RSS. CPU per
response remains above parity at 1.4480 [1.2392, 1.4735]. Use R377 as
the next Cranelift CPU control. The interpreter CPU gate and the
combined V3-05 acceptance remain open. The sole ledger stays 28/29.
See the [R377 C++ screen](evidence/runtime-backend-validation/vjblog-native-borrowed-struct-layout-arm64-20261130-r377/cpp-screen/acquisition/summary.json).

R379 places dynamic strings produced by typed result encoding directly
in the native value store. Source literals and concatenation retain
their existing interning paths. The isolated same-CFG HTTP callback
differential and all ten ARM64 VJBlog pairs passed correctness. Against
R377, p95 was 0.9355 (95% CI [0.8224, 0.9518]); CPU per response was
0.9805 [0.9281, 1.0249]. Retain the candidate on the experimental line
for its p95 result. The CPU interval crosses parity and the other
confidence bounds do not establish nonregression. See the
[R379 screen](evidence/runtime-backend-validation/vjblog-native-dynamic-string-encoding-arm64-20261201-r379/causal-screen/acquisition-native-baseline/summary.json).

R379 also completed ten isolated ARM64 pairs against the frozen R289
C++ binary. Throughput, startup, p95 and peak RSS meet their original
bounds. CPU per response is 1.4132 (95% CI [1.3159, 1.5076]).
Use R379 as the next Cranelift CPU control, retaining the measured
p95 gain relative to R377. The separate C++ screens do not quantify
a causal CPU improvement. V3-05 remains open at 28/29 overall.
See the [R379 C++ screen](evidence/runtime-backend-validation/vjblog-native-dynamic-string-encoding-arm64-20261201-r379/cpp-screen/acquisition/summary.json).

R380 returns the compiled function address from the compilation owner
lookup, removing a second map lookup on direct calls. The isolated
direct-call differential and ten ARM64 VJBlog pairs passed correctness.
CPU per response was 0.9977 relative to R379 (95% CI [0.9667, 1.0540]).
This does not establish a CPU improvement. R379 remains the Cranelift
control. See the [R380 screen](evidence/runtime-backend-validation/vjblog-native-direct-call-resolution-arm64-20261201-r380/causal-screen/acquisition-native-baseline/summary.json).

R381 gives checked CFG string literals shared ownership so the
specialized interpreter can reuse their bytes when executing literal
instructions. Ten isolated ARM64 VJBlog pairs against the R379
source-matched interpreter passed correctness. CPU per response was
0.9921 (95% CI [0.9810, 1.0114]); peak RSS was 0.9976 [0.9968, 0.9990].
Retain the candidate and evidence for the RSS result. The CPU interval
crosses parity and V3-05 remains open. See the
[R381 screen](evidence/runtime-backend-validation/vjblog-interpreter-shared-cfg-literals-arm64-20261201-r381/causal-screen/acquisition-interpreter/summary.json).

The exact R381 specialized interpreter completed ten isolated ARM64
pairs against the R289 C++ binary. Throughput was 1.4479, startup 0.8134,
p95 0.7618, and peak RSS 0.4000; all four confidence bounds meet the
original gates. CPU per response is 1.3482 (95% CI [1.2828, 1.3946]).
Use R381 as the interpreter control for the next CPU experiment. The
Cranelift control remains R379. The five metrics still require combined
acceptance, and the sole ledger stays 28/29.
See the [R381 C++ screen](evidence/runtime-backend-validation/vjblog-interpreter-shared-cfg-literals-arm64-20261201-r381/cpp-screen/acquisition/summary.json).

R382 moves the interpreter return operand out of its finished frame.
The isolated record execution test and all ten ARM64 VJBlog pairs
passed correctness. CPU per response was 1.0201 relative to R381
(95% CI [0.9200, 1.0649]). Keep R381 as the interpreter control.
See the [R382 screen](evidence/runtime-backend-validation/vjblog-interpreter-return-value-transfer-arm64-20261201-r382/causal-screen/acquisition-interpreter/summary.json).

R383 skips sorting and intermediate field tuples when checked record
descriptors already follow declaration order. Reversed descriptors
still produce declaration-order values. Record execution and all ten
ARM64 VJBlog pairs passed. CPU per response was 0.9865 versus R381
(95% CI [0.9620, 1.0415]); retain R381 as the interpreter control.
See the [R383 screen](evidence/runtime-backend-validation/vjblog-interpreter-ordered-record-construction-arm64-20261201-r383/causal-screen/acquisition-interpreter/summary.json).

R384 resolves interpreted function declarations through a compact
ordered index per module. The isolated dispatch test and ten ARM64
VJBlog pairs passed. Relative to R381, throughput was 1.0085
(95% CI [1.0061, 1.0155]), p95 was 0.9891 [0.9792, 0.9948], and CPU
per response was 0.9950 [0.9836, 1.0074]. Retain the candidate for
the throughput and p95 gains. CPU parity remains open. See the
[R384 screen](evidence/runtime-backend-validation/vjblog-interpreter-module-function-index-arm64-20261201-r384/causal-screen/acquisition-interpreter/summary.json).

The exact R384 interpreter passed throughput, startup, p95 and RSS in
ten ARM64 pairs against the frozen R289 C++ component. CPU per response
was 1.3749 (95% CI [1.3653, 1.3844]). R384 is the interpreter control
for the next causal CPU experiment. The separate R381 and R384 C++
screens compare each producer with C++; only the direct R384/R381
screen isolates the function lookup change. V3-05 remains open.
See the [R384 C++ screen](evidence/runtime-backend-validation/vjblog-interpreter-module-function-index-arm64-20261201-r384/cpp-screen/acquisition/summary.json).

R385 moves terminal outcomes directly into tasks with no waiters.
The native waiter replay and all seven bounded settlement invariants
passed. Ten interpreter pairs against R384 measured CPU per response
at 0.9943 (95% CI [0.9753, 1.0100]); R384 remains the interpreter
control. See the [R385 screen](evidence/runtime-backend-validation/vjblog-task-settlement-outcome-transfer-arm64-20261201-r385/causal-screen/acquisition-interpreter/summary.json).

R386 applies the same settlement change to the R379 Cranelift control.
Ten ARM64 pairs passed replay and cleanup. CPU per response was 0.9966
(95% CI [0.9853, 1.0114]); peak RSS was 0.9799 [0.9692, 0.9883].
Retain R386 for the measured RSS gain. The CPU interval crosses parity
and the sole ledger remains 28/29. See the
[R386 screen](evidence/runtime-backend-validation/vjblog-native-task-settlement-transfer-arm64-20261201-r386/causal-screen/acquisition-native-baseline/summary.json).

R386's ten-pair comparison against the frozen C++ producer met the
throughput, p95 and peak RSS bounds. Startup was 0.9809 with a 95% upper
bound of 1.0013; CPU per response was 1.5000 [1.4810, 1.5097]. R386
remains available as the RSS candidate, and R379 remains the
startup-qualified Cranelift control. See the
[R386 C++ screen](evidence/runtime-backend-validation/vjblog-native-task-settlement-transfer-arm64-20261201-r386/cpp-screen/acquisition/summary.json).

### Measured request CPU split

The archived R379, R384 and R386 process reports separate server user and
system CPU through the same Darwin observer. Subtract the load-start
snapshot (index 1) from load-end (index 2), convert ticks using the recorded
timebase, and divide by validated response count. User plus system CPU
reconstructs the published per-response total within 0.001 us in every run.

| Producer | Paired median extra user CPU (us/response) | Paired median extra system CPU (us/response) |
| --- | ---: | ---: |
| R379 Cranelift | 8.029 | 31.311 |
| R384 interpreter | 1.603 | 31.778 |
| R386 Cranelift | 11.308 | 33.298 |

The system CPU excess recurs in both Rust engines. Substituting the
paired C++ user CPU while holding Rust system CPU fixed leaves median
total ratios of 1.337 for R379 and 1.356 for R384. These arithmetic
substitutions identify where to measure, without assigning the cost to
individual syscalls. Compare per-response socket, readiness/wakeup and
SQLite syscall counts on isolated ARM64 producers before changing
the shared host path. The acceptance metrics and sole ledger are unchanged.

R387 disables the separate SQLx worker ping on idle checkout while
retaining worker failure handling on the real operation. The isolated
cancellation and connection-reuse tests and all ten ARM64 interpreter
VJBlog pairs passed. Relative to R384, CPU per response was 0.9264
(95% CI [0.9162, 0.9606]); paired median savings were 1.97 us user
and 4.67 us system CPU per response. Peak RSS also improved.
Throughput, startup and p95 intervals cross parity with the parent.
Retain R387 and requalify against C++ before using it as a control.
See the [R387 screen](evidence/runtime-backend-validation/vjblog-sqlite-pool-checkout-ping-arm64-20261201-r387/causal-screen/acquisition-interpreter/summary.json).

The exact R387 interpreter met the throughput, startup, p95 and peak RSS
bounds across ten ARM64 pairs against R289 C++. CPU per response remains
above parity at 1.3127 (95% CI [1.2972, 1.3344]). R387 is the next
interpreter control. The R388 Cranelift screen applies the same SQLite
pool change to the R379 source parent. V3-05 remains open at 28/29 overall.
See the [R387 C++ screen](evidence/runtime-backend-validation/vjblog-sqlite-pool-checkout-ping-arm64-20261201-r387/cpp-screen/acquisition/summary.json).

R388 applies the R387 pool checkout change to R379. Ten isolated ARM64
pairs measured CPU per response at 0.9436 (95% CI [0.9345, 0.9551]).
The exact R388 binary then met throughput, startup, p95 and peak RSS
bounds against R289 C++; CPU per response was 1.4264 [1.4012, 1.4355].
R388 is the Cranelift control and R387 is the interpreter control for
the remaining CPU work. The separate C++ screens do not isolate the
checkout change. V3-05 remains open and the sole ledger stays 28/29.
See the [R388 causal screen](evidence/runtime-backend-validation/vjblog-cranelift-sqlite-checkout-ping-arm64-20261201-r388/causal-screen/acquisition-native-baseline/summary.json)
and [C++ screen](evidence/runtime-backend-validation/vjblog-cranelift-sqlite-checkout-ping-arm64-20261201-r388/cpp-screen/acquisition/summary.json).

The completed R378 request samples contain 19, 28 and 33
`semaphore_signal_trap` observations under SQLx `return_to_pool`.
The SQLite query worker path contains 58, 46 and 74 `fcntl`
observations and 88, 93 and 98 `stat` observations. Sample counts
identify the owners without measuring their per-response CPU cost.

SQLx 0.9 pool drop spawns a return task and pings SQLite before making
the connection idle. SQLite's ping sends a worker command and awaits
an acknowledgement. SQLx uses that ordering to observe pending
rollback and detect a broken worker, including when a transaction or
in-flight operation is dropped. A completed, reusable VJ query is a
separate ownership case: the query worker has acknowledged the
operation and VJ has cleared its request handlers. An optimization at
return must carry that proof through the lease and leave rollback,
cancellation, fatal worker failure and pool shutdown ordered. The
public `after_release` hook runs before the built-in ping, so it does
not remove a worker round trip. The existing ping remains the
boundary for all other return paths.

R389 awaits SQLx pool return inside the existing query task. The
cancellation and connection reuse test and ten ARM64 VJBlog pairs
passed. CPU per response was 1.0043 relative to R387 (95% CI
[0.9997, 1.0168]); startup was 0.9749 [0.9524, 0.9898] and peak
RSS was 0.9750 [0.9709, 0.9968]. Retain R389 for its startup and
RSS measurements. SQLx still runs the worker acknowledgement, so
this comparison isolates return scheduling and leaves the ping cost
unmeasured. See the [R389 screen](evidence/runtime-backend-validation/vjblog-sqlite-inline-pool-return-arm64-20261201-r389/causal-screen/acquisition-interpreter/summary.json).

The exact R389 interpreter met the throughput, startup, p95 and RSS
bounds in ten isolated ARM64 pairs against R289 C++. CPU per response
was 1.3551 (95% CI [1.3285, 1.3812]). R389 is the interpreter control
for isolating the worker acknowledgement cost with inline return held
fixed. R388 remains the Cranelift control. V3-05 remains open.
See the [R389 C++ screen](evidence/runtime-backend-validation/vjblog-sqlite-inline-pool-return-arm64-20261201-r389/cpp-screen/acquisition/summary.json).

R390 reuses one acknowledged SQLite worker result for pool return
after a successful reusable query in autocommit mode. Subsequent
worker commands invalidate the acknowledgement. The cancellation,
connection reuse and rollback modules passed. Ten verified ARM64
pairs against R389 measured CPU per response at 0.9436 (95% CI
[0.9196, 0.9490]) and p95 at 0.9906 [0.9744, 0.9948]. The measured
manifest binds both modified vendored SQLite files. Retain R390 for
CPU and p95, pending C++ requalification and the Cranelift screen.
V3-05 remains open. See the
[R390 screen](evidence/runtime-backend-validation/vjblog-sqlite-acknowledged-pool-return-arm64-20261201-r390/causal-screen/acquisition-interpreter-verified/summary.json).

The exact R390 interpreter met throughput, startup, p95 and peak RSS
bounds across ten ARM64 pairs against the frozen R289 C++ component.
CPU per response was 1.2961 (95% CI [1.2868, 1.3041]). R390 is the
interpreter control. R391 applies inline return and acknowledgement
reuse together to the R388 Cranelift source. The sole ledger stays 28/29.
See the [R390 C++ screen](evidence/runtime-backend-validation/vjblog-sqlite-acknowledged-pool-return-arm64-20261201-r390/cpp-screen/acquisition/summary.json).

R391 combines inline pool return and worker acknowledgement reuse in
Cranelift. Ten ARM64 pairs against R388 passed replay and cleanup;
CPU per response was 0.9716 (95% CI [0.9580, 0.9972]), p95 was 0.9885
[0.9785, 0.9993], and peak RSS was 0.9937 [0.9881, 0.9980]. The exact
candidate met the four non-CPU bounds against frozen R289 C++; CPU
per response was 1.3757 [1.3456, 1.3807]. Use R391 and R390 as the
Cranelift and interpreter controls. V3-05 remains open at 28/29 overall.
See the [R391 causal screen](evidence/runtime-backend-validation/vjblog-cranelift-sqlite-acknowledged-return-arm64-20261201-r391/causal-screen/acquisition-native-baseline/summary.json)
and [C++ screen](evidence/runtime-backend-validation/vjblog-cranelift-sqlite-acknowledged-return-arm64-20261201-r391/cpp-screen/acquisition/summary.json).

The R390 and R391 process snapshots still assign a paired median
27.05 and 25.59 us/response of extra system CPU versus C++. Paired
median extra user CPU is -0.27 and 8.20 us/response, respectively.
R392 notifies the single host-event receiver only on an empty-to-nonempty
transition, after releasing the queue mutex. Capacity, close/drain and
all ten ARM64 VJBlog pairs passed. CPU per response versus R390 was
0.9905 (95% CI [0.9789, 0.9976]); other confidence bounds do not
establish parent nonregression. Retain R392 for the measured CPU gain
and requalify the exact candidate. See the
[R392 screen](evidence/runtime-backend-validation/vjblog-host-event-wake-arm64-20261201-r392/causal-screen/acquisition-interpreter/summary.json).

The exact R392 interpreter met the four non-CPU bounds across ten
ARM64 pairs against R289 C++. CPU per response was 1.2689 (95% CI
[1.1336, 1.3081]). Use R392 as the interpreter control. R393 tests
the same wake change on the R391 Cranelift source. V3-05 remains open.
See the [R392 C++ screen](evidence/runtime-backend-validation/vjblog-host-event-wake-arm64-20261201-r392/cpp-screen/acquisition/summary.json).

R393 applies the queue wake change to Cranelift. Ten ARM64 pairs
against R391 passed replay and cleanup. Peak RSS was 0.9867 (95% CI
[0.9749, 0.9918]); CPU per response was 0.9971 [0.9881, 1.0052].
The exact binary passed the four non-CPU bounds against R289 C++;
CPU per response was 1.3857 [1.3501, 1.3860]. Retain R393 for the
measured RSS gain and use it as the Cranelift control with R392 as
the interpreter control. V3-05 remains open.
See the [R393 causal screen](evidence/runtime-backend-validation/vjblog-cranelift-host-event-wake-arm64-20261201-r393/causal-screen/acquisition-native-baseline/summary.json)
and [C++ screen](evidence/runtime-backend-validation/vjblog-cranelift-host-event-wake-arm64-20261201-r393/cpp-screen/acquisition/summary.json).

R394 polls SQLite pool acquisition before the cancellation timer.
The isolated cancelled-acquisition test and ten interpreter VJBlog
pairs passed. Against R392, p95 was 0.9853 (95% CI [0.9722, 0.9981])
and CPU per response was 0.9962 [0.9851, 1.0080]. Retain R394 for
the p95 improvement pending C++ requalification. See the
[R394 screen](evidence/runtime-backend-validation/vjblog-sqlite-acquire-ready-first-arm64-20261201-r394/causal-screen/acquisition-interpreter/summary.json).

The exact R394 interpreter met throughput, startup, p95 and peak RSS
bounds over ten ARM64 pairs against R289 C++. CPU per response was
1.2566 (95% CI [1.2481, 1.3006]). R394 is the next interpreter control,
and R393 is the Cranelift control. The remaining CPU gaps leave V3-05
open at 28/29 overall. See the
[R394 C++ screen](evidence/runtime-backend-validation/vjblog-sqlite-acquire-ready-first-arm64-20261201-r394/cpp-screen/acquisition/summary.json).

Reconstructing the twenty R394/R393 C++ pairs from the load-boundary
observer snapshots gives paired median extra system CPU of 25.92 and
26.99 us/response, respectively. The user CPU differences are -1.50
and +7.49 us/response. Median reductions from the Rust totals needed
for C++ parity are 21.00% and 27.84%. The remaining difference
requires request-phase syscall attribution beyond user-space stack
sampling. A native ARM64 System Trace tool probe successfully exported
the `syscall` table with process, thread, call, on-core CPU time and
wait time fields. Use PID and measured-phase markers to count syscalls
and sum on-core time per validated response. Keep trace runs separate
from the performance gate and validate response replay before using
their attribution.

R396 isolates SQLite acquisition-first polling on Cranelift against
R393 in ten ARM64 pairs. CPU per response was 0.9868 (95% CI
[0.9738, 1.0030]); the interval crosses parity. The candidate and
evidence remain available for follow-up. R393 remains the Cranelift
control for CPU attribution. See the
[R396 screen](evidence/runtime-backend-validation/vjblog-cranelift-sqlite-acquire-ready-arm64-20261201-r396/causal-screen/acquisition-native-baseline/summary.json).

The [R395 syscall trace](evidence/runtime-backend-validation/vjblog-request-system-trace-arm64-20261201-r395/result.md)
locates Cranelift's 14,020 request-window reactor wakes across SQLite
worker completion (4,938), service command delivery (4,319), HTTP
callback replies (3,704), and timer registration (1,059). The first
three owners account for 92.4% of wakes. The trace counts scheduling
events; process CPU per validated response remains the causal metric.

The Rust host service runtime owns both the HTTP listener and the
database command receiver. HTTP dispatch queues a callback to the
execution owner and awaits its one-shot reply. An asynchronous query
then crosses from the execution owner to the service command receiver
and from the service task to the SQLite worker. Keep connection
ownership and interruptible execution when evaluating this path. The
next Cranelift CPU experiment should isolate one mandatory request
handoff and measure whether removing its wake reduces process CPU,
using the exact R393 control and the existing four performance guardrails.

R395's raw syscall timing cannot provide an additive CPU budget.
Within the matched PID and request windows, reported on-core time
exceeds the corresponding syscall duration for 4,455 of 26,113
interpreter `kevent` rows and 5,650 of 28,494 Cranelift rows. Keep
the wake counts for attribution and measure CPU on untraced pairs.

The SQLite handoff spans two ownership boundaries. The service thread
admits pool work and schedules it; the SQLx connection worker executes
the queued query and sends an acknowledgement. The admitted operation
and connection remain owned until that acknowledgement, including
when the waiting future is dropped. A handoff change must preserve
that retirement rule as well as service-task capacity and shutdown
drain. The existing dropped-query-future regression is the direct
lifecycle check for this boundary.

R397 receives ready host service commands in FIFO batches of up to
16, bounded by available task slots. The isolated ARM64 candidate and
R393 control completed all ten VJBlog replay and cleanup pairs.
Candidate/control startup was 0.9926 (95% CI [0.9800, 0.9970]), CPU
per response was 0.9908 [0.9697, 1.0095], and peak RSS was 1.0178
[1.0033, 1.0203]. Retain the candidate and its startup evidence.
R393 remains the Cranelift CPU control. The CPU interval crosses
parity and RSS exceeds the parent guardrail. V3-05 remains open.
See the [R397 paired results](evidence/runtime-backend-validation/vjblog-cranelift-service-command-batch-arm64-20261201-r397/causal-screen/acquisition-native-baseline/summary.json).

R395 wake-side syscall durations put the next causal screen at the
handoff level. For 4,096 Cranelift responses, the elapsed duration
summed over SQLite completion wakes was 0.832 us/response; service
command wakes contributed 0.806 and HTTP reply wakes 0.661.
The same sums for the interpreter were 0.900, 0.690 and 0.654.
These values cover the sending syscall only. They exclude the
receiver's scheduling and polling, and therefore do not bound the
full handoff cost. The Cranelift process CPU gap has paired median components of 26.99 us/response system CPU
and 7.49 us/response user CPU. A candidate that only cheapens the wake syscall targets a small
part of that gap.

The retained R393 source already combines SQLite result and idle
acknowledgement at the worker. Service completion then returns the
pool connection and publishes the result. Consolidating the delivery
path requires retaining admission until publication and retiring
unusable connections before they can be checked out again. The
relevant causal comparison is the full round trip with ownership
retained, using untraced process CPU as the deciding metric.

R398 gives pooled service queries one task owner through worker
acknowledgement and result publication. The independent dropped-query,
database close and graceful HTTP shutdown regressions passed. Ten
ARM64 pairs against R393 passed response replay and cleanup. CPU per
response was 0.9880 (95% CI [0.9789, 1.0007]); peak RSS was 1.0060
[1.0017, 1.0131]. Retain the candidate and evidence. R393 remains the
Cranelift CPU control and V3-05 stays open at 28/29 overall.
See the [R398 paired results](evidence/runtime-backend-validation/vjblog-cranelift-sqlite-query-owner-arm64-20261201-r398/causal-screen/acquisition-native-baseline/summary.json).

R395 response replay confirms identical route counts for all three
producers: 1,366 health, 1,365 metadata and 1,365 posts. The health
handler evaluates four live directory predicates per response, or
5,464 calls in the workload. The PID-filtered trace contains 5,204
interpreter and 4,940 Cranelift `stat64` rows attributed specifically
to the Rust directory host function. Only eight more occur outside
each request window. C++ has 3,393 non-SQLite `stat64` rows in its
request window, a count with no equivalent per-host-call attribution.
These counts establish stack ownership for observed events. They do
not establish an equivalent cross-producer event census or a difference
in the number of directory predicates executed. Use entry counters
at the owning host functions to establish work counts before using
syscall ratios to prioritize another SQLite or filesystem change.

R399 acquired the R289 C++ component's built-in HTTP and database
owner counters on a serial native ARM64 public-read run. Independent
replay validated all 96 workload responses, and exit was graceful.
The process reported 100 transport completions and 128 asynchronous
query completions. These are process-wide diagnostic counts, including
activity outside replay, so the query count is not normalized to the
96 responses. Preserve the C++ count as a direct owner observation.
Use equivalent query completion counters and explicit measurement
boundaries before comparing it with either Rust producer.
See the [R399 report](evidence/runtime-backend-validation/vjblog-cpp-request-work-arm64-20261201-r399/report.json) and [response replay](evidence/runtime-backend-validation/vjblog-cpp-request-work-arm64-20261201-r399/replay.json).

R400 adds query completion counters to an isolated R393 Cranelift
producer and replays the same 96 serial responses as R399. All
responses validated and shutdown was graceful. Rust logged 66
ordinary query and 69 query-or-null successes, with no failed outcomes.
Its final 128 completions are evenly split between the two classes
and repeat the four-completion pattern 32 times. R399 logs 128
profiled C++ query completions. The Rust prefix contains seven more
completions; readiness attempts differ (92 Rust, 25 C++), and the
logs have no explicit load boundary marker. The observed periodic
sequence supports equal measured route work as a hypothesis. Profile
or instrument matched load boundaries to distinguish startup and
readiness before treating the totals as equivalent. No CPU gate was
acquired. See the [R400 report](evidence/runtime-backend-validation/vjblog-rust-request-work-arm64-20261201-r400/report.json) and [response replay](evidence/runtime-backend-validation/vjblog-rust-request-work-arm64-20261201-r400/replay.json).

R401 separates diagnostic output around a serial load window. C++
limits database profiling to the first 128 rows per operation class,
so the 96-response diagnostic reaches the cap. With 72 responses per
producer, C++ and Cranelift each record 96 query completions within the
load window, below the cap, and zero after it. Both runs pass independent
response replay and graceful shutdown. Excess logical query count does
not explain the CPU gap for this serial fixture. Use the same query
count to compare physical SQLite work and completion delivery cost.
See the [R401 phase counts](evidence/runtime-backend-validation/vjblog-query-completion-boundaries-arm64-20261201-r401/query-counts-uncapped.json).

R402 records 96 SQLite stage samples for 72 independently replayed
Cranelift responses with graceful shutdown. Against the archived R401
C++ diagnostic, median elapsed worker time is 22.29 vs 13.00 us and
p95 is 98.83 vs 37.00 us. Summed worker time is 44.52 vs 21.08
us/response. Cranelift worker-return to SQLx acknowledgement is 4.54
us median; C++ worker-finish to owner acceptance is 3.00 us median.
These are separate instrumented runs and the latter intervals have
different endpoints. Focus the next attribution inside the query
worker by separating connection policy, statement lookup and binding,
SQLite stepping, row conversion and reset. The elapsed times do not
establish a share of process CPU. See the [R402 stage summary](evidence/runtime-backend-validation/vjblog-sqlite-worker-stages-arm64-20261201-r402/stage-summary.json).

R403 records 96 internal SQLite query stage samples across 72
validated Cranelift responses. Inside the instrumented worker, the
summed elapsed time per response is 44.83 us for SQLite stepping,
2.57 us for row conversion, 2.23 us for the cache/reset residual,
0.81 us for connection policy entry and reset, and 0.28 us for
statement preparation and binding. Stepping accounts for 88.4% of
the recorded phase sums. The next comparison needs statement work
and pager behavior inside SQLite. The ordinary collector rejected
the C++ SQLite cost-profile setting, so no matched C++ inner-stage
comparison or CPU gate was acquired.
See the [R403 stage summary](evidence/runtime-backend-validation/vjblog-sqlite-inner-stages-arm64-20261201-r403/stage-summary.json).

R404 and R405 record identical SQLite statement work for the serial
72-response fixture, including startup and readiness. Each producer
runs 103 statements with 23,658 VM steps, 2,251 full-scan steps, 50
sorts and zero reprepares. Cranelift's measured window contains 96
statements and 14,424 VM steps.
Both producers pass independent response replay and graceful exit;
the C++ profile pairs all eight connection-open and completion records.
The excess VM instruction or reprepare hypothesis is ruled out for
this fixture. Compare pager statistics and SQLite build/runtime
configuration to explain higher elapsed stepping cost with equal work.
See the [C++ diagnostic](evidence/runtime-backend-validation/vjblog-cpp-sqlite-statement-work-arm64-20261201-r404/cpp/report.json) and [statement counts](evidence/runtime-backend-validation/vjblog-rust-sqlite-statement-work-arm64-20261201-r405/statement-summary.json).

R406 aligns bundled Rust SQLite's default memory accounting with
the checked C++ build by compiling with `SQLITE_DEFAULT_MEMSTATUS=0`.
The retained pair uses the R393 Rust source on both sides. In ten
ARM64 pairs, CPU per response is 0.8291 (95% CI [0.8151, 0.8328]),
throughput is 1.0311 [1.0292, 1.0357], and p95 is 0.9828
[0.9720, 0.9913]. Peak RSS is 1.0049 [1.0016, 1.0226] and startup
nonregression against the parent is inconclusive. Retain R406 for
the confirmed CPU gain and apply the original C++ gates to the
exact candidate. See the [R406 causal screen](evidence/runtime-backend-validation/vjblog-cranelift-sqlite-memstatus-arm64-20261201-r406/causal-screen/acquisition-native-baseline/summary.json).

The exact R406 binary completes ten ARM64 pairs against R289 C++.
Throughput, startup, p95 and peak RSS meet the original confidence
bounds. CPU per response is 1.1531 (95% CI [1.1469, 1.1575]).
Use R406 as the next Cranelift CPU control and test the same SQLite
build default independently against R394 interpreter. V3-05 remains
open at 28/29 overall. See the [R406 C++ screen](evidence/runtime-backend-validation/vjblog-cranelift-sqlite-memstatus-arm64-20261201-r406/cpp-screen/acquisition/summary.json).

R407 applies the same SQLite build default to the exact R394
interpreter source. In ten native ARM64 pairs, CPU per response is
0.8097 (95% CI [0.8062, 0.8204]); throughput is 1.0342 and p95
is 0.9679, with both intervals on the improving side of parity.
The exact candidate then completes ten pairs against R289 C++.
Throughput, startup, p95 and peak RSS meet the original bounds.
CPU per response is 1.0307 [1.0175, 1.0402]. Retain R407 as the
interpreter control with R406 for Cranelift. V3-05 remains open at
28/29 overall. See the [R407 causal screen](evidence/runtime-backend-validation/vjblog-interpreter-sqlite-memstatus-arm64-20261201-r407/causal-screen/acquisition-interpreter/summary.json)
and [R407 C++ screen](evidence/runtime-backend-validation/vjblog-interpreter-sqlite-memstatus-arm64-20261201-r407/cpp-screen/acquisition/summary.json).

R408 sets the verified SQLite memory accounting default in the
repository Cargo configuration. With no inherited `LIBSQLITE3_FLAGS`,
ordinary native ARM64 release builds for the interpreter and
Cranelift both identify the requested backend and embed
`DEFAULT_MEMSTATUS=0`. R406 and R407 remain the CPU evidence for
their measured producers. See the [R408 verification](evidence/runtime-backend-validation/vj-sqlite-memstatus-build-policy-arm64-20261201-r408/verify.sh).

R409 reconstructs user and system CPU from the exact saved load-start
and load-end observer snapshots. For each of the 40 runs, the sum
reproduces the reported CPU per response. Relative to C++, paired
median differences in us/response are +3.53 user, +10.19 system and
+13.70 total for R406 Cranelift; -5.21 user, +8.26 system and +2.94
total for R407 interpreter. These are separate medians of paired
differences. The interpreter already saves user CPU, so target
system CPU first. The previous R395 trace predates the SQLite build
change and cannot attribute the remaining difference. See the
[R409 observer breakdown](evidence/runtime-backend-validation/vjblog-post-memstatus-cpu-attribution-arm64-20261201-r409/summary.json).

R410 records separate post-Memstatus System Trace runs for R289
C++ and R407 interpreter. Each passes 4,096 response replays and
graceful shutdown. The captured windows contain 5,180 C++ and 24,016
interpreter `kevent` rows; the interpreter includes 11,609 Mio polls
and 12,407 wakes. The interpreter also records 3,642 `getentropy`
calls, with none observed in the C++ window. The Rust UUID host
fills 16 bytes directly from the system source per call. The C++
UUID host consumes thread-local batches of system entropy and
discards inherited bytes when the process ID changes. This gives
a distinct candidate for the interpreter CPU gate: batch UUID
entropy with the same process boundary and keep the secure token
and UUID formatting paths fixed for the first comparison. Trace
counts are diagnostic and do not establish process CPU savings.
See the [R410 syscall summary](evidence/runtime-backend-validation/vjblog-post-memstatus-system-trace-arm64-20261201-r410/syscall-summary.json).

R411 batches interpreter UUID entropy on the R407 source with a
thread-local buffer and process-ID invalidation. Ten ARM64 causal
pairs measure CPU per response at 0.9878 (95% CI [0.9834, 0.9888]).
Throughput, p95 and RSS improve; the startup interval crosses parity.
Across both candidate screens, 81,920 response IDs are distinct and
canonical UUIDv4. R411 meets throughput, startup, p95 and peak RSS
bounds against R289 C++, with CPU per response at 1.0379 [1.0281,
1.0437]. Preserve R411 for its matched gains. V3-05 remains open
at 28/29 overall. See the [causal screen](evidence/runtime-backend-validation/vjblog-interpreter-uuid-entropy-arm64-20261201-r411/causal-screen/acquisition-interpreter/summary.json),
[C++ screen](evidence/runtime-backend-validation/vjblog-interpreter-uuid-entropy-arm64-20261201-r411/cpp-screen/acquisition/summary.json), and
[UUID verification](evidence/runtime-backend-validation/vjblog-interpreter-uuid-entropy-arm64-20261201-r411/uuid-verification.json).

R412 applies the R411 UUID entropy change to the R406 Cranelift
source. Ten ARM64 causal pairs measure CPU per response at 0.9862
(95% CI [0.9817, 0.9979]) and startup at 1.0104 [1.0020, 1.0217]
relative to R406. Both candidate screens validate 81,920 distinct
canonical UUIDv4 response IDs. Against R289 C++, R412 meets the
throughput, startup, p95 and peak RSS bounds. CPU per response is
1.1416 [1.1356, 1.1482]. Retain R412 on the experimental line for
the causal CPU improvement. V3-05 remains open at 28/29 overall.
See the [causal screen](evidence/runtime-backend-validation/vjblog-cranelift-uuid-entropy-arm64-20261201-r412/causal-screen/acquisition-native-baseline/summary.json),
[C++ screen](evidence/runtime-backend-validation/vjblog-cranelift-uuid-entropy-arm64-20261201-r412/cpp-screen/acquisition/summary.json), and
[UUID verification](evidence/runtime-backend-validation/vjblog-cranelift-uuid-entropy-arm64-20261201-r412/uuid-verification.json).

R413 installs scoped SQLite query handlers directly in the R411
interpreter. The independent query cancellation and connection reuse
check passes. In ten ARM64 pairs against R411, CPU per response is
1.0016 (95% CI [0.9859, 1.0062]) and peak RSS is 0.9833
[0.9575, 0.9938]. Preserve the candidate for the measured RSS gain.
The exact binary meets four bounds against C++ but CPU per response is
1.0304 [1.0185, 1.0341]. The separate C++ acquisitions do not establish
a causal CPU improvement. V3-05 remains open at 28/29.
See the [causal screen](evidence/runtime-backend-validation/vjblog-interpreter-sqlite-handler-install-arm64-20261201-r413/causal-screen/acquisition-interpreter/summary.json)
and [C++ screen](evidence/runtime-backend-validation/vjblog-interpreter-sqlite-handler-install-arm64-20261201-r413/cpp-screen/acquisition/summary.json).

R414 switches the R413 interpreter's UUID formatter to fixed-width
lowercase hexadecimal encoding. Ten ARM64 pairs put CPU per response
at 0.9942 (95% CI [0.9878, 0.9995]) and p95 at 0.9912 [0.9829,
0.9997] relative to R413. Both candidate screens validate 81,920
unique canonical UUIDv4 response IDs. Against R289 C++, throughput,
startup, p95 and peak RSS pass; CPU per response is 1.0193 [1.0139,
1.0262]. Retain R414 as the interpreter experimental control. V3-05
remains open at 28/29 overall. See the [causal screen](evidence/runtime-backend-validation/vjblog-interpreter-uuid-format-arm64-20261201-r414/causal-screen/acquisition-interpreter/summary.json),
[C++ screen](evidence/runtime-backend-validation/vjblog-interpreter-uuid-format-arm64-20261201-r414/cpp-screen/acquisition/summary.json), and
[UUID verification](evidence/runtime-backend-validation/vjblog-interpreter-uuid-format-arm64-20261201-r414/uuid-verification.json).

R415 applies the R414 fixed-width UUID formatter to the R412
Cranelift control. Ten ARM64 pairs measure CPU per response at
0.9933 (95% CI [0.9900, 0.9986]), p95 at 0.9934 [0.9826, 0.9998],
and throughput at 1.0084 [1.0007, 1.0119]. Startup and RSS intervals
cross parent parity. Both screens validate 81,920 unique canonical
UUIDv4 response IDs. Against R289 C++, throughput, startup, p95 and
peak RSS bounds pass. CPU per response is 1.1260 [1.1161, 1.1382].
Retain R415 as the Cranelift experimental control. V3-05 remains
open at 28/29 overall. See the [causal screen](evidence/runtime-backend-validation/vjblog-cranelift-uuid-format-arm64-20261201-r415/causal-screen/acquisition-native-baseline/summary.json),
[C++ screen](evidence/runtime-backend-validation/vjblog-cranelift-uuid-format-arm64-20261201-r415/cpp-screen/acquisition/summary.json), and
[UUID verification](evidence/runtime-backend-validation/vjblog-cranelift-uuid-format-arm64-20261201-r415/uuid-verification.json).

R416 enables TCP_NODELAY on accepted interpreter connections to
match the C++ transport setting. In ten ARM64 pairs against R414,
CPU per response is 1.0049 (95% CI [0.9929, 1.0086]) and peak RSS
is 0.9836 [0.9695, 0.9968]. The exact candidate meets four bounds
against C++; CPU per response is 1.0238 [1.0186, 1.0313].
Both screens validate 81,920 distinct canonical UUIDv4 IDs. Preserve
R416 for its measured RSS gain. R414 remains the interpreter CPU
control and R415 the Cranelift control. V3-05 remains open at 28/29.
See the [causal screen](evidence/runtime-backend-validation/vjblog-interpreter-tcp-nodelay-arm64-20261201-r416/causal-screen/acquisition-interpreter/summary.json)
and [C++ screen](evidence/runtime-backend-validation/vjblog-interpreter-tcp-nodelay-arm64-20261201-r416/cpp-screen/acquisition/summary.json).

R417 uses Hyper's contiguous write buffer on the R414 interpreter.
Ten ARM64 causal pairs measure CPU per response at 0.9985
(95% CI [0.9947, 1.0048]) and throughput at 0.9922 [0.9870,
0.9993]. Against C++, four bounds pass; CPU per response is 1.0254
[1.0184, 1.0321]. Keep R414 as the interpreter CPU control. Socket
write layout and TCP_NODELAY have now been tested separately. The
remaining measured system CPU gap warrants focusing on mandatory
reactor crossings and their receiving-side execution.
See the [causal screen](evidence/runtime-backend-validation/vjblog-interpreter-http-flat-write-arm64-20261201-r417/causal-screen/acquisition-interpreter/summary.json)
and [C++ screen](evidence/runtime-backend-validation/vjblog-interpreter-http-flat-write-arm64-20261201-r417/cpp-screen/acquisition/summary.json).

R418 resolves the return value of the R410 interpreter's 11,609
Mio polling calls. Of these, 11,278 return events and 331 return
zero. A single event is returned on 7,447 calls. The captured
reactor traffic is predominantly event-bearing, so focus the next
causal change on consolidating producer-to-reactor handoffs. The
trace counts returned events including internal wakers; they do not
identify consumer work by themselves. See the
[R418 poll counts](evidence/runtime-backend-validation/vjblog-reactor-poll-attribution-arm64-20261201-r418/syscall-summary.json).

R419 groups the retained R410 wakes by owner between successive
Mio poll starts. The trace contains 342 additional service-command
wakes, 990 additional SQLite worker wakes and 450 additional HTTP
reply wakes in those intervals. The grouping does not prove that a
wake is redundant because polls can overlap producer calls. At the
source boundary Tokio's current-thread scheduler enqueues a remote
task then calls the I/O driver's unpark. Mio issues a separate
EVFILT_USER trigger for each call. The common wake path spans all
three producers, whereas command batching only affects one. Any
coalescing candidate must preserve notification across a poll
consuming its event and a producer enqueueing before the next park.
See the [R419 wake overlap](evidence/runtime-backend-validation/vjblog-reactor-wake-overlap-arm64-20261201-r419/syscall-summary.json).

R420 models coalescing at the Tokio I/O driver boundary. A producer
publishes work before requesting a kernel trigger. Re-arming before
polling admits a lost wake after the old token is consumed but before
the next park. Re-arming only when the wake token is received leaves
no stranded work in the bounded three-publication model, including
an in-flight trigger and unrelated I/O. Tokio's current-thread
dispatcher rechecks queued work after the park returns. A runtime
candidate still needs an atomic-ordering review and isolated native
wakeup, shutdown and I/O checks. See the
[R420 state exploration](evidence/runtime-backend-validation/vj-reactor-wake-token-model-arm64-20261201-r420/result.txt).

R421 exercises the wake acknowledgement protocol on native ARM64 Mio
1.2.3. Each process delivers 80,000 distinct values from four producers,
passes unrelated UDP readiness and joins every producer. Ordinary
delivery calls the kernel wake primitive 80,000 times; acknowledging the
wake token before draining the queue reduces this to 1,640 in the
burst prototype. This is a wake count for the isolated protocol.
Tokio integration and the original VJBlog gates remain open. See the
[ordinary run](evidence/runtime-backend-validation/vj-mio-wake-ack-arm64-20261201-r421/ordinary.log)
and [coalesced run](evidence/runtime-backend-validation/vj-mio-wake-ack-arm64-20261201-r421/coalesced.log).

R422 integrates wake-token acknowledgement in a private Tokio 1.53.1
copy for macOS. The current-thread runtime delivers all 80,000 remotely
spawned tasks and joins all four producers. A separate native ARM64
process passes UDP readiness with the same driver. The driver clears
its pending flag only on the wake token. The original VJBlog workload
and concurrent I/O with remote wakes remain to be verified on this
candidate. No V3-05 credit. See the [remote task receipt](evidence/runtime-backend-validation/vj-tokio-wake-ack-arm64-20261201-r422/remote.log)
and [socket receipt](evidence/runtime-backend-validation/vj-tokio-wake-ack-arm64-20261201-r422/socket.log).

R423 links the R414 interpreter against the R422 Tokio wake
acknowledgement patch. The ARM64 lockfile changes only Tokio's
source identity. All ten isolated VJBlog pairs pass replay and
cleanup. CPU per response is 0.9962 (95% CI [0.9940, 1.0014]).
Throughput, startup, p95 and peak RSS intervals cross parent parity
as well. Preserve the diagnostic candidate. R414 remains the
interpreter CPU control; the burst prototype's wake reduction does
not establish a full-service CPU gain. V3-05 remains open at 28/29.
See the [R423 causal screen](evidence/runtime-backend-validation/vjblog-interpreter-tokio-wake-ack-arm64-20261201-r423/causal-screen/acquisition-interpreter/summary.json).

R424 traces the exact R414 and R423 interpreter producers in separate
ARM64 runs. Each replays all 4,096 responses and exits normally.
Observed Mio wake calls fall from 13,995 to 9,330, and observed
`kevent` calls fall from 27,381 to 21,446; `writev` coverage is
4,085 versus 3,936. The trace shows the coalescer acting on the
service path even though the captures are not a full event census.
R423's untraced paired CPU interval still crosses parity. Keep R414
as the CPU control and prioritize removing handoff work or queue
transitions instead of more tuning of the same wake primitive.
See the [R424 syscall counts](evidence/runtime-backend-validation/vjblog-tokio-wake-ack-trace-arm64-20261201-r424/syscall-summary.json).

R425 replaces the pooled SQLite acquisition cancellation timer with
scope-tree notifications on the R414 interpreter. The isolated
acquisition cancellation and running-query cancellation/reuse checks
pass. Ten ARM64 service pairs pass replay and cleanup. CPU per
response is 0.9984 (95% CI [0.9936, 1.0026]); the interval crosses
parent parity. Preserve the candidate and use R414 as the interpreter
CPU control. The service screen does not isolate notifications from
ancestor cancellation or scope retirement. V3-05 remains open
at 28/29 overall. See the [R425 causal screen](evidence/runtime-backend-validation/vjblog-interpreter-sqlite-cancel-notify-arm64-20261201-r425/causal-screen/acquisition-interpreter/summary.json).

R426 substitutes the checked C++ SQLite 3.53.4 amalgamation for
the R414 interpreter's bundled 3.51.3, with the same Rust bindings,
dependency versions and memory accounting option. All ten native
ARM64 pairs pass replay and cleanup. CPU per response is 0.9990
(95% CI [0.9959, 1.0073]) and peak RSS is 1.0044 [1.0030, 1.0078].
The release change alone does not establish a CPU gain. Keep R414
as interpreter control and retain the evidence. V3-05 remains
open. See the [R426 causal screen](evidence/runtime-backend-validation/vjblog-interpreter-sqlite-amalgamation-arm64-20261201-r426/causal-screen/acquisition-interpreter/summary.json).

R427 builds the R414 interpreter with Cargo release Thin LTO.
Ten ARM64 pairs put CPU per response at 0.9863 (95% CI [0.9710,
0.9936]), throughput at 1.0107 [1.0022, 1.0217], p95 at 0.9791
[0.9614, 0.9879], and RSS at 0.9910 [0.9786, 0.9988]. Startup
crosses parent parity. The exact candidate meets four original
bounds against R289 C++. CPU per response is 1.00024 [0.99113,
1.00831], so the CPU upper bound is still above 1.00. Retain R427
as the interpreter experimental control and test Thin LTO separately
on R415 Cranelift. Both screens validate 81,920 unique UUIDv4 IDs.
V3-05 remains open at 28/29. See the [causal screen](evidence/runtime-backend-validation/vjblog-interpreter-thin-lto-arm64-20261201-r427/causal-screen/acquisition-interpreter/summary.json)
and [C++ screen](evidence/runtime-backend-validation/vjblog-interpreter-thin-lto-arm64-20261201-r427/cpp-screen/acquisition/summary.json).

R428 builds the R415 Cranelift source with release Thin LTO.
Ten ARM64 causal pairs put CPU per response at 0.9719 (95% CI
[0.9697, 0.9795]), throughput at 1.0296 [1.0216, 1.0347], and p95
at 0.9696 [0.9599, 0.9725]. Startup improves and RSS crosses parent
parity. The exact candidate meets throughput, startup, p95 and RSS
bounds against R289 C++; CPU per response is 1.1023 [1.0923, 1.1152].
Both screens validate 81,920 unique UUIDv4 IDs. Retain R428 as the
Cranelift control with R427 as the interpreter control. V3-05
remains open at 28/29. See the [causal screen](evidence/runtime-backend-validation/vjblog-cranelift-thin-lto-arm64-20261201-r428/causal-screen/acquisition-native-baseline/summary.json)
and [C++ screen](evidence/runtime-backend-validation/vjblog-cranelift-thin-lto-arm64-20261201-r428/cpp-screen/acquisition/summary.json).

R429 builds the exact R427 interpreter source with full LTO.
Ten ARM64 causal pairs put CPU per response at 0.9494 (95% CI
[0.9428, 0.9574]), throughput at 1.0897 [1.0786, 1.0968], and p95
at 0.9280 [0.9178, 0.9317]. The exact binary passes all five original
bounds against R289 C++ in ten isolated pairs. CPU per response is
0.9521 [0.9432, 0.9573]. Both screens verify 81,920 unique UUIDv4
IDs. Retain R429 as the interpreter producer with passing performance
evidence. Cranelift still requires its own CPU pass, so V3-05 stays
open at 28/29 overall. See the [causal screen](evidence/runtime-backend-validation/vjblog-interpreter-fat-lto-arm64-20261201-r429/causal-screen/acquisition-interpreter/summary.json)
and [C++ screen](evidence/runtime-backend-validation/vjblog-interpreter-fat-lto-arm64-20261201-r429/cpp-screen/acquisition/summary.json).

R430 builds the exact R428 Cranelift source with full LTO. Ten
isolated ARM64 pairs put CPU per response at 0.9774 (95% CI
[0.9696, 0.9812]), throughput at 1.0251 [1.0212, 1.0321] and p95 at
0.9736 [0.9623, 0.9805]. Startup and RSS intervals cross parent parity.
Against R289 C++, the exact candidate meets four original bounds.
CPU per response is 1.0817 [1.0765, 1.0903]. Both screens verify
81,920 unique UUIDv4 IDs. Retain R430 for Cranelift and R429 for the
already qualified interpreter. V3-05 remains open at 28/29 overall.
See the [causal screen](evidence/runtime-backend-validation/vjblog-cranelift-fat-lto-arm64-20261201-r430/causal-screen/acquisition-native-baseline/summary.json)
and [C++ screen](evidence/runtime-backend-validation/vjblog-cranelift-fat-lto-arm64-20261201-r430/cpp-screen/acquisition/summary.json).

R431 trains a full-LTO Rust host profile from the R430 Cranelift
source on an isolated 4,096-request ARM64 public-read process at
concurrency eight. Independent replay and graceful exit pass. The
LLVM 22.1.8 profile merges 37,476 function records. Only the release
producer built with the merged profile is eligible for the
concurrency-16 paired gate. See the [training replay](evidence/runtime-backend-validation/vjblog-cranelift-host-pgo-arm64-20261201-r431/training/replay.json)
and [merged profile summary](evidence/runtime-backend-validation/vjblog-cranelift-host-pgo-arm64-20261201-r431/profile-summary.txt).

See the [R359 design and verification record](evidence/runtime-backend-validation/vjblog-cranelift-deferred-session-liveness-arm64-20261130-r359/architecture-plan.md).

A candidate must preserve identical spills, safepoint roots,
and pre-effect failure behavior. Compare the isolated candidate against its
exact current-source parent, then use the original formal comparison against
C++ to confirm the startup gate and measure the remaining metrics.

Advance one metric at a time. For this candidate, require the Cranelift
startup ratio against C++ to have a 95% upper bound at or below 1.00.
Separately compare every other metric with the exact parent on the same
isolated workload. Require the paired 95% lower bound for throughput to be
at least 1.00 and the upper bounds for p95, CPU per response, and peak RSS
to be at most 1.00. An interval crossing a guardrail leaves retention
unverified. Once startup passes and those guardrails hold, retain the
verified producer as the next comparison control. Apply the same rule
when addressing the remaining metrics, including startup as a guardrail.
The V3-05 point requires the original combined gate.

### V3-05 native array append attribution and storage screen (R353–R354)

R353 traced the Rust native append helper to two separate costs: materializing
the incoming element for type validation and copying and revalidating the
existing native array. R354 screened a persistent chunk representation for the
storage cost. All 20 isolated service runs passed response, database, and
shutdown checks. CPU per response was 0.9950× control [0.9412, 1.0484],
outside the frozen retention contract. Overlapping host activity limits
causal interpretation. The candidate was withdrawn and the two existing
array correctness regressions passed again. R352 remains the formal result.
The next investigation isolates replacement validation and materialization by
actual input shape across the typed native and runtime storage branches.
See the [R354 result](evidence/runtime-backend-validation/vjblog-rust-native-array-persistent-chunks-arm64-20261130-r354/result.md).

### V3-05 ARM64 cached-CFG startup attribution (R342–R348)

R342's service correctness run was not accepted because isolation was not proven. R343 stopped at collector preflight, R344 served all 65,536 requests but used `VJ_RUN_CACHE` (the enable switch) rather than `VJ_RUN_CACHE_DIR` (the directory override), and R345 stopped before launching a service because its fixture manifest was absent. Each failure is retained as its own module and was not retried.

R346–R348 used a fresh process, `env -i`, module-owned HOME/TMPDIR/XDG/cache/runtime/artifact/trace paths, a private pre-seeded R293 artifact, one source lane, and the immutable R16 seed. They validated every response body/header, database immutability, cache acceptance, restoration, async liveness, graceful exit, and evidence archive readback. These diagnostic modules do not map to a canonical ledger row and earn no point.

R348's trace accepted the 8,062,914-byte checked-CFG artifact. The measured diagnostic subphases were JSON decode 32.92 ms, canonical serialization 10.19 ms, integrity hash 4.17 ms, entry identity 0.04 ms, input identity 2.34 ms, shape validation 9.91 ms, and host-module validation 0.01 ms. The full decode boundary was 59.64 ms. This one-run diagnostic build identifies JSON decode as the largest individual operation; it does not establish production latency or a V3-05 performance change. See the [R346 result](evidence/runtime-backend-validation/vjblog-cranelift-cached-startup-phase-attribution-arm64-20261130-r346/result.md), [R347 result](evidence/runtime-backend-validation/vjblog-cranelift-cached-validation-subphase-attribution-arm64-20261130-r347/result.md), and [R348 acquisition plan](evidence/runtime-backend-validation/vjblog-cranelift-cached-validation-subphase-attribution-arm64-20261130-r348/acquisition-plan.md).

R349 selected a fixed binary envelope around the existing typed JSON payload, retaining all input identity, structure, ownership/liveness, and pre-effect checks. R350 implemented the format and passed its isolated codec modules. See the [R349 architecture decision](evidence/runtime-backend-validation/vjblog-cranelift-cache-artifact-envelope-architecture-20261130-r349/architecture-decision.md) and [R350 result](evidence/runtime-backend-validation/vjblog-cranelift-cache-envelope-codec-correctness-arm64-20261130-r350/result.md). The next correctness-only step is isolated service acceptance with the new-format artifact.

### V3-05 format-11 cached-service correctness (R351)

R351 generated its artifact by source-compiling the unchanged canonical VJBlog entry path, then used a separate process with fresh HOME/TMPDIR/XDG/work/database paths to consume it. The 8,062,811-byte format-11 artifact was accepted; the decoder verified the envelope digest before JSON, then preserved entry/input identity, shape, host-module, restoration, and async-liveness checks before execution. All 65,536 response bodies and headers validated, database state and bytes remained unchanged, the archive readback passed, and the service exited normally. This is correctness-only evidence and adds no point. See the [R351 result](evidence/runtime-backend-validation/vjblog-cranelift-cache-envelope-vjblog-service-arm64-20261130-r351/result.md) and [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-cranelift-cache-envelope-vjblog-service-arm64-20261130-r351/acquisition-plan.md).

R352 is the latest formal parity attempt for V3-05 and did not pass. Its 30 isolated invocations completed all correctness, response replay, database immutability, and graceful-shutdown checks. The remaining work is to profile the common Rust request/runtime path under this same source-lane workload and identify an owned CPU-cost boundary before making any performance change. Preserve the R352 result and the R293 thresholds; do not rerun unchanged code as a substitute for root-cause evidence. The R352 source lane is not an envelope-specific causal comparison.

### V3-05 cached-CFG envelope implementation correctness (R350)

R350 implemented the 48-byte format-11 envelope and removed the embedded digest and canonical re-serialization pass. Four isolated native ARM64 Cargo modules passed: malformed header/digest/length rejection, total-size boundary, valid round-trip with fresh type restoration and execution, and stale-source/truncated-cache rejection. Each invocation ran serially; each `isolate_test!` child used fresh HOME, XDG, TMPDIR, working directory and fixture. The initial test-binary compile exposed one stale test call to the slot-indexed task mark bitmap; only that test was updated to the production API, and the final module passed. No ledger point was awarded. See the [R350 acquisition plan](evidence/runtime-backend-validation/vjblog-cranelift-cache-envelope-codec-correctness-arm64-20261130-r350/acquisition-plan.md) and [result](evidence/runtime-backend-validation/vjblog-cranelift-cache-envelope-codec-correctness-arm64-20261130-r350/result.md).

### V3-05 ARM64 performance host admission architecture (R323)

R322 preserved host telemetry but did not use it to distinguish external host
work from candidate effects.
Its candidate pairs 4 and 7 overlapped with the Android release-selection E2E
Node process tree: unrelated process CPU was 1.87 s and 2.32 s during measured
windows lasting 0.384 s and 0.413 s; aggregate host busy CPU was 77.57% and
83.98%. These observations explain why those samples are contaminated, not
whether R322 code caused the metric failures. R322 remains rejected by its
frozen bounds and is not rerun.

R323 adds whole-run host CPU residual attribution and retains process-tree
snapshots as diagnostic evidence. It introduces no host-load eligibility
threshold: external activity is recorded as a quantitative covariate, and a
visible independent test or benchmark makes affected paired causal attribution
confounded without deleting samples. The existing workload, ten alternating
pairs, statistical method, metric formulas, and candidate limits remain
unchanged. R323 adds no ledger point. See the [R323 architecture plan]
(evidence/runtime-backend-validation/vjblog-arm64-host-cpu-attribution-20261130-r323/architecture-plan.md),
[acquisition plan](evidence/runtime-backend-validation/vjblog-arm64-host-cpu-attribution-20261130-r323/acquisition-plan.md),
and [result](evidence/runtime-backend-validation/vjblog-arm64-host-cpu-attribution-20261130-r323/result.md).

### V3-05 native heap-decode call-site diagnostic (R324)

R324's isolated Rust Cranelift ARM64 public-read run replayed all 65,536
measured response bodies and headers after 65,536 warmup requests, preserved
the R16 seed and database counts, and shut down normally. It recorded 12
decoder sites. `native_value_decode` had 22,455,733 process-lifetime calls;
`native_string_compare.left` and `.right` each had 3,226,646. Those counts
include initialization and warmup. Sampled diagnostic-build thread CPU values
are retained but are not production-cost estimates. Source inspection localized
the narrow next candidate to native string comparison: Rust decodes both ABI
handles into owned runtime values, while C++ compares owner-scoped
`StringView`s. R322's rejected generic borrowed-view candidate is not repeated.
R324 adds no point. See the [R324 result]
(evidence/runtime-backend-validation/vjblog-rust-native-heap-decode-callsite-arm64-20261130-r324/result.md).

### V3-05 native string-comparison borrow screen (R325)

The two isolated owner-store and helper correctness modules passed separately.
The frozen ten-pair ARM64 acquisition completed all 20 producer runs with
65,536 validated warmup requests and 4,096 validated measured responses per
run, response replay, unchanged database state, observer admission, and clean
shutdown. Candidate/control median ratios (95% bootstrap intervals) were
throughput 1.0017 [0.9875, 1.0103], startup 0.9992 [0.9771, 1.0214], client
p95 1.0071 [0.9887, 1.0271], CPU/response 1.0024 [0.9924, 1.0166], and peak
RSS 0.9816 [0.9563, 1.0047]. The candidate failed the frozen CPU median,
throughput lower bound, and startup, p95, and RSS upper bounds. The production
borrow hunk was removed; no point was added. The isolated collector's separate
warmup count and matching test-process rate-limit capacity are retained. The
sole ledger remains **28/29 (96.55%)**, V3-05 remains **0/1**. See the [R325
result](evidence/runtime-backend-validation/vjblog-rust-native-string-compare-arm64-20261130-r325/result.md).

### V3-05 native host-operation decode attribution (R326)

One isolated native ARM64 diagnostic process validated 65,536 warmup and
65,536 measured public-read responses and retained 29,847,186 bytes of its
64 MiB cap. `intrinsic.string.startsWith` led the two-heap-argument operations
with 348,844 calls and 697,688 heap handles. Its sampled decode CPU was
1,599,696 ns over 5,450 samples. The per-site sampled CPU cannot be extrapolated
or used to rank absolute owner cost: scaled samples sum to 481.7 ms, while the
aggregate host-decode timer reports 294.4 ms. Source comparison found Rust
materializes both strings before generic dispatch; C++ obtains two
owner-scoped `StringView`s. Source tracing found a more general owning
boundary: generic Rust heap decoding repeats handle/slot/generation validation
across type probes before returning the runtime value. R326 selects that shared
decoder boundary for the R327 causal screen and adds no point. See the
[R326 result](evidence/runtime-backend-validation/vjblog-rust-native-host-decode-attribution-arm64-20261130-r326/result.md).

### V3-05 shared native-value lookup screen (R327)

R327 passed its two isolated correctness modules and completed all ten frozen
ARM64 pairs. The candidate reduced median CPU per response by 1.86%, below the
required 5%; its confidence interval included regression. Peak RSS median rose
4.85%, with the full interval above parity. Throughput's lower bound was
0.9287, startup's upper bound 1.0335, and p95's upper bound 1.0739, so the
candidate failed all five frozen metric limits. Its production API/path was
removed; the decoder equivalence module passed again on the restored path. The
per-pair evidence and decision are recorded in the [R327 result](evidence/runtime-backend-validation/vjblog-rust-native-value-single-lookup-arm64-20261130-r327/result.md).

### V3-05 native host argument allocation screen (R328)

R328's isolated inline-buffer test passed, and the ten-pair ARM64 screen showed
a 5.38% lower median CPU/response ratio. Its 95% interval still included
regression ([0.8806, 1.0081]); throughput's lower bound was 0.9738, startup's
upper bound 1.0403, p95's upper bound 1.0039, and peak-RSS's upper bound
1.0077. The complete frozen gate failed, so the `smallvec` dependency and
production buffer change were removed. R328 adds no ledger point. See the
[R328 result](evidence/runtime-backend-validation/vjblog-rust-native-host-inline-arguments-arm64-20261130-r328/result.md).

### V3-05 HTTP route-match selection screen (R329)

The isolated route-index differential passed 106,398 cases against its linear
reference. The ARM64 ten-pair screen rejected the candidate under the unchanged
service gate: CPU/response median 1.0011 [0.9697, 1.0197], throughput 0.9843
[0.9204, 1.0221], startup 1.0071 [0.9876, 1.0456], client p95 0.9931
[0.9507, 1.0445], and peak RSS 0.9682 [0.9527, 1.0037]. The candidate
preserved route results but did not improve CPU or throughput; all production
changes were removed. R329 adds no point. See the [R329 result]
(evidence/runtime-backend-validation/vjblog-rust-http-route-backtracking-arm64-20261130-r329/result.md).

### V3-05 rate-limit borrowed-hit lookup screen (R330)

Four isolated rate-limit modules passed separately, covering repeated fixed
windows, policy reset, expiry cleanup, and global capacity/oldest-key eviction.
The ten-pair ARM64 screen rejected the nested-map borrowed-hit candidate:
CPU/response median 1.0079 [0.9449, 1.0682], throughput 0.9992
[0.9693, 1.0153], startup 1.0342 [1.0067, 1.0389], client p95 0.9897
[0.9769, 1.0120], and peak RSS 1.0265 [0.9632, 1.0303]. The production
change was removed and the isolated modules passed again against the restored
rate-limit implementation. R330 adds no point. See the [R330 result]
(evidence/runtime-backend-validation/vjblog-rust-rate-limit-borrowed-hit-arm64-20261130-r330/result.md).

### V3-05 serial persistent-array re-acquisition (R331)

R331 re-ran the immutable R324 candidate under the shared ARM64 comparison
lock. Ten alternating pairs completed with all 20 response replays, database
preservation, readiness, and shutdown checks passing. Peak RSS improved 5.74%
with its full confidence interval below parity, but CPU/response remained at
parity and throughput, startup, and p95 failed their frozen bounds. The
persistent-array candidate therefore remains rejected; no source change or
ledger point was retained. See the [R331 result]
(evidence/runtime-backend-validation/vjblog-rust-native-array-rrb-serial-reacquisition-arm64-20261130-r331/result.md).

Status: Active validation plan; the sole ledger is **28/29 (96.55%)**, with V3-05 **0/1**. R245 freezes the performance method and execution architecture; R246 records the current-source ARM64 parity baseline. R248/R249 reject child Task/frame preparation as the primary CPU-gap cause; R251 identifies repeated native-value sweep/hash cost. R252's slot-epoch `NativeValueStore` candidate **passed its isolated causal screen** and remains a bounded local improvement; R253 nevertheless failed C++ parity. R258-05 through R266-02 pass their bounded tagged-frame, async-root, owner, callable, nested-return, and real callback correctness subchecks. R267 is the previous formal comparison. R270 localized repeated field ABI calls in async record-parameter materialization; the Rust change now reuses the checked batch materializer, reducing observed field-helper crossings without bypassing typed-field validation. R271 was the current-source ARM64 baseline after that change. R272 stopped at producer-hash preflight before starting any producer. R273 applied a lazy checked-program string literal pool on the Rust Cranelift path and completed the unchanged ARM64 protocol: the interpreter still misses CPU/response; Cranelift misses throughput, startup, p95, and CPU/response while meeting RSS. R273 is not a causal comparison and does not establish that literal pooling caused a performance change. R274 passes three isolated correctness subchecks for async record projection across a multi-target owner call; it adds no V3-05 point and makes no performance claim. R275 attributes a current-source Cranelift sample's hot collection path to full task/heap graph marking at native-value sweep safepoints; this is diagnostic evidence only. C++'s unified collector is a reference, not an unquestioned oracle; its dense marking strategy already failed the frozen 5% retention line in R201/R202. Do not adopt generational collection without a complete write-barrier/root protocol. R276 maps 263/279 unknown-binary stack rows to 53 lazy Cranelift ranges, but its broad diagnostics output overflowed the collector log and its final task-port sample failed; the module remains partial. R277 separates address-map diagnostics from broad execution tracing but stops before workload launch because its performance-mode collector requires a pinned resource observer. R278 retained correctness-mode ARM64 response and address-map data, but inherited host HOME and temporary-directory variables and failed the isolation contract. R279/R280 re-acquired the same ARM64 workload with private per-process environments and reproduce different visible stack ownership; sampled weights do not establish collection frequency or causality. R281 recorded 58,731 allocation-budget-triggered Rust native-value sweeps across 131,072 validated responses; direct runtime-GC arena sweeps were not included. R282's two frozen-producer acquisitions failed to capture complete aggregates because that producer hard-capped trace storage at 16 MiB/100,000 events. R283 completed the matched ARM64 C++ diagnostic workload: 231 heap-triggered component collections, 231 completed, zero task/environment/allocating-kernel triggers, and 393.80 ms inclusive collection CPU time. R281 function attribution assigns 48,904 budget-triggered sweeps and 14.01 s of diagnostic sweep time to active `dispatch` tasks (83.27% of sweeps and 78.11% of attributed sweep time). These unlike counters/clocks do not establish a performance ratio or a causal policy defect. R284–R287 traced repeated Rust native-value materialization to closure capture: R287 attributed 51,160,004 runtime-array insertions to capture encoding while `applyApiPolicies` was active. R288 confirmed the root cause and fix on the identical isolated ARM64 workload: promoting validated immutable captures to the native representation once reduced capture-array insertions to 391 (−99.9992%) and all native-value insertions by 86.8520%, while 65,536/65,536 measured responses, replay, unchanged seed database, and graceful shutdown still passed. An isolated GC test proves native capture handles stay rooted with the closure and are reclaimed with it. R289 completed the frozen ten-pair ARM64 performance protocol: interpreter passes throughput/startup/p95/RSS but misses CPU at 1.4337x C++; Cranelift passes RSS only, with throughput 0.7881x, startup 1.5664x, p95 1.3949x, and CPU/response 1.8660x. The closure-capture change is correct, but V3-05 remains unaccepted. The C++ component environment already owns a closure capture snapshot; no C++ defect was found. The sole ledger remains unchanged. R290/R291 then re-profiled the post-R288 producer: the instrumented R290 sample showed diagnostic map/hash overhead, while the uninstrumented R291 sample confirmed the current leading path is Rust native-value sweep and runtime-graph traversal. R291 is diagnostic only and adds no module or point; see the [R291 result](evidence/runtime-backend-validation/vjblog-rust-uninstrumented-hot-path-profile-arm64-20261130-r291/result.md). R318 measured current-source callable analysis at 9.282 ms (the local fixed-point loops account for 3.129 ms) and `native.cfg_liveness` at 15.871 ms. It confirms a bounded cold-start opportunity, but that phase alone cannot meet the frozen request-CPU reduction criterion. The sole ledger remains 28/29; V3-05 remains 0/1.
R292's isolated native-value sweep-budget screen reduced Cranelift CPU/response 16.50% relative to the prior Rust Cranelift producer within its memory bound. The frozen R293 ten-triplet ARM64 comparison nevertheless leaves V3-05 open: interpreter fails only CPU/response; Cranelift fails startup, p95, and CPU/response. The sole ledger remains 28/29 (96.55%).

R298 tested a candidate that replaces the duplicate Rust native-aggregate walk with one ExecutionState-owned interleaved Task/runtime-heap/native-slot worklist. Six isolated correctness modules and the non-native interpreter build check passed, including suspended continuation roots, closure capture reclamation, settlement transient roots, stale-handle pre-sweep failure and fresh-epoch recovery. Its ten-pair ARM64 causal screen rejected the candidate: Cranelift CPU/response improved 3.00% versus its parent, below the frozen 5% minimum, and startup's upper confidence bound exceeded parity; the interpreter did not show a bounded CPU improvement. Against C++, both current Rust producers still fail full parity (interpreter CPU/response 1.446x; Cranelift startup 1.584x and CPU/response 1.580x). The evidence and raw per-process reports are archived in the [R298 result](evidence/runtime-backend-validation/vjblog-rust-runtime-mark-workspace-reuse-arm64-20261130-r298/result.md). No C++ contract defect was established, so C++ is unchanged. The sole ledger remains 28/29 (96.55%); V3-05 remains 0/1.

R294 completed twelve isolated current-producer owner profiles on ARM64: three
measured profiles each for C++, Rust interpreter, and Rust Cranelift, plus
three separate Cranelift startup profiles. All measured profiles validated
65,536 responses and headers, preserved database counts, and exited cleanly;
the archive used 162,766,436 of 536,870,912 bytes. Its inclusive `sample`
call graphs identify recurrent Rust runtime and generated-code paths but do
not provide exact JIT-body ownership or exclusive savings. They select no
production change. R295 freezes the next architecture/method decision: retain
R238/R258's compiled-generation, execution-session, and checked typed-frame
boundaries, then use current-producer exact owner attribution before a single
causal code change. No source or acceptance threshold changes. See the
[R294 result](evidence/runtime-backend-validation/vjblog-rust-cpp-execution-owner-reprofile-arm64-20261130-r294/result.md)
and [R295 architecture plan](evidence/runtime-backend-validation/vjblog-rust-cpp-current-owner-architecture-arm64-20261130-r295/architecture-plan.md).
R296 completed the frozen three-triplet exact-owner acquisition on ARM64, but
its C++ analyzer incorrectly replaced exact symbol ownership with a JIT-range
lookup for every address-bearing leaf. That made ordinary symbolized C++
execution appear unresolved and invalidated R296's no-owner conclusion. R297
corrected the offline analyzer without recapturing or modifying the frozen
inputs: C++ leaves use a unique active generated-code range when present,
otherwise preserve their exact symbol owner, and leave only unknown raw PCs
unresolved. The corrected C++ unresolved share is 45.99%–47.97%, not
95.22%–96.28%. The unchanged R295 selector now selects the Rust Cranelift
`execution` owner in all three triplets; its conservative excess lower bounds
are 27,894.06, 27,333.94, and 28,586.74 ns/response against a 27,327.30
half-gap line. No exact Cranelift body has a repeated strict majority, so the
selection is at the owner boundary only. This diagnoses an R296 tooling defect,
not a C++ or Rust runtime defect; C++ remains a comparison, not an unquestioned
oracle. R297 adds no point: the sole ledger remains **28/29 (96.55%)**, V3-05
**0/1**. See the [R296 result](evidence/runtime-backend-validation/vjblog-rust-cpp-exact-owner-attribution-arm64-20261130-r296/result.md),
[R297 correction](evidence/runtime-backend-validation/vjblog-rust-cpp-owner-classification-correction-arm64-20261130-r297/result.md),
and [corrected owner bounds](evidence/runtime-backend-validation/vjblog-rust-cpp-owner-classification-correction-arm64-20261130-r297/acquisition/owner-selection.json).
R298 freezes one isolated causal candidate at the selected Rust execution
owner: reuse per-session graph-mark scratch buffers without changing tracing,
root validation, mark semantics, or sweep policy. Mature-runtime comparison
supports owner-scoped reusable workspaces; it does not justify transplanting
another collector. The architecture and stop rules are in the
[R298 plan](evidence/runtime-backend-validation/vjblog-rust-runtime-mark-workspace-reuse-arm64-20261130-r298/architecture-plan.md).

R299 compared Rust Cranelift direct-call resolution with the C++ ARM64
authenticated call-site and activation-local call-plan path, and reviewed the
V8 lazy jump-table pattern. The resolver appeared in 0.104%–0.163% of inclusive
R296 request-phase Cranelift sample weight; this does not support it as a
standalone 5% CPU improvement candidate and does not quantify startup. No
direct-call rewrite or C++ defect is supported. R296 C++ profiles still leave
45.99%–47.97% of sample weight unresolved, so the next architecture decision
requires narrowly scoped C++ symbol attribution tied to the parity producer.
See the [R299 decision](evidence/runtime-backend-validation/vjblog-rust-direct-call-dispatch-review-arm64-20261130-r299/architecture-plan.md)
and [result](evidence/runtime-backend-validation/vjblog-rust-direct-call-dispatch-review-arm64-20261130-r299/result.md).

R300 built a symbol-retaining diagnostic candidate for the exact ARM64 macOS
27.2.1 target. Its `__text` base and file offset match the frozen R289/R294 C++
producer, but the section is 880 bytes larger and its bytes differ. The frozen
identity gate therefore stopped symbolication; no old sample address was mapped
to this candidate, and no C++ or Rust runtime defect was established. The
existing C++ unresolved share remains 45.99%–47.97%; this attribution route
requires exact-producer symbols or a matching archived link map/dSYM before a
causal code change. R300 adds no point: the sole ledger remains **28/29
(96.55%)**, V3-05 **0/1**. See the [R300 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-static-symbol-attribution-arm64-20261130-r300/result.md).
R300 first confirmed that a rebuilt diagnostic image cannot symbolize the old
C++ samples unless its `__text` is byte-identical. R301 then used the exact
target triple recorded beside the retained original producer
(`aarch64-macos.27.2.1...27.2.1-none`), but the current-source symbol build
still differs by 880 `__text` bytes. No old C++ sample was symbolized. The exact
original binary has no retained matching dSYM or link map, so this comparison is
closed rather than continued by address proximity. This is not evidence of a
C++ runtime defect. The actionable Rust evidence remains R291/R292's native-value
graph traversal and allocation-debt boundary; its measured reduction is real
against the Rust control, but R293/R298 still fail C++ parity. Any next Rust
change needs a concrete current-producer owner and a frozen architecture before
implementation. R300/R301 add no point: the sole ledger remains **28/29
(96.55%)**, V3-05 **0/1**. See the [R300 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-static-symbol-attribution-arm64-20261130-r300/result.md)
and [R301 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-exact-target-symbol-build-arm64-20261130-r301/result.md).
Owner: Runtime implementation maintainers.

R302 freezes the next Rust Cranelift candidate at the checked projection/helper
boundary, not in GC policy. R294/R291 show repeated `native_struct_fields`
activity, and source inspection confirms that the request helper reconstructs
checked schema maps and descriptor/result vectors for metadata already known
at compile time. The selected architecture binds immutable projection plans to
their JIT code owner, preserves dynamic handle/type/root validation, and removes
per-request metadata reconstruction. This follows the mature Module/Store
separation documented by Wasmtime without transplanting its GC model. The C++
comparison found no contract defect, so C++ remains unchanged. R302 is an
architecture decision only; the causal candidate still requires isolated
correctness and the frozen ARM64 screen. See the [R302 architecture plan]
(evidence/runtime-backend-validation/vjblog-rust-compiled-projection-plan-arm64-20261130-r302/architecture-plan.md).
The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.

## Purpose

Replace the former P1–P7 validation and optimization sequence with a new,
module-based runtime-backend validation plan. The former status and quantitative
acceptance documents are archived under
[`archive/optimization-p1-p7/`](archive/optimization-p1-p7/). Their summary
measurements and recorded score snapshots remain historical facts; the
high-volume raw P1–P7 experiment trees were purged at the user's request (see
the [cleanup receipt](archive/optimization-p1-p7/evidence-purge-2026-11-23.json)).
The new validation modules replace the old acceptance process; they do not
continue its tasks, reuse its denominator, or inherit its scores. Each module
has an independent workload and evidence boundary, and a pass establishes only
that module's result.

The replacement plan validates whether a maintainable execution path for the
current checked-program work is correct and suitable for real backend-service
and automation workloads. Do not add execution tiers or performance claims
until correctness, ownership, and workload evidence justify them.

## Quantified progress ledger

This is the sole progress denominator for the replacement plan. The former
P1–P7 records and scores are excluded. One row is one acceptance module and
earns one point only when its stated contract passes in its own isolated
process with module-owned evidence. A partial result earns zero until the
whole row passes. The rows below are the current frozen scope; changing the
denominator requires an explicit plan revision with a reason and a preserved
prior ledger snapshot. Revision 2026-11-26 adds V1-20 after the C++/Rust source
comparison found a shared runtime-boundary behavior that Rust rejected before
lowering. Revision 2026-11-26 also adds V1-21 after source comparison found
that Rust parsed but rejected lexical `defer`, while the C++ source engine
implements lexical cleanup. The prior frozen total was 22/25 (88.00%); the new
row was registered before its isolated acceptance run.
Revision 2026-11-26 adds V1-22 after direct host-contract comparison found
that C++ registers `intrinsic.gc` but the Rust `ProcessHost` does not. The
module is added before its independent acceptance run and is bounded to the
current C++ checked-component contract: metric IDs 1–21 return zero, unknown
IDs return -1, and report export returns the `vj.gc.diagnostic.v1` JSON shape.
The follow-up registry audit parsed all 24 standard-library source files and
found 18 imported intrinsic modules containing 103 module-qualified imported
function names; all are now present in the Rust host registry. The audit is a
wiring-completeness check, not a semantic parity claim for every host function.
V1-22 passed its isolated interpreter and Cranelift behavior checks and this
isolated registry audit on native ARM64; the evidence is under
[`rust-std-gc-host-contract-arm64-20261126-r1`](evidence/runtime-backend-validation/rust-std-gc-host-contract-arm64-20261126-r1/).
On 2026-11-26 V1-21 was reopened within the then-frozen 26-row denominator:
comparison with the C++ checked-component cancellation path found that Rust
must run registered `defer` cleanup before settling a cancelled suspended
task. The Rust interpreter and Cranelift now route cancellation through a
checked CFG cleanup edge; the isolated cancellation subcase passed on ARM64.
V1-19 was reopened within that denominator after C++/Rust comparison exposed
an unverified generic enum payload-inference case. The comparison established
that the checked C++ engine rejects the legacy `[object]` fixture at checked
type admission, while both engines accept payload-driven inference for the
supported `[int]` array case. Rust now implements that case in body analysis
and Cranelift; isolated interpreter/native and C++ checks pass. The object
fixture is retained as an explicit fail-closed boundary test and does not
qualify dynamic-object payload support. V1-19 is accepted again; its previously
recorded HTTP, database, and runtime subcases remain evidenced.

The original frozen validation scope is complete at **27/27 modules (100%)**;
its ARM64 result records a Cranelift regression against the Rust interpreter,
not a Rust-versus-C++ comparison. The user has now made Rust performance at
least equal to C++ an explicit requirement. The current scope therefore adds
two atomic modules: one freezes the real-workload comparison protocol, and one
requires both Rust execution solutions to meet that protocol. An earlier
complete formal current-source ARM64 comparison, R159, completed all ten paired
triplets. Both Rust backends have higher throughput and lower interpreter p95
and peak RSS than C++; interpreter CPU/response is 1.433x C++, Cranelift
CPU/response 1.606x, and Cranelift startup 17.745x. Cranelift p95's interval
crosses the 1.00 parity bound. R159 therefore fails V3-05 on CPU/response for
both Rust backends and on Cranelift startup and p95. R186 re-acquired the exact
post-activation-stack-refactor producers but is incomplete: nine complete
triplets show Cranelift throughput 0.2276x, startup 19.0719x, p95 4.5452x, and
CPU/response 4.2666x C++ descriptively; the tenth C++ observer failed before it
could provide a valid RSS observation. The partial sample cannot satisfy the
frozen gate. R160 ruled out the settled-await fast path because its branch was not
exercised by this workload; R161 ruled out safepoint root-vector allocation
as a material standalone CPU cost. The strongest remaining supported root is
the cumulative Rust checked-CFG aggregate/helper boundary versus C++ typed
component execution, not one isolated await transition or allocation. R105
remains historical evidence because its Rust source hashes do not
match the current producers. Earlier R29 data records the first parity baseline; a
measured local string-operation path did not improve the gap and was removed;
the R29 acquisition records interpreter throughput at 62.04% of C++ and
Cranelift throughput at 56.19%. R37 and R38 three-pair SQL-validation-cache
screens also failed: both Rust solutions measured about 39% of C++ throughput
and 16.9–18.1x CPU per response, so the cache was removed. These diagnostic
screens add no modules. R234 is the latest complete formal ten-pair ARM64
comparison of the current producers after R231/R232 cold-entry and owner
lifecycle changes. A post-acquisition source audit found that Rust's
background worker only changes owner state; it does not prepare the compilation
catalog as the C++ worker does. R234 is therefore not a post-alignment
comparison. Its interpreter ratios are throughput 1.4021 [1.3631, 1.4386],
startup 0.8865 [0.8505, 0.9087], p95 0.7734 [0.5028, 0.8317], CPU/response
1.3779 [1.3123, 1.4275], and peak RSS 0.4233 [0.4229, 0.4283]. Cranelift
ratios are throughput 0.1495 [0.1475, 0.1588], startup 1.7553 [1.7370,
1.8473], p95 6.6872 [3.7967, 6.9091], CPU/response 6.1073 [5.7234, 6.2299],
and peak RSS 0.6079 [0.6056, 0.6482]. The interpreter fails only CPU/response;
Cranelift fails all five metrics. R234 establishes the current producer gap,
not the outcome of a fully C++-aligned Rust owner-preparation strategy.
Rust/C++ parity remains unestablished.
Current progress is **29/29 modules (100%)**. R432 closes V3-05 for the frozen ARM64 VJBlog workload and the three recorded producers.

R231 changed Rust Cranelift cold-entry execution to the checked interpreter
and added native promotion after eight callback invocations. R232 demonstrated
that the initial Rust implementation still compiled declarations synchronously
from the callback, unlike C++'s background component catalog publication.
R233 retained a failed acquisition in which a scoped publication worker blocked
shutdown. R234 follows the corrected shutdown lifecycle and on-demand
declaration compilation path; it passed route, async-continuation, pre-effect,
response, database, and shutdown checks, but still fails the performance gate.
A later source audit found that its background thread only changes owner state
and does not perform C++-equivalent catalog preparation. See R232–R234 below.

| Workstream | Accepted / target | Progress | Remaining boundary |
|---|---:|---:|---|
| V0 — bounded same-CFG feasibility | 1 / 1 | 100% | None within the scalar smoke contract. |
| V1 — selected correctness and failure-boundary modules | 22 / 22 | 100% | V1-22 `std.gc` contract and standard-library intrinsic registration audit passed. |
| V2 — backend-owner decision | 1 / 1 | 100% | Bounded Rust Cranelift viability is recorded; ordinary product ownership is unchanged. |
| V3 — performance qualification | 5 / 5 | 100% | R432 passed all five frozen metrics for both Rust producers. |
| **Total** | **29 / 29** | **100%** | **All registered modules accepted.** |

### V3-05 frozen ARM64 performance re-acquisition after closure capture reuse (R289)

R289 rebuilt the current C++ ReleaseFast component runtime and both current Rust
producers, then completed all ten frozen 4,096-request paired triplets. Response
replay, unchanged database, and graceful shutdown passed for every run. Rust
interpreter ratios [95% CI] were throughput 1.3475 [1.3336, 1.3717], startup
0.9414 [0.9128, 0.9631], p95 0.8139 [0.7802, 0.8228], CPU/response 1.4337
[1.4192, 1.4520], and RSS 0.4160 [0.4154, 0.4171]. Cranelift ratios were
throughput 0.7881 [0.7745, 0.7907], startup 1.5664 [1.5278, 1.5981], p95
1.3949 [1.3742, 1.4127], CPU/response 1.8660 [1.8482, 1.8855], and RSS
0.6414 [0.6398, 0.6425]. Thus the interpreter misses only CPU/response, while
Cranelift still misses throughput, startup, p95, and CPU/response. R289 adds no
ledger point; the sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**. See
the [R289 result](evidence/runtime-backend-validation/vjblog-rust-closure-capture-reuse-arm64-20261130-r289/result.md)
and [paired summary](evidence/runtime-backend-validation/vjblog-rust-closure-capture-reuse-arm64-20261130-r289/raw/summary.json).

### V3-05 post-R288 uninstrumented collection-path attribution (R290–R291)

R290 captured the live-request sample with the R288 diagnostics producer. Its
65,536 response bodies and headers, database identity, and graceful shutdown
passed, but the profile included execution-diagnostic map/hash activity and is
not used as an uninstrumented CPU attribution. R291 used the exact R289
uninstrumented ARM64 Cranelift producer and matched its current implementation
sources. All 65,536 body/header checks and replay passed, the seed database was
unchanged, shutdown was graceful, and the five-second sample was bound to the
producer PID.

R291's main thread had 1,606 samples. The inclusive call graph contained
`sweep_native_values_if_due_with_roots` in 523 samples (32.57%),
`mark_runtime_graph` in 500 (31.13%), `native_struct_fields` in 220 (13.70%),
and `native_array_append` in 284. These counts overlap; they are not additive
CPU shares. The flat profile places SipHash and hash-table insertion beneath
the graph-marking path. The post-R288 diagnostic run measured 13,302,467
native-value allocations and 12,753 allocation-triggered sweeps (1,043.09
allocations per sweep). Rust currently schedules the next native-value sweep
at `max(live / 4, 1,024)`, so this workload is reaching the minimum interval.
This supports a trigger-policy experiment; it does not quantify its expected
speedup. R201 slot marks and R202 direct reuse of graph marks already failed
their frozen causal screens and remain rejected.

The Rust `NativeValueStore` is a separate owner-local handle arena. Its collector
must discover native handles reachable through runtime tasks and heap objects;
that cross-domain tracing cost is specific to the Rust owner boundary. The C++
component collector already traces heap, tasks, environment cells and closures
through one shared worklist with owner allocation debt. This evidence identifies
no defect in that C++ implementation, so it receives no speculative change.
The frozen R292 architecture keeps Rust's owner-local arena, full root traversal,
and hard session caps, changing only the existing full-sweep allocation-debt
floor from 1,024 to 8,192 (one eighth of its existing 65,536 per-kind slot cap)
while retaining `max(live / 4, floor)`. This borrows the debt-amortization
invariant used by the C++ large-heap collector without copying its ownership or
root model. Go and .NET official GC references support treating collection
thresholds as a measured CPU/memory pacing decision; their heap algorithms and
thresholds are not transplanted. Both the isolated allocation-boundary test and
the frozen causal ARM64 screen passed: at 8,192 live handles the trigger
boundary is exact, and the R292 candidate reduced CPU/response to 0.8350 of its
R289 control (paired 95% interval 0.8256–0.8382), with throughput 1.3467,
startup 1.0004, p95 0.8147, and peak RSS 0.9977. All six runs validated 65,536
response bodies and headers, unchanged seed database and graceful shutdown.
The candidate is retained for formal C++ comparison; this is not V3-05
acceptance. See the [R292 result](evidence/runtime-backend-validation/vjblog-rust-native-sweep-budget-arm64-20261130-r292/result.md),
[R292 architecture decision](evidence/runtime-backend-validation/vjblog-rust-native-sweep-budget-arm64-20261130-r292/architecture-plan.md),
[screen contract](evidence/runtime-backend-validation/vjblog-rust-native-sweep-budget-arm64-20261130-r292/acquisition-plan.md),
and the [R291 frozen plan](evidence/runtime-backend-validation/vjblog-rust-uninstrumented-hot-path-profile-arm64-20261130-r291/acquisition-plan.md)
and [result](evidence/runtime-backend-validation/vjblog-rust-uninstrumented-hot-path-profile-arm64-20261130-r291/result.md).

### V3-05 current-source Rust Cranelift root-tracing attribution (R275)

R275 profiled one isolated native ARM64 VJBlog public-read process after the
R273 source state. All 65,536 warmup and 65,536 measured responses passed the
frozen body/header replay; the database remained unchanged, shutdown was clean,
and the five-second `sample` acquisition succeeded. The 2,300-row main-thread
sample shows one concrete nested path with 764 samples in
`native_struct_fields`, 749 in its native-helper root wrapper, 573 in
`sweep_native_values_if_due_with_roots`, 201 in `mark_runtime_graph`, and 110
in `HashMap::insert` below that graph-mark branch. These inclusive stack counts
overlap and must not be added or translated to a predicted speedup. The
one-run diagnostic throughput, startup, p95, CPU/response, and RSS are not
comparable to V3-05's paired ten-triplet measurements.

The Rust native-value sweep performs a full task/heap root walk to discover
native closure captures, then traces native-value slots. The C++ component
collector provides the relevant architectural reference: one pending worklist
spans heap, task, environment-cell, and closure domains, with reusable
collection scratch and dense marks for slot-based domains. It also hashes
closure identities. Rust's corresponding Task/Heap `HashSet` construction is a
real source difference, but the R201 slot-marking candidate improved CPU by
only 3.21%, below its 5% retention line; R202 mark reuse did not help. Do not
repeat those changes. V8/Go generational collectors depend on remembered
references and mutation barriers; the native struct/array store is mutable and
does not currently provide a complete remembered-set protocol, so this design
is not adopted. The inspected C++ path has no demonstrated correctness defect
and receives no code change.

The raw profile also contains unsymbolized Cranelift PCs. R276 captured a
partial address map: 263/279 unknown-binary frame rows map uniquely to 53
checked-CFG code ranges, covering 5,239/5,255 inclusive frame weight. The
remaining 16 frames do not match; inclusive call-tree weights overlap and are
not exclusive CPU share. R276 did not complete its acquisition contract because
broad execution diagnostics overflowed the log bound and its final task-port
resource snapshot failed. R277 then verified that the map-only diagnostic
producer excludes broad execution tracing, but its performance-mode collector
stopped at observer preflight before launching VJBlog. R278 retained a
correctness-mode run with 65,536 validated measured bodies and headers and
215/223 unknown-binary frame rows mapped to 53 checked-CFG ranges, but its
runner inherited the host HOME and temporary-directory variables and failed
the isolation contract. It is not an accepted module. Its call tree remains a
provisional clue for the `native_struct_fields` → helper safepoint →
native-value sweep → runtime graph marking path, including `HashMap::insert`;
inclusive samples do not establish exclusive CPU cost or causal speedup. R279
and R280 completed isolated C++ and Rust correctness-mode samples with private
HOME/TMP/XDG paths, the same source manifest, seed, and response workload. R280
reproduces the Rust path with 732 inclusive `native_struct_fields`, 717 helper,
581 sweep, and 218 `mark_runtime_graph` frames; 206/223 unknown-binary frame
rows map to checked-CFG ranges. The C++ sample records one sampled
`ComponentJobPump::enumerate_combined_roots` frame, not an invocation count.
This is different stack visibility, not proof of collection frequency or
performance causality. No ledger point is added: the
sole ledger remains **28/29 (96.55%)**, with V3-05 **0/1**. See the [R275 acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-current-profile-arm64-20261130-r275/acquisition-plan.md)
and [result](evidence/runtime-backend-validation/vjblog-rust-cranelift-current-profile-arm64-20261130-r275/result.md),
the [R276 partial result](evidence/runtime-backend-validation/vjblog-rust-cranelift-lazy-jit-map-arm64-20261130-r276/result.md),
the [R277 preflight result](evidence/runtime-backend-validation/vjblog-rust-cranelift-lazy-jit-map-arm64-20261130-r277/result.md),
and the [R278 attribution result](evidence/runtime-backend-validation/vjblog-rust-cranelift-lazy-jit-map-arm64-20261130-r278/result.md),
[R279 C++ sample result](evidence/runtime-backend-validation/vjblog-cpp-cranelift-gc-path-arm64-20261130-r279/result.md),
[R280 Rust sample result](evidence/runtime-backend-validation/vjblog-rust-cranelift-gc-path-arm64-20261130-r280/result.md).

The collector method remains undecided. Mature tracing collectors make GC
frequency an explicit CPU/memory tradeoff based on live heap, roots, and
allocation rate; concurrent/incremental marking additionally requires barriers
that preserve reachability invariants. Therefore, do not copy Go/V8/G1 policy
or introduce generations into this owner-local handle arena. First quantify
actual Rust native-value sweep entries/time and C++ collection entries, trigger
reasons, and durations under the frozen workload. Then change only the owner
boundary implicated by those counts; run isolated correctness/root-liveness
checks and compare an uninstrumented ARM64 A/B against the frozen V3-05 bounds.
If the measured change does not meet the existing CPU/response gate without
violating throughput, startup, p95, RSS, or semantic constraints, revert that
candidate and test the next measured cause. References: [Go GC cost and pacing
model](https://go.dev/doc/gc-guide), [V8 concurrent marking and write-barrier
invariants](https://v8.dev/blog/concurrent-marking), and [G1 adaptive marking
threshold and root-scan model](https://docs.oracle.com/en/java/javase/27/gctuning/garbage-first-g1-garbage-collector.html).

R281 completed the fixed isolated ARM64 `public-read` workload: 65,536 warmup
and 65,536 measured responses, with all measured bodies/headers validated, the
R16 database identity unchanged, and graceful shutdown. The diagnostic build
recorded **58,731 allocation-budget-triggered sweeps**, **17,940,765,041 ns**
of budget-triggered sweep-path elapsed time. It did not count arena sweeps
invoked directly by runtime heap/task collection. R284 measures that second
entry class and all arena insertions by stored-value kind/owner. R281 recorded
13,638,082 root values and 34,052,395 walked tasks. Per-budget-triggered-sweep
means were 232.21 roots and 579.80 tasks. These counts quantify one Rust
owner-local sweep path; diagnostic timing is not performance evidence and does
not prove a beneficial collection-policy change. Its function-level counters
attribute 48,904 budget-triggered sweeps (83.27%) and 14,013,440,124 ns
(78.11%) to active `dispatch` tasks. R283 acquired the same fixed workload on
the current-source C++ component-runtime producer: 231/231 collections
completed, all 231 were heap triggered, and inclusive collection CPU totaled
393,797,245 ns. The C++ and Rust triggers and clocks differ, so their counts
and time cannot be divided into a performance ratio. R282's frozen producer
hard-capped traces at 16 MiB and 100,000 events; R283's current-source 256 MiB
producer captured complete GC priority records. The next root-cause
discriminator is Rust native-value allocation counts by stored-value kind and
owning operation, plus complete counts for both sweep entry classes. These
identify whether to fix a high-volume producer or the collector's budget
boundary. R284 measured 101,158,348 native-value insertions and 59,754 total
sweeps, including 1,278 direct runtime-GC collections. R285 added
insertion-origin attribution: of 53,242,923 runtime arrays, 51,149,838 were
inserted through `native-baseline-create-array` while `applyApiPolicies` was
active; append and nominal struct-array paths were much smaller. R286 separates
the array-creation callers: 51,847,533 runtime arrays entered through native
result encoding, including 51,149,838 while `applyApiPolicies` was active; the
native String-array helper accounted for 43,605. R287's caller census
identified repeated closure-capture encoding as the dominant allocation
boundary. R288's one-time capture ownership promotion reduced that origin from
51,160,004 to 391 array insertions and total native-value insertions by
86.8520% under the same fixed workload. The C++ R283 collection counters
remain internally reconciled; the C++ component closure path already owns its
capture snapshot, and no C++ defect is indicated. These acquisitions are
diagnostic, not performance acceptance. No ledger point is added: the sole ledger remains
**28/29 (96.55%)**, V3-05 **0/1**. See the [R281 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-gc-counts-arm64-20261130-r281/result.md)
and [acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-gc-counts-arm64-20261130-r281/acquisition-plan.md), [R283 result](evidence/runtime-backend-validation/vjblog-cpp-cranelift-gc-counts-arm64-20261130-r283/result.md), [R284 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-native-value-allocation-census-arm64-20261130-r284/result.md), [R285 result](evidence/runtime-backend-validation/vjblog-rust-array-insertion-origin-arm64-20261130-r285/result.md), and [R286 result](evidence/runtime-backend-validation/vjblog-rust-native-array-boundary-arm64-20261130-r286/result.md), [R287 result](evidence/runtime-backend-validation/vjblog-rust-native-array-encode-caller-arm64-20261130-r287/result.md), and [R288 result](evidence/runtime-backend-validation/vjblog-rust-native-closure-capture-cache-arm64-20261130-r288/result.md).

### V3-05 lazy Rust Cranelift string literal pool and ARM64 re-acquisition (R272–R273)

R270's current-source ARM64 diagnostic trace attributed 645,120 calls of the
native string-literal helper to `applyApiPolicies` over 8,192 measured
responses. C++ resolves immutable component literal IDs through an
execution-owner lazy pool; Rust instead wrote every literal byte to a fresh
Cranelift stack slot, passed a pointer/length helper ABI, decoded UTF-8, and
re-interned by content on each evaluation. Rust now indexes checked-program
string literals deterministically, emits the stable ID, lazily interns each
literal once per execution owner, and retains the resulting handle in native
GC roots. The data table and lookup are compiled only with the native-baseline
feature, leaving the interpreter's startup path unchanged. The C++ pool
already implements this owner/lifetime model correctly, so it was not changed.

The isolated `native_backend_passes_string_literals_to_host_calls` module
passed after the ABI and constant-lowering updates. R272's harness then failed
before producer startup because its copied script still expected the R271 Rust
binary hashes; the failed preflight is retained at
[R272](evidence/runtime-backend-validation/vjblog-rust-cpp-lazy-literal-pool-arm64-20261130-r272/)
and contains no timing sample. R273 froze the corrected binary identities and
completed all ten original V3-05 triplets. The paired median Rust/C++ ratios
and 95% intervals are:

| Metric | Rust interpreter | Rust Cranelift | Required 95% bound |
|---|---:|---:|---:|
| Validated throughput | 1.344742 [1.332347, 1.360564] | 0.225766 [0.222980, 0.226873] | Lower bound >= 1.00 |
| Application startup | 0.956019 [0.927969, 0.977988] | 1.610965 [1.590034, 1.623469] | Upper bound <= 1.00 |
| p95 response latency | 0.808967 [0.799364, 0.813936] | 4.583221 [4.450470, 4.625858] | Upper bound <= 1.00 |
| CPU per validated response | 1.449855 [1.436326, 1.459287] | 4.340073 [4.279961, 4.356754] | Upper bound <= 1.00 |
| Peak RSS | 0.422815 [0.420938, 0.443497] | 0.660000 [0.657346, 0.684387] | Upper bound <= 1.00 |

The interpreter fails only CPU/response; Cranelift passes only RSS. R273 is a
current-producer re-acquisition, not a causal comparison against R271, so the
ratio differences do not prove the literal change caused improvement. No V3-05
point is added: the sole ledger remains **28/29 (96.55%)**, with V3-05 **0/1**.
See [R273 acquisition evidence](evidence/runtime-backend-validation/vjblog-rust-cpp-lazy-literal-pool-arm64-20261130-r273/)
and its [result](evidence/runtime-backend-validation/vjblog-rust-cpp-lazy-literal-pool-arm64-20261130-r273/result.md).

### V3-05 async record projection across a dynamic owner call (R274)

The Rust native-baseline selector previously rejected an async record parameter
when its field projections used a typed frame and a multi-target call also
needed the original owner value. The dynamic-call lowering already excludes
multi-target declarations from the typed-frame parameter ABI; the missing
owner-handle propagation at each dispatch arm was the Rust boundary defect.
R274 preserves the original owner handle at those arms and keeps the caller's
frame address out of dynamic dispatch. The isolated selector and interpreter /
Cranelift differential modules pass. The audited C++ checked-frame and GC-root
ownership contracts showed no corresponding defect, so no C++ change was made.
See the [R274 result](evidence/runtime-backend-validation/native-async-record-dynamic-owner-frame-arm64-20261130-r274/result.md)
for exact commands, module isolation, source identities, and the correctness
scope. These are V3-05 correctness subchecks only; no performance measurement
was run and no ledger point is added. The sole ledger remains **28/29
(96.55%)**, with V3-05 **0/1**.

### V3-05 current-source ARM64 re-acquisition after record materialization change (R270–R271)

R270's field-site attribution found that `handle`'s field projection sites
were already inlined; the remaining individual-field helper calls came from
async record-parameter prologue materialization. Rust now routes that prologue
through the existing checked batch owner-record materializer instead of
emitting one helper ABI call per field. The diagnostic acquisition observed
301,264 individual-field calls in R270 run08; the final shared-helper R270
run10 reported 397,831 total individual-plus-batch checked-field ABI calls,
versus 489,554 in run08. These diagnostic counts measure helper-boundary calls,
not field work or elapsed performance, and the runs are not a causal performance
comparison. See [R270 acquisition evidence]
(evidence/runtime-backend-validation/vjblog-rust-cranelift-field-site-attribution-arm64-20261130-r270/).

R271 then re-acquired the unchanged V3-05 protocol with current-source,
no-diagnostics ARM64 Rust producers and the frozen C++ reference. All ten
triplets completed with the required response replay, unchanged database,
clean shutdown, target identity, and producer identity checks. The median
Rust/C++ ratios and paired-bootstrap 95% intervals are:

| Metric | Rust interpreter | Rust Cranelift | Required 95% bound |
|---|---:|---:|---:|
| Validated throughput | 1.343739 [1.324651, 1.358203] | 0.205207 [0.203119, 0.207556] | Lower bound >= 1.00 |
| Application startup | 0.908378 [0.903045, 0.920655] | 1.545168 [1.487600, 1.591176] | Upper bound <= 1.00 |
| p95 response latency | 0.819681 [0.807901, 0.824956] | 4.901631 [4.745733, 5.039612] | Upper bound <= 1.00 |
| CPU per validated response | 1.451990 [1.424824, 1.474783] | 4.659397 [4.634907, 4.726291] | Upper bound <= 1.00 |
| Peak RSS | 0.413861 [0.413473, 0.447843] | 0.648922 [0.644836, 0.655036] | Upper bound <= 1.00 |

The interpreter fails only CPU/response; Cranelift fails throughput, startup,
p95, and CPU/response. R271 therefore earns no V3-05 point. The sole ledger
remains **28/29 (96.55%)**, and V3-05 remains **0/1**. Raw reports, paired
ratios, exact identities, and commands are retained in the [R271 receipt]
(evidence/runtime-backend-validation/vjblog-rust-cpp-current-parity-arm64-20261130-r271/).

### V3-05 Rust/C++ comparison and strategy correction (R233–R234)

R233 is an incomplete acquisition, not a performance result. Its first triplet
ended because a scoped component-compilation worker blocked normal Cranelift
shutdown; the collector forced that process to exit. It produced no paired
ratios and no performance decision. The lifecycle was corrected before the
next acquisition. See the [R233 failure receipt]
(evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r233/result.md).

R234 completed all ten isolated ARM64 triplets. Both Rust producers passed the
response replay, unchanged-database, and clean-shutdown checks. The paired
candidate/C++ medians and 95% bootstrap intervals are:

| Metric | Rust interpreter / C++ | Rust Cranelift / C++ | Required bound |
|---|---:|---:|---:|
| Validated throughput | 1.4021 [1.3631, 1.4386] | 0.1495 [0.1475, 0.1588] | lower bound >= 1.00 |
| Startup | 0.8865 [0.8505, 0.9087] | 1.7553 [1.7370, 1.8473] | upper bound <= 1.00 |
| p95 latency | 0.7734 [0.5028, 0.8317] | 6.6872 [3.7967, 6.9091] | upper bound <= 1.00 |
| CPU per response | 1.3779 [1.3123, 1.4275] | 6.1073 [5.7234, 6.2299] | upper bound <= 1.00 |
| Peak RSS | 0.4233 [0.4229, 0.4283] | 0.6079 [0.6056, 0.6482] | upper bound <= 1.00 |

The interpreter fails CPU/response; Cranelift fails all five bounds. The
R234 shows both Rust candidates still miss parity, but it was not a
post-alignment experiment: Rust's worker only changes lifecycle state, while
C++ prepares and publishes a real component catalog in the background. Keep
R234 as current-producer evidence and do not attribute its result to full
strategy alignment. V3-05 remains **0/1**, and the sole ledger remains **28/29
(96.55%)**. No metric or point is inferred from R233. See the
[R234 result](evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r234/result.md),
[R234 correction](evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r234/amendment-01.md),
[frozen protocol](evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r234/acquisition-plan.md),
and [raw paired summary](evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r234/raw/summary.json).

### V3-05 array-iteration capability preflight (R235)

The reachable-code preflight now checks `ForEachArray` terminators with the
same array-type predicate used by Cranelift lowering. An unsupported or
non-array iterable is rejected before application effects rather than being
discovered only when its function body is lowered. The isolated regression
mutates a checked loop to an integer iterable after a host-effect call and
proves the host call count remains zero:

```sh
CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline --lib native_preflight_rejects_unsupported_array_iteration_before_execution
```

The test passed on native ARM64. R235 closes this one terminator capability
gap only. Reachable-code preflight is not yet complete, and Rust still prepares
its Cranelift catalog synchronously; this is not C++ strategy alignment and
does not authorize another performance comparison. Keep the sole ledger at
**28/29 (96.55%)**, with V3-05 **0/1**.

### V3-05 branch-condition pre-effect preflight (R236)

The reachable-code terminator preflight now checks the same `Bool` condition
contract used by Cranelift branch lowering. The isolated ARM64 regression
corrupts a checked branch condition to `Int` after compiling a program whose
entry first calls a host effect; native execution rejects the CFG with
`native branch condition must have Bool type`, and the host call count remains
zero. The module passed with:

```sh
CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline --lib native_preflight_rejects_invalid_branch_before_execution
```

R236 adds pre-effect coverage for this branch contract only. It does not
complete reachable-code preflight or align Rust's synchronous compilation
catalog preparation with the C++ background publication strategy. It adds no
ledger point: the sole ledger remains **28/29 (96.55%)**, and V3-05 remains
**0/1**.

### V3-05 compiler-owner strategy research and architecture decision (R237)

Primary-source research of Wasmtime, V8, and Cranelift supports separating
checked program preparation, background-safe compiler work, executable-code
publication, and runtime-owned mutable state. Wasmtime validates and creates a
module environment before compiling functions independently into inert
artifacts, then installs executable code into a retained compiled-module owner
([Wasmtime architecture](https://docs.wasmtime.dev/contributing-architecture.html)).
V8's background compiler avoids accessing mutable runtime-heap objects and
defers heap-dependent finalization; it also keeps inner-function compilation
lazy where that is appropriate ([V8 background compilation](https://v8.dev/blog/background-compilation),
[V8 WebAssembly pipeline](https://v8.dev/docs/wasm-compilation-pipeline)).
Cranelift's `JITModule` is `Send` but not `Sync`; function definition and
finalization mutate it, and returned entry pointers remain valid only while
the module's code memory remains alive ([Cranelift JITModule API](https://docs.rs/cranelift-jit/latest/cranelift_jit/struct.JITModule.html)).

The current VJ ownership boundary is the constraint to fix: `ModuleAnalysis`
owns a mutable `TypeStore`, then typed HIR and CFG borrow it; Rust
`run_application` synchronously constructs `NativeCompiledFunction`; and
`NativeCompilationOwner::schedule_component_baseline` currently launches a
thread that changes lifecycle state without preparing a compiler catalog.
By comparison, C++ `ComponentBaselineCode::compile(..., eager=false)` prepares
the retained catalog and per-function slots without emitting machine code;
the tier worker publishes that owner, and `ensure_compiled` emits a function
when first used.

The VJ adaptation is an immutable checked-compilation owner rather than a
copy of another engine's compiler:

1. After body checking completes, make the checked type graph and CFG metadata
   share an immutable `Arc` owner. Keep type interning mutable only during
   checking; do not deep-clone the type graph, forge `'static` references, or
   let the worker access interpreter, host, Task, closure, or GC state.
2. Complete reachable-callable and terminator preflight synchronously before
   any user-visible or host effect. The worker may prepare compiler metadata,
   but must not discover an unsupported reachable CFG after execution starts.
3. Start in the checked interpreter. At the existing promotion threshold,
   schedule one deduplicated component-catalog preparation on a worker that
   owns the immutable checked input. Publish the catalog only after preparation
   succeeds; interpreter execution remains the fallback while it is pending.
4. Keep one mutable `JITModule` owner. Compile each reached declaration lazily
   under that owner, finalize its definitions before publishing its entry, and
   retain the owner until no native activation, callback, or continuation can
   use its pointers. Worker retirement must settle before those inputs or code
   are reclaimed.
5. Independently verify pre-effect rejection, cold interpreter fallback,
   single catalog publication, per-function publication, async Task/capture/GC
   lifetime, and shutdown. Then reacquire the frozen ten-pair ARM64 comparison
   for interpreter and Cranelift across all five V3-05 metrics.

This is an architecture direction, not implemented strategy alignment or a
performance result. The specific implementation work is to change checked
type/CFG ownership so a worker can safely retain the immutable input without
copying it, then make the published native owner perform real catalog setup.
R237 adds no module or score; the sole ledger remains **28/29 (96.55%)** and
V3-05 remains **0/1**.

### V3-05 frozen implementation methodology and execution plan (R238)

R238 freezes the implementation approach before further source changes. The
objective is Rust/C++ strategy parity for the existing VJBlog service workload,
not a new backend, a benchmark-only path, or a revised acceptance target. The
current R234 result remains the pre-alignment baseline. The V3-05 gates and
ten-pair ARM64 protocol in R234 are unchanged: validated throughput lower
95% confidence bound at least 1.00; startup, p95 latency, CPU per response,
and peak RSS upper 95% confidence bounds at most 1.00, for **both** Rust
execution solutions against C++. Correctness replay, unchanged database, and
clean shutdown remain prerequisites.

#### Selected architecture

Use a checked-program-owned immutable compilation input and a real, retained
component compiler owner, matching the observable C++ tier lifecycle while
keeping Rust's checked CFG and Cranelift implementation. Freeze the type graph
only after body analysis finishes; the owner carries shared `Arc` ownership of
the frozen type graph and existing immutable CFG/catalog data. CFG execution
and compilation obtain short-lived borrowed views from that owner. Do not deep
clone the type graph, extend references beyond their owner, introduce unsafe
lifetimes, or expose interpreter/host/Task/closure/GC state to compilation
workers. Mutable type interning ends before publication; after that boundary,
all readers see the same immutable graph and type IDs.

Keep admission separate from code generation. Before application or host
effects, synchronously validate every reachable callable target and terminator
that can make the selected checked program unsupported. Represent the result
as immutable prepared metadata owned with the checked program. This preserves
fail-closed behavior and prevents a background worker from discovering a
semantic rejection after effects have begun. It does not eagerly emit native
machine code.

At the existing promotion threshold, schedule exactly one deduplicated worker
for the checked-program owner. The worker prepares the real declaration
catalog and Cranelift compilation context from immutable input; interpreter
execution continues while preparation is pending or has failed. One owner
serializes mutation of its `JITModule` because Cranelift marks it `Send` but
not `Sync`. A declaration becomes dispatchable only after its definition is
finalized. Retain the catalog/JIT owner until all activations, callbacks, and
continuations holding its entry pointers have ended; shutdown joins or settles
the worker before reclaiming either code memory or its checked input. A failed
worker publishes no partial catalog or function pointer and leaves the
validated interpreter path available.

This is the selected fit, rather than a wholesale Wasmtime or V8 port:
Wasmtime's separation of validation, parallel compilation artifacts, and
executable installation informs the ownership boundary; V8's rule that
background compilation must not access mutable runtime heap informs the worker
boundary; Cranelift's actual `JITModule` mutability and pointer-lifetime
contract determines serialization and retention. The C++ implementation is
the strategy comparator, while the checked-program contract remains the
correctness authority.

#### Fixed execution sequence and acceptance gates

| Step | Bounded change | Isolated acceptance before proceeding |
|---|---|---|
| 1. Freeze checked input | Move the completed type graph into shared immutable ownership; make CFG/catalog access retain that owner without deep-copying or unsafe lifetime extension. | Build the relevant Rust configurations; one isolated lifetime/identity module proves owner retention and stable `TypeId` lookup after the checking session returns. Existing interpreter differential modules remain unchanged. |
| 2. Freeze preflight | Separate reachable-callable/terminator admission from native compilation preparation and return immutable prepared facts. | Atomic invalid-callable and invalid-terminator modules each prove rejection before a host-effect counter changes; supported CFG still produces the same interpreter result. |
| 3. Publish a real catalog | Replace the state-only thread with one deduplicated worker that builds the retained component catalog from the immutable prepared input. | Atomic lifecycle module proves one job per owner, interpreter fallback while pending, one complete publication on success, and no partial publication on failure. |
| 4. Publish code safely | Serialize per-declaration mutation, finalize before dispatch publication, and retain the JIT owner across active Task/callback/continuation use. | Separate atomic modules prove first-use compilation, async continuation/callback validity, and clean shutdown with no stale entry pointer. |
| 5. Qualify performance | Make no further strategy changes during acquisition; run the frozen ten paired ARM64 triplets for C++, Rust interpreter, and Rust Cranelift. | Both Rust candidates pass all five R234 confidence-bound gates and all three correctness/shutdown prerequisites. Only then V3-05 changes from 0/1 to 1/1. |

If an isolated gate fails, stop at its owning boundary and use that module's
failure evidence to repair the root cause; do not run later gates or broaden
the denominator. If strategy alignment passes correctness but either Rust
candidate misses a frozen metric, preserve V3-05 at 0/1 and use one
module-isolated ARM64 trace to identify the dominant measured phase before
selecting a causal change. Do not repeat unchanged broad suites or tune from
noise. Reacquire all five metrics only after the selected causal change passes
its owning correctness modules. Intel remains limited to basic Docker
correctness and supplies no performance evidence.

R238 freezes the method and architecture. Its first implementation result is
recorded in R239; the architecture decision adds no score. The sole ledger
remains **28/29 (96.55%)**, and V3-05 remains **0/1**.

### V3-05 immutable checked type owner and detached CFG lifetime (R239)

The successful `CheckedProgram` now publishes its type graph as shared
immutable `Arc<TypeStore>` ownership. Module and body analysis retain the sole
mutable owner while interning and contextual typing are in progress; body
analysis requires unique Arc access. Typed CFG lowering then clones that same
Arc into `TypedCfgProgram`, whose immutable module, host, and source metadata
were already Arc-owned. The CFG no longer borrows the checking session, so a
future compiler worker can own the checked CFG without copying the type graph
or extending a reference lifetime. Portable CFG restoration follows the same
owner contract.

The isolated ARM64
`typed_cfg_retains_shared_type_owner_after_checked_session_drop` module passed.
It proves the checked program and CFG share the identical Arc, then drops both
the checked program and compilation session and verifies that the CFG still
resolves the same `TypeId` to `Int`. The native-baseline library check and
format check passed. No unsafe lifetime, deep type-graph copy, semantic
behavior change, or C++ change was introduced in this ownership slice.

This completes R238 step 1's owner-retention acceptance only. Synchronous
reachable-code preflight, real background catalog preparation, safe function
publication, async runtime lifetime, and the frozen performance gate remain
open. R239 adds no ledger row or score: the sole ledger remains **28/29
(96.55%)**, and V3-05 remains **0/1**. The ARM64 module command was:

```sh
CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline,execution-diagnostics --lib typed_cfg_retains_shared_type_owner_after_checked_session_drop
```

### V3-05 owned native preflight result (R240)

Native admission now returns an owned `NativePreparedProgram`: it retains an
`Arc<TypedCfgProgram>`, the entry identity, reachable declaration identities,
and immutable callable-target analysis. The preflight itself still runs
synchronously before the native entry can execute. Compilation reconstructs
short-lived function borrows from the retained checked CFG, so the prepared
result does not retain references into a checking session or a caller-owned
program. Existing direct-call and task-entry ABIs are unchanged.

The isolated ARM64
`native_preflight_rejects_invalid_branch_before_execution` and
`native_preflight_rejects_invalid_reachable_closure_identity_before_execution`
modules passed; both invalid programs are rejected before their counted host
effect occurs. The supported
`native_compound_integer_assignments_match_the_interpreter` differential also
passed. Native-baseline `cargo check`, `cargo fmt --check`, and
`git diff --check` passed. The checks use the target-specific ARM64 Cargo cache;
each module runs in its own test process.

This completes the owned-result implementation slice for R238 step 2, not the
entire admission proof: all remaining lowering-time rejection classes still
need classification and pre-effect coverage before background preparation can
be relied on. No worker, catalog publication, performance claim, ledger row,
or score is added. R240 adds no ledger row or score; the sole ledger remains
**28/29 (96.55%)**, and V3-05 remains **0/1**. The isolated module commands
were:

```sh
CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline,execution-diagnostics --lib native_preflight_rejects_invalid_branch_before_execution
CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline,execution-diagnostics --lib native_preflight_rejects_invalid_reachable_closure_identity_before_execution
CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline,execution-diagnostics --lib native_compound_integer_assignments_match_the_interpreter
```

### V3-05 real background catalog worker (R241)

Entry setup now completes and retains the owned native preflight before user or
host effects, but no longer builds the Cranelift catalog synchronously. After
the existing promotion threshold, one owner-deduplicated worker prepares the
real `NativeCompiledFunction` catalog from the owned checked CFG, frame
layouts, liveness, and callable facts. It publishes the complete compiler owner
under one state transition. Pending and failed states expose no function
pointer, so interpreter execution remains available. Session retirement marks
the owner unavailable and joins its worker before the session releases its
compiler state.

The isolated ARM64
`native_compilation_owner_publishes_complete_catalog_atomically` module passed.
It proves interpreter execution before scheduling, `None` dispatch while
pending, idempotent scheduling (one worker per owner), complete catalog
publication with no function pointer published prematurely, first-use entry
compilation, and a controlled failed-result transition that publishes no
catalog. The existing checked integer compiler, invalid-branch and invalid
closure preflight modules, async shared-cell regression, and VJBlog HTTP
callback regression also passed independently. The HTTP regression's
diagnostics recorded zero native task steps, so it proves the fallback route
path and does not qualify native callback execution. Native-baseline
`cargo check`, formatting, and `git diff --check` passed on ARM64.

R241 completes R238 step 3's catalog lifecycle slice, not safe native-code
publication or async runtime lifetime. First-use code publication is still
serialized by the owner lock but has not yet passed the separate R238 step 4
pointer-lifetime and callback acceptance. No performance comparison was run;
the frozen ARM64 gate remains after step 4. R241 adds no ledger row or score:
the sole ledger remains **28/29 (96.55%)**, and V3-05 remains **0/1**. The
atomic worker-module command was:

```sh
CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline,execution-diagnostics --lib native_compilation_owner_publishes_complete_catalog_atomically
```

### V3-05 compiler-owner architecture review (R242)

The implementation sequence was reviewed against primary-source designs from
V8, SpiderMonkey, Wasmtime, LLVM ORC, and the current C++ component owner. The
common boundary is explicit ownership transfer: background work consumes
owned or immutable compiler inputs; runtime-owned mutable state stays with its
execution context; generated code is not callable until a serialized
finalization/publication step makes both the entry and its code owner visible;
shutdown settles in-flight jobs before releasing their inputs or code.

The upstream mechanisms are not interchangeable. V8 prepares a compilation
job and its dependency information on the runtime thread, runs constrained
optimization in the background, then validates dependencies and installs code
on the owning thread ([V8 concurrent compilation job API](https://chromium.googlesource.com/v8/v8/+/216bcf9fb3cd1e24e06d594c5f6a2ebfdcf37d1c/src/compiler.h),
[background compilation design](https://chromium.googlesource.com/v8/v8/+show/d6a92ca4858786aef57a8cf49b359742ea1194aa/docs/compiler/concurrency-and-background-compilation.md)).
SpiderMonkey's ref-counted, realm-independent `Stencil` is an owned frontend
artifact that may be produced off-thread and later instantiated in a runtime
realm ([SpiderMonkey JSStencil API](https://raw.githubusercontent.com/mozilla-firefox/firefox/main/js/public/experimental/JSStencil.h)).
Wasmtime separates a shareable compilation `Engine` and compiled `Module` from
the short-lived, single-threaded `Store` that owns instances and host state
([Wasmtime architecture](https://docs.wasmtime.dev/contributing-architecture.html),
[Engine API](https://docs.wasmtime.dev/api/wasmtime/struct.Engine.html),
[Store API](https://docs.wasmtime.dev/api/wasmtime/struct.Store.html)).
LLVM ORC transfers a materialization unit's program representation into the
compiler call and resolves lookups only when definitions are safely
materialized; its dependency tracking prevents releasing code still needed by
other definitions ([ORCv2 design](https://llvm.org/docs/ORCv2.html)).

For this VJ path, the C++ `ComponentBaselineCode` is the direct lifecycle
comparator: it retains the immutable checked program, initializes a stable
per-function catalog in the background, serializes first-use function
compilation, installs each allocation before a release-store of its entry,
and retains the catalog for the checked generation. Rust must match those
observable lifecycle properties, not copy V8's heap broker, SpiderMonkey's
GC-specific stencil, Wasmtime's Wasm `Store`, or ORC's linker architecture.
The checked CFG and Rust runtime are the semantic and ownership authorities.

#### Frozen VJ ownership model

1. **Checked generation:** one immutable, reference-counted owner contains the
   checked CFG, frozen type graph, callable facts, and preflight result. Type
   interning ends before this owner is published. Compiler jobs retain this
   owner directly and carry stable declaration identities; they never borrow
   from a checking session or access interpreter, host, Task, closure, or GC
   state.
2. **Catalog worker:** the promotion threshold schedules at most one job for
   the generation. It builds the complete Cranelift catalog from the immutable
   input. `Pending`, `Ready`, `Failed`, and `Retired` are generation states;
   no partially prepared catalog or callable entry is observable. Runtime
   execution keeps using the interpreter while the catalog is pending or
   failed.
3. **First-use code installation:** one retained compiler owner exclusively
   serializes mutation of its `JITModule`. For a declaration, lowering,
   definition, relocation/finalization, and entry lookup complete before the
   dispatch record becomes visible. The entry and the code-memory owner form
   one lifetime unit: every execution state that can resume or invoke that
   entry retains that unit. Do not expose a bare address beyond the owning
   session/generation or rely on a caller to keep an unrelated map alive.
4. **Runtime and callbacks:** a runtime session owns mutable host bindings,
   task queues, activations, and callback delivery. Compilation workers do
   not invoke host callbacks. A callback enters the same session that owns
   its task state; async suspension/resumption retains the compiled-code
   lifetime unit until settlement or cancellation.
5. **Retirement:** closing a generation prevents new scheduling and
   publication, joins its compiler worker, settles or cancels its in-session
   tasks, and only then releases dispatch records and JIT code memory. A
   retired generation cannot publish or resume an entry.

This retains R238's selected C++-aligned strategy while making code-pointer
ownership an explicit invariant rather than an inference from the session
map. At R242, step 4 had not demonstrated native Task/callback execution or
the lifetime unit through resumption; the HTTP route test's native Task-step
count was zero. R243 adds the native callback route and host-event
suspend/resume evidence. R242 itself changed no source behavior and added no
acceptance point.

#### Implementation and acceptance order

| Order | Work | Required isolated evidence |
|---|---|---|
| A | Preserve pre-effect whole-reachable-program admission and immutable generation ownership. | Existing R239–R240 owner-retention, invalid-branch, invalid-closure, and supported-CFG modules remain the evidence. |
| B | Keep one generation-scoped catalog worker with all-or-nothing publication and interpreter fallback. | Existing R241 atomic catalog lifecycle module remains the evidence. |
| C | Make code entry publication retain its code-generation lifetime unit across a real native Task and host callback. | R243 passes on ARM64: the real route callback suspends on pending host Tasks (`native_task_suspensions=7`), both backends complete all 20 host Task events and match the response, and the owner remains live through callback completion. |
| D | Prove retirement with both pending and completed work. | Passed: R244 holds a successfully compiled catalog before publication, starts retirement, proves retirement waits for worker exit, then proves the retired owner did not publish and cannot dispatch. R243 proves completed callbacks/Tasks precede session retirement and stale dispatch is rejected after close. |
| E | Reacquire the frozen V3-05 performance protocol. | Only after A–D pass, run the existing ten paired ARM64 triplets and require both Rust solutions to meet all five frozen confidence-bound limits. |

Do not use sleeps or callback-count luck to make C deterministic. Use
test-owned synchronization points around catalog readiness or first-use
publication and a controlled host event for suspension, leaving production
scheduling and callback semantics unchanged. If inspection shows that the
current session already supplies the required lifetime unit, test that
ownership directly; otherwise change the owner representation before
accepting C. A failure is fixed in the owning publication or runtime-lifetime
boundary, then only its dependent atomic module and direct regression are
rerun.

R242 records architecture research and the revised implementation order only.
R243 completes the callback/suspended-Task portion of order C. R244 completes
the pending-publication portion of order D together with R243's completed-task
retirement checks. No denominator or score changes: the sole ledger remains
**28/29 (96.55%)**, and V3-05 remains **0/1**. Correctness orders A–D now pass;
the next step is the frozen ARM64 performance qualification.

### V3-05 real route callback with native Task ownership checks (R243)

The isolated `native_backend_serves_vjblog_posts_route_through_http_callback`
module now checks the real `/api/posts` route on both the interpreter and
Cranelift. It verifies matching HTTP 200 responses, the page-size-10 empty
result, the `nosniff` header, matching query traces, and the callback lifecycle.
The test host holds each database Task pending and resolves it only through
the next explicit host completion event. The native session asserts that
published Task entries have a live compilation owner, session close retires
that owner, and the retired owner refuses new dispatch.

On native ARM64, the isolated test passed in both the parent and fresh child
test processes. Each backend completed ten callbacks and twenty database Task
completion events. Cranelift diagnostics recorded nine Task creations, 26
native Task steps (10 initial and 16 resume steps), 17 advances, and seven
native Task suspensions. The response and query-trace contracts passed, and
the code owner remained live until session retirement. This completes R238
step 4's active callback/suspend-resume ownership subcase. The independent
pending-worker retirement subcase remains in step 4. No performance data was
collected and no ledger point was added. The sole ledger remains **28/29
(96.55%)**, with V3-05 **0/1**. See the [R243 module plan](evidence/runtime-backend-validation/native-task-callback-owner-arm64-20261129-r243/module-plan.md)
and [receipt](evidence/runtime-backend-validation/native-task-callback-owner-arm64-20261129-r243/receipt.json).

The ARM64 module command was:

```sh
CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline,execution-diagnostics --lib native_backend_serves_vjblog_posts_route_through_http_callback
```

### V3-05 catalog retirement before publication (R244)

The isolated
`native_compilation_owner_retirement_blocks_pending_publication` module uses a
test-owned condition-variable gate immediately before the catalog worker's
publication transition. The worker first compiles the real catalog
successfully, then waits at the gate. The test starts owner retirement and
observes the `Retired` lifecycle before releasing the worker; retirement must
still be waiting because it joins the worker. Once released, the worker's
publication compare-exchange cannot transition `Retired` to `Published`.
The module then verifies that no dispatch is available and the owner state is
not `Ready`. The gate exists only under `cfg(test)` and does not change
production scheduling.

The ARM64 module passed in the parent and its isolated child process. It proves
pending-publication shutdown ordering directly, rather than inferring it from
the worker counter or a timing delay. Together with R243's completed
Task/callback retirement case, this completes R238 order D. It adds no ledger
point; the sole ledger remains **28/29 (96.55%)**, with V3-05 **0/1**. No
performance data was collected in this correctness module. See the [R244
module plan](evidence/runtime-backend-validation/native-catalog-retirement-arm64-20261129-r244/module-plan.md)
and [receipt](evidence/runtime-backend-validation/native-catalog-retirement-arm64-20261129-r244/receipt.json).

The exact ARM64 module command was:

```sh
CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline,execution-diagnostics --lib native_compilation_owner_retirement_blocks_pending_publication
```

### V3-05 performance architecture and causal-method freeze (R245)

R245 freezes the method and target architecture before the next production-code
change. It does not add an acceptance module, change the V3-05 denominator, or
revise its performance limits. R238's checked-generation, compiler-owner,
publication, callback-lifetime, and retirement decisions remain valid; R239–R244
have passed their isolated gates. Those decisions solve safe ownership and cold
preparation, but do not by themselves explain or close the measured steady-state
CPU and latency gap. Do not treat completion of R238 orders A–D as performance
strategy alignment.

#### Evidence-bounded root cause

R234 is a pre-alignment comparison, not a current-source result. It recorded
Rust interpreter CPU/response at 1.3779 [1.3123, 1.4275] times C++, and Rust
Cranelift at 6.1073 [5.7234, 6.2299] times C++; Cranelift throughput was
0.1495 [0.1475, 0.1588] times C++. The source manifest differs from the current
worktree, so these values quantify the historical gap only. They must not be
used as the current baseline or credited to R239–R244. R246 rebuilt and pinned
all three producers from the current worktree and completed the frozen ten-pair
ARM64 protocol; its numbers below supersede R234 for current-source comparison.

The strongest root-cause evidence is the execution path, not the catalog worker:

* R70 attributes 7.700 s of 7.710 s inclusive native task-step time to generated
  Cranelift entry invocations (99.863%); adapter work outside those entries is
  about 81 ns per request. Host bodies and native-value sweeps are nested within
  generated invocation time and cannot be added to it.
* R73 rejected runnable-child queue reordering: the paired CPU/response ratio
  regressed to 1.0177 [1.0045, 1.0191], and source tracing showed that the
  change did not remove generated-entry re-entry. Its evidence attributes the
  structural difference to C++ admitting eligible awaited calls into an
  existing component frame while Rust creates and advances a separate child
  Task/native activation.
* Current Rust source represents native outcomes as `Returned`, `Pending`,
  `Activation`, and `CallActivation`, and executes them through
  `execute_task_step`/`advance_native_task`. C++ runs a compiled function through
  `ComponentBaselineCode::run` inside its existing component-frame scheduler.
  This is a concrete, source-localized candidate cause; current-source dynamic
  counts must confirm it before code is changed.

The evidence does not show that Cranelift machine-code generation itself is
the root, nor that every async call can be fused. The selected hypothesis is
the per-call activation/continuation protocol on eligible awaited native calls.
Treat it as falsifiable: if current-source counters show that those calls do not
account for a material share of native entry transitions or time, do not
implement fusion; return to the measured owning path. Amdahl's-law lower bounds
from R234 are historical prioritization only: interpreter CPU/response would
need about 27.5% less Rust CPU to reach parity, while Cranelift would need about
83.6% less CPU and 6.69x its measured throughput. These calculations motivate a
structural hypothesis rather than another isolated helper tweak; they are not
current acceptance data.

#### Selected execution architecture

Keep Cranelift as the native code generator and retain the R238 immutable
checked-generation and code-owner model. Rebuild the Rust native execution
protocol around a generation-owned native call/continuation stack, rather than
extending the current one-Task/one-activation-per-async-call protocol:

1. **Checked generation:** retain one immutable `Arc<TypedCfgProgram>` with
   admission facts and stable declaration identities. Whole-reachable-program
   validation still completes before user or host effects. The compiler may
   retain this data, but never mutable interpreter, host, Task, closure, or GC
   state.
2. **Compiled generation:** one owner serializes `JITModule` mutation and owns
   all finalized code, per-declaration publication state, and code-pointer
   lifetime. The existing background worker prepares immutable compiler
   metadata; it does not touch runtime state. A function is callable only after
   finalization and atomic publication. Existing owner retirement behavior is
   preserved.
3. **Execution session:** each request/session exclusively owns mutable host
   bindings, heap and GC roots, callback delivery, cancellation, and externally
   observable Task identities. It retains the compiled-generation owner while
   any native frame or continuation can resume into its code.
4. **Native call/continuation stack:** lower statically proven, directly
   awaited native calls into the parent's compiled activation/frame stack.
   Continue through completed internal calls without allocating and scheduling
   a separate child Task or returning to the outer Rust scheduler at each call.
   Suspend only when the awaited operation is genuinely pending outside the
   native call chain (for example, a host completion); resume from an owned
   typed continuation frame. Preserve ordinary Task creation when Task identity
   escapes, the target is dynamic, or existing semantics require independent
   scheduling. Do not fuse an edge whose observable behavior is unproven.
5. **Runtime helpers:** generated code uses the narrow existing checked runtime
   ABI for host effects, heap access, and GC safepoints. Root slots and
   cancellation/defer state remain owned by the session's continuation stack;
   do not bypass these semantics for a benchmark path.

This is a VJ-specific adaptation, not a port of Wasmtime, V8, or LLVM ORC.
Wasmtime's immutable compiled `Module` versus isolated mutable `Store`, V8's
rule against background access to mutable runtime-heap objects, and ORC's
materialization/lifetime tracking support the ownership seams. Cranelift's
`JITModule` API requires mutable definition/finalization and states that code
pointers remain valid only while their module-owned memory lives. Those sources
support the safety model, not the performance hypothesis. The C++ component
engine supplies the observable call/continuation behavior to match; its machine
code emitter is not copied wholesale, and C++ is modified only if a concrete
contract defect is found.

#### Fixed method and implementation order

| Phase | Work | Exit condition before the next phase |
|---|---|---|
| 0. Design freeze | Preserve R238–R244 ownership decisions; adopt the falsifiable awaited-call hypothesis and the architecture above. | This R245 record is the controlling design. No source edit is made to improve performance before the next two evidence gates. |
| 1. Current-source baseline | Rebuild C++, Rust interpreter, and Rust Cranelift from one frozen source state on native ARM64. Record source manifests, target/configuration identities, executable identities, and exact commands. Run the already-frozen ten paired triplets; do not alter workload, metrics, resampling, or parity limits. | A complete current-source baseline with response replay, database immutability, clean shutdown, and all five metrics. If acquisition is invalid, repair only its acquisition cause and retain the failed evidence. |
| 2. Causal confirmation | In a separate fresh-process diagnostic module using the same route mix and correctness checks, record per completed response: native entry invocations, child Task creations, activation/call transitions, true external pending suspensions/resumes, and time by these transitions. Correlate the counts with the C++ component-frame path. Keep diagnostic binaries and evidence separate from the baseline. | The awaited-call/activation path must account for a measured opportunity large enough to address the failed current-source CPU and latency bounds. If not, stop this design branch and identify the actual dominant measured phase. |
| 3. Minimal structural refactor | Implement the native call/continuation stack for only the proven statically awaited edges. Do not combine it with helper, allocator, GC, array, or codegen tuning. | Independent ARM64 modules prove same-CFG values and effect order, awaited completion, true host suspension/resume, escaping Task identity fallback, cancellation/defer cleanup, closure roots, GC during suspension, reentrancy, and generation retirement. Each module owns its process, mutable state, temp/output/evidence, and cache identity. |
| 4. Causal screen | Compare exact parent and candidate producers on the same ARM64 service input with paired processes. Use the already-defined throughput, startup, p95, CPU/response, and RSS formulas; label the screen diagnostic only and retain every run. | Continue only if correctness passes and the predicted transition count falls while the CPU/response direction improves without a clear p95/RSS regression. A neutral or contrary result rejects this intervention; do not repeat the same hypothesis. |
| 5. V3-05 acceptance | Freeze the selected producer and run the existing formal ten-pair protocol unchanged. | Both Rust interpreter and Rust Cranelift must pass all five existing 95% confidence-bound limits against C++, plus response replay, unchanged database, and clean shutdown. Only then update the one canonical ledger from 28/29 to 29/29. |

All tests and diagnostics remain atomic modules with independent processes,
mutable state, environment, scratch/output/evidence roots, and target-specific
cache identities. Performance collection is ARM64 native only; x86 is limited
to Docker basic correctness and is not used here. A candidate that fails its
own correctness or predicts the wrong causal signature is reverted at its
owning Rust execution seam. A candidate that is correct but misses the formal
parity bounds remains unaccepted; continue from a newly measured dominant cause
without changing the frozen acceptance target. Do not increase the ledger
denominator for diagnostic work.

R245 froze design and methodology only; it changed no runtime source and added
no ledger point. Phase 1 is complete in R246. The new baseline confirms a
material current-source gap but does not establish its cause: the interpreter
misses CPU/response parity, while Cranelift misses throughput, startup, p95,
and CPU/response; both pass the RSS bound. V3-05 remains **0/1**, and the sole
ledger remains **28/29 (96.55%)**. Phase 2 must now test the causal hypothesis
with isolated runtime counters before implementation.

R246's producer identities, raw per-process reports, ten-pair ratios, and
confidence intervals are recorded in the [R246 acquisition plan]
(evidence/runtime-backend-validation/vjblog-rust-cpp-current-source-arm64-20261129-r246/acquisition-plan.md).
R234 remains historical and its Rust producer hashes are not used for the new
baseline. The next authorized work is Phase 2: collect and analyze only the
transition/time counters needed to confirm or reject the awaited-call
activation hypothesis; no production refactor starts before that result.

### V3-05 current-source Rust/C++ ARM64 baseline (R246)

R246 rebuilt and hash-pinned C++, Rust interpreter, and Rust Cranelift from the
same current worktree, then completed all ten frozen ARM64 triplets. All 30
producer processes exited normally without timeout, replay-validated 4,096
measured responses apiece, preserved their database row counts across shutdown,
and archived a readback-verified database matching the immutable seed hash.
The exact binaries, environment, source manifest, reports, and raw paired
statistics are retained in the [R246 evidence directory]
(evidence/runtime-backend-validation/vjblog-rust-cpp-current-source-arm64-20261129-r246/).

| Metric | Rust interpreter / C++ | Rust Cranelift / C++ | Required 95% bound |
|---|---:|---:|---:|
| Validated throughput | 1.4205 [1.3759, 1.4469] | 0.1498 [0.1443, 0.1548] | lower bound >= 1.00 |
| Startup | 0.8624 [0.8437, 0.8948] | 1.4687 [1.4069, 1.5001] | upper bound <= 1.00 |
| p95 latency | 0.7832 [0.7202, 0.7981] | 6.7187 [6.3487, 7.0706] | upper bound <= 1.00 |
| CPU per response | 1.4046 [1.3039, 1.4686] | 6.1640 [5.7738, 6.3177] | upper bound <= 1.00 |
| Peak RSS | 0.4260 [0.4235, 0.4272] | 0.6272 [0.6214, 0.6322] | upper bound <= 1.00 |

The interpreter passes four bounds and fails CPU/response. Cranelift passes only
RSS and fails the other four. These ratios establish the current-source
performance gap, not its cause. R246 adds no acceptance module or point: the
sole ledger remains **28/29 (96.55%)**, and V3-05 remains **0/1**. R247's first
triplet is retained but invalid for causal attribution: the C++ runner rejected
the sampling setting before launch, and the Rust collector looked for diagnostic
logs at a fixed path instead of the reported random work root. The Rust services
themselves completed the correctness workload and emitted diagnostics. The
corrected [R248 causal diagnostic]
(evidence/runtime-backend-validation/vjblog-rust-execution-causal-arm64-20261129-r248/acquisition-plan.md)
preserves the frozen workload and stop rule while fixing those two runner
boundaries. The combined [R248/R249 screen]
(evidence/runtime-backend-validation/vjblog-rust-execution-causal-arm64-20261129-r249/acquisition/combined-diagnostic-summary.json)
measures interpreter child setup at 1,995–2,129 ns/completion against an
18,052 ns half-gap line, and Cranelift deferred child creation at
4,940–5,028 ns/completion against a 231,109 ns line. Neither boundary reaches
the predeclared causal-selection line in any of three triplets, so direct-
await Task/frame fusion is rejected as the primary performance fix. R249 also
shows that 99.76% of Cranelift task-step wall time is inside generated-entry
invocation, but this is nested wall time and cannot identify CPU ownership.
Therefore no production runtime architecture change is selected from R248/R249.

R250 froze the architecture-selection method: profile the exact unpadded R246
producers on the same ARM64 service workload, attribute exclusive running CPU
samples to generated VJ code, runtime helpers, host/database work, and
system/runtime owners, then compare normalized owner cost per validated
response. Its fixed four-second cap passed C++ (56.97% coverage) and Rust
interpreter (64.37%) but failed Cranelift (12.82% of a 36.063-second measured
phase), so no three-triplet architecture selection can be made. The failure is
retained at
[R250](evidence/runtime-backend-validation/vjblog-rust-execution-cpu-ownership-arm64-20261129-r250/result.md).

R251 keeps the same frozen owner map, CPU-gap half-lines, workload and semantic
boundaries. It fixes only the capture-duration defect, setting per-producer
caps to 75% of the R250 pilot phase duration (7 seconds C++, 6 seconds
interpreter, 28 seconds Cranelift), rounded upward. Passing C++ and interpreter
triplet-1 profiles are reused; the failed Cranelift profile is preserved and
replaced only by a new isolated capture. R251's pre-acquisition protocol is at
[the R251 plan](evidence/runtime-backend-validation/vjblog-rust-execution-cpu-ownership-arm64-20261129-r251/acquisition-plan.md).
Only a repeated, mapped owner that clears the half-gap line can select the next
design boundary; causal performance proof still requires the unchanged
ten-triplet V3-05 gate. The diagnostic changes neither V3-05 nor the sole
ledger.

### V3-05 NativeValueStore collection architecture (R252)

R251 identifies hash-table insertion and SipHash under the native-value store's
per-collection `HashSet<u64>` as a repeated exclusive Cranelift CPU owner. The
candidate is limited to that owner: reuse the store's generational slot index
for a parallel per-slot `u32` collection epoch table and a store-owned reusable
`Vec<u32>` of pending slot indices. Normalize and validate each root/edge through the
existing handle boundary, mark a slot before following its child edges, and
release nothing until the entire reachable graph validates. This removes the
hash set without changing handle encoding, safepoint publication, collector
cadence, TaskArena/ManagedHeap marks, resource accounting, or other runtime
owners. The mark table stays length-aligned with the slot vector and epoch wrap
clears the table before reusing epoch 1. The full rationale,
invariants, and fixed order of work are in the
[R252 architecture and acceptance plan](evidence/runtime-backend-validation/vjblog-native-value-slot-marking-arm64-20261129-r252/architecture-plan.md).

R252 was diagnostic/candidate work and added no module or point. Before its
production edit, the complete current worktree was built and the pre-change
producer identities were frozen. The three paired ARM64 sets then
measure that binary beside the one-change candidate under the fixed R201
protocol and independent process roots. The candidate is rejected unless CPU/response
median is at most 0.95 with paired 95% upper bound below 1.00, throughput
median is at least 0.95, and startup, p95, and peak RSS upper bounds are each
at most 1.05. Only a screen pass permits the unchanged formal ten-triplet
V3-05 gate. V3-05 remains **0/1** and the sole ledger remains **28/29
(96.55%)** until both Rust producers meet every formal bound.

R252 completed the required isolated checks and all three causal pairs. The
candidate replaced the native-value sweep's per-collection `HashSet<u64>` with
the planned generation-validated slot-index epoch table and reusable worklist.
Eight independent native-value correctness modules passed, including epoch
wrap, native-array child tracing, native-struct child retention, duplicate
roots after slot reuse, nullable sentinels, invalid-root recovery, interned
literal retention, and resource-budget release. The diagnostics-enabled ARM64
library check also passed.

| Causal metric, candidate / pre-change Cranelift | Median ratio [paired 95% interval] | Frozen R252 retention rule | Result |
|---|---:|---:|---|
| CPU per response | 0.7413 [0.7305, 0.7417] | median <= 0.95; upper < 1.00 | Pass |
| Validated throughput | 1.3696 [1.3615, 1.3745] | median >= 0.95 | Pass |
| Startup | 0.9962 [0.9727, 1.0289] | upper <= 1.05 | Pass |
| p95 latency | 0.7594 [0.6948, 0.7914] | upper <= 1.05 | Pass |
| Peak RSS | 1.0176 [0.9488, 1.0278] | upper <= 1.05 | Pass |

All 12 producer runs passed response replay, database immutability, clean
shutdown, and metric validation. The 138,923,555-byte archive is below the
536,870,912-byte acquisition budget. The causal screen therefore retains this
candidate for the formal gate; it does not change the sole score of **28/29
(96.55%)** or V3-05 **0/1**.

The three-pair candidate/C++ figures remain diagnostic context, not formal
acceptance: Cranelift throughput is 0.2968 [0.2958, 0.2968], startup 1.5731
[1.5727, 1.6397], p95 2.9684 [2.8494, 3.1101], CPU/response 4.7876 [4.7545,
4.8097], and peak RSS 0.6069 [0.6051, 0.6078]. Thus this root-cause change
materially reduces Cranelift CPU per response while substantial Rust/C++ parity
gaps remain. The unchanged formal ten-pair V3-05 gate is the next acceptance
step. The frozen method, producer identities, individual run evidence, and
results are in the [R252 acquisition](evidence/runtime-backend-validation/vjblog-native-value-slot-marking-arm64-20261129-r252/result.md).

Primary references: [Wasmtime architecture](https://docs.wasmtime.dev/contributing-architecture.html),
[V8 background compilation](https://v8.dev/blog/background-compilation),
[LLVM ORC design](https://llvm.org/docs/ORCv2.html), and
[Cranelift `JITModule`](https://docs.rs/cranelift-jit/latest/cranelift_jit/struct.JITModule.html).

### Frozen acceptance-module register

`1 → 1` means accepted; `0 → 1` means not yet accepted. “Evidence” points to
the detailed receipt in this plan or its module-owned evidence directory.
Passing a row proves only its named workload and contract.

| ID | Atomic module and acceptance boundary | Current → target | Status / evidence |
|---|---|---:|---|
| V0-01 | Same checked scalar CFG returns `42` in interpreter and Cranelift; native code-generation smoke succeeds. | 1 → 1 | Accepted; [V0 acquisition](#first-acquisition-v0-arm64-correctness-smoke). |
| V1-01 | Whole-program admission and scalar checked-CFG result. | 1 → 1 | Accepted; [V1 first differential cell](#v1-first-differential-cell-same-typed-cfg). |
| V1-02 | Branches, direct/indirect calls, function values, recursion error, and activation cleanup. | 1 → 1 | Accepted; [coverage inventory](#existing-test-inventory). |
| V1-03 | Selected bounded array and nominal-struct construction, indexing, and field reads. | 1 → 1 | Accepted; [coverage inventory](#existing-test-inventory). |
| V1-04 | Direct mutable-local integer compound operators and float `+`, `-`, `*`, `/`, prefix, and postfix updates. | 1 → 1 | Accepted; [assignment and update follow-ups](#follow-up-rust-integer-compound-assignment). |
| V1-05 | One-level `[int]` element and nominal integer-field assignment/update, including nongeneric and closed-generic direct-field cases and the recorded array copy-on-write case. | 1 → 1 | Accepted; [projected update follow-ups](#follow-up-rust-array-element-incrementdecrement), including [generic struct identity](#follow-up-rust-generic-struct-field-identity). |
| V1-06 | Recursive nested array/struct Places preserve checked types, update ordering, and copy-on-write ownership. | 1 → 1 | Accepted; [Rust nested Place differential](#v1-sixty-second-verification-cell-rust-recursive-nested-place-differential), with the [shared-cell captured struct-field follow-up](#follow-up-rust-shared-cell-captured-struct-field-assignment). |
| V1-07 | Selected String/Bytes host values, ordering, UTF-8 replacement, and HTTP text-decoding contracts. | 1 → 1 | Accepted for the enumerated cases; [UTF-8 replacement contract](#c-and-rust-utf-8-replacement-decoding-contract). |
| V1-08 | Selected function-value, closure-capture, dynamic-callable, mutable function-array, and native-root retention cases. | 1 → 1 | Accepted for the enumerated cases; [closure follow-ups](#rust-cranelift-closure-valued-function-captures), including [direct assignment](evidence/runtime-backend-validation/rust-function-array-assignment-arm64-20261126-r1/) and [nested replacement](evidence/runtime-backend-validation/rust-nested-function-array-replacement-arm64-20261126-r1/). |
| V1-09 | Native Task result ABI for the selected scalar, aggregate, nullable, and enum results. | 1 → 1 | Accepted for the registered result shapes; [Task ABI modules](#native-taskvoid-local-and-await-contract). |
| V1-10 | Same-CFG async suspension/resumption and task outcome propagation. | 1 → 1 | Accepted for the registered cases; [async task outcomes](#v1-sixth-differential-cell-async-task-outcomes). |
| V1-11 | Cancellation during suspension, error propagation, and same-session recovery. | 1 → 1 | Accepted for the registered cases; [cancellation modules](#v1-seventh-differential-cell-cancellation-during-async-suspension). |
| V1-12 | Selected native heap reclamation, safepoint root retention, and captured-value lifetime. | 1 → 1 | Accepted for the registered cases; [native heap collection](#v1-rust-cranelift-runtime-heap-collection-at-native-allocation-safepoints). |
| V1-13 | Production Rust SQLite query/batch and nullable result contracts on both Rust execution backends. | 1 → 1 | Accepted for selected workloads; [SQLite batch modules](#v1-fiftieth-verification-cell-sqlite-batch-cancellation-parity). |
| V1-14 | Real router compilation/dispatch and selected HTTP callback delivery. | 1 → 1 | Accepted for the registered routes; [router callback modules](#current-source-public-http-router-callback-retest). |
| V1-15 | Selected HTTP wire, live listener, socket, and graceful-shutdown contracts. | 1 → 1 | Accepted for the recorded cases; [HTTP listener modules](#rust-http-listener-request-and-callback-response-path). |
| V1-16 | Selected real VJBlog service routes produce the registered response contracts on interpreter and Cranelift. | 1 → 1 | Accepted for the listed routes only; [VJBlog service modules](#v1-vjblog-public-post-list-pagination-on-interpreter-and-cranelift). |
| V1-17 | Selected ordinary CLI/filesystem automation workload produces identical exit and persisted-file results. | 1 → 1 | Accepted; [binary filesystem differential](#v1-forty-seventh-verification-cell-binary-filesystem-interpretercranelift-differential). |
| V1-18 | Every in-scope test module runs in a separate process with isolated mutable state, environment, paths, caches, and evidence; failures do not suppress sibling results. | 1 → 1 | Accepted; [V1-18 isolation audit](#v1-eighteenth-module-runtime-backend-test-isolation-audit). |
| V1-19 | Selected C++/Rust shared semantic, HTTP, database, and runtime-boundary contracts match their recorded oracle. | 1 → 1 | Accepted; supported `[int]` payload inference passes in C++ and Rust, and `[object]` is explicitly rejected at the C++ checked-type boundary. See [the runtime contract record](#follow-up-async-lambda-shared-cell-capture-across-await) and [generic enum inference](#v1-19-follow-up-generic-enum-payload-inference-boundary). |
| V1-20 | A non-void language `throw` lowers to a failure terminator; interpreter and Cranelift report the same language failure, stop before following statements, and remain reusable after the failed entry. | 1 → 1 | Accepted; [Rust language-throw module](#v1-20-rust-language-throw-failure-propagation). |
| V1-21 | Rust implements lexical `defer` for LIFO block exit, return-value preservation, loop break/continue, and async-task cancellation before task settlement; interpreter and Cranelift agree on one checked CFG. | 1 → 1 | Accepted; synchronous cleanup and isolated async cancellation subcases pass. See [V1-21 Rust lexical defer cleanup](#v1-21-rust-lexical-defer-cleanup) and the [cancellation acquisition contract](evidence/runtime-backend-validation/rust-defer-cancellation-arm64-20261126-r1/acquisition-plan.md). |
| V1-22 | Rust exposes the C++ checked-component `std.gc` source contract: all 21 assigned metric IDs return `0`, unknown IDs return `-1`, and `exportReport()` returns the exact `vj.gc.diagnostic.v1` JSON schema; independently audit that every named `intrinsic.*` import across the standard library has a Rust host registration. | 1 → 1 | Accepted; interpreter and Cranelift behavior tests pass in isolated processes, as does the isolated 18-module/103-symbol registry audit; [frozen module contract and evidence](evidence/runtime-backend-validation/rust-std-gc-host-contract-arm64-20261126-r1/acquisition-plan.md). |
| V2-01 | Written backend-owner decision based on V1 correctness, coverage, complexity, target support, and real workload evidence. | 1 → 1 | Accepted as a bounded Rust-engine decision; see [V2 backend-owner decision](#v2-backend-owner-decision-record-2026-11-26). |
| V3-01 | Freeze workload, producer, target, comparison, metrics, numerical thresholds, sample/CI rule, and stop condition before measurement. | 1 → 1 | Accepted before acquisition; [frozen ARM64 VJBlog interpreter/native protocol](evidence/runtime-backend-validation/vjblog-rust-backend-pair-arm64-20261126-r1/acquisition-plan.md). |
| V3-02 | Acquire paired native ARM64 measurements for the frozen workload and preserve raw evidence. | 1 → 1 | Accepted; 10/10 pairs passed all response and cleanup gates (40,960 validated requests per backend). [r16 raw evidence](evidence/runtime-backend-validation/vjblog-rust-backend-pair-arm64-20261126-r16/). |
| V3-03 | Apply the frozen rule to the results and record pass, no-change, or stop decision. | 1 → 1 | Accepted with `regression`: throughput ratio 0.035785 (95% CI 0.035103–0.036138), p95 ratio 23.874 (23.710–24.659), peak RSS ratio 2.617 (2.607–2.625). Do not claim Cranelift acceleration for this workload; [r16 summary](evidence/runtime-backend-validation/vjblog-rust-backend-pair-arm64-20261126-r16/raw/summary.json). |
| V3-04 | Freeze a native ARM64 real-service protocol comparing C++ component runtime with both Rust interpreter and Cranelift, including correctness, isolation, five numerical metrics, paired confidence rules, and stop condition. | 1 → 1 | Frozen before measurement; parity-decision, deterministic-bootstrap, and producer-output checks pass 3/3; r1/r2 stopped in preflight without application samples; [current Rust/C++ parity acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261126-r3/acquisition-plan.md). |
| V3-05 | Both Rust execution solutions meet or exceed C++ on validated throughput, startup, p95 latency, server CPU per response, and peak RSS under the frozen V3-04 workload. | 1 → 1 | [R432 frozen comparison](evidence/runtime-backend-validation/vjblog-rust-cpp-final-triplets-arm64-20261201-r432/acquisition/summary.json) passed all five gates for both Rust producers. |

### V3-05 diagnostic follow-up (R74)

R74 isolated Rust native-task creation on the ARM64 public-read workload.
At the 10,000-completion diagnostic snapshot, Cranelift recorded 96,703 native
task steps (9.6703/response), 50,037 suspensions (5.0037/response), and 46,699
task creations (4.6699/response). The successful response replay, database
immutability, and graceful shutdown all passed. Task creation consumed
13.46 ms of 617.11 ms inclusive native-code invocation time (2.18%); eliminating
that entire boundary could improve that interval by at most 2.23%. R71's C++
fused-entry count was 4.6688 per configured response pass, but the counters and
capture windows are not semantically identical. The evidence rejects excess
Rust task-creation count/time as the main explanation and, with R73's rejected
queue-inlining screen, narrows the main contradiction to per-response work
inside generated-code invocation: checked-CFG operations and runtime helpers.
The specific expensive operation remains unproven. Next, attribute that work
against the same real response paths before selecting a causal change. R74 is
diagnostic only: no V3-05 point and no denominator change. See [R74 result](evidence/runtime-backend-validation/vjblog-rust-native-task-create-boundary-arm64-20261127-r74/result.md)
and [acquisition contract](evidence/runtime-backend-validation/vjblog-rust-native-task-create-boundary-arm64-20261127-r74/acquisition-plan.md).

### V3-05 diagnostic follow-up (R75)

R75 mapped R74's dominant native task-time identities to source functions and
reproduced them in two isolated 10,000-completion ARM64 runs. `handlePosts`
consumed 24.47%/24.66%, `applyApiPolicies` 22.84%/23.03%, `healthResponse`
17.72%/17.79%, and `dispatch` 16.61%/16.33% of native task-step time. The same
four functions account for 81.64% in both runs. C++ R71 confirms the corresponding
named route targets, but its direct-call-helper counters are not equivalent to
Rust per-function task-step elapsed time. These results locate the cost on the
async request chain, but do not yet identify the expensive CFG operation/helper.
Task creation remains about 2.2% of native invocation time; queue inlining was
already rejected by R73. Next attribute operation and helper work inside these
four functions before selecting a causal code change. R75 is diagnostic only;
V3-05 remains 0/1, with no denominator change. See [R75 result](evidence/runtime-backend-validation/vjblog-rust-native-task-function-source-attribution-arm64-20261127-r75/result.md)
and [acquisition contract](evidence/runtime-backend-validation/vjblog-rust-native-task-function-source-attribution-arm64-20261127-r75/acquisition-plan.md).

### V3-05 diagnostic follow-up (R76)

R76 attributed host/adapter and native-value sweep costs to the active Rust
native-task function in an isolated ARM64 workload snapshot. At 10,000 completed
callbacks, task-step time was 639.63 ms and generated-code invocation time was
639.02 ms. Across the process, host bodies accounted for 89.17 ms (13.94%),
native host decode/encode for 16.74 ms (2.62%), and native value sweeps for
61.65 ms (9.64%). Task creation was 13.88 ms (2.17% of native invocation) and
overlaps that interval. In the four R75 hot functions, these boundaries leave
substantial time unaccounted, including in `handlePosts` and `dispatch`, whose
host bodies consume only 4.75% and 2.02% of their respective task-step time.
This narrows the main cost to generated Cranelift code and runtime helpers not
yet attributed; it does not identify a specific root operation. Next measure
per-function generated-code size and helper entry/cost, then compare the exact
same route operations in C++. R76 is diagnostic only; no V3-05 point or
denominator change. See [R76 result](evidence/runtime-backend-validation/vjblog-rust-native-task-helper-cost-by-function-arm64-20261127-r76/result.md)
and [acquisition contract](evidence/runtime-backend-validation/vjblog-rust-native-task-helper-cost-by-function-arm64-20261127-r76/acquisition-plan.md).

### V3-05 diagnostic follow-up (R78)

R78 fixed a concrete Rust async-call correctness mismatch: native Cranelift task
creation previously queued a child, while the interpreter begins it at the call
boundary, producing different observable host-effect order from the C++ fused
path. The isolated differential now observes `[1, 2]` in both Rust executors.
Implementing eager native entry exposed a continuation-root bug: callable
registers encode closure references as `FUNCTION_ID` plus a payload marker, but
the continuation spill layout changed the tag to `HEAP_HANDLE` without removing
the marker. GC then treated a valid closure reference as a stale slot. Spills
now preserve the callable tag, and a running activation publishes its roots
until its continuation is parked or completed. The 13 isolated native-async
modules pass, including GC during captured-callable and shared-cell suspension.

R78's frozen ARM64 three-pair VJBlog screen passed response, database, and
shutdown checks for all six processes, with no material regression. It did not
meet the predeclared CPU improvement threshold: candidate/control CPU per
response was 0.9932 (paired 95% interval 0.9782–0.9969), below the required 5%
median reduction. Throughput was 0.9966, startup 0.9920, p95 0.9796, and peak
RSS 0.9984. Retain the code for its correctness fix; make no performance claim.
The 99.86% generated-entry share remains the main performance boundary; early
child advancement alone is not enough to materially reduce it. R78 is
diagnostic only; no V3-05 point or denominator change. See [R78 result]
(evidence/runtime-backend-validation/vjblog-rust-native-async-eager-entry-arm64-20261127-r78/result.md)
and [acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-async-eager-entry-arm64-20261127-r78/acquisition-plan.md).

### V3-05 diagnostic follow-up (R81)

R81 carried checked nominal field ordinals through HIR/CFG and used indexed native
struct-field access, preserving initializer source evaluation order. The artifact
round-trip regression and interpreter/Cranelift differential both pass in separate
processes. The frozen five-pair ARM64 R80→R81 VJBlog source-lane screen completed
all response replay, database immutability, and graceful-shutdown checks. Ratios
are candidate/control: throughput 1.0082 [0.9669, 1.0786], startup 0.9903
[0.9825, 0.9995], p95 0.9687 [0.8892, 1.0166], CPU/response 1.0078
[0.9655, 1.0278], and peak RSS 1.0300 [1.0112, 1.0663]. The candidate misses
the frozen CPU-improvement line (median <=0.95 and interval upper <1.00), so this
change earns no performance claim and no ledger point. It is retained for the
checked field-layout contract, not claimed as a speedup. R81 tested a secondary
frequent Rust helper path; the next investigation returns to generated Cranelift
entry work, which R70 measured at about 99.86% of inclusive task-step time. Do
not continue field-index tuning against this sample. See [R81 result]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-field-index-arm64-20261127-r81/result.md)
and [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-field-index-arm64-20261127-r81/acquisition-plan.md).

### V3-05 diagnostic follow-up (R82)

R82 tested a reachable-CFG native string-literal pool against the R81 ARM64
Cranelift producer. The implementation removed per-execution byte stores and
`intern_native_string_literal` helper calls by resolving each reachable literal
before code generation and rooting its handle in the execution state. Both
isolated correctness modules passed, including native literal comparison and a
forced native-value sweep. The frozen five-pair service screen rejected the
optimization: throughput ratio 0.9386 [0.9103, 0.9593], startup 0.8486
[0.8393, 0.8527], p95 1.0920 [1.0415, 1.1434], CPU/response 1.0285
[1.0060, 1.0429], and peak RSS 0.9466 [0.9211, 0.9623]. The R79 helper count
did not identify a dominant CPU cost; pre-interning reduced startup but
regressed request CPU, throughput, and p95. The implementation is rejected as
a performance change and must not be retuned against the same sample. This
diagnostic adds no ledger point: V3-05 remains 0/1 and total progress remains
28/29 (96.55%). See [R82 result]
(evidence/runtime-backend-validation/vjblog-rust-native-reachable-literal-pool-arm64-20261127-r82/result.md)
and [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-reachable-literal-pool-arm64-20261127-r82/acquisition-plan.md).

### V3-05 diagnostic follow-up (R85)

R83/R84 sampling found generated `vj_native_entry_abi_v2` wrappers on the
Cranelift task path. R85 tested the causal hypothesis that their repeated
parameter/capture tag, auxiliary-word, and Boolean-payload checks materially
contribute to request CPU. The candidate removed only those repeated checks;
frame state, slot/argument counts, and pointer checks were retained. The
five-pair ARM64 public-read screen rejected it: throughput ratio 0.9617
[0.9149, 1.0160], startup 0.9901 [0.9876, 0.9932], p95 1.0643
[0.9653, 1.1884], CPU/response 1.0095 [0.9842, 1.1045], and peak RSS
1.0026 [0.9628, 1.0072]. All 40,960 candidate responses and all 40,960
control responses passed body/header replay; isolated database state and
graceful shutdown checks passed. The proposed repeated checks are not shown to
be the request-CPU root cause, and the candidate was reverted without a retry.
Continue attribution among generated Cranelift operations and the Rust runtime
helpers they call. R85 is diagnostic only: V3-05 remains 0/1 and total progress
remains 28/29 (96.55%). See [R85 result]
(evidence/runtime-backend-validation/vjblog-rust-native-entry-wrapper-validation-arm64-20261127-r85/result.md)
and its [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-entry-wrapper-validation-arm64-20261127-r85/acquisition-plan.md).

### V3-05 diagnostic follow-up (R86)

R84 function-level helper sampling identified frequent Rust native string
concatenation in `handleMetadata` and `queryPage`. R86 tested whether avoiding
content hashing/intern-table lookup for each newly concatenated value would
materially reduce request CPU. The isolated long-concatenation interpreter and
Cranelift differential passed before measurement. The five-pair ARM64 screen
showed throughput 1.0336 [1.0010, 1.0388], startup 1.0050
[0.9959, 1.0105], p95 0.9640 [0.9444, 1.0107], CPU/response 0.9948
[0.9706, 1.0038], and peak RSS 0.9824 [0.9793, 0.9918]. All 40,960 measured
responses passed body/header replay, database-state and shutdown checks. The
candidate improved throughput and peak RSS, but missed the frozen CPU keep line
of median <= 0.95 with CI upper < 1.00; content interning is therefore not
established as the main CPU root. The change was reverted without retuning.
Continue profiling the generated checked-CFG operations and their runtime
helpers. R86 adds no ledger point: V3-05 remains 0/1 and total progress remains
28/29 (96.55%). See [R86 result]
(evidence/runtime-backend-validation/vjblog-rust-native-string-concat-direct-insert-arm64-20261127-r86/result.md)
and its [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-string-concat-direct-insert-arm64-20261127-r86/acquisition-plan.md).

### V3-05 diagnostic follow-up (R87)

R87 tested the duplicate recursive type-check hypothesis for generic array
indexing. R84's sampled estimate attributed about 470 ms to 299,910 such calls
in `handlePosts`; the candidate removed the pre-encoder type traversal while
retaining typed encoding and its checks. The isolated nested `[[Int]]`
interpreter/Cranelift differential passed. The five-pair ARM64 screen measured
throughput 0.9976 [0.9858, 1.0146], startup 0.9989 [0.9939, 1.0043], p95
1.0051 [0.9919, 1.0457], CPU/response 1.0022 [0.9757, 1.0382], and peak
RSS 0.9722 [0.9406, 0.9964]. All 40,960 measured responses passed body/header
replay, database-state and shutdown checks. The candidate showed no throughput
or CPU improvement and missed the frozen CPU keep line; the removed check was
restored. Keep the nested-array test as isolated semantic coverage. R87 adds no
ledger point: V3-05 remains 0/1 and total progress remains 28/29 (96.55%). See
[R87 result]
(evidence/runtime-backend-validation/vjblog-rust-native-value-array-index-single-validation-arm64-20261127-r87/result.md)
and its [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-value-array-index-single-validation-arm64-20261127-r87/acquisition-plan.md).

### V3-05 diagnostic follow-up (R88)

R88 tested whether nested-array ABI encoding's `Vec` deep copy materially
contributes to Cranelift request CPU. It shared the existing immutable Arc
backing while preserving validation, per-handle ownership/accounting, and
copy-on-update value semantics. The isolated nested-array mutation differential
passed. The five-pair ARM64 service screen measured throughput 1.0193
[0.9901, 1.0346], startup 0.9962 [0.9858, 0.9971], p95 0.9841
[0.9621, 1.0199], CPU/response 0.9904 [0.9815, 1.0242], and peak RSS
0.9717 [0.9409, 1.0058]. All 40,960 candidate and control responses passed
body/header replay and equivalence; database-state and graceful-shutdown checks
passed. The CPU median is about 0.96% lower but misses the frozen 5% keep line
and its interval-upper requirement. Shared nested-array storage is therefore
not established as a material request-CPU cause; the implementation was
reverted and will not be retuned against this workload. Keep the isolated
nested-array value-semantics test. R88 adds no ledger point: V3-05 remains 0/1
and progress remains 28/29 (96.55%). See [R88 result]
(evidence/runtime-backend-validation/vjblog-rust-native-nested-array-shared-storage-arm64-20261127-r88/result.md)
and its [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-nested-array-shared-storage-arm64-20261127-r88/acquisition-plan.md).

### V3-05 diagnostic follow-up (R89)

R84 sampled `native_struct_literal` at about 580 ms across 830,255 calls and
`native_array_append` at about 527 ms across 490,752 calls. Both helpers built
temporary root vectors on every call, although collection only consumes them
when the existing safepoint predicate is true. R89 lazily built those vectors
at due safepoints; all three isolated correctness modules passed. The five-pair
ARM64 screen measured throughput 1.0011 [0.9725, 1.3151], startup 0.9974
[0.9938, 1.0014], p95 1.0004 [0.6841, 1.0507], CPU/response 0.9988
[0.9007, 1.0365], and peak RSS 0.9742 [0.9443, 0.9885]. All 40,960
candidate and control responses passed replay/equivalence; database-state and
graceful-shutdown checks passed. CPU improvement was not demonstrated and the
interval crosses parity; throughput and p95 intervals were wide due to first-
pair variation. The candidate was reverted without retry. R89 adds no ledger
point: V3-05 remains 0/1 and progress remains 28/29 (96.55%). See [R89 result]
(evidence/runtime-backend-validation/vjblog-rust-native-lazy-helper-roots-arm64-20261127-r89/result.md)
and its [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-lazy-helper-roots-arm64-20261127-r89/acquisition-plan.md).

### V3-05 diagnostic follow-up (R90)

R90 replaced bounded temporary vectors in `native_struct_literal` with
stack-resident scratch buffers. All three isolated constructor/function-field
correctness modules passed, but the five-pair ARM64 screen did not show a CPU
gain: candidate/control CPU per response was 1.0078 [0.9848, 1.0177]. The
candidate was reverted without retry. This falsifies the scratch-allocation
hypothesis for the frozen public-read workload; it does not identify the
remaining dominant cost. R84 used an `execution-diagnostics` producer whose
per-event maps and timing hooks perturb the sampled hot path; its `HashSet` and
SipHash counts cannot estimate production cost. R61 has a non-diagnostic
release sample, but it predates the current R81 control and is insufficient to
select today's root. R91 refreshes the request-phase sample on the exact R81
release control with diagnostics disabled, then partitions mutually exclusive
sample locations into generated-code PCs, Rust runtime/helper frames, and
remaining runtime/host work. No code change is justified until this current
production sample identifies a material owner boundary. R90 adds no ledger point: V3-05 remains 0/1 and progress remains 28/29
(96.55%). See [R90 result]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-helper-stack-arm64-20261127-r90/result.md)
and its [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-helper-stack-arm64-20261127-r90/acquisition-plan.md).

### V3-05 diagnostic follow-up (R95)

R95 traced a material Rust request-CPU cost to repeated SQLx SQLite handle
handoffs. `query_with_admission` previously acquired the per-connection SQLx
worker handle separately for cancellation-handler setup/cleanup, request SQL
authorizer setup/reset, and synchronous query execution. The query now performs
that lifecycle under one `LockedSqliteHandle`. Four isolated cancellation,
cleanup, row/parameter, and multi-statement rejection modules passed before
measurement. On native ARM64, five paired same-source Rust Cranelift runs reduced
CPU per validated response to 0.7784 [0.7662, 0.7970] of control, a 22.16%
median reduction. Throughput, startup, p95, and peak-RSS medians remained within
the frozen diagnostic no-regression limits; all responses, database-state
checks, and shutdown checks passed. This confirms the handle lifecycle as a
material owner boundary, not the entire Rust/C++ performance gap. The prior R93
profile attributed only 1.04% exclusive running samples to generated-code PCs,
with substantial host/runtime activity; R95's causal result supersedes the
earlier handoff hypothesis but does not explain every Cranelift/helper cost.
Next, R96 profiles the current single-handoff producer on ARM64 and partitions
exclusive CPU samples across generated Cranelift code, its Rust helpers,
SQLite/SQLx, and service/runtime work before choosing another optimization.
R95 adds no ledger point: V3-05 remains 0/1 and canonical progress remains
28/29 (96.55%). See [R95 result]
(evidence/runtime-backend-validation/vjblog-rust-native-sqlite-handle-coalescing-arm64-20261127-r95/result.md)
and its [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-sqlite-handle-coalescing-arm64-20261127-r95/acquisition-plan.md).

### V3-05 diagnostic follow-up (R96)

R96 profiled the R95 single-handoff producer on native ARM64. It validated all
65,536 public-read responses and headers, response equivalence, unchanged
database state, graceful shutdown, matching profiler/server PID, and 5,023
in-phase Running samples. The trace covered 56.56% of the measured phase.
Inclusive `execute_task_step` stack membership was 41.09% of selected samples;
its exclusive leaves partition into Rust engine 23.19%, runtime/system 16.30%,
and generated-code PCs 1.59%. A post-acquisition nearest-owner partition of all
samples assigns 52.24% to VJ engine, 23.13% to SQLite/SQLx, 22.93% to Tokio/Mio
host runtime, and 1.59% to generated-code PCs; the remaining 0.10% is unresolved.
Thread and inclusive-frame membership overlap these leaf weights. The largest
exclusive nearest-native-helper owner bucket was `native_host_call_thunk` at
4.64%; string interning accounted for 4.42%, and native-value sweeping 3.66%.
The exclusive generated-code leaf weight is 1.59%, which caps eliminating all
sampled generated PCs at 1.016x for this partial trace. Rust SipHash leaves
account for 6.57% but span literal interning and type/enum validation, so the
profile does not justify replacing one map or hasher as a presumed root. These
bounds rule out generated instruction PCs or one helper as a sufficient
explanation for the remaining gap.

Source comparison finds a concrete boundary difference consistent with the
profile: C++ uses a checked `ComponentOperationPlan` to execute supported
synchronous runtime operations in the current native frame, reserving callbacks
for external effects. Rust Cranelift currently routes checked host calls through
the generic `native_host_call_thunk` adapter. This difference is not yet a
causal explanation for the whole parity gap. R71/R72 also recorded 9.667 Rust
native task steps and 5.000 suspensions per completed callback, versus 4.668
C++ fused async entries and no ordinary scheduler children per configured
response pass. Those instrumentation scopes are not equivalent; taken with
R73's rejected ready-queue-only change, they make Rust's separate activation
and continuation entry the leading structural hypothesis. The next change
must first separate initial task entry from resumed continuation cost, then
reduce that boundary if its measured cost is material while preserving host
ABI, ownership, and continuation roots. Validate with isolated
correctness/lifecycle checks and an ARM64 causal screen. R96 adds no ledger
point; V3-05 remains 0/1 and
canonical progress remains 28/29 (96.55%). See [R96 result]
(evidence/runtime-backend-validation/vjblog-rust-native-current-sqlite-profile-arm64-20261127-r96/result.md)
and its [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-current-sqlite-profile-arm64-20261127-r96/acquisition-plan.md).

### V3-05 diagnostic follow-up (R97)

R97 adds diagnostic-only initial-entry and await-resume counters at the
`NativeActivation` boundary and exercised the current Rust Cranelift VJBlog
public-read source lane on native ARM64. All 16,384 measured response bodies
and headers passed; 16,384 warm-up responses passed; the database was
unchanged; and the server exited cleanly. At the 30,000-completion diagnostic
snapshot, Rust had 290,038 native task steps (9.668 per completion): 140,036
initial entries (4.668 per completion) and 150,002 resumed entries (5.000 per
completion). Their accumulated step timers were 2.052 s and 1.260 s,
respectively. These timers are diagnostic-only, include instrumentation, and
overlap across nested task execution; do not add them to task-creation or
generated-invocation counters, or interpret them as standalone CPU shares.

The cost is distributed across request functions. At this snapshot,
`applyApiPolicies` accumulated 887 ms, `handle` 765 ms, `handlePosts` 721 ms,
and `dispatch` 340 ms. `healthResponse` accumulated 327 ms, of which 303 ms
was in resumed steps; `handlePosts` accumulated 721 ms, of which 683 ms was in
resumed steps. This rules out one business function as a sufficient root.
R97 also confirms that step multiplicity alone is not the distinguishing
factor: earlier Rust and C++ diagnostics reported roughly 9.67 Rust steps and
4.67 C++ fused async entries per completion, but their instrumentation scopes
are not equivalent. R73 already rejected changing runnable-child queue order
alone (CPU/response regressed 1.77%). Together with R96's small exclusive
generated-PC share and large Rust-engine owner share, the remaining common
structural hypothesis is the per-async-call activation/continuation boundary:
Rust creates a separate task activation while C++ admits supported async
children into its existing job frame stack. The next causal change must remove
that duplicate owner/entry boundary while preserving task publication,
await-result propagation, cancellation, and GC roots; queue priority changes
or a single-function rewrite are not substitutes.

R97 is a correctness-checked diagnostic acquisition, not a performance
comparison or causal screen. It changes no V3-05 acceptance state or point;
the sole register remains 28/29 (96.55%). See [R97 result]
(evidence/runtime-backend-validation/vjblog-rust-native-task-entry-resume-diagnostic-arm64-20261127-r97/result.md)
and its [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-task-entry-resume-diagnostic-arm64-20261127-r97/acquisition-plan.md).

### V3-05 diagnostic follow-up (R98)

R98 tested one concrete high-frequency Rust runtime helper hypothesis instead
of changing Cranelift machine-code emission: borrow checked nominal type
arguments and the stored Struct value during field reads, cloning only the
selected result. The three isolated ARM64 nominal-Struct, direct-function, and
capturing-closure correctness modules passed. The five-pair ARM64 VJBlog
public-read screen passed response replay, database immutability, and graceful
shutdown for all ten processes. However, candidate/control CPU per response
was 1.0190 [0.9733, 1.0849]; it did not meet the frozen 5% improvement line
and crossed parity. The candidate was rejected and the source restored to its
exact pre-candidate snapshot. This rules out the removed owner/type-argument
clone work as a sufficient root fix; do not retune this operation against the
same workload.

R97's sampled helper diagnostic places this operation below several more
frequent costs: nominal-field reads 1,982,893 calls (estimated 361 ms), string
literal interning 4,924,832 calls (estimated 340 ms), nominal Struct creation
1,660,799 calls (estimated 324 ms), string concatenation 660,184 calls
(estimated 235 ms), array append 982,312 calls (estimated 203 ms), and native
value-array indexing 799,996 calls (estimated 183 ms). These figures scale
sampled timings by 64 and overlap task-step timers; they prioritize source
inspection but are not exclusive CPU shares. R82 already rejected eager
whole-program literal pre-interning, so the next literal investigation must
identify its additional request-time cost before changing the same boundary.
R98 adds no point or denominator: the sole register remains 28/29 (96.55%),
and V3-05 remains 0/1. See [R98 result]
(evidence/runtime-backend-validation/vjblog-rust-native-nominal-field-borrow-arm64-20261127-r98/result.md)
and its [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-nominal-field-borrow-arm64-20261127-r98/acquisition-plan.md).

Progress is recomputed only from this register. New discoveries that fall inside
an existing row are recorded as sub-items and do not increase the denominator;
a genuinely new acceptance boundary requires an explicit plan revision before
it is counted. The row-level receipts remain isolated and are not pooled into a
second score.

## Current evidence and scope

- The repository's Rust `engine` is a separate implementation scope; this plan
  does not make it the ordinary product owner or select a permanent host
  language.
- The Rust package already contains a specialized interpreter and an optional
  Cranelift native-baseline prototype. `engine/src/native_baseline.rs` explicitly
  describes the prototype as incomplete and fail-closed for unsupported CFG.
- The first check is therefore a bounded feasibility test of the existing
  prototype, not an adoption decision, full-language qualification, or
  performance experiment.
- Target for the first check: native ARM64 macOS,
  `aarch64-apple-darwin`, Rust `1.98.1`, debug test profile. Interpreter and
  native-baseline builds use separate stable target directories.
- The optional native backend is pinned to Cranelift `0.135.2` by
  `engine/Cargo.toml`/`engine/Cargo.lock`.

## Design principles

1. **One semantic boundary.** Fully check the transitive static-import graph
   before effects, then lower the admitted entry to the checked typed CFG.
   Execution backends consume that representation rather than reimplementing
   source semantics.
2. **Keep a reference executor.** The specialized interpreter is the
   correctness oracle. Compare observable values, errors, host effects, task
   outcomes, and resource cleanup against native execution for equivalent
   inputs.
3. **Prefer one native backend before tiering.** Evaluate Cranelift against the
   current CFG and runtime contracts. Do not add trace JIT, speculative
   specialization, or additional selectors until representative profiles prove
   a concrete need and a single native path is semantically complete enough.
4. **Fail closed at the owning boundary.** Unsupported forms must be rejected
   before user-visible effects or use an explicitly specified checked fallback.
   Never silently substitute another backend.
5. **Measure total cost.** If correctness and coverage qualify a backend, include
   compile time, cold startup, steady-state service metrics, peak memory, and
   cleanup. Compare the same producer, target, fixture, request set, and
   externally visible behavior.
6. **Keep evidence atomic and reproducible.** One module per process with fresh
   mutable state and module-owned output/evidence. Performance measurements run
   only on native ARM64 and only after a frozen plan names the primary metric,
   comparison, and decision rule.

## Validation stages

### V0 — Same checked program, interpreter versus Cranelift

**Status: passed for the bounded scalar slice; broader coverage remains open.**

- Use the existing fully checked integer program `func main() -> int { return
  6 * 7; }`.
- Run the same isolated test once with
  `solution-specialized-interpreter` and once with
  `solution-native-baseline`.
- Require both runs to return integer `42`, pass the ordinary checked-program
  pipeline, and exit successfully. Keep each Cargo target directory and test
  process separate.
- Also run the native code-generation smoke that verifies the checked integer
  CFG is compiled to callable machine code.
- This stage establishes only a small supported-slice equivalence. It does not
  establish broad language parity, product suitability, or a speedup.
- ARM64 macOS result: interpreter and native baseline each passed the same test
  with one selected test and expected result `42`; the focused native
  code-generation test also passed. All three processes exited zero. Details
  and producer identities are in the [V0 acquisition evidence](evidence/runtime-backend-validation/cranelift-interpreter-smoke-arm64-20261123-r1/).

### V1 — Coverage and failure-boundary matrix

- **Status: in progress; scalar, function-value, recursion/cleanup, Boolean
  and String Host ABI, async task-outcome, async-cancellation, String safepoint
  root-lifecycle, scalar CLI automation, synchronous `[Int]` construction/index,
  nominal Int/String struct and struct-array differentials, and direct named,
  noncapturing sync-closure, async named-function struct-field dispatch, and
  String-valued and nominal HTTP Response task continuations, full
  Request/[PathParameter] -> Task<Response> field dispatch, and statically
  analyzed indexed async dispatch from finite Route arrays, including append,
  public `httpRouter.serve` middleware composition and one HTTP callback,
  captured-closure storage and invocation from nominal Route values (including a
  Database-shaped capture), actual VJBlog taxonomy and public archive route
  construction, String ordering across all comparison operators, and production
  SQLite batch `Task<Int?>` results,
  passed.**
  Differential cells compare the same checked CFG under the Cranelift baseline
  and a fresh reference interpreter state. This remains a small subset, not the
  full matrix. Per-cell status below is chronological; later cells supersede
  earlier capability snapshots when they cover the same execution path.
- Enumerate representative checked-CFG features from the current backend
  workloads: scalar control flow, direct and indirect calls, aggregates and
  strings, host operations, async suspension/resumption, cancellation,
  allocation/GC roots, errors, and shutdown.
- For every feature, require interpreter/native outcome equivalence, or a
  specific pre-effect rejection/fallback contract. Record unsupported cases
  rather than hiding them behind feature aliases.
- Prioritize one backend-service task and one automation task before coding
  toward broader runtime claims. The initial candidates and their current
  Cranelift boundaries are recorded below.
- Gate: all selected behavior, failure, cancellation, and cleanup cases pass
  independently. No performance claim.

#### Existing test inventory

| Behavior | Interpreter evidence | Cranelift evidence | V1 disposition |
|---|---|---|---|
| Whole-program checking, scalar arithmetic | `driver::tests::runs_entry_only_after_whole_program_check_and_cfg_lowering`; `driver::tests::executes_a_fully_checked_entry_through_the_product_pipeline` | The same selected product-pipeline tests under the native feature; `native_baseline::tests::compiles_checked_integer_cfg_to_native_machine_code` | Scalar same-input smoke and direct checked-CFG comparison pass. |
| Branches, direct calls, function values | `execution::tests::executes_checked_module_initialization_calls_branches_and_integer_rules`; `execution::tests::synchronous_calls_use_the_activation_stack_and_preserve_return_destinations` | `driver::tests::native_baseline_resolves_a_function_value_through_a_local_slot`; native dynamic-call lowering | New isolated source-CFG comparison passes for a local function value, a same-target merge, and a two-target mutable local. |
| Recursion and activation cleanup | `execution::tests::synchronous_calls_use_the_activation_stack_and_preserve_return_destinations` | `driver::tests::native_recursion_enforces_the_interpreter_activation_limit` | New same-CFG differential passes: both report `RecursionLimit`, then both sessions invoke a safe function and return `7`. |
| Integer compound assignment | C++ checked CFG lowers `+=`, `-=`, `*=`, `/=`, and `%=` through a checked Place and scalar operation | `driver::tests::native_compound_integer_assignments_match_the_interpreter` | Rust body analysis and CFG now lower the five operators for local integer bindings; one isolated same-CFG ARM64 differential passes with result `3`. Projected Places and floating-point compound assignment remain unqualified. |
| Integer array-element compound assignment | C++ checked CFG reads and commits an array projection through a checked Place | `driver::tests::native_compound_array_element_assignments_match_the_interpreter` | Rust typed HIR, CFG, interpreter storage, and Cranelift's owner-local array helper now execute all five operators on a mutable local `[int]`; one isolated same-CFG ARM64 differential passes with result `3`. Other projections and element types remain unqualified. |
| Array compound-assignment copy-on-write | C++ checked Place commits the projected update without modifying a copied aggregate value | `driver::tests::native_compound_array_assignment_preserves_copied_value` | One isolated same-CFG ARM64 differential passes with encoded result `815`, proving the copied value remains `8` while the updated binding becomes `15`. This qualifies only one `[int]` alias shape. |
| Integer struct-field compound assignment | C++ checked-CFG lowering reads and commits a mutable `Box.value` place for all five scalar compound operators | `driver::tests::native_compound_struct_field_assignments_match_the_interpreter` | Rust body analysis, typed HIR, CFG, interpreter storage, and Cranelift's owner-local copy-on-write struct helper now support the direct mutable-local case. The isolated same-CFG ARM64 differential passes in parent and fresh child with result `1`. Generic and captured receivers remain unqualified. |
| Prefix and postfix increment/decrement | C++ checked-CFG lowering updates a checked mutable Place and returns the updated value for prefix and old value for postfix | `driver::tests::native_prefix_increment_decrement_match_the_interpreter`; `driver::tests::native_postfix_increment_decrement_match_the_interpreter`; `driver::tests::native_float_increment_decrement_match_the_interpreter`; `driver::tests::native_array_element_increment_decrement_match_the_interpreter`; `driver::tests::native_struct_field_increment_decrement_match_the_interpreter` | Rust handles direct mutable locals, integer elements of local arrays, and integer fields of local nominal structs. Separate isolated same-CFG ARM64 differentials pass in parent and fresh child: integer prefix `43`, integer postfix `34`, float predicate `1`, array element `3553`, struct field `3553`. Nested projections remain unqualified. |
| Float compound assignment | C++ checked-CFG lowering supports all four arithmetic compound operators on float Places | `driver::tests::native_float_compound_assignments_match_the_interpreter` | The isolated same-CFG ARM64 module applies `+=`, `-=`, `*=`, and `/=`; interpreter and Cranelift both return `1`. Cranelift now lowers float `+`, `-`, `*`, and `/`. Direct mutable local only; projected Places and modulo remain unqualified. |
| Float comparisons | C++ checked-CFG lowering supports equality, inequality, and all four relational comparisons on float values | `driver::tests::native_float_comparisons_match_the_interpreter` | The isolated same-CFG ARM64 module passes finite comparisons and NaN semantics in parent and fresh child; both backends return `1`. This qualifies only the exercised values and operators. |
| Async tasks, suspension and cancellation | `execution::tests::pending_await_resumes_the_async_task`; `execution::tests::nested_hot_async_calls_use_the_iterative_dispatcher` | `driver::tests::native_backend_creates_async_child_tasks_with_arguments`; `native_baseline::tests::native_generated_suspend_and_resume_preserve_task_result_type`; async outcome and cancellation differential tests | Same-CFG differentials pass success, host-error propagation, root cancellation during host wait, and same-session recovery. |
| Host ABI, Boolean, String values and ordering | `driver::tests::links_required_host_abi_before_running_a_checked_application`; interpreter String ordering in `execution.rs` | `driver::tests::native_backend_preserves_boolean_values_across_host_calls`; `driver::tests::native_backend_passes_string_literals_to_host_calls`; `driver::tests::native_backend_matches_string_ordering_for_all_comparison_operators`; native safepoint tests | String and Boolean host calls and all six String comparison operators now have direct same-CFG interpreter/Cranelift comparisons with independent host instances. |
| Async lambda with mutable shared-cell capture across `await` | C++ component-product selector `cpp_async_lambda_shared_cell_survives_await` | Rust same-CFG selector `driver::tests::native_async_lambda_preserves_shared_cell_capture_across_await` | Each engine ran its own isolated ARM64 module. Both awaited a pending child/host task and returned `18`; the Rust module also matched the interpreter on the same checked CFG. This is the registered capture/task-boundary case, not blanket C++/Rust parity. |
| Aggregates, collections, closures, safepoints, shutdown | Interpreter tests include `execution::tests::constructs_nominal_structs_and_reads_fields_by_declaration_identity` and `execution::tests::array_for_in_preserves_order_break_continue_and_empty_exit`; cancellation/resource cases are in `execution.rs` | Same-CFG `[Int]/[String]`, nominal arrays, async function fields, Request/PathParameter Task<Response>, finite appended Route dispatch, actual `std.httpRouter.compileRoutes`/`dispatch`, a public `serve` callback through middleware composition, actual VJBlog taxonomy route construction, and the production async category handler with isolated mock database hosts. | Bounded arrays, value-mode captures, statically targeted closures, and the selected production category-handler path pass separate differentials. A separate ordinary-process workload exercises production SQLite and a real loopback HTTP listener on both Rust execution backends against the same fixed JSON contract. A separate native-value-store cell verifies limited safepoint reclamation and root retention. This remains one selected service slice, not full application parity; general GC semantics and unbounded arrays are not claimed. |

The inventory distinguishes “a test exists” from “the same checked input has
been compared across backends.” Scalar, function-value, recursion/cleanup,
String/Boolean Host ABI, async task-outcome, async cancellation, a String local
live across a host-call safepoint, and the selected scalar CLI automation task
now have direct execution evidence. The String and `[Int]` safepoint cases check
root-path code generation and continued value usability, but do not force
garbage collection. The earlier array pre-effect rejection acquisition records
the pre-implementation boundary and is superseded by the scoped `[Int]` lowering
evidence below.

#### Selected representative workload candidates

| Role | Existing Rust-engine test | Checked-CFG features | Current Cranelift boundary |
|---|---|---|---|
| Backend service | `engine/tests/cli.rs::ordinary_run_serves_vjblog_public_taxonomy_routes_with_node_equivalent_json`; `engine/tests/cli.rs::ordinary_run_serves_vjblog_public_post_and_page_details`; `engine/tests/cli.rs::ordinary_run_serves_vjblog_sitemap_with_public_entries_only`; `engine/tests/cli.rs::ordinary_run_serves_vjblog_rss_with_public_items_only`; `engine/tests/cli.rs::ordinary_run_serves_vjblog_public_search_with_node_equivalent_filtering`; `engine/tests/cli.rs::ordinary_run_serves_vjblog_health_with_node_equivalent_schema_and_directory_state`; `engine/tests/cli.rs::ordinary_run_serves_vjblog_public_archive_routes_with_node_equivalent_json`; `engine/tests/cli.rs::ordinary_run_serves_vjblog_public_feed_with_node_equivalent_json`; `engine/tests/cli.rs::native_backend_serves_vjblog_public_feed_metadata_with_nullable_sql_rows` | VJBlog taxonomy, detail, sitemap, RSS, search, health, archive, and JSON-feed HTTP routes; async SQLite open/query; public visibility and paging; filesystem readiness; `Route` arrays and async handlers; JSON/XML response construction | Same-CFG differentials cover actual `compileRoutes`/`dispatch` and a separate production async category-handler call using isolated mock database hosts. The selected ordinary-process slices cover production Rust SQLite, public `serveHttp` callback delivery, and loopback listener/socket behavior in interpreter and Cranelift builds for the listed routes. The broader VJBlog application and live Node-process comparison remain unproven. |
| Automation | `engine/tests/cli.rs::ordinary_run_uses_binary_byte_operations_and_filesystem_write`; `native_baseline_runs_binary_filesystem_workload`; `native_baseline_runs_a_fully_checked_program_through_ordinary_cli` | Bytes construction/index/slice/search/text conversion; filesystem read/write/metadata/exclusive-create/removal; symlink-aware canonicalization; CLI integer exit status and control flow | The exact same `BINARY_FILESYSTEM_PROGRAM` source passed in separate interpreter and Cranelift ARM64 processes, with the same exit result and persisted-file state. Evidence: `docs/plan/evidence/runtime-backend-validation/binary-filesystem-backend-differential-arm64-20261123-r1/` and `cli-automation-native-arm64-20261123-r1/`. This qualifies only the selected local filesystem workload, not network automation or broader CLI semantics. |

Current-source native ARM64 retest (2026-11-25): the exact isolated module
`ordinary_run_serves_vjblog_public_taxonomy_routes_with_node_equivalent_json`
passed independently with both `solution-specialized-interpreter` and
`solution-native-baseline`. Each run exercised the real VJBlog route module,
SQLite, `serveHttp`, and loopback listener, then matched the exact `/api/tags`
and `/api/categories` JSON bodies. Interpreter cache growth was 0 KiB;
Cranelift cache growth was 385,832 KiB. Commands, source snapshots, output,
exit codes, and hash manifests are under
`evidence/runtime-backend-validation/vjblog-taxonomy-live-route-interpreter-arm64-20261125-r1/`
and
`evidence/runtime-backend-validation/vjblog-taxonomy-live-route-cranelift-arm64-20261125-r1/`.

### V1 fortieth verification cell: Rust String ordering parity

- Cranelift previously lowered String `==` and `!=` only, although the
  interpreter already implements lexicographic `<`, `>`, `<=`, and `>=`. The
  actual VJBlog archive route therefore failed native preflight on a checked
  String range comparison.
- The native String helper now returns normalized ordering (-1, 0, or 1); the
  checked CFG lowering applies all six comparison operators to that result.
  This matches the Rust interpreter's String ordering and the existing C++
  `StringCompare` contract; the C++ implementation required no change.
- One isolated same-CFG ARM64 differential passed 1/1 for true and false
  outcomes across all six operators, including equality boundaries and a
  non-ASCII ordering case. Evidence is in
  `docs/plan/evidence/runtime-backend-validation/vjblog-archive-and-string-ordering-arm64-20261123-r1/`.
- This closes only this String operator gap; it adds no GA point or performance
  claim.

### V1 forty-first verification cell: VJBlog public archive HTTP routes

- The isolated ordinary-process module exercises `/api/archive`,
  `/api/archive/:year`, `/api/archive/:year/:month`, page clamping, normalized
  inputs, invalid-month rejection, production SQLite, and a loopback listener.
  Its fixture now includes the schema consumed by the real route's visibility
  predicate and archive projection. Expected JSON follows the route's current
  pagination and media-field contract.
- The same test passed 1/1 under `solution-specialized-interpreter` and
  `solution-native-baseline`, each in a separate ARM64 process with its own
  package, database, cache, child process, port, and output records. Evidence is
  in `docs/plan/evidence/runtime-backend-validation/vjblog-archive-and-string-ordering-arm64-20261123-r1/`.
- This is one selected VJBlog archive slice, not full application parity or a
  live Node.js comparison. No performance was measured and no GA point is added.

The binary-filesystem workload now has isolated interpreter and Cranelift modules using the same `BINARY_FILESYSTEM_PROGRAM` source and equivalent assertions for its persisted payload and removed exclusive-create file. Both pass on ARM64. The earlier native-only acquisition remains in the evidence archive as the first native acceptance. Its backend blockers were `Bytes` missing from local-store admission, `int?` host results lacking an owner-managed representation, and task-result decoding treating a statically tagged nullable handle with a zero payload as live. The Rust backend now boxes present optional integers in the execution-owned native-value arena, keeps `None` as the zero nullable sentinel, and recognizes that sentinel while decoding native results. C++ `bytes.byteAt` already returns canonical Null or Int and needed no change; this remains a Rust-engine differential, not a C++ product comparison. An isolated async differential also covers both present and absent `int?` task results. Evidence: [native binary-filesystem module](evidence/runtime-backend-validation/native-binary-filesystem-arm64-20261123-r1/), [interpreter/native differential](evidence/runtime-backend-validation/binary-filesystem-backend-differential-arm64-20261123-r1/), and [native Optional<Int> task module](evidence/runtime-backend-validation/native-optional-int-task-arm64-20261123-r1/). This qualifies the selected Bytes/filesystem slice only; it adds no GA point, does not qualify all filesystem automation, and makes no performance claim.

### V1 forty-third verification cell: native Bytes and nullable Int

- One isolated ARM64 Cranelift CLI process runs the real standard-library Bytes
  and filesystem workload. It checks byte indexing at present and absent
  positions, slicing, prefix/contains operations, UTF-8 text conversion,
  filesystem write/read/metadata, exclusive creation, removal, and symlink
  canonicalization. The process exited successfully and the fixture assertions
  verified the resulting bytes and cleanup.
- A second isolated ARM64 process awaits native async functions returning
  `int?`; present and absent values both pass the source-level checks. This
  covers Optional<Int> encoding through task creation, task completion, await
  resume, and result decoding.
- The Rust-only root fixes are local-store admission for `Bytes`, owner-scoped
  boxing for present Optional<Int>, typed async resume encoding, and decoding
  the zero-payload nullable handle sentinel as `None`. The corresponding C++
  Bytes host behavior already returns canonical `Null`/`Int`, so no C++ source
  change was warranted. No performance measurement or GA point is claimed.

### V1 eighth differential cell: String safepoint root lifecycle

- The same checked CFG keeps a String local live over an intervening host call,
  then passes it to a second host call. Independent interpreter and Cranelift
  hosts require the expected call order and exact String contents; each run
  returns `29`.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/string-safepoint-lifecycle-arm64-20261123-r1/`.
- Scope limit: the test exercises the native safepoint root publication/lifetime
  path, but does not trigger collection. It is not evidence of GC correctness or
  aggregate support.

### V1 service candidate disposition

- `engine/tests/cli.rs::ordinary_run_serves_vjblog_public_taxonomy_routes_with_node_equivalent_json`
  remains the selected backend-service workload. Its checked path includes
  closures, route arrays, JSON aggregates, indexing, SQLite and HTTP host work.
- The bounded public-router callback path and the actual asynchronous category
  handler now pass separate same-CFG differentials. The handler and callback
  differentials use deterministic mock database and HTTP hosts. A separate
  ordinary-process taxonomy workload now exercises production SQLite and a
  loopback HTTP listener on both Rust execution backends against the same fixed
  response contract. This establishes the selected route slice only; it does
  not establish full application parity or a Node process comparison. Expand
  only from a concrete checked CFG boundary and retain pre-effect rejection for
  unsupported forms.

#### Historical captured-handler pre-effect rejection

- The first implementation rejected captured handler fields before execution.
  That result is retained as a historical baseline; it is superseded by the
  later captured-field storage and invocation differentials below.
- Validation at that revision: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/route-handler-pre-effect-rejection-arm64-20261123-r1/`.
- It does not define the current captured-closure boundary or qualify the
  selected VJBlog service.

#### Current actual-router pre-effect boundary

- The current source fixture uses the real `engine/stdlib/std/httpRouter.vj`
  graph and reaches `httpRouter.serve`, but its synchronous `main` stores the
  returned `Task<void>` in a local. That local representation remains outside
  the native-baseline contract and must be rejected before entry effects. The
  Route handler field itself is supported by the later route-array and callback
  differentials; it is not the reason for this rejection.
- `driver::tests::native_backend_rejects_stored_server_task_before_filesystem_effect`
  checks the checked-CFG host boundary. The separate CLI test
  `native_baseline_rejects_stored_server_task_before_filesystem_effects` checks
  the actual launcher, current local-store diagnostic, empty child stdout, and
  absence of its filesystem marker. The isolated ARM64 CLI evidence is under
  `docs/plan/evidence/runtime-backend-validation/real-http-router-stored-task-rejection-arm64-20261123-r1/`.
- The earlier actual-router pre-effect acquisition is retained only as
  historical evidence at
  `docs/plan/evidence/runtime-backend-validation/real-http-router-callgraph-rejection-arm64-20261123-r1/`.
  The later isolated callback differentials below separately validate accepted
  Route dispatch and the public `serve` path for bounded fixtures.
- Storage note: the shared stable ARM64 target caches reached
  5,480,117,847 bytes, exceeding this acquisition's 5 GiB budget by
  111,408,727 bytes. Four lock-protected cleanups removed only obsolete Cargo
  incremental sessions; the current stable caches are 5,198,027,794 bytes and
  below the budget. Reconciliation receipts are retained in the acquisition
  directory above. Respect the remaining cache headroom before further builds.

### V1 thirteenth differential cell: direct named function field

- A checked `HandlerSlot { handler: addOne }` is stored in a local; Cranelift
  resolves `route.handler` to the unique direct function target and invokes it.
  Interpreter and Cranelift both return `42`.
- The supported slice is limited to direct named synchronous functions with no
  captures, Int/Bool parameters, and Int/Bool results. Function identity is
  stored in the owner-safe nominal value; closures and async handlers remain
  unsupported.
- Validation: native ARM64 function-field differential passed 1/1, and the
  real Route call-graph pre-effect rejection regression passed 1/1 in separate
  processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/nominal-direct-handler-native-differential-arm64-20261123-r1/`.
- Disposition: this is a bounded step toward handler dispatch, not general
  closure coverage or Route parity. The actual Route closure call remains
  explicitly rejected before host effects.

### V1 fourteenth differential cell: noncapturing closure field dispatch

- A checked `HandlerSlot` contains the closure `(value: int) => value + 1`.
  The closure has no captures, is represented by a synthetic callable code
  identity, compiled as a native function unit, recovered from the nominal
  field, and invoked. Interpreter and Cranelift both return `42`.
- This earlier cell established only the no-capture case. Later cells below
  establish bounded value-mode captures and static invocation from a nominal
  handler field.
- Validation at that revision: native ARM64 noncapturing closure differential
  passed 1/1; earlier captured-field rejection evidence remains historical.
  Evidence:
  `docs/plan/evidence/runtime-backend-validation/noncapturing-closure-handler-arm64-20261123-r1/`.
- Scope at this cell was limited to noncapturing synchronous closures with
  Int/Bool parameters/results and one statically known target. A sync closure
  may also return `Task<Int>` from a supported async child. Captured handler
  support is now bounded to value-mode, ABI-supported captures and a single
  checked target; async closure bodies, shared-cell captures, runtime-multiple
  targets, and the VJBlog `Task<Response>` handler path remain open. No service
  parity or performance claim is made.

### V1 fifteenth differential cell: closure-returned Task<Int>

- A nominal handler field stores a noncapturing synchronous closure with type
  `(int) -> Task<int>`. Its body calls an async named child; the async `main`
  awaits the returned task. The same checked CFG returns `42` in the
  interpreter and Cranelift.
- The native closure target analysis and async-dependency collection include
  closure code identities. Native locals now accept only the bounded
  `Task<Int/Bool>` result subset used by supported callable signatures; other
  task result types are not enabled by this change.
- Validation: the new ARM64 interpreter/Cranelift differential passed 1/1.
  The synchronous closure-field differential, captured-closure pre-effect
  rejection, and real `std.httpRouter` call-graph pre-effect rejection each
  passed 1/1 in isolated processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/noncapturing-closure-task-int-differential-arm64-20261123-r1/`.
- This is not yet the RouteHandler signature: the real handler is an async
  closure over `Request` and `[PathParameter]` returning `Task<Response>`, and
  dispatches through indexed route storage. The actual `std.httpRouter` serve
  call graph remains rejected before effects; no service parity is claimed.

### V1 sixteenth differential cell: async named function in a handler field

- A nominal `HandlerSlot` stores the async named function `later` through the
  type `(int) -> Task<int>`. The async caller invokes the field and awaits the
  returned task. Interpreter and Cranelift execute the same checked CFG and
  both return `42`.
- Native function-field target validation now distinguishes an async function
  body's `Int`/`Bool` result from its callable `Task<Int/Bool>` type. The
  statically known async target is compiled through the existing task-entry
  and continuation path; captures and unsupported parameter/result types
  remain outside this slice.
- Validation: ARM64 differential passed 1/1. The sync closure-field,
  capturing-closure pre-effect rejection, and actual `std.httpRouter`
  pre-effect rejection regressions each passed 1/1 in separate processes.
  Evidence:
  `docs/plan/evidence/runtime-backend-validation/async-named-handler-field-task-int-arm64-20261123-r1/`.
- This advances the callable/task ABI, not the full RouteHandler ABI: actual
  Request and `[PathParameter]` arguments, `Task<Response>`, indexed handler
  dispatch, and the `serveHttp` callback path remain unsupported.

### V1 seventeenth differential cell: String-valued task continuation

- An async named function stored in a handler field returns the pre-interned
  String literal `"task-string-result"`. Its async caller awaits the field
  call and passes the resumed String to a text host function. Independent
  interpreter and Cranelift runs both return the exact byte length, `18`.
- The native scheduler now interns String task outcomes in the session-owned
  native value arena before publishing them to a native continuation.
  `NativeResumeValue` validates both arena identity and the live generational
  handle before exposing the payload to generated code; active continuation
  roots retain the handle through resume.
- Validation: ARM64 String continuation differential passed 1/1. The async
  `Task<Int>` function-field differential, captured-closure pre-effect
  rejection, and actual `std.httpRouter` pre-effect rejection each passed 1/1
  in isolated processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-task-string-continuation-arm64-20261123-r1/`.
- Scope is deliberately narrow: the test's result is a pre-interned literal,
  and it does not establish bounded dynamic response-body allocation,
  composite `Response` encoding, or heap-handle spills across repeated awaits.
  RouteHandler parameters, indexed dispatch, and the actual serve callback
  path remain unimplemented.

### V1 eighteenth differential cell: stdlib Response task result

- The same checked CFG stores an async named function in a handler field with
  type `(int) -> Task<Response>`. The async child constructs the actual
  `std.httpTypes.Response` with a `Header` array, String body and file path,
  Int status, and Bool transfer flag. The caller awaits it, reads `body`, and
  passes the exact String to an independent text host. Interpreter and
  Cranelift both return `18`.
- Native struct values now accept Bool fields and bounded arrays of leaf
  nongeneric structs. Composite nominal results are carried through task
  settlement and continuation resume as session-owned heap handles; resume
  validates the arena and generational handle before exposing it. Struct
  construction validates the nested array and nominal identities.
- Validation: the ARM64 Response differential passed 1/1. String and Int task
  handler regressions, nominal struct-array regression, capturing-handler
  pre-effect rejection, and real `std.httpRouter` pre-effect rejection each
  passed 1/1 in isolated processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-http-response-task-handler-field-arm64-20261123-r1/`.
- Scope is one statically known handler with an Int argument and one await.
  It does not support Request/[PathParameter] parameters, dynamic/unbounded
  response strings, general composite handle spill across repeated awaits,
  indexed route-table dispatch, or the actual std.httpRouter serve callback.
  No HTTP/SQLite service parity is claimed.

### V1 nineteenth differential cell: stdlib PathParameter[] handler argument

- The test imports the actual `PathParameter` declaration from
  `std.httpRouter`, constructs a one-element array, stores an async named
  function in a handler field of type `([PathParameter]) -> Task<int>`, and
  invokes/awaits it. The child reads `parameters[0].value` and sends that exact
  String to `std.string.scalarLen`. Interpreter and Cranelift both return `2`.
- Native async task-call lowering now admits supported heap-handle arguments.
  The task adapter validates and normalizes the owner arena, decodes the
  nominal array, and stores a payload-only argument in the activation; root
  traversal reattaches and validates the arena before collection.
- Validation: ARM64 differential passed 1/1. The `Response` task differential,
  nominal struct-array regression, and actual `std.httpRouter` pre-effect
  rejection each passed 1/1 in separate processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-path-parameter-handler-argument-arm64-20261123-r1/`.
- This is only the PathParameter-array half of RouteHandler inputs. `Request`,
  combined Request/[PathParameter] signatures, indexed route-table handler
  dispatch, and real `std.httpRouter.serve` execution remain unsupported.

### V1 twenty-first differential cell: combined Request/[PathParameter] Task<Response>

- The checked fixture uses the exact `std.httpTypes.Request`,
  `std.httpTypes.Response`, and `std.httpRouter.PathParameter` nominal types.
  An async named handler with type
  `(Request, [PathParameter]) -> Task<Response>` reads `request.path` and the
  path parameter, builds a Response whose status is the path length and whose
  body is the parameter value, then returns it through the native task
  continuation. The caller awaits the response and reads its status and body.
- Interpreter and Cranelift each observe `"/users/42"` followed by `"42"` at
  the text host and return `11`. The same test also retains a Task<Int> handler
  using the same Request and parameter values.
- Validation: ARM64 combined-signature differential passed 1/1; PathParameter
  heap-argument, single-argument Response task, captured-closure rejection,
  and real route call-graph pre-effect rejection regressions passed separately.
  Evidence:
  `docs/plan/evidence/runtime-backend-validation/combined-request-routehandler-response-arm64-20261123-r1/`.
- This is a statically known field target, not indexed route-table dispatch.
  The `std.httpRouter.serve` callback path and service workload remain
  unsupported; no service parity is claimed.

### V1 twentieth differential cell: stdlib Request and PathParameter[] arguments

- The fixture loads the actual `std.httpTypes.Request`, `Header`,
  `MultipartPart`, and `std.httpRouter.PathParameter` declarations. It
  constructs a Request with Header and MultipartPart arrays, Bytes fields,
  null optional String fields, and a Boolean field. A capture-free async
  named handler receives `(Request, [PathParameter])`, reads
  `request.path` and `parameters[0].value`, and returns their measured lengths.
  Independent interpreter and Cranelift runs both return `11` and observe the
  exact host strings `"/users/42"` and `"42"`.
- Native heap-value ABI now includes bounded Bytes handles; composite Request
  construction validates its Bytes, optional String, array element, and
  nominal identities. Native task-call arguments carry payload-only handles;
  the task adapter restores arena identity, and activation root traversal
  validates handles before tracing.
- Validation: ARM64 differential passed 1/1. The PathParameter-only,
  Response task, nominal struct-array, capturing-handler rejection, and real
  `std.httpRouter` pre-effect rejection regressions passed 1/1 each in isolated
  processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-request-handler-arguments-arm64-20261123-r1/`.
- This validates parameter transport and field reads, not the complete
  RouteHandler return signature. The tested handler returns `Task<Int>`; the
  combined `Task<Response>`, indexed dispatch, and actual serve callback remain
  unimplemented.

### V1 twenty-second differential cell: indexed async handlers in a Route array

- The fixture uses the actual stdlib `Route`, `Request`, `Response`, and
  `PathParameter` declarations. A bounded two-element `[Route]` literal holds
  two different async named handlers. The program selects `routes[1].handler`,
  passes Request and `[PathParameter]`, awaits `Task<Response>`, then reads the
  returned status/body. Interpreter and Cranelift both return `11`.
- Native function-target analysis carries possible struct values through
  nominal arrays, local array loads, dynamic indexing, and subsequent handler
  field reads. It derives the finite target union from the literal array.
  Multi-target async call lowering emits function-ID comparisons and creates
  the selected target's native task with the heap-handle arguments.
- Validation: ARM64 indexed Route-array differential passed 1/1. The combined
  Request/[PathParameter] Task<Response> field differential, captured-handler
  pre-effect rejection, and actual `std.httpRouter` route-graph pre-effect
  rejection each passed 1/1 in isolated processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-indexed-route-handler-dispatch-arm64-20261123-r1/`.
- This covers finite source Route-array literals, not the actual
  `std.httpRouter` compiled/mutated route table. Its `serveHttp` callback path
  is still unsupported and no service parity is claimed.
### V1 twenty-third differential cell: appended Route-array handler dispatch

- The indexed-handler differential now starts with `mut routes: [Route] = []`
  and appends two actual stdlib `Route` values with different async named
  handlers. It selects `routes[1].handler`, passes the actual Request and
  PathParameter array, awaits `Task<Response>`, and reads the result. Interpreter
  and Cranelift both return `11`; the selected handler's path and parameter
  values are observed in the same order.
- Native lowering adds an owner-safe, capacity-bounded `ArrayAppend` helper.
  Static target analysis adds appended struct values to the possible elements
  of a local array, carries them through local loads and dynamic indexing, and
  derives the finite handler target union used by multi-target async dispatch.
- Validation: appended Route-array differential passed 1/1. Combined Request /
  PathParameter Task<Response> field-call and actual std.httpRouter pre-effect
  rejection regressions each passed 1/1 in separate processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-appended-route-array-dispatch-arm64-20261123-r1/`.
- This proves native append/index/dispatch for a source-local finite Route
  array. It does not yet cover `compileRoute`'s CompiledRoute values and their
  nested arrays, the stdlib route-index build, `serveHttp` callback delivery,
  or listener lifecycle. No service parity is claimed.
### V1 twenty-fourth differential cell: String-array route-compilation primitives

- A host `split` returns a bounded `[String]`; the program appends one segment to
  a new `[String]`, reads its length, indexes the appended value, and measures
  it. Interpreter and Cranelift both return `4` on the same checked CFG.
- Native host-result encoding now stores supported `[String]` results in the
  owner-scoped NativeValueStore. The bounded append helper mutates the existing
  owner handle, while length and index helpers validate the checked array type
  and handle generation. This covers the String-array primitives used by
  `compileRoute` for `segments` and `parameterNames`.
- Validation: ARM64 differential passed 1/1. The finite appended Route-array
  dispatch test and real `std.httpRouter` pre-effect rejection each passed 1/1
  in separate processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-string-array-split-append-index-arm64-20261123-r1/`.
- This does not yet support arrays of `CompiledRoute` values, interprocedural
  handler propagation through the actual `compileRoutes` loop, or the serve
  callback path. No service parity is claimed.
### V1 twenty-fifth differential cell: CompiledRoute-shaped nested arrays

- A nongeneric `CompiledRoute`-shaped struct contains `[String]` segments,
  `[Int]` parameter indices, `[String]` parameter names, Bool metadata, and a
  direct function field. Native code stores it in a mutable local array with
  `ArrayAppend`, indexes it, recovers the handler, and invokes the handler.
  Interpreter and Cranelift both return `42`.
- Nominal-array eligibility now admits leaf structs whose fields include
  bounded primitive arrays. This keeps the array element itself shallow and
  avoids accepting recursively self-containing nominal arrays without a
  termination proof.
- Validation: ARM64 nested-array/handler differential passed 1/1. String-array
  split/append/index, indexed async Route-array dispatch, and actual
  std.httpRouter pre-effect rejection regressions each passed 1/1 in separate
  processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-compiled-route-shaped-array-arm64-20261123-r1/`.
- The fixture is structurally CompiledRoute-shaped but does not call private
  `std.httpRouter.compileRoute` or prove handler propagation through its
  Request/Route parameters and return. Actual interprocedural compileRoutes,
  serveHttp callback delivery, and service parity remain unimplemented.
### V1 twenty-sixth differential cell: handler summaries across a Route helper

- The fixture passes a Route containing one of two named handlers into a
  synchronous `compileRoute(Route) -> CompiledRoute`-shaped helper. The helper
  reads `route.handler` and returns a nominal value with nested primitive
  arrays and the handler field. Its caller appends that result to a mutable
  CompiledRoute-shaped array, indexes the array, and invokes the handler.
  Interpreter and Cranelift both return `42`.
- Native target analysis now propagates aggregate handler-field summaries from
  call arguments into struct parameters, through function return summaries,
  and back into call results. ArrayAppend and Index preserve the summary so
  multi-target dispatch remains statically bounded.
- Validation: ARM64 interprocedural handler-summary differential passed 1/1.
  CompiledRoute-shaped nested-array, finite indexed async Route-array, combined
  Request/PathParameter Task<Response>, and actual std.httpRouter pre-effect
  rejection regressions passed 1/1 each in isolated processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-compile-route-handler-summary-arm64-20261123-r1/`.
- This test uses a compileRoute-shaped fixture, not the private function in the
  actual std.httpRouter module. The actual `compileRoutes` loop, its full
  inter-module mutable table flow, and the serveHttp callback remain to be
  validated; no service parity is claimed.
### V1 ninth differential cell: synchronous Int-array construction and indexing

- The same checked CFG constructs `[41]`, stores it in a local, crosses an
  observable audit host call, then reads `items[0] + 1`. Both interpreter and
  Cranelift return `42` and perform exactly one host call. The array stays in
  the execution state's `NativeValueStore`; generated code carries only its
  opaque handle, and the live local is published in the native safepoint root
  map.
- Both backends then run `bad()`, whose negative index must report
  `RuntimeErrorKind::InvalidIndex`; each same session can subsequently run
  `safe()` and return `7`. No additional host call occurs.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/int-array-native-differential-arm64-20261123-r1/`.
- Scope: synchronous `[Int]` literals up to 4096 elements, local storage, and
  Int indexing only; an execution session is capped at 65,536 live array handles
  and 262,144 total Int elements. Exceeding a cap returns
  `RuntimeErrorKind::HeapHandleExhausted`. No mutation, nested/non-Int arrays,
  aggregate return, or host array arguments are qualified. This cell did not
  exercise automatic collection; the later native-value-store cell validates
  limited safepoint reclamation separately. The owner/length/session-budget
  test passed separately in its own process. The earlier pre-effect rejection evidence remains historical:
  `docs/plan/evidence/runtime-backend-validation/service-array-rejection-arm64-20261123-r1/`.
- Disposition: this small backend addition benefits service/automation code
  that uses numeric collections and gives agents a narrow, checked failure and
  recovery contract. The boundary is explicit in typed CFG checks and two
  runtime helpers; the execution state owns generational handles, safepoint
  liveness marks live handles, and cumulative limits bound retention until
  session drop. Complexity is limited to literal/index lowering and owner
  helpers; collection, mutation, and general aggregate ABI remain excluded.
  Validation is the isolated ARM64 differential and owner-budget test above,
  not a performance result or acceptance of the full service workload.

### V1 tenth differential cell: owner-safe nominal Int structs

- The same checked CFG constructs `Pair { right: 20, left: 22 }`, keeps the
  value live across the audit host call, passes it to `total(pair)`, then reads
  fields by name. Interpreter and Cranelift both return `42` and perform one
  host call.
- `ExecutionState::NativeValueStore` owns the `RuntimeValue::Struct`; generated
  code carries only an owner-local generational handle. Safepoint liveness
  publishes the live local. Runtime helpers validate the checked TypeId and
  nominal DeclarationId, copy field names/Int values from call-scoped stack
  descriptors, and do not retain those pointers.
- Scope: nongeneric structs with up to 64 Int fields, with a limit of 65,536
  live struct handles and 262,144 total fields per session. This cell did not
  exercise collection/reclamation; limited automatic reclamation is validated
  only by the later isolated native-value-store cell. Generic, nested,
  non-Int fields, mutation, aggregate returns, and host struct arguments remain
  unsupported.
- Validation: ARM64 differential and separate NativeValueStore
  owner/identity/per-struct-limit tests passed 1/1 each. Evidence:
  `docs/plan/evidence/runtime-backend-validation/nominal-int-struct-native-differential-arm64-20261123-r1/`.
- This does not qualify the selected VJBlog service: Route fields include
  String and handler function values, while JSON/database/HTTP paths require
  additional aggregate and async capabilities.
- Disposition: this backend/service/automation slice gives agents a typed,
  owner-safe construction/access boundary with explicit validation and
  failures. Complexity is limited to two runtime helpers, call-scoped
  descriptors, and bounded session storage. It is not a performance result or
  a service-parity claim.

### V1 eleventh differential cell: nominal String fields

- The same checked CFG constructs `Label { code: 35, name: "payload" }`, calls
  the audit host while the struct remains live, passes it to `readName(label)`,
  reads the String field, then sends that String through the text Host ABI.
  Interpreter and Cranelift both observe host calls in order (`audit`, then
  `measure("payload")`) and return `42`.
- The native constructor validates the checked TypeId/DeclarationId and
  copies the String from an owner-validated handle into the session-owned
  struct. Construction and field-read helpers publish input handles to
  `ExecutionState` root scopes; generated code retains no Rust pointers.
- Scope remains nongeneric structs with at most 64 Int/String fields and the
  existing per-session struct/field budgets. Values are retained until session
  drop; the test does not force collection. Generic, nested, other field types,
  mutation, and aggregate returns remain unsupported.
- Validation: ARM64 String-field differential, Int-field regression, and
  owner/field-value test each passed 1/1 in separate processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/nominal-string-struct-native-differential-arm64-20261123-r1/`.
- Reassessment: String/Int fields advance value handling relevant to request
  and metadata structs, but the selected Route also contains a handler
  function, and its arrays, JSON values, closure dispatch, and async HTTP/SQLite
  work remain unsupported. No service parity is claimed.
- Disposition: this scoped addition benefits backend services and automation
  that pass typed metadata records, and gives agents an exact owner/type/field
  contract. Complexity is one generalized struct value descriptor plus two
  helpers and scoped roots. Validation is correctness-only, not performance or
  full-service acceptance.

### V1 twelfth differential cell: arrays of nominal Int/String structs

- The same checked CFG constructs `[Label]` with two nominal values, keeps the
  array live over an audit host call, reads `labels[1]`, extracts its String
  field, and passes that field to the text Host ABI. Interpreter and Cranelift
  both return `42`; both host sequences are `audit` then `measure("payload")`.
- The owner keeps the outer array in `NativeValueStore`; nominal element values
  use deduplicated generation-checked handles. The generated struct-array
  literal and index helpers root their inputs while resolving/copying values.
  Per-session live array/struct quotas apply. This cell does not exercise
  collection/reclamation; limited automatic reclamation is validated only by
  the later isolated native-value-store cell.
- Validation: native ARM64 array differential and separate String-struct,
  Int-struct, and Int-array regression tests passed 1/1 each. Evidence:
  `docs/plan/evidence/runtime-backend-validation/nominal-struct-array-native-differential-arm64-20261123-r1/`.
- Route reassessment: Route arrays remain unsupported because Route's handler
  field is a function/closure rather than Int or String. JSON aggregates,
  closure-backed dispatch, and async HTTP/SQLite host paths are still outside
  this slice; no VJBlog service parity is claimed.
- Disposition: this supports service/automation metadata lists using the
  supported nominal type and gives agents explicit owner, index, and failure
  boundaries. Complexity is limited to one nominal-array literal/index ABI and
  owner-store helpers. Validation is correctness-only, not performance or
  full-service acceptance.

### V2 — Backend-owner decision

- Review V1 coverage, compile-time/complexity cost, target support, code
  ownership, artifact reproducibility, and the ability to diagnose or repair
  failures.
- Decide whether Cranelift is viable within the Rust engine scope, whether the
  existing ordinary product owner should remain selected, or whether a different
  backend experiment is warranted.
- Do not bridge Rust and the ordinary C++/Zig product or migrate product
  ownership without a separate explicit architecture decision.

#### V2 backend-owner decision record — 2026-11-26

- **Decision:** Cranelift is viable for the registered Rust
  `solution-native-baseline` checked-CFG correctness and selected
  backend-service/automation workloads. Keep the ordinary product under its
  existing guarded Zig build and C++ implementation owner. Do not migrate
  product ownership or bridge the Rust package into that product.
- **Correctness and workload basis:** at the time this decision was recorded,
  all 19 registered V1 acceptance modules were accepted, including same-CFG
  interpreter differentials, selected database and HTTP workloads, live
  listener/callback cases, VJBlog routes, filesystem automation, and the
  C++/Rust shared-boundary cases. The V1 register defines the scope; it does
  not claim exhaustive language parity.
- **Implementation comparison:** targeted C++ behavior review found the
  supported mutable captured-struct-field contract was rejected by Rust
  Cranelift. Rust now implements the shared-cell load/update/store path. Its
  nongeneric and closed-generic captured-field differentials pass in isolated
  ARM64 processes; see the
  [captured field receipt](evidence/runtime-backend-validation/rust-shared-cell-struct-field-arm64-20261126-r1/)
  and [generic identity receipt](evidence/runtime-backend-validation/rust-shared-cell-generic-struct-field-arm64-20261126-r1/).
- **Complexity, target, and evidence limits:** the Rust backend remains inside
  its Cargo package and has its own checked-CFG, native-value, execution, and
  host boundaries. The root product build remains a separate C++/Zig owner.
  V1 evidence is native ARM64 correctness evidence; it contains no paired
  performance qualification or cold-build cost comparison. The decision is
  therefore limited to correctness/workload viability and does not select a
  product migration, claim performance parity, or qualify unregistered
  language behaviors.
- **Result:** V2-01 passes with this bounded owner disposition. The remaining
  performance questions are isolated in V3-01 through V3-03.

#### V2 applicability follow-up — ARM64 paired measurement

- The later V3 acquisition confirms the selected Cranelift path is correct for
  the registered observable contract but is not a performance tier for this
  workload: throughput is 0.035785× the interpreter, p95 latency is 23.874×,
  and peak RSS is 2.617×. The bounded V2 decision remains unchanged: keep the
  Rust backend as an isolated correctness/prototype path and retain the
  ordinary C++/Zig product owner. This result does not justify product migration
  or a speedup claim. See [the paired ARM64 result](evidence/runtime-backend-validation/vjblog-rust-backend-pair-arm64-20261126-r16/raw/summary.json).

### V3 — Performance qualification (only after V1/V2)

- Freeze a representative workload, exact producer/target/fixture, paired
  protocol, primary metric, guardrails, and acceptance rule before acquisition.
- Compare interpreter and native backend for the same observable contract.
  Report compile time, cold startup, p50/p95/p99, throughput, CPU per validated
  response, peak memory, and process/resource cleanup as applicable.
- If a single native backend cannot meet measured workload needs, use
  profile-backed evidence to justify at most one additional optimization tier.
- Do not rerun an unchanged candidate merely to move an interval.

#### V3-01 — Frozen ARM64 Rust backend comparison

The performance acquisition is frozen in
[`vjblog-rust-backend-pair-arm64-20261126-r1`](evidence/runtime-backend-validation/vjblog-rust-backend-pair-arm64-20261126-r1/acquisition-plan.md)
before any timed run. It compares the Rust specialized interpreter and Rust
Cranelift builds of the same source against three real VJBlog public routes.
The decision thresholds are relative non-inferiority gates, not an external
latency or capacity SLA: Cranelift needs a measured 10% throughput gain to be
called materially faster; p95 latency may regress by at most 10%, and sampled
server RSS by at most 20%. Results that do not resolve those thresholds after
the fixed sample count end as inconclusive, without extension or a performance
claim.

#### V3-02 and V3-03 — paired ARM64 result

- Acquisition r16 completed all ten pairs. Each backend passed the 2,048
  warm-up requests and 4,096 measured requests per measured process across
  `/health`, `/api/posts`, and `/api/metadata`; all 40,960 measured responses
  per backend matched the frozen status, header, and body oracle. Every cold
  start and measured process exited with status 0 after graceful shutdown, and
  all 22 process-local database copies remained byte-identical to the fixture.
- Frozen-rule decision: `regression`. The paired Cranelift/interpreter
  throughput ratio is 0.035785 (95% CI 0.035103–0.036138), p95 latency ratio
  is 23.874 (23.710–24.659), peak RSS ratio is 2.617 (2.607–2.625), and CPU
  seconds per validated response ratio is 12.883 (12.721–13.148). Both
  guardrail confidence intervals lie above their maximum allowed ratios.
- This completes V3-02 and V3-03 as validation modules while rejecting the
  claim that this Cranelift configuration accelerates the selected VJBlog
  workload. It does not establish a product-level performance SLA or blanket
  backend suitability. The isolated acquisition plan, fixture, source manifest,
  builds, per-process records, raw samples, and summary are under
  [r16 evidence](evidence/runtime-backend-validation/vjblog-rust-backend-pair-arm64-20261126-r16/).

## First acquisition: V0 ARM64 correctness smoke

- Target: `aarch64-apple-darwin`, macOS ARM64, Rust `1.98.1`.
- Test profile: Cargo debug unit-test profile; no benchmark or performance
  instrumentation.
- Interpreter target directory:
  `engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-debug-interpreter`
- Native-baseline target directory:
  `engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-debug-cranelift`
- Build-storage budget: 4 GiB total across the two stable target directories.
  Stop before exceeding this budget; retain matching target directories for
  reuse rather than creating per-run caches.
- Evidence budget: 16 MiB under
  `docs/plan/evidence/runtime-backend-validation/cranelift-interpreter-smoke-arm64-20261123-r1/`.
- Owner: runtime backend validation.
- Completion state: passed-scoped-correctness.
- Retirement plan: keep structured run results, exact test-output excerpts, and
  the manifest with the evidence; keep Cargo products only as stable matching
  build caches. Do not delete active or unarchived evidence.

### V1 first differential cell: same typed CFG

- Implementation: `engine/src/native_baseline.rs` now runs the exact checked
  CFG through `Interpreter` using a separate host/runtime owner and compares its
  result with direct Cranelift execution. The test fails if either the expected
  `42` or backend-to-reference parity changes.
- Validation: native ARM64, `solution-native-baseline`, one test in one process.
  This establishes the first V1 differential cell only; it does not establish
  broader coverage or performance.
- Evidence: `docs/plan/evidence/runtime-backend-validation/cranelift-interpreter-cfg-differential-arm64-20261123-r1/`.

### V1 second differential cell: function-value dispatch

- Implementation: the driver test compiles each source fixture once into a
  checked typed CFG, executes it with a fresh interpreter owner and then a
  fresh Cranelift execution owner, and compares the results.
- Cases: a function value stored in a local; a same-target control-flow merge;
  and a mutable local with two possible function targets.
- Validation: native ARM64 targeted test passed 1/1; all three source-derived
   cases returned `42` in both backends. Evidence:
  `docs/plan/evidence/runtime-backend-validation/function-value-differential-arm64-20261123-r1/`.
  No performance data.

### V1 third differential cell: recursion error and cleanup

- The same source-derived checked CFG is run in an interpreter session and a
  Cranelift session. Both must report `RecursionLimit`; each session then invokes
  `safe()` and must return `7`, proving caller state is reusable after failure.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/recursion-cleanup-differential-arm64-20261123-r2/`.
  The preceding compile-only failure is retained separately as r1.

### V1 fourth differential cell: String Host ABI

- The same source-derived checked CFG passes the exact String literal through
  the declared `intrinsic.text@1` Host ABI. Separate interpreter and Cranelift
  sessions each use an independent host instance; both hosts validate the
  function identity, argument type, and exact string contents and return length
  `21`.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/string-host-abi-differential-arm64-20261123-r1/`.
  No performance data.

### V1 fifth differential cell: Boolean Host ABI

- The same source-derived checked CFG calls `intrinsic.bool@1` with `false`;
  separate interpreter and Cranelift Host instances both receive a Boolean,
  return `true`, and cause the program to return `42`.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/boolean-host-abi-differential-arm64-20261123-r1/`.
  No performance data.

### V1 sixth differential cell: async task outcomes

- The same async checked CFG suspends on `fetch()`. With a successful task
  completion, both backends return `42`; with a rejected task, both propagate
  `HostFailure("fetch failed")`. After each outcome, the same interpreter and
  native sessions invoke `safe()` and return `7`.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/async-task-outcome-differential-arm64-20261123-r1/`.
  No performance data.

### V1 seventh differential cell: cancellation during async suspension

- The host cancels the suspended root task while `fetch()` is awaiting an event.
  Interpreter and Cranelift must both propagate `Cancelled`; each same session
  must then call `safe()` and return `7`.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/async-cancellation-differential-arm64-20261123-r1/`.
  No performance data.

## Success criteria and limits

V0 passes only if the selected interpreter and Cranelift test processes both
return `42`, the native code-generation smoke passes, all processes exit zero,
and the recorded input/test identities match. Failure is retained and diagnosed
at the owning boundary. A pass opens V1; it does not accept the old P1–P7
contracts, prove full VJ semantics, select a permanent implementation language,
or claim performance improvement.

## Mature-system references

- [V8 Sparkplug](https://v8.dev/blog/sparkplug): a deliberately fast baseline
  compiler, interpreter-compatible frames, and attention to startup and
  real-world workloads.
- [V8 Maglev](https://v8.dev/blog/maglev): an intermediate SSA/CFG tier whose
  compile cost, deoptimization state, and runtime benefit are designed together.
- [PyPy architecture](https://doc.pypy.org/en/latest/architecture.html):
  meta-tracing depends on a deliberately structured interpreter/toolchain and
  is not a drop-in JIT recipe for this CFG runtime.
- [Bytecode Alliance Cranelift progress](https://bytecodealliance.org/articles/cranelift-progress-2022):
  a production-used, multi-target backend with differential testing and
  incremental compilation; this motivates evaluation, not automatic adoption.
- [Cranelift JIT module API](https://docs.rs/cranelift-jit/latest/cranelift_jit/struct.JITModule.html):
  executable-memory ownership and function lifetime must be part of the VJ
  backend/resource contract.

## V1 twenty-seventh differential cell: actual router table and one HTTP callback through a test wrapper

- The isolated source fixture copies the actual `std.httpRouter.vj` and appends
  only a test-only `serveForTest` wrapper. That wrapper calls the production
  `compileRoutes` and `dispatch` functions, captures the compiled `Router` in a
  value-mode callback closure, and calls the production `serveHttp` host ABI.
- A fake host service submits one owned `Request` DTO for `/selected`, receives
  the VJ `Response`, releases the retained callback, and completes the server
  task. Interpreter and Cranelift execute the same checked CFG with separate
  runtime/host owners. Both return `1`, observe `/selected` in the selected
  handler, and return a response whose body is `/selected`.
- Cranelift now lowers the bounded `ForEachArray` route-build loop, propagates
  handler summaries through Router captures and async task parameters, creates
  owner-managed value-mode callback closures, and enters both synchronous
  task-returning and async callback targets through compiled native entries.
  The callback is not silently routed through the interpreter in the native
  session. Callback release and task completion are checked in both runs.
- Validation: native ARM64 targeted callback/dispatch differential passed
  1/1. The compileRoute-shaped summary, finite indexed Route dispatch, and
  real-router pre-effect rejection regressions passed 1/1 each in separate
  processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/actual-http-router-compiled-dispatch-arm64-20261123-r1/`.
- Scope limits: this is not a socket/listener test and does not call the public
  `std.httpRouter.serveWithMiddleware` path; its test-only wrapper avoids the
  middleware dynamic-call graph. It does exercise the actual production
  `compileRoutes`, `dispatch`, captured Router callback shape, `serveHttp` ABI,
  one Request, and one Response. Shared-cell and function-valued captures,
  middleware composition, full VJBlog JSON/SQLite behavior, and service parity
  remain open. No performance data or GA point is claimed.
- Disposition: this directly benefits backend-service validation by exercising
  the actual finite route table and callback ownership boundary. The checked
  test makes target propagation, callback delivery, task completion, and
  callback release observable to agents without hiding unsupported behavior.
  Closure/task ABI and aggregate capture analysis add moderate core-runtime
  complexity, so the feature is restricted to bounded value-mode captures and
  static callback targets; the test-only wrapper remains in the test fixture,
  not the standard library. ARM64 differential and focused regressions are
  proportional correctness evidence, not full product acceptance.

## V1 twenty-eighth differential cell: public router serve and middleware callback

- The isolated fixture uses the public `std.httpRouter.serve` entry with the
  real `compileRoutes`, `dispatch`, `serveWithMiddleware`, and
  `composeMiddleware` implementations. An empty middleware array keeps the
  middleware behavior minimal while still exercising the public composition
  path. A fake host delivers one GET `/selected` callback and records the
  returned Response; no listener or socket is opened. The fixture consumes the
  repository's canonical host-module catalogue without duplicate ABI specs.
- Interpreter and Cranelift execute the same checked CFG with independent
  runtime and host owners. Both return the expected server completion value,
  select `/selected`, and produce the matching response body. The callback
  enters the compiled native target; callback release and task completion are
  checked.
- Root cause fixed: interprocedural callable-return summaries now propagate
  function targets through helper return values, allowing the result of
  `composeMiddleware(handler, middleware)` to reach the `serveHttp` callback
  argument. A related empty-target-set panic was fixed at its owning boundary:
  singleton extraction now evaluates `targets[0]` lazily instead of using
  eager `bool::then_some` argument evaluation.
- Validation: the isolated native ARM64 test
  `driver::tests::native_backend_runs_public_http_router_callback_path` passed
  1/1. Evidence, including earlier failed attempts and the passing run, is
  retained under
  `docs/plan/evidence/runtime-backend-validation/public-http-router-serve-callback-arm64-20261123-r5/`.
- The fixture now binds through the canonical production host catalogue. It no
  longer appends duplicate String and router host declarations or gates the
  router binding on a copied host spec. A fresh isolated rerun passed 1/1; the
  exact source snapshot, producer, and run records are under
  `docs/plan/evidence/runtime-backend-validation/public-http-router-serve-callback-arm64-20261123-r6/`.
- Scope limits: this does not open a listener, use sockets, run the VJBlog
  JSON/SQLite workload, or establish full service parity or performance. It
  adds no GA point and does not change any GA ledger.

## V1 twenty-ninth differential cell: nonempty middleware and callable identity flow

- The public router fixture now passes a one-element `[Middleware]` array
  containing a named `passThrough(next) -> next` middleware. The fake host
  delivers one GET `/selected` request; the interpreter and Cranelift execute
  the same checked CFG with independent runtime and host owners and return the
  same completion value and response body. Callback release and server-task
  completion are observed in both runs.
- Root cause: callable-target analysis waited for every store to a loop-carried
  local to have a target set. In `composeMiddleware`, the update call returns
  its `composed` parameter, so its target depends on the same local load whose
  target analysis was waiting on that call result. The resulting cycle kept the
  handler target out of the `serveHttp` callback parameter summary.
- Fix: callable analysis records direct function-parameter returns. It closes
  an unresolved loop-carried store only when every possible callee is proven to
  return the exact local value passed to that parameter; unrelated unknown
  values remain unresolved and fail closed. Nonempty function-array literals
  now retain bounded, statically known named functions, validate their checked
  signatures, and use runtime-owned storage and checked indexing.
- Validation: the isolated native ARM64 differential passed 1/1. Its acquisition
  plan, source snapshot, run output, producer identity, result, and manifest are
  under
  `docs/plan/evidence/runtime-backend-validation/public-http-router-nonempty-middleware-array-arm64-20261123-r3/`.
  This r3 run revalidated the tightened identity summary against exact source
  snapshots; the earlier r2 passing artifact remains separately preserved. The
  prior pre-effect rejection and target-analysis diagnosis remain separately
  archived in their own module directories. No performance data or GA point is
  claimed.
- Scope remains bounded to a nonempty array of named functions with one
  pass-through middleware. Invocation of captured function-valued closures,
  multiple runtime middleware target combinations, listener/socket service
  behavior, and the VJBlog JSON/SQLite workload remain open.

## V1 thirtieth differential cell: VJBlog taxonomy route construction with captured database capability

- The isolated fixture loads the actual VJBlog workspace package and its full
  transitive static-import graph, then calls
  `publicTaxonomyRoutes(Database { token: 23 })`. It checks that all four
  production `Route` values are created under both the interpreter and
  Cranelift from the same checked CFG.
- The test host accepts the checked ABI declarations and fails on every host
  call. No database query, HTTP callback, listener, socket, JSON response, or
  service request occurs in this cell.
- Root cause fixed in the native struct ABI: a capturing closure is represented
  by a native heap handle, but nominal struct lowering labelled every
  function-typed field as `FUNCTION_ID`. The runtime then decoded the closure
  handle payload as a direct function identity and rejected the `Route.handler`
  field. The lowering now preserves the heap-handle representation for
  capturing closure fields, and native nominal structs retain those closure
  values without interning them as direct-function identities.
- Validation: the isolated native ARM64 test
  `driver::tests::native_backend_constructs_real_vjblog_taxonomy_routes_with_database_captures`
  passed 1/1; both backends returned route count `4`. The module result, exact
  source snapshots, producer identity, run output, and manifest are under
  `docs/plan/evidence/runtime-backend-validation/vjblog-taxonomy-route-capture-arm64-20261123-r6/`.
  A second isolated module verified a captured Route handler with an earlier
  host effect: both backends returned `0`, and each independent host observed
  exactly one audit call. Its evidence is under
  `docs/plan/evidence/runtime-backend-validation/capturing-route-handler-after-host-effect-arm64-20261123-r1/`.
  These modules add no GA point or performance data.

## V1 thirty-first differential cell: captured closure field invocation

- An isolated `HandlerSlot` stores a synchronous closure that captures one
  integer, then reads and invokes it through the nominal field. The interpreter
  and Cranelift execute the same checked CFG and both return `42`.
- Root cause fixed at the owning ABI boundaries: struct-field reads re-encode
  closure references as owner-scoped heap handles, and native direct closure
  calls fetch each checked value-mode capture from the matching closure owner
  and append it to the compiled closure entry arguments. The capture helper
  validates closure code identity, capture index, and checked type before
  encoding the value.
- Validation: the isolated ARM64 test
  `driver::tests::native_backend_dispatches_capturing_closure_fields_in_nominal_structs`
  passed 1/1. Acquisition inputs, producer, command output, and manifest are in
  `docs/plan/evidence/runtime-backend-validation/capturing-closure-route-field-dispatch-arm64-20261123-r1/`.
- This proves one statically known synchronous closure with one supported
  value-mode capture. It does not establish the asynchronous VJBlog handler,
  database, JSON, listener, or service path.

## V1 thirty-second differential cell: captured Database value in handler

- The isolated fixture imports the real `std.db.Database` nominal type,
  captures `Database { token: 23 }` in a Route-shaped handler, reads the token
  inside the compiled closure, and invokes the handler through its stored array
  element. Interpreter and Cranelift both return `42` from the same checked CFG.
- Validation: the native ARM64 test
  `driver::tests::native_backend_dispatches_route_closure_with_captured_database_value`
  passed 1/1 using the repository stdlib and independent interpreter/native
  states. Its corrected input snapshot, earlier fixture-resolution failure,
  passing command output, producer identity, and manifest are under
  `docs/plan/evidence/runtime-backend-validation/captured-database-route-handler-arm64-20261123-r1/`.
- This verifies transport and read access for the Database value shape; it does
  not invoke the production VJBlog taxonomy handler or issue a database query.
  The production async handler is covered in a separate later differential;
  production SQLite and HTTP callback delivery remain open.

### V1 thirty-third differential cell: checked unit-enum values

- The native ABI now represents a checked no-payload enum by its variant index
  and lowers exhaustive matching to checked discriminant branches. Payload
  enums remain unsupported and fail closed; this change does not assign them a
  scalar representation.
- Root cause: the native value-tag classifier had no representation for enums,
  and the CFG lowerer did not handle `EnumMatch` or the unreachable exit emitted
  after an exhaustive returning match. The fix validates the checked enum's
  declaration, contiguous variant identities, and zero payloads before using
  the index; the exhaustive match's no-match edge reaches the native error
  block.
- Validation: `driver::tests::native_backend_matches_checked_unit_enum_variants`
  passed 1/1 on native ARM64. The same checked CFG returned `13` under the
  interpreter and Cranelift. The isolated acquisition is recorded in
  `docs/plan/evidence/runtime-backend-validation/unit-enum-differential-arm64-20261123-r1/`.
  This adds no GA point and no performance data.

### VJBlog workspace isolation

- The VJBlog differential helper now creates a per-test temporary workspace,
  copies the package manifest and `src` tree into it, and writes the test entry
  there. It no longer creates temporary source files under the shared
  `vjblog/tests` tree. A native ARM64 differential of the production taxonomy
  route constructor passed 1/1 after this refactor; the workspace acquisition
  is `docs/plan/evidence/runtime-backend-validation/isolate-vjblog-workspace-arm64-20261123-r1/`.

## V1 thirty-fourth differential cell: production VJBlog taxonomy handler

- The production async category handler now runs from its captured Database
  capability through the same checked CFG in a fresh interpreter state and a
  fresh Cranelift state. The isolated test stdlib and workspace are copied into
  per-test temporary directories; each backend receives a separate mock host.
- Root causes fixed in their owning Rust native-baseline boundaries: scalar
  module constants are lowered from their checked constant records, with
  mutable globals still rejected before effects; unit-enum integer
  discriminants are validated and reconstructed as typed enum values at async
  task creation; and nominal-struct storage accepts Float and enum values
  already admitted by its checked field ABI. Non-internable fields remain
  owner-scoped values rather than receiving an incorrect structural key.
- Validation: `driver::tests::native_backend_invokes_vjblog_taxonomy_handler_with_captured_database`
  passed 1/1 on native ARM64. Both backends issued two equivalent SQL calls
  with the captured token `23`, observed response status `200`, constructed
  equivalent JSON response bodies, and returned `200`. The exact command,
  producer identity, source snapshots and output are under
  `docs/plan/evidence/runtime-backend-validation/vjblog-taxonomy-handler-invocation-arm64-20261123-r4/`.
  This adds no GA point and no performance data.
- Scope: the host is an isolated deterministic test double, not SQLite. This
  cell directly invokes the production handler; it does not deliver the
  request through `serveHttp`, open a listener/socket, or establish full
  VJBlog service parity. The next cell delivers one actual VJBlog route
  callback through the public router/`serveHttp` boundary with isolated hosts.

## V1 thirty-fifth differential cell: VJBlog taxonomy route through serve callback

- The production `publicTaxonomyRoutes` route is now exercised through the
  public `std.httpRouter.serve` path. A test-owned HTTP host delivers one
  synthetic `GET /api/categories` callback, receives and releases its response,
  then completes the server task. Interpreter and Cranelift each run in fresh
  state with separate mock hosts and the isolated VJBlog workspace and stdlib.
- Root cause fixed in the Rust Cranelift baseline: captured callable values
  were rejected at dynamic-call lowering and were not represented consistently
  across closure matching, capture loading, task creation, continuation spills,
  and nominal-struct function fields. The baseline now carries captures through
  the async task ABI, preserves function-value spill representation, and derives
  struct field tags from checked callable targets; unsupported mixed target
  sets still fail before effects. No corresponding CPP defect was implicated by
  this Rust Cranelift failure, so the CPP implementation was not changed.
- Validation: `driver::tests::native_backend_serves_vjblog_taxonomy_route_through_http_callback`
  passed 1/1 on native ARM64. Both backends built the same four-route table,
  delivered and released the callback, observed Database tokens `[23, 23]`,
  performed equivalent query calls, and returned HTTP 200 with the expected
  empty-items JSON body. The exact command, producer identity, source snapshots,
  and test output are under
  `docs/plan/evidence/runtime-backend-validation/vjblog-taxonomy-serve-callback-arm64-20261123-r1/`.
  This adds no GA point and no performance data.
- Scope: the callback and database are deterministic test hosts; this does not
  use production SQLite, a listener/socket, or a real network. It validates the
  public router-to-callback execution path, not complete VJBlog service parity.
  The next backend-service cell is the production SQLite/service comparison.

## V1 thirty-sixth verification cell: Rust HTTP router host parity

- The production Rust `ProcessHost` now registers the same
  `intrinsic.httpRouter` ABI as the CPP host and implements route compilation
  and matching with the same immutable trie contract: method-specific roots,
  literal-over-parameter precedence, nonempty parameter segments, and stable
  first-registration behavior for equivalent patterns. `RouteIndex` is an
  opaque runtime value bound to both its checked nominal declaration and its
  owning task arena; a value from another execution instance is rejected.
- The VJBlog callback differential no longer injects a linear route-index
  stub. Its router calls now delegate to the production Rust `ProcessHost`;
  HTTP callback delivery and database queries remain deterministic isolated
  test hosts. Three process-isolated ARM64 tests passed: trie precedence and
  duplicate behavior, task-arena ownership, and the actual public VJBlog
  `/api/categories` callback path with interpreter/Cranelift equivalence.
- CPP was not changed: the inspected CPP host already exposes the matching
  ABI, immutable trie, and owner-bound native resource. This closes the Rust
  host implementation gap without duplicating a second selector. Evidence,
  source snapshots and exact test outputs are under
  `docs/plan/evidence/runtime-backend-validation/rust-http-router-host-arm64-20261123-r1/`.
  This adds no GA point, no performance data, and no full service or SQLite
  acceptance. The isolated production SQLite/service slice is covered by the
  thirty-eighth cell below; broader service coverage remains open.

## V1 thirty-seventh verification cell: Rust ProcessHost database and HTTP ABI

- The Rust ProcessHost now implements the production synchronous database query,
  transactional database batch submission, standard string intrinsics used by
  VJBlog,
  and the five-field HTTP Response shape already enforced by the CPP host.
  Synchronous database reads use SQLite `query_only` on the leased connection
  and restore it before returning it to the pool; a failed restore retires that
  connection. Rust query, execute, synchronous query, transaction statements,
  and batch statements now use the same SQLite authorizer policy as CPP:
  request SQL cannot issue transaction-control, SAVEPOINT, PRAGMA, ATTACH, or
  DETACH actions. Batch execution uses one `BEGIN IMMEDIATE` transaction;
  failed preparation, binding, execution, or commit rolls back before the
  connection can return to the pool. A focused process-isolated test confirms
  PRAGMA rejection through ordinary execute; the other denied actions are
  enforced by the same SQLite callback but are not each separate test cases.
- Process-isolated specialized-interpreter modules passed against fresh SQLite
  files: the batch module rejected an embedded `COMMIT`, rolled back both an
  authorizer rejection and a failing second statement, bound integer parameters,
  and committed a valid two-statement batch. The synchronous-read module
  returned the inserted value; a separate module confirmed that `querySync`
  rejects writes. The production taxonomy HTTP route
  integration test also passed against the five-field Response ABI.
- The test source calls `executeBatchOrNull`, whose public return type is
  `Task<Int?>`. An earlier Cranelift acquisition rejected this result before
  effects; that limitation is superseded by the isolated cross-backend batch
  verification recorded below. No CPP change was needed for this ABI path.
- Validation: ARM64 `cargo check --tests` passed for
  `solution-native-baseline`; isolated database batch and synchronous-read
  process modules passed for the `solution-specialized-interpreter` feature.
  Native-baseline process checks passed for sync-query write rejection,
  connection-configuration SQL rejection, VJBlog taxonomy routing, and
  transaction commit/rollback. Formatting and whitespace checks passed. This
  verification adds no GA point, no performance data, and no full VJBlog
  service parity claim.

## V1 thirty-ninth verification cell: execute rejects row-producing SQL before effects

- C++ `SqliteConnection::execute` checks `sqlite3_column_count` before stepping
  a statement and directs row-producing SQL to `query`. Rust SQLx `execute`
  previously stepped `INSERT ... RETURNING` successfully, creating a
  cross-backend contract mismatch.
- Rust now prepares the statement on the leased SQLite connection and checks
  result-column metadata before execution. Statements with result columns fail
  with the same `Row-producing SQL requires query` rule before the write. The
  transaction execute path applies the same check; ordinary query and batch
  paths retain their own row-handling behavior.
- The isolated ordinary execute regression passed under both
  `solution-specialized-interpreter` and `solution-native-baseline`; the test
  reopens the module-owned database and proves the row count remains zero. A
  separate specialized-interpreter module passed the transaction execute
  nullable-failure contract and committed the still-empty transaction. The
  isolated production taxonomy HTTP service test also passed under both Rust
  backends after the change.
- Exact commands, logs, source diff, and module results are under
  `docs/plan/evidence/runtime-backend-validation/sqlite-execute-row-contract-arm64-20261123-r1/`.
  CPP needed no modification because its pre-effect rejection is already at the
  correct boundary. This closes one Rust parity defect only; it adds no GA
  point, no performance data, and no broader service-parity claim.

## V1 thirty-eighth verification cell: production taxonomy HTTP service slice

- The same selected CLI integration test was run once with
  `solution-specialized-interpreter` and once with `solution-native-baseline`,
  each as a separate ARM64 Cargo test process. Each invocation creates its own
  temporary package, SQLite database, VJ cache, child VJ process, and loopback
  listener. It sends independent GET requests to `/api/tags` and
  `/api/categories`, then checks status, content type, ordering, pagination
  metadata, and the exact JSON bodies against the fixed contract.
- Both runs passed 1/1. Their commands, stdout, stderr, exit codes, and bounded
  result manifest are retained in
  `docs/plan/evidence/runtime-backend-validation/vjblog-taxonomy-production-service-arm64-20261123-r1/`.
- This closes the production SQLite and real listener/callback gap for this
  selected route slice. The test's expected JSON is the contract fixture; it
  does not launch Node.js as a live comparison process. Other VJBlog routes,
  full application parity, performance comparison, and GC/reclamation remain
  outside this cell. It adds no GA point and no performance claim.
- After the latest native aggregate-target propagation changes, the same
  exact-filtered workload was rerun in separate specialized-interpreter and
  native-baseline ARM64 processes; both passed 1/1 with the same fixed response
  contract. Current source snapshots and results are archived in
  `docs/plan/evidence/runtime-backend-validation/vjblog-taxonomy-production-service-arm64-20261124-r2/`.

## V1 forty-second verification cell: native VJBlog feed with nullable SQL rows

- The isolated native ARM64 integration module starts the actual
  `vjblog/src/api/publicFeedRoutes` service with a private SQLite database,
  cache, source fixture, and loopback port. A GET `/api/metadata` request
  returns the exact JSON body and JSON content type, exercising the production
  router callback and `Task<[[SqlValue]]?>` result path. A second GET
  `/api/navigation` reads a page whose `nav_order` is SQL `NULL`; the response
  confirms that the nested native task result preserves payload-free
  `SqlValue::Null` through VJ conversion and JSON serialization.
- Root cause: the CPP value store reserves payload zero for nullable heap
  handles and encodes a slot as `index + 1`; the Rust store encoded slot zero
  directly. Its first heap allocation therefore collided with the null
  sentinel. Rust now uses the same slot-plus-one/generation layout, rejects a
  zero low word, and preserves the sentinel through handle tracing and reuse.
  The native baseline now supports optional single-level heap handles and the
  payload-free `SqlValue::Null` variant used by the real route. C++ required no
  change because its existing implementation already satisfied the shared
  contract.
- Validation on ARM64: the isolated real Feed HTTP module, the interpreter vs
  Cranelift nullable nested-array task differential, and the first-handle
  sentinel unit test each passed 1/1. `cargo fmt --check` and `git diff --check`
  passed. Exact commands, outputs, and source snapshots are retained under
  `docs/plan/evidence/runtime-backend-validation/vjblog-feed-native-nullable-sql-rows-arm64-20261123-r1/`.
- This verifies only the metadata and navigation routes plus nullable SQL/task
  representation; it does not establish all Feed routes, full VJBlog
  compatibility, or any
  performance improvement. It adds no GA point and no performance claim.

## V1 forty-fourth verification cell: lazy Optional<Int> coalescing parity

- The C++ checked-CFG lowering evaluates the right operand only when the
  optional is absent. Rust CFG lowering previously emitted both operands before
  a generic `Binary` instruction, so fallback effects ran eagerly in both the
  interpreter and Cranelift. The mismatch belonged at the shared checked-CFG
  construction boundary, not in either backend's service layer.
- Rust CFG construction now lowers `??` to an explicit null test, Some-only
  `OptionalUnwrap`, None-only fallback block, and typed Phi merge. The
  interpreter unwraps the value directly. Cranelift unwraps heap optionals
  without changing their handle representation and decodes Optional<Int>
  through the execution-owned native value arena. CFG artifact and compiler ABI
  versions advance together so cached eager-coalesce artifacts are rejected.
- Separate isolated ARM64 modules passed 1/1 under `solution-specialized-interpreter`
  and `solution-native-baseline`. Each module verifies a present byte returns
  `90` without invoking fallback and an absent byte invokes its fallback once,
  returns `41`, and creates its own exclusive marker file. Commands, terminal
  output, source snapshots, and manifests are archived in the corresponding
  `interpreter-optional-int-coalesce-arm64-20261123-r1/` and
  `native-optional-int-coalesce-arm64-20261123-r1/` evidence directories.
- C++ already has the intended lazy branch semantics, so it required no code
  change. This closes only this coalescing behavior; it adds no GA point, no
  performance measurement, and no claim of complete optional-type support.

### V1 forty-fifth verification cell: native-value reclamation and root safety

- Root cause: the C++ value store already had mark/prepare/sweep collection,
  while Rust's `NativeValueStore` contained an unconnected sweep operation.
  Rust therefore held native arrays, bytes, structs, and enums until session
  teardown, making live-value quotas behave like cumulative allocation quotas
  in long-running native sessions.
- Rust now runs a bounded pressure sweep at published native safepoints,
  reclaims each value kind through its owner store, and releases the matching
  live-resource counters. Task continuations and currently active native
  frames contribute roots. Resume encoding itself does not initiate collection:
  a native activation can be temporarily moved out of `TaskArena`, so its
  scheduler caller publishes that activation's roots before a due sweep.
- Four separate ARM64 test processes passed 1/1 each: active helper roots stay
  alive through the safepoint, suspended continuation handles keep captured
  closure cells alive, reclaimed values release array/bytes/struct/enum live
  budgets, and a 66,000-iteration array workload completes in one long-lived
  session rather than exhausting the 65,536-handle cap. Interpreter
  `cargo check --tests` also passed on the same ARM64 target.
- Exact commands, per-process stdout/stderr/exit codes, source snapshots,
  target identity, and hashes are in
  `docs/plan/evidence/runtime-backend-validation/native-value-store-safepoint-sweep-arm64-20261123-r1/`.
  This qualifies only the stated native-value pressure-reclamation paths. It
  does not establish general GC correctness, full C++/Rust parity, GA status,
  or performance; it adds no GA point and no performance claim.

### V1 forty-sixth verification cell: actual-router `Task<void>` local and listener

- C++ comparison showed that the component frame stores checked Task-typed
  locals as task-arena handles and traverses them as task roots. Rust Cranelift
  already had the task tag, spill, continuation, decoding, and root mechanisms;
  its local-store admission predicate was the missing implementation boundary.
- Rust now admits ordinary Task-typed local stores and publishes their task
  handle at native safepoints. The isolated same-CFG router module passes in
  the parent and fresh child: interpreter and Cranelift each create their own
  filesystem marker, compile the real route indexes, reach `serveHttp`, and
  stop with the same expected host sentinel.
- A separate isolated ordinary `vj run` module stores and awaits the real
  `httpRouter.serve` task, opens a loopback listener, and serves `GET /health`
  with HTTP 200 and exact body `ok`. Both Cargo parent and fresh child passed.
  Commands, raw outputs, exit codes, source snapshots, and hashes are in
  `evidence/runtime-backend-validation/rust-taskvoid-router-local-arm64-20261125-r2/`.
- This supersedes the earlier rejection as the implementation result for this
  specific Task<void> local and route/listener path. It does not establish
  arbitrary Task values, complete router or service parity, GA completion, or
  performance.

### V1 forty-seventh verification cell: binary filesystem interpreter/Cranelift differential

- Both tests execute the same immutable `BINARY_FILESYSTEM_PROGRAM` source in
  separate ARM64 Cargo processes with isolated packages, seed trees, caches,
  symlinks, and outputs. The source checks byte indexing, slicing, searching,
  UTF-8 conversion, file write/read/metadata, exclusive creation, removal, and
  canonicalized paths through a symlink. Both tests require exit status zero,
  persisted `payload.bin` bytes exactly `ABCD`, and absence of
  `exclusive.bin` after cleanup.
- The specialized interpreter and native-baseline modules each passed 1/1.
  Commands, per-process logs and exit codes, source snapshots, target identity,
  and hashes are retained in
  `docs/plan/evidence/runtime-backend-validation/binary-filesystem-backend-differential-arm64-20261123-r1/`.
- This closes one local filesystem automation differential in the Rust engine.
  It does not compare the C++ product, establish full filesystem parity, or
  cover network automation. No GA point or performance claim is added.

## Cross-scope correctness repair: `removeFile` entry semantics

- The C++ runtime previously called `rmdir` after file removal failed. That
  could delete an empty directory, and a missing path returned false despite
  the public Rust standard-library contract treating it as successful removal.
- The C++ runtime now delegates to one owning helper that removes only regular
  file entries and symbolic-link entries, treats missing paths as success,
  rejects empty/NUL-containing paths, and distinguishes a non-file result from
  an operating-system failure. The ABI wrapper sends operating-system failures
  through the existing structured filesystem error path.
- The Rust host now inspects the directory entry itself instead of following a
  symlink before deletion. It returns false for directories and other
  non-file entries, removes symlinks without touching their targets, treats
  missing paths as success, and continues to propagate operating-system
  failures. Its host path boundary rejects empty and NUL-containing paths.
- ARM64 evidence is isolated by implementation: the C++ helper module and
  guarded product build are recorded in
  [C++ removeFile evidence](evidence/runtime-backend-validation/cpp-remove-file-contract-arm64-20261124-r1/);
  the exact Rust unit selection uses its own Cargo target directory and is
  recorded in
  [Rust removeFile evidence](evidence/runtime-backend-validation/rust-remove-file-contract-arm64-20261124-r1/).
  Both behavior modules passed, and the guarded C++ build exited zero.
- This repairs only the shared file-removal behavior. It does not claim full
  C++/Rust runtime parity, add a V1 completion point, change GA status, or make
  a performance claim.

### `exists` missing-path classification

- The Rust host returns `false` when a path is missing or a parent component
  is not a directory. The C++ checked filesystem entry previously returned
  `false` only for `ENOENT` and surfaced `ENOTDIR` as an error, despite both
  cases meaning that the requested path cannot exist.
- The C++ checked entry now classifies both `ENOENT` and `ENOTDIR` as absent.
  The Rust implementation already had this behavior and required no change.
- The guarded native ARM64 C++ build passed after the change. This is a narrow
  error-classification repair; it adds no V1 completion point and makes no
  broader parity or performance claim.

### Revalidation after aggregate iteration-load propagation

- The production public-router callback differential was rerun after the
  latest native-baseline aggregate iteration-load propagation change. Its
  isolated ARM64 process passed 1/1: interpreter and Cranelift completed the
  same checked CFG, returned matching results, and satisfied callback release
  and server-task completion assertions.
- The acquisition plan, 16 byte-verified source snapshots, separate stdout and
  stderr logs, module result, and test-binary SHA-256 are retained in
  `docs/plan/evidence/runtime-backend-validation/actual-router-target-propagation-arm64-20261124-r1/`.
  The stable ARM64 Cargo target cache remained below its declared 5 GiB budget.
- This revalidates existing public-router callback coverage; it adds no V1
  coverage cell, GA point, performance data, listener/socket coverage, or
  broader service-parity claim.

### Shared directory-creation result semantics

- The two C++ directory-creation entry points had opposite result bugs:
  `std.fs.mkdir` reported failure when the target directory already existed,
  while `io.mkdir` treated every `EEXIST` entry, including a regular file, as
  success. Rust `std.fs.createDirectory` already returns true for an existing
  directory and false for an existing non-directory entry.
- Both C++ entry points now use one helper that reports success only when the
  target is a directory after the operation. `std.fs.mkdir` and `io.mkdir`
  both pass the VJ string's explicit length, preventing an embedded NUL from
  truncating the requested path. This preserves idempotent directory creation,
  rejects existing files and invalid paths, and matches the Rust host's
  empty/NUL path rejection. Rust behavior required no implementation change.
- Independent C++ helper and Rust filesystem-runtime modules each passed 1/1
  in separate processes with separate temporary roots. The C++ module proves
  NUL input does not create a truncated prefix; the Rust module proves invalid
  paths are rejected before directory creation. The updated `io.mkdir`
  translation unit compiles with the length-preserving wrapper. The earlier
  guarded-build attempt stopped because Zig reported
  `build.zig:1:1: error: file contents changed during update`. The test-module
  migration also edits `build.zig`, so it could have overlapped that build;
  the diagnostic does not identify which process changed the file. Once the
  worktree stabilized, the guarded ARM64 product build passed via
  `scripts/maintenance/vj_build.sh`; it produced the checked standard-library
  program and semantic pack with exit status 0. This validates the current
  build graph and product compilation, not runtime behavior of `io.mkdir`.
  The focused acquisition plans, source snapshots, logs, and binary identities
  are retained in the separate
  `cpp-create-directory-contract-arm64-20261124-r3/` and
  `rust-create-directory-contract-arm64-20261124-r3/` evidence directories.
- This is a narrow shared contract repair. It adds no runtime-backend V1 cell,
  GA point, performance data, or full-language parity claim.

### C++ filesystem existence path length

- The legacy C++ `_fs_exists` entry passed `VjNativeString::chars` directly to
  `stat`, so an embedded NUL could make a path for an existing prefix return
  true. The Rust host resolves paths from the full string and rejects empty or
  NUL-containing inputs before checking existence.
- C++ now validates the path against its explicit byte length before `stat`.
  The isolated ARM64 module verifies a real directory is found while an
  embedded-NUL path sharing that directory's prefix and an empty path are
  rejected. The production native-filesystem translation unit compiles with
  the change. The Rust implementation already had the matching input guard,
  so no Rust source change was needed.
- Evidence is in
  `docs/plan/evidence/runtime-backend-validation/cpp-exists-entry-contract-arm64-20261124-r1/`.
  This closes only the C++ exists-path truncation issue; it adds no V1 cell,
  GA point, performance data, or broader filesystem-parity claim.

### C++ filesystem path and byte-content boundaries

- The same length-loss defect existed in the legacy C++ filesystem entry
  points for file reads, metadata queries, copies, renames, absolute-path
  resolution, and file writes. Directory listing also copied overlong input
  into a fixed buffer and could operate on a truncated prefix. Plain and
  checked C++ filesystem APIs now share the same nonempty, exact-length path
  contract before native path operations, and listing rejects overlong paths
  instead of truncating them.
- Write content is length-delimited data, not a C-string path. Synchronous,
  asynchronous, and handle-based write paths now preserve embedded NUL bytes;
  path validation remains strict. This matches Rust's `resolve_path` guard and
  byte-oriented `write_bytes` implementation, so no Rust source change was
  required.
- The independent directory-creation and exists modules pass, and both
  production C++ translation units compile in the isolated ARM64 acquisition
  at
  `docs/plan/evidence/runtime-backend-validation/cpp-filesystem-path-and-write-contract-arm64-20261124-r2/`.
  After unifying the remaining checked/plain path call sites, the current
  `vj_native_fs.cpp` translation unit also passes an isolated ARM64
  syntax-only compile at
  `docs/plan/evidence/runtime-backend-validation/cpp-filesystem-path-contract-tu-arm64-20261124-r6/`.
  The removeFile module passes its isolated ARM64 run at
  `docs/plan/evidence/runtime-backend-validation/cpp-filesystem-remove-entry-contract-arm64-20261124-r2/`.
  The independent write/append module, including NUL path rejection and NUL
  content preservation, passes in
  `docs/plan/evidence/runtime-backend-validation/cpp-filesystem-write-entry-contract-arm64-20261124-r3/`.
  The isolated Rust byte-write parity test passes in
  `docs/plan/evidence/runtime-backend-validation/rust-filesystem-nul-content-arm64-20261124-r1/`;
  it confirms the existing Rust implementation preserves the same payload
  bytes without requiring a Rust implementation change.
  The guarded ARM64 product build now succeeds after the test/build graph
  stabilized. The generated `bin/vj` starts and reports `vjlanguage v1.0.0-rc.1`;
  its binary hash matches the build input receipt. The build and startup record
  is in
  `docs/plan/evidence/runtime-backend-validation/cpp-filesystem-guarded-product-build-arm64-20261124-r1/`.
  This verifies product build integration, not execution of the filesystem
  workload or broad filesystem parity.
- This is a C++ path and content boundary repair only. It adds no V1 cell,
  GA point, performance data, or full-language parity claim.

### C++ `absolutePath` preserves lexical path semantics

- `std.fs.absolutePath` is documented to make a path absolute without resolving
  symlinks; `std.fs.canonicalize` is the separate API that resolves symlinks
  and requires the target to exist. The C++ implementation previously called
  `realpath` and then `weakly_canonical`, so an existing symlink could change
  the meaning of `..` and non-existent paths could take a different fallback.
- C++ now joins relative paths to the current directory and applies lexical
  normalization only. Rust `filesystem_runtime::absolute_path` already uses
  this contract; its implementation is unchanged.
- The isolated ARM64 module first passed 1/1 with 6/6 assertions, then passed
  again on the current worktree with 1/1 case and 8/8 assertions. The current
  module also checks trailing-separator normalization. The updated production
  `vj_native_fs.cpp` translation unit passed an ARM64 syntax-only compile.
- The current `build/tests/doctest.zig` differs from the initial acquisition
  snapshot only in the macOS `secure_random` framework configuration; the
  filesystem target is unchanged. The current-worktree revalidation and its
  exact source snapshot are in
  `evidence/runtime-backend-validation/cpp-absolute-path-contract-arm64-20261124-r2/`;
  the initial acquisition remains in the `-r1` directory.
- Rust's independent trailing-separator module passed 1/1 on ARM64 in
  `evidence/runtime-backend-validation/rust-absolute-path-trailing-separator-arm64-20261124-r1/`.
  This closes one C++/Rust filesystem contract mismatch. The C++ isolated
  module contributes its own GA module point; the Rust unit test is separate.
  This adds no V1 coverage cell, performance result, or full product-runtime
  acceptance.

### C++ `readText` rejects malformed UTF-8 at the filesystem boundary

- The Rust filesystem owner converts file bytes with `String::from_utf8` and
  reports `InvalidData`. The C++ native filesystem helper previously returned
  the raw bytes as `std::string`, deferring rejection to the later VJ string
  constructor. That let an invalid text value cross the filesystem result
  boundary and gave the helper different failure semantics from Rust.
- C++ now validates the completed text buffer in the native filesystem helper
  and returns `illegal_byte_sequence` before publishing malformed text. Valid
  UTF-8 is returned unchanged. Rust production behavior already matched the
  contract and needed no implementation change.
- The independent C++ module passed 1/1 case with 9/9 assertions. The
  independent Rust test passed 1/1 and verified `InvalidData`. Evidence:
  `evidence/runtime-backend-validation/cpp-read-text-invalid-utf8-arm64-20261124-r1/`
  and `evidence/runtime-backend-validation/rust-read-text-invalid-utf8-arm64-20261124-r1/`.
- The C++ module contributes its own GA module point. This adds no V1 coverage
  cell, performance result, or whole-runtime acceptance claim.

### C++ `writeBytesNew` removes a partial file after write failure

- The C++ exclusive-create path previously returned the write error but left
  the newly created, partially written destination in place. A retry then saw
  that stale file and returned the ordinary "already exists" result. Rust's
  `write_bytes_new` already removes the destination after a failed `write_all`.
- C++ now arms an owning path-cleanup guard immediately after `O_EXCL`
  creation and disarms it only after all writes and `close` succeed. The same
  guard keeps private-replacement temporary-file cleanup tied to its owner.
  Rust behavior is already consistent, so its implementation did not change.
- The isolated native ARM64 module forced `RLIMIT_FSIZE` to zero, ignored
  `SIGXFSZ`, and verified both the write error and absence of the partial
  destination. It passed 1/1 case with 6/6 assertions. The source snapshots,
  command, module result, and target identity are in
  `evidence/runtime-backend-validation/cpp-write-bytes-new-failure-cleanup-arm64-20261124-r1/`.
- This repairs one cross-language filesystem failure contract. The C++
  isolated module contributes its own GA module point; it adds no V1 coverage
  cell, performance result, or broader parity claim.

### C++ and Rust `createDirectory` existing-file result

- The Rust implementation returns `false` when the path already names a
  regular file. The C++ component host previously converted the same case to
  an `EEXIST` host error. Its post-`EEXIST` recheck also needed to distinguish
  a newly created directory from a newly created non-directory entry.
- C++ now returns the directory predicate for an entry observed after
  `EEXIST`, and returns `false` for an already existing non-directory. Rust
  now uses that same predicate after `AlreadyExists`, making the result
  independent of whether the entry existed before the first metadata query or
  appeared while directory creation was in progress. Other metadata failures
  still propagate.
- The independent C++ component-filesystem module and Rust runtime module each
  passed on ARM64, one test process per implementation; each verified the
  existing file was preserved and reported false. Evidence is in
  `evidence/runtime-backend-validation/cpp-native-create-directory-existing-file-arm64-20261124-r1/`
  and
  `evidence/runtime-backend-validation/rust-create-directory-idempotence-arm64-20261124-r1/`.
- This aligns one synchronous filesystem result contract. The C++ isolated
  module contributes its own GA module point; the Rust test remains an
  independent correctness check. No V1 coverage cell, performance result, or
  broader parity claim is added.

### C++ component `removeFile` operates on the directory entry

- The Rust and public `std.fs.removeFile` contracts remove regular files and
  symbolic-link entries, including links to directories; a real directory
  remains in place and returns `false`. The C++ component filesystem helper
  used `stat`, which follows links, and returned an error for a link to a
  directory.
- C++ now uses `lstat` for removal classification, unlinks regular-file and
  symbolic-link entries, and returns `false` for other entry types. Other
  filesystem metadata queries continue to follow links. Rust already matched
  the contract and required no source change.
- Separate isolated ARM64 C++ and Rust modules passed. They verify regular
  file removal, real-directory preservation, and removal of symlinks to both
  files and directories without touching their targets. Evidence:
  `evidence/runtime-backend-validation/cpp-native-remove-file-symlink-entry-arm64-20261124-r1/`
  and
  `evidence/runtime-backend-validation/rust-remove-file-entry-contract-current-arm64-20261124-r1/`.
- This aligns one component-host filesystem contract. The C++ isolated module
  contributes its own GA module point. No V1 coverage cell, performance result,
  or broader parity claim is added.

### C++ and Rust filesystem scope replacement ownership

- The failure was path-based cleanup ownership surviving a file generation
  change. A cancelled scope could retain a path after another mutation removed
  its file and a later exclusive create installed a replacement at the same
  path. Rust's synchronous `std.fs` mutations bypassed the async ownership
  ledger and its synchronization; C++ also needed to discard stale records
  when exclusive creation established a new file generation.
- Both implementations now serialize mutating operations and cancellation
  cleanup through 64 path-lock stripes, so unrelated paths do not share one
  global filesystem lock. Rust synchronous `writeBytes`, `writeBytesNew`, and
  `removeFile` use the same resources and path locks as async filesystem
  operations. Successful removal, atomic private replacement, and exclusive
  creation clear stale ownership records before the new generation is tracked.
  C++ uses the same ownership invalidation on remove, private replacement, and
  exclusive creation. If C++ cannot record ownership after creating a file, it
  removes that file before reporting failure.
- The Rust isolated ARM64 regression passed 1/1. The final C++ native ARM64
  `filesystem-scope-replacement` module passed 1/1 with 306/306 assertions; its
  fixed host-linker prerequisite passed 1/1 with 13/13 assertions. The final
  source-matched records are `evidence/runtime-backend-validation/rust-filesystem-scope-replacement-arm64-20261124-r3/`
  and `evidence/runtime-backend-validation/cpp-filesystem-scope-replacement-arm64-20261124-r5/`.
- The C++ runner reports the selected isolated module's own +1 point. The Rust
  test adds no score. This validates only the scoped ownership replacement
  behavior; it does not establish full C++/Rust filesystem parity, add a V1
  coverage cell, or provide performance evidence.

## V1 forty-eighth verification cell: SQLite batch `Task<Int?>` across Rust backends

- The isolated CLI module executes production `executeBatchOrNull` against a
  fresh SQLite file. It checks rejection and rollback of transaction-control
  SQL, rollback after a failing statement, and commit of a valid two-statement
  batch with the returned nullable row count consumed by the caller.
- The same module passed 1/1 in separate native ARM64 processes under
  `solution-specialized-interpreter` and `solution-native-baseline`. This
  confirms the current Cranelift task-resume path correctly carries the
  `Optional<Int>` result; the older pre-effect rejection is no longer current.
  Commands, outputs, producer identity, source snapshots and hashes are in
  `docs/plan/evidence/runtime-backend-validation/rust-database-batch-optional-int-arm64-20261124-r1/`.
- This closes only the SQLite batch and nullable task-result slice. It adds no
  GA point, performance data, C++ parity claim, or full database/service
  acceptance.

## V1 forty-ninth verification cell: SQLite batch trailing-comment parity

- Root cause: C++ `SqliteConnection::compile` accepts SQLite trivia after one
  prepared statement (ASCII whitespace, extra semicolons, `--` line comments,
  and `/* ... */` block comments), then rejects any second statement before
  effects. Rust `execute_statement` previously rejected every non-whitespace
  tail. Consequently a valid batch accepted by C++ failed on the Rust runtime.
- The Rust parser now consumes only the same trailing trivia categories and
  rejects any remaining SQL before binding or stepping the statement. C++ was
  already enforcing the intended contract; its isolated regression test pins
  that behavior rather than changing the production parser.
- The isolated C++ module passed 1/1 with 8/8 assertions. The Rust
  `executes_atomic_database_batches` module passed 1/1 in separate ARM64
  `solution-native-baseline` and `solution-specialized-interpreter` processes.
  It commits statements with both comment forms, rejects a second statement
  without effects, and retains rollback checks for denied transaction-control
  SQL and failed batches.
- Commands, separate stdout/stderr, exact source snapshots and SHA-256 manifest
  are in
  `docs/plan/evidence/runtime-backend-validation/sqlite-batch-trailing-comments-arm64-20261124-r1/`.
- This closes only SQLite batch tail parsing for these three execution paths.
  It does not establish full database/service parity, performance, or overall
  GA completion.

## V1 fiftieth verification cell: SQLite batch cancellation parity

- Root cause: C++ database workers propagate each request's cancellation flag
  into SQLite's progress and busy handlers and check it between batch statements
  and before commit. Rust batch host calls previously submitted no cancellation
  scope, so cancellation could leave SQLite work running and allow a batch to
  commit after its task was cancelled.
- Rust now carries the host task's weak cancellation scope through the service
  command into the SQLite batch owner. The owner installs per-operation SQLite
  progress and busy handlers, checks cancellation before statements and commit,
  clears handlers before rollback, and retires a connection if handler or
  rollback cleanup cannot restore a reusable state. The callback context has a
  stable heap address for its complete registered lifetime.
- The C++ component database test fixture was missing the `StringArray` node
  required by the current database host contract. Adding that contract type
  lets the isolated cancellation module construct the current signature graph.
- Six independent ARM64 processes passed: the cancellation-and-rollback unit
  module and atomic-batch regression module under both Rust
  `solution-native-baseline` and `solution-specialized-interpreter`, plus two
  C++ modules. `active_batch_cancellation` exercises the actual
  `DbExecuteBatchOrNull` API (83/83 assertions), and `active_write_cancellation`
  verifies execute and `RETURNING` cancellation (394/394 assertions). The batch
  test interrupts SQLite, rolls back all writes, and queries the surviving
  connection; the transaction test discards cancelled uncommitted rows, preserves
  unrelated work, and reuses its surviving connection.
- Commands, separated outputs, module results, immutable source snapshots, and
  their SHA-256 manifest are in
  `evidence/runtime-backend-validation/sqlite-batch-cancellation-arm64-20261124-r1/`.
- This closes only the SQLite batch cancellation and rollback slice. It adds no
  V1 coverage cell, performance result, full database/service parity claim, or
  GA completion.

### C++/Rust ordinary SQLite operation cancellation

- Root cause: C++ workers install the operation's cancellation flag in SQLite's
  progress/busy handlers. Rust batch operations already carried a cancellation
  scope, but ordinary asynchronous query/execute host commands dropped the
  caller's scope before reaching the SQLite connection. A cancelled task could
  therefore leave a long query or write running.
- Rust now carries the current task scope through each ordinary asynchronous
  query/execute command and installs a SQLite progress handler for the statement
  lifetime. The handler is removed before the connection returns to the pool;
  the connection is retired if cleanup fails. A statement that completed
  successfully before cancellation remains successful, avoiding a false
  failure report after a committed write.
- Two isolated ARM64 Rust modules passed independently: cancellation interrupts
  a recursive write without committing rows, and cancellation interrupts a
  recursive query while the same connection remains usable for a follow-up
  query. C++ source already contains the corresponding operation-scoped
  cancellation handler; no C++ source was changed for this slice.
- Commands, Rust and C++ source snapshots, and SHA-256 manifests are recorded
  in `evidence/runtime-backend-validation/rust-sqlite-write-cancellation-arm64-20261124-r1/`
  and `evidence/runtime-backend-validation/rust-sqlite-query-cancellation-arm64-20261124-r1/`.
- This closes only ordinary asynchronous SQL query/execute cancellation
  propagation in Rust. Synchronous queries and explicit transaction lifecycle
  operations are outside this slice. It adds no performance result, V1
  coverage cell, or GA point.

### C++/Rust SQLite lock-wait cancellation

- Root cause: SQLite does not invoke its statement progress callback while a
  statement is waiting for a locked database. The Rust query/execute path had
  propagated cancellation and installed a progress callback, but a blocked
  write still waited for the configured busy timeout. Before the fix, the
  isolated ARM64 module took 5.238901042 seconds after cancellation was sent
  25 ms into the wait.
- Rust now installs an operation-scoped SQLite busy handler alongside the
  progress callback under the same locked connection handle. The handler uses
  the same cancellation scope, bounds its backoff by the configured 5-second
  timeout, and retains callback state until both handlers are removed. Pool
  lease entry clears stale handlers before the connection is reused; failed
  cleanup retires the connection. C++ already uses the operation cancellation
  scope in its SQLite busy handler, so no C++ source change was needed.
- Two independent ARM64 modules passed: the blocked write returned within the
  correctness bound of 500 ms, completed in 0.04 seconds, and left no row
  behind; a separate pooled-connection module confirmed that abandoned
  cancellation handlers are cleared before the next query. Evidence and source
  snapshots are in
  `evidence/runtime-backend-validation/rust-sqlite-busy-cancellation-arm64-20261124-r1/`.
- This closes only cancellation during ordinary SQLite lock waits. It is a
  correctness bound, not a performance result; it adds no V1 coverage cell,
  GA point, or full database/service parity claim.

### C++/Rust SQLite transaction-operation cancellation

- Root cause: transaction host calls obtained the caller task's cancellation
  scope, but the Rust host-service commands dropped it. C++ keeps the operation
  cancellation token through SQLite worker execution and retires a transaction
  whose operation is cancelled.
- Rust now carries the scope through transaction begin/query/execute/finish.
  Query and execute install the operation-scoped busy/progress handlers and
  roll back/remove the transaction capability when cancellation is observed.
  Commit uses the busy handler so a lock wait is interruptible; an interrupted
  SQLx transaction schedules rollback when it is dropped. Explicit rollback
  still runs as cleanup after cancellation, then reports the canceled task.
  C++ already implements the corresponding operation-token behavior; no C++
  source change was needed.
- A published transaction capability is now owned by the cancellation scope
  that created it. The host-service runtime periodically removes and rolls back
  transactions whose owner scope was cancelled or released, closing the gap
  between successful begin publication and the interpreter accepting its task
  completion.
- Twelve independent ARM64 processes passed: pool-wait cancellation for query
  and transaction begin, owner cancellation and release after transaction
  publication, commit cancellation during a reader-lock wait, and rollback
  after cancellation; each module ran under `solution-native-baseline` and
  `solution-specialized-interpreter`. Pool-wait cancellation returned before
  the only in-memory connection was released and left no published transaction.
  The owner-scope cases removed the capability and rolled back pending writes.
  Commit cancellation returned within 500 ms and left the uncommitted row
  absent; explicit rollback still released transaction state after cancellation.
  The transaction DDL row-count regression also passed in both configurations.
  Evidence and before/after source snapshots are in
  `evidence/runtime-backend-validation/rust-sqlite-transaction-lifecycle-cancellation-arm64-20261124-r1/`.
- Scoped query, execute, batch, and transaction-begin operations now observe
  cancellation while waiting for pool capacity using a 25 ms poll interval.
  Owner-scope cleanup runs on a 100 ms service maintenance tick, so abandoned
  transactions are rolled back asynchronously rather than at the exact
  cancellation instruction. Full transaction parity, performance, and broader
  service parity remain unproven; this adds no V1 coverage cell or GA point.

### C++/Rust SQLite affected-row count boundary

- Root cause: SQLx's `rows_affected()` delegates to SQLite's
  `sqlite3_changes()`, which reports the previous DML count after statements
  such as `CREATE INDEX`. C++ already compares `sqlite3_total_changes64()`
  before and after execution and returns zero when the total did not change.
- Rust now uses the same before/after total-change test for both ordinary and
  transaction execution, while retaining SQLx's direct affected-row result
  when SQLite reports a change.
- The isolated C++ `sqlite_execute_reports_no_stale_changes_for_ddl` module
  passed 1/1 with 4/4 assertions. The isolated Rust
  `database_runtime::tests::execute_and_transaction_report_zero_for_ddl_after_row_changes`
  test passed 1/1 under both `solution-native-baseline` and
  `solution-specialized-interpreter`; it checks ordinary and transaction DDL
  after a successful insert.
- Commands and immutable source snapshots are recorded in
  `docs/plan/evidence/runtime-backend-validation/sqlite-execute-row-count-arm64-20261124-r1/`.
  This closes one SQLite row-count mismatch only; it adds no V1 cell, GA point,
  performance result, or full database parity claim.

### C++/Rust SQLite non-finite parameter boundary

- Root cause: Rust `bind_parameter` rejected non-finite `SqlValue.Float` values,
  but the lower-level Rust batch binder passed them to SQLite. C++'s shared
  SQLite binder also passed NaN and infinities through. SQLite may coerce NaN
  to SQL NULL, making the same input produce a different observable outcome.
- C++ now rejects non-finite doubles in the shared SQLite bind boundary with
  `SQLITE_MISMATCH`, before stepping the statement. Rust's batch binder applies
  the same finite-value rule already used by its single-statement host path.
- The independent C++ `sqlite_rejects_nonfinite_float_parameters_before_effects`
  module passed 1/1 with 17/17 assertions. It verifies NaN and both infinities
  are rejected by execute and query, the failed writes add no rows, a finite
  float still succeeds, and the connection remains usable.
- The independent Rust
  `database_runtime::tests::batch_rejects_nonfinite_float_parameters_without_effects`
  test passed 1/1 under both `solution-native-baseline` and
  `solution-specialized-interpreter`, each in its own ARM64 process. It verifies
  all three non-finite values are rejected and leave the table empty.
- Commands and immutable source snapshots are recorded in
  `docs/plan/evidence/runtime-backend-validation/sqlite-nonfinite-float-parameters-arm64-20261124-r1/`.
  This closes one cross-language SQLite parameter contract mismatch only; it
  adds no V1 cell, GA point, performance result, or full database parity claim.

### C++/Rust SQLite single-statement execution boundary

- Root cause: the C++ SQLite connection prepares one statement and rejects a
  non-trivia tail before executing it. Rust's query paths preflighted only the
  first statement's result shape, while SQLx can execute the remaining
  semicolon-separated statements from the same query string. A request could
  therefore mutate the database in Rust where the corresponding C++ request
  was rejected.
- Rust now checks SQLite's `sqlite3_prepare_v3` tail before any query or execute
  path proceeds. It accepts only the same trailing whitespace, semicolons, and
  SQL comments accepted by the C++ connection, finalizes the preflight statement,
  and rejects a second statement before effects. This is shared by ordinary,
  synchronous, and transaction query/execute paths.
- The isolated C++ `sqlite_query_rejects_second_statement_before_effects`
  module passed 1/1 with 6/6 assertions and confirmed the second statement did
  not delete the existing row. Four independent Rust modules passed under both
  `solution-native-baseline` and `solution-specialized-interpreter`; they cover
  ordinary execute, query, synchronous query, and transaction query rejection.
- Commands and immutable source snapshots are recorded in
  `docs/plan/evidence/runtime-backend-validation/sqlite-single-statement-parity-arm64-20261124-r1/`.
  This closes the single-statement boundary for these SQLite entry points only;
  it adds no V1 cell, GA point, performance result, or full database/service
  parity claim.

### C++/Rust SQLite empty and NUL SQL input boundary

- Root cause: the Rust preflight treated empty or NUL-containing SQL as if it
  had no result columns. SQLx accepts a no-statement query as an empty operation,
  while its SQLite parser can observe a valid prefix before an embedded NUL.
  C++ rejects empty, NUL-containing, and comment-only SQL before execution.
- Rust now rejects empty and NUL-containing input before SQLite preparation and
  rejects successful preparation that produces no statement. Syntax errors
  remain delegated to SQLx for its normal diagnostic.
- The isolated C++ `sqlite_rejects_sql_without_a_statement` module passed 1/1
  with 7/7 assertions, and `sqlite_rejects_nul_sql_before_effects` passed 1/1
  with 6/6 assertions. Rust equivalents passed 1/1 under both
  `solution-native-baseline` and `solution-specialized-interpreter`, each in
  its own ARM64 process. The NUL case proves a valid INSERT prefix is not
  applied.
- Commands and immutable source snapshots are recorded in
  `docs/plan/evidence/runtime-backend-validation/sqlite-empty-and-nul-sql-arm64-20261124-r1/`.
  This closes only these SQLite input-validation mismatches; it adds no V1 cell,
  GA point, performance result, or full database/service parity claim.

### C++/Rust SQLite foreign-key enforcement

- Root cause: SQLx enables SQLite foreign-key enforcement by default, while
  SQLite itself defaults it off and the C++ connection setup did not override
  that default. Identical inserts into a schema with a foreign key therefore
  had different outcomes across backends.
- C++ now enables and verifies `PRAGMA foreign_keys=ON` before installing the
  request authorizer. Rust explicitly enables the same setting in its
  `SqliteConnectOptions`, keeping the contract independent of SQLx defaults.
- The isolated C++ `sqlite_enforces_foreign_keys_for_each_connection` module
  passed 1/1 with 10/10 assertions. The Rust equivalent passed 1/1 under both
  `solution-native-baseline` and `solution-specialized-interpreter`, in
  separate ARM64 processes. Each backend rejects an orphan child row without
  mutation, then accepts it after inserting the parent.
- Commands and immutable source snapshots are recorded in
  `docs/plan/evidence/runtime-backend-validation/sqlite-foreign-key-enforcement-arm64-20261124-r1/`.
  This closes one connection-configuration mismatch only; it adds no V1 cell,
  GA point, performance result, or full database/service parity claim.

### C++/Rust filesystem ownership identity across path aliases

- A tracked file generation could be removed through one spelling (`sub/../file`) and recreated through another (`file`). The old cancellation record still referred to the first spelling, so cancelling its creator scope could unlink the replacement. The same path-string identity bug existed in both filesystem owners.
- Both implementations now key ownership and mutation locks by the resolved parent directory plus the final entry name. Resolving only the parent preserves final symbolic-link entry semantics while unifying aliases through `.`/`..` and parent-directory symlinks. Filesystem operations still use the requested path.
- The isolated Rust ARM64 regression passed 1/1. The isolated C++ ARM64 `filesystem-scope-alias-replacement` module passed 1/1 with 281/281 assertions; its independent host-linker prerequisite passed 1/1 with 13/13 assertions. Module-specific source snapshots, commands, and results are archived under `rust-filesystem-scope-alias-replacement-arm64-20261124-r1/` and `cpp-filesystem-scope-alias-replacement-arm64-20261124-r1/`.
- Only the C++ module contributes its own GA point. This closes the path-alias replacement case only; it does not establish full filesystem parity or performance.

### C++/Rust SQLite TEXT UTF-8 boundary

- Root cause: SQLite can store arbitrary bytes in a `TEXT` value. Rust decodes
  SQL TEXT into `String` and rejects invalid UTF-8, while the C++ connection
  previously copied those bytes directly into its string alternative.
- C++ now validates SQLite TEXT bytes before constructing `SqliteValue`; an
  invalid value fails with `SQLITE_MISMATCH`. Rust already rejected the same
  value during SQLx string decoding; its isolated regression test confirms the
  behavior and verifies a subsequent valid query still works.
- The isolated ARM64 C++ module `sqlite_query_rejects_invalid_utf8_text` passed
  1/1 with 6/6 assertions, including a successful valid-text query after the
  rejected result. The isolated Rust
  `database_runtime::tests::query_rejects_invalid_utf8_text` test passed 1/1.
- Module-specific commands, source manifests, snapshots, and results are
  recorded under `docs/plan/evidence/runtime-backend-validation/` in the
  corresponding `*-sqlite-text-utf8-arm64-20261124-r1/` directories. The C++
  module contributes one GA point; this closes only the SQLite TEXT decoding
  mismatch and does not establish full database parity or performance.

### C++/Rust SQLite default storage profile

- Root cause: the C++ default `RollbackFull` profile explicitly switches an
  existing file to `journal_mode=DELETE` and verifies `synchronous=FULL`.
  SQLx leaves `journal_mode` unset by default, so Rust preserved a file's
  existing WAL mode even though the corresponding C++ open changed it to
  rollback journaling.
- Rust now explicitly selects `SqliteJournalMode::Delete` and
  `SqliteSynchronous::Full` at the shared pool-open boundary. This applies to
  every connection created by that pool.
- One isolated ARM64 module seeded an existing database as WAL, opened it
  through the Rust runtime, and checked two separate pool connections. Both
  reported `journal_mode=delete` and `synchronous=2` under
  `solution-native-baseline` and `solution-specialized-interpreter`, each in a
  separate process.
- A second independent module opened `sqlite::memory:` under both backends and
  confirmed that SQLite retained `journal_mode=memory` and
  `synchronous=2` (FULL).
- Commands, source snapshots, binary identities, and results are in
  `docs/plan/evidence/runtime-backend-validation/sqlite-default-storage-policy-arm64-20261124-r1/`.
  This aligns the Rust open path with the C++ default profile only; it does not
  claim Rust support for C++'s WAL or PERSIST profiles, full database parity,
  performance, or a V1/GA point.

### C++/Rust SQLite URL filename boundary

- Root cause: both C++ database service owners strip only the `sqlite:` scheme
  and pass the remaining bytes as the filename. Rust used SQLx's URL parser,
  which percent-decodes the path and applies options such as `?mode=ro`; the
  same VJ URL could therefore open a different path or mode across runtimes.
- Rust now validates the scheme and nonempty NUL-free suffix, then passes the
  suffix verbatim to `SqliteConnectOptions::filename`. The in-memory pool
  decision now checks for the exact `:memory:` filename, matching C++.
- An isolated ARM64 module created and wrote a private file whose literal name
  ended in `?mode=ro`. It passed 1/1 under both
  `solution-native-baseline` and `solution-specialized-interpreter`, in
  separate processes.
- Commands and source snapshots are in
  `docs/plan/evidence/runtime-backend-validation/sqlite-url-filename-contract-arm64-20261124-r1/`.
  The C++ boundary already matched this contract, so no C++ change was needed.
  This closes only the filename-suffix interpretation mismatch; it adds no V1
  cell, GA point, performance result, or full database parity claim.

### C++/Rust SQLite close admission and operation lifetime

- Root causes: Rust pool close did not wait for operations already admitted;
  the host receiver also spawned work before reserving admission, so a later
  close command could win the race before an earlier-received query was polled.
  Transaction commands could not reserve admission by awaiting the transaction
  map, because transaction execution holds that Tokio mutex across SQL awaits
  and would block reception of unrelated commands.
- Rust now gives each database pool a shared lifecycle gate and RAII operation
  leases. The service receiver reserves a pool lease before spawning each
  database operation. Each task retains a completion lease through enqueueing
  its host completion event, so close cannot overtake earlier received work.
  Close removes the capability and marks that owner closing at command
  reception, waits for admitted async-operation and completion leases, rolls
  back remaining transactions, then closes the pool. Transaction begin checks the closing
  state before publishing its capability and rolls back if close has started.
- Transaction operations use a separate, short-held token-to-pool admission
  index. The receiver can reserve without awaiting the global
  transaction execution mutex; transaction SQL and lifecycle remain owned by
  the existing transaction map. Completion, database close, and periodic
  cancellation pruning remove stale index entries.
- Four isolated ARM64 modules passed under both
  `solution-native-baseline` and `solution-specialized-interpreter`, each in
  separate Cargo processes: close waits for an admitted query; close waits for
  a pre-spawn admission and its completion lease; transaction admission does
  not wait for the transaction execution lock; and a begin blocked on the sole
  in-memory connection is rolled back without publishing a capability after
  close begins.
- Evidence and source snapshots are in
  `docs/plan/evidence/runtime-backend-validation/sqlite-close-admitted-query-arm64-20261124-r1/`,
  `docs/plan/evidence/runtime-backend-validation/sqlite-close-admitted-begin-arm64-20261124-r1/`,
  `docs/plan/evidence/runtime-backend-validation/sqlite-close-command-admission-order-arm64-20261124-r1/`,
  and
  `docs/plan/evidence/runtime-backend-validation/sqlite-close-transaction-index-arm64-20261124-r1/`.
  The existing C++ admission/close owner already satisfies this ordering; no
  C++ source change was necessary. This closes the Rust close-vs-in-flight
  operation boundary only; it does not establish complete database parity,
  performance, or a V1/GA point.

### C++/Rust SQLite duplicate-close capability admission

- The C++ component service accepted another `DbClose` for a database after
  the first close had synchronously stopped admission. Its worker intentionally
  permits close jobs on a closing pool, so each repeated call could add another
  close waiter. Rust removes the database token from its pool registry before
  beginning close; a repeated call is rejected as a stale or invalid capability.
- C++ now rejects `DbClose` at the component capability boundary when the
  resource is already closing, using the same stale-capability diagnostic as
  Rust. No Rust production change was needed because `start_close` already
  removes the capability before marking the pool closing.
- The isolated native ARM64 module `duplicate_database_close_is_rejected`
  passed 1/1 test with 38/38 assertions and contributed its own GA module
  point. It verifies that the first close completes and a second close cannot
  publish another Task. Evidence and source snapshots are archived in
  `docs/plan/evidence/runtime-backend-validation/cpp-rust-sqlite-duplicate-close-arm64-20261124-r1/`.
- This closes repeated close admission only; it does not establish complete
  SQLite/backend parity, performance, or full V1/GA acceptance.

### C++/Rust SQLite synchronous-query admission after close

- C++ `ComponentDatabaseService::query_sync` used
  `DatabaseResource::acquire_accepted`, which bypasses the resource-level
  `closing_` check intended for work admitted before close. A synchronous query
  arriving after close admission could therefore acquire another pool
  connection while close waited for existing work. Rust's `query_sync` obtains
  an operation lease through `get_admitted_pool`, which rejects a closing
  database before acquiring a connection.
- C++ now uses ordinary `DatabaseResource::acquire` for the synchronous query,
  enforcing the close gate at the resource owner, and maps an already-closed
  capability to the same stale-capability diagnostic returned by Rust. Rust
  already satisfies the lifecycle contract and required no source change.
- The isolated native ARM64 module
  `synchronous_query_is_rejected_after_close_admission` passed 1/1 with 46/46
  assertions. It holds one connection from a file-backed pool, admits close,
  then verifies that a synchronous read is rejected while another connection
  remains available. Evidence and source snapshots are archived in
  `docs/plan/evidence/runtime-backend-validation/cpp-rust-sqlite-sync-query-close-admission-arm64-20261124-r1/`.
- This closes only synchronous-query admission after close; it does not
  establish complete SQLite/backend parity, performance, or full V1/GA
  acceptance.

### V1 fifty-first verification cell: mutable array append preserves copy snapshots

- Root cause: the Rust Cranelift append helper mutated the array stored in an
  owner-local handle slot. Copying a handle into a second VJ local therefore
  caused both locals to observe the append. The interpreter instead performs
  copy-on-write on the mutated local, and C++ `ValueStore::array_append` creates
  a new array handle and returns it through the updated value.
- Rust now copies the array's immutable backing values, appends the new element,
  allocates a fresh owner-local array handle, and writes that returned handle
  back to the generated local variable. Other aliases retain their prior array
  version. The C++ owner already had this behavior, so no C++ production change
  was needed.
- The isolated same-checked-CFG differential reproduced the mismatch before
  the fix: interpreter returned `12` while Cranelift returned `22`. After the
  fix, both return `12`. Four separate compatibility modules also passed for
  integer arrays across safepoints, string-array append/index, nominal
  struct-array append/index, and transient-array reclamation.
- Commands, source snapshots, and SHA-256 manifests are in
  `docs/plan/evidence/runtime-backend-validation/native-array-append-copy-snapshot-arm64-20261124-r1/`.
  This closes the copied-local append snapshot case only; it does not establish
  all mutable-array semantics, complete backend parity, performance, or full
  V1/GA acceptance.

### V1 fifty-second verification cell: public HTTP router callback with the production route index

- Root cause in the earlier callback fixture: its test host returned a source
  RouteIndex containing only routeCount and hard-coded GET /selected as the
  match result. The fixture therefore bypassed the production route trie and
  could not prove dynamic path matching.
- The isolated host now builds and owns the same HttpRouteIndex used by the
  production host, validates its task owner, and calls its matcher. The single
  callback request uses /users/4%32; the real std.httpRouter path extracts the
  dynamic parameter and the production URL decoder returns "42".
  Interpreter and Cranelift execute the same checked CFG and both return 1;
  the callback response is checked for status 13 and body "42", and the test
  verifies callback release and server-task completion.
- Validation: the ARM64 module passed 1/1 in its own Cargo test process;
  formatting and scoped diff checks passed. Source snapshots, command, result,
  and SHA-256 manifest are in
  docs/plan/evidence/runtime-backend-validation/actual-http-router-callback-route-index-arm64-20261124-r1/.
- This exercises the production standard-library compileRoutes,
  serveWithMiddleware, and dispatch bodies plus production route-index
  matching and path decoding. The test host still supplies the serveHttp
  request/event boundary; it opens no listener or socket. It is not full
  network-service parity, a performance result, or full V1/GA acceptance.
- After the aggregate handler-target propagation change, the same isolated
  callback differential was rerun on native ARM64 with the exact-filtered
  `driver::tests::native_backend_runs_public_http_router_callback_path`
  selector and passed 1/1. Current source snapshots and the retest result are
  archived separately in
  `docs/plan/evidence/runtime-backend-validation/actual-http-router-callback-route-index-arm64-20261124-r2/`.

### V1 fifty-third verification cell: one real HTTP callback reaches the dynamic route handler

- A focused CLI module starts an ordinary VJ HTTP server on a leased loopback
  port and sends exactly one request to `/users/4%32`. The production
  `std.httpRouter` compiler, route index, dispatcher, HTTP listener, callback
  bridge, and path decoder participate. The response is checked for status
  200 and body `id=42 path=/users/4%32`.
- The module passed 1/1 under both `solution-native-baseline` and
  `solution-specialized-interpreter`, each in an exact-filtered Cargo process
  with its own temporary package/cache and target-specific build directory.
- The first native run exposed a stale three-field `Response` initializer in
  the existing CLI fixture after the HTTP ABI added `filePath` and
  `removeFileAfterOpen`. The fixture now supplies the empty-file defaults;
  both backend runs then passed.
- Commands, raw stdout/stderr, and source snapshots are archived in
  `docs/plan/evidence/runtime-backend-validation/native-http-single-callback-arm64-20261124-r1/`.
- This proves one loopback request/response through the native-baseline and
  interpreter configurations. It does not establish performance, concurrent
  HTTP behavior, external deployment, full backend parity, or full V1/GA
  acceptance.

### V1 fifty-fourth verification cell: Rust route index matches the C++ linear contract

- The C++ route index module passed its linear-reference test through the
  guarded ARM64 Zig target. It completed 106,400 doctest assertions, including
  106,398 route lookups over the finite pattern/path/method matrix and
  deterministic generated route sets.
- Rust now has a single isolated unit module using an independent linear
  matcher. It passed 1/1 and 106,398 reference lookups over the same finite
  matrix, plus deterministic generated route sets and empty, owned-index,
  method-case, and deep-path cases.
- No routing mismatch was found, so neither production matcher needed a
  behavior change. Source snapshots, command output, and SHA-256 manifest are
  archived in
  `docs/plan/evidence/runtime-backend-validation/http-route-index-cpp-rust-reference-parity-arm64-20261124-r1/`.
- This verifies route-selection semantics at the C++ and Rust index owners; it
  does not claim end-to-end C++/Rust service parity, performance, or full
  V1/GA acceptance.

### V1 fifty-fifth verification cell: C++ and Rust URL path-segment decoding

- The C++ URL decoder contract now has one production helper,
  `url_detail::decode_path_segment`, shared by the regular URL host, inline
  host, and compiled host. This removes three separate compositions of percent
  decoding and UTF-8 validation that could drift independently.
- The isolated C++ doctest and filtered Rust unit test both pass on native
  ARM64. They cover literal `+`, one-pass percent decoding, valid UTF-8,
  malformed escapes, truncated encodings, overlong encodings, surrogates, and
  code points above U+10FFFF. C++ passed 15/15 assertions; Rust passed 1/1
  test.
- No C++/Rust contract mismatch was observed. The pure C++ helper extraction
  centralizes existing behavior; Rust production behavior did not need a
  change. Source snapshots, exact commands, outputs, and SHA-256 manifest are
  archived in
  `docs/plan/evidence/runtime-backend-validation/url-path-segment-cpp-rust-contract-arm64-20261124-r1/`.
- This verifies the shared decoder contract and unit-level parity. It does not
  claim complete C++/Rust HTTP service parity, performance, or full V1/GA
  acceptance.

### V1 fifty-sixth verification cell: duplicate JSON object members retain order

- The Rust JSON visitor previously indexed object members by key and replaced
  an earlier value when the input repeated a key. The C++ JSON host and VJ's
  sequence-shaped `JsonValue.Object([JsonField])` preserve every member in
  input order. Rust now appends each visited member, matching that contract.
- The atomic C++ doctest round-trips
  `{"dup":1,"middle":0,"dup":2}` byte-for-byte and passed 1/1 test with
  8/8 assertions. The isolated Rust regression checks all three ordered
  members and the same serialized output; it passed 1/1 test. Both ran on
  native ARM64 in separate processes.
- Exact commands, source snapshots, results, and SHA-256 manifest are archived
  in
  `docs/plan/evidence/runtime-backend-validation/json-duplicate-key-order-cpp-rust-arm64-20261124-r1/`.
- This verifies only duplicate-member preservation and ordering across these
  parse/stringify paths. It does not establish broad JSON parity, service
  parity, performance, or full V1/GA acceptance.

### V1 fifty-seventh verification cell: JSON numeric representation parity

- The C++ `JsonValueHost` and `ComponentJson` encoders used `snprintf("%.17g")`,
  while Rust's JSON serializer emitted the shortest round-trip representation.
  That made equivalent Float values produce different JSON bytes and encoded
  negative zero as `-0`, which reparses as an Integer. Both C++ owners now use
  one shared shortest-round-trip formatter that appends `.0` when needed to
  retain the Float representation.
- C++ already converts positive unsigned integer tokens above `i64::MAX` to
  Float. Rust previously rejected those values; its JSON visitor now uses the
  same Integer/Float boundary. The literal `9223372036854775808` serializes as
  `9.223372036854776e+18`, and negative zero remains `-0.0`.
- Independent ARM64 C++ modules passed: the focused JsonValueHost numeric
  contract (78/78 assertions) and a dedicated ComponentJson Float-text module
  (75/75). The isolated Rust module passed 1/1. The corpus covers exponent
  notation thresholds, multi-digit mantissas, positive and negative values,
  over-range unsigned integers, and negative zero. Both C++ owners emit the
  Rust spellings; ComponentJson's focused check runs separately from its
  broader ownership and allocation tests.
- Exact commands, source snapshots, outputs, and SHA-256 manifest are archived
  in
  `docs/plan/evidence/runtime-backend-validation/json-integer-range-cpp-rust-arm64-20261124-r1/`.
- The boundary checks exposed two `to_chars` formatting differences: negative
  exponent zero-padding (`1e-06` versus Rust's `1e-6`) and notation selection
  (`1e-5`/`1e+15` versus Rust's `0.00001`/`1000000000000000.0`). The shared C++
  formatter now expands scientific notation to decimal in the tested exponent
  interval -5 through 15, and removes leading zeroes from exponents outside
  that interval. A second test caught exponent handling being skipped for a
  mantissa containing a decimal point; the formatter now records that point
  and continues through exponent conversion. The three implementations pass
  the same tested numeric corpus. This closes only the tested integer-boundary
  and Float-text mismatches; it does not establish complete JSON parity,
  service parity, performance, or full V1/GA acceptance.

- A supplemental native ARM64 differential compared the production C++ float
  formatter with the locked Rust `serde_json` serializer for 15,000 finite
  `f64` bit patterns, including exponent thresholds, subnormal/normal edges,
  varied powers-of-ten mantissas, and a deterministic random corpus. All 15,000
  serialized number texts matched byte-for-byte. Input, exact helper snapshots,
  separate process outputs, runner, and hashes are archived in
  `docs/plan/evidence/runtime-backend-validation/json-float-format-random-differential-arm64-20261124-r1/`.
  This adds no V1/GA cell and does not prove complete JSON parity.

### V1 fifty-eighth verification cell: invalid JSON fails consistently

- The Rust `std.json.parse` contract reports malformed input as a runtime
  error, but both C++ typed JSON owners converted parser failure into
  `JsonValue::Null`. `JsonValueHost::parse`, `ComponentJson::parse`, and the
  bounded ComponentJson host path now return failure before publishing any
  value. `std.json.parseValue` documents the same invalid-input behavior;
  Rust's parser already followed it.
- Independent C++ modules passed for `JsonValueHost` and both ComponentJson
  parse entry points. Each rejects `{` with `invalid JSON`; the JsonValueHost
  sentinel remains unchanged, and a failed ComponentJson construction can
  subsequently parse `null`. The broader owner modules also passed with
  malformed inputs checking `isValid == false` and parse failure.
- The isolated Rust parser test passed 1/1. C++ owner modules passed 9/9 and
  11/11 focused assertions; broader JsonValueHost and ComponentJson modules
  passed 465/465 and 656/656 assertions respectively. Each module ran in its
  own process on native ARM64.
- Exact commands, source snapshots, and SHA-256 manifest are archived in
  `docs/plan/evidence/runtime-backend-validation/json-parse-error-cpp-rust-arm64-20261124-r1/`.
- This verifies the selected malformed-input/error-publication boundary only;
  it does not establish full JSON parity, service parity, performance, or full
  V1/GA acceptance.

### V1 fifty-ninth verification cell: JSON string encoding uses one C++ owner

- `JsonValueHost` and `ComponentJson` had separate JSON string escaping loops;
  only `JsonValueHost` validated UTF-8 before serialization. The duplicate
  implementation could drift, and ComponentJson depended on the String
  construction boundary to guarantee valid UTF-8. Both encoders now use the
  shared `json_string.hpp` validator and appender while retaining their
  owner-specific error messages. ComponentHeap continues to reject invalid
  UTF-8 at String construction.
- Two isolated native ARM64 C++ modules passed independently: JsonValueHost
  (34/34 assertions, including rejection without publishing an invalid
  string) and ComponentJson (32/32 assertions, including rejection at the
  ComponentHeap String boundary). The isolated Rust string contract passed
  1/1 test. The fixed corpus covers controls, quotes, backslashes, UTF-8,
  U+2028/U+2029, and HTML-sensitive characters.
- Commands, source snapshots, results, and SHA-256 manifest are archived in
  `docs/plan/evidence/runtime-backend-validation/json-string-encoding-cpp-rust-arm64-20261124-r1/`.
- This verifies the selected escaping and UTF-8 boundaries only; it does not
  establish complete JSON/backend parity, service parity, performance, or
  full V1/GA acceptance.

### V1 sixtieth verification cell: UTC date-time host contract

- C++ ordinary-host and component-host UTC formatting had separate
  implementations. The component path rejected an empty format, accepted an
  embedded-NUL format by truncating it, and narrowed timestamps without the
  ordinary host's `time_t` range check. Both C++ paths now use one formatter.
  Rust's parse and format helpers explicitly reject embedded NUL, matching the
  C++ string boundary. Chrono also required complete date/time fields while
  C++ `std::get_time` starts from the Unix epoch fields; Rust now fills only
  absent fields with those same defaults and rejects the date directives that
  C++ explicitly refuses to interpret. Chrono also accepts leap-second value
  60 and normalizes it into the next timestamp, while the C++ host rejects
  every second above 59. Rust now checks the parsed second before Chrono's
  conversion so it preserves the C++ boundary. Chrono also recognizes its
  fractional-second and extended timezone directives (`%f`, `%.f`, `%:z`, and
  `%+`), which `std::get_time` rejects. Fractional seconds cannot be preserved
  by the integer-seconds return type, and Chrono's naive conversion does not
  reconcile parsed offsets; the Rust directive scan now rejects these
  extensions, including width and colon modifiers, before conversion.
- Independent native ARM64 modules passed: the C++ ordinary date-time host
  (240/240 assertions in the latest run), the isolated component host-handoff
  module (21/21 assertions; 196 unrelated cases skipped), and the Rust datetime
  contract (1/1 Cargo test before the latest formatter additions). The
  component module compiled the production executor after its formatter was
  routed through the shared helper; that selected case does not execute the
  datetime host branch. C++ and Rust both cover empty format,
  epoch formatting/parsing, year-only and date-only input, invalid dates,
  rejected timezone/week/year-day directives, and embedded NUL. Both reject
  hour 24, minute 60, second 60, `%f` fractional seconds, `%:z` offsets, and `%+`
  RFC3339 input; Rust also checks the `%.f` fraction form. C++ additionally
  checks timestamp overflow.
- Commands, source snapshots, results, and SHA-256 manifest are archived in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-contract-cpp-rust-arm64-20261124-r1/`.
- The leap-second normalization repro, Rust repair, and updated Rust test are
  archived separately in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-second-range-cpp-rust-arm64-20261124-r2/`.
- Chrono-only fractional/offset directive boundaries and their Rust rejection
  are archived separately in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-format-extension-cpp-rust-arm64-20261124-r3/`.
- Date-time formatting also had a cross-platform dialect mismatch. macOS
  `strftime` emitted `%f` as `f`, `%.3f` as `.3f`, `%:z` as `:z`, and `%z` as
  `+0800` for a `gmtime_r` calendar; Linux glibc emitted `%z` as `+0000` but
  `%Z` as `GMT`, while Chrono uses UTC and emits `%Z` as `UTC`. C++ now expands
  UTC timezone directives to canonical `+0000`, `+00:00`, `+00:00:00`, `+00`,
  and `UTC` before calling `strftime`; Rust retains the equivalent Chrono UTC
  directives. Both implementations reject fractional seconds, RFC3339 `%+`,
  unsupported timezone modifiers, and incomplete directives before formatting.
  Isolated ARM64 modules pass: C++ 214/214 assertions and Rust 1/1 test. A
  Docker x86_64 correctness run both reproduces the glibc `%z`/`%Z` mismatch
  and compiles/calls the production C++ formatter, which returns the canonical
  UTC spellings; it is not performance evidence.
  The exact probe output, source snapshots, test results, and hashes are in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-format-output-cpp-rust-arm64-20261124-r4/`.
- A native macOS dialect probe found two directives that differed despite the
  same UTC epoch input: libc `strftime` returned local-time-derived `-27000` for
  `%s` and literal `P` for `%P`, while Chrono returned Unix second `0` and `am`.
  The C++ host now expands `%s` from the input timestamp and `%P` from its UTC
  hour before calling libc; the Rust host retains Chrono's matching semantics.
  Both reject modifiers on these directives. The updated isolated C++ module
  passed 240/240 assertions. A fresh rustc harness compiled the exact current
  Rust host helper bodies against the locked Chrono artifact and passed seven
  formatter assertions; the full Cargo unit target was not rebuilt because
  Cargo target-cache usage exceeds the plan budget. Probe source and output,
  production source snapshots, test results, and hashes are archived in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-format-libc-directives-cpp-rust-arm64-20261124-r5/`.
- A focused C++/Rust contract review found one remaining parse mismatch: C++
  rejects an empty input or empty format, while Rust Chrono treats an empty
  format as an epoch parse. Rust now rejects both cases at the host boundary.
  The same isolated module also verifies the shared `%E`/`%O` normalization and
  unsupported-directive rejection contract. Native ARM64 C++ passed 291/291
  assertions; a separate `rustc` harness compiled the exact production Rust
  helpers against the existing locked Chrono artifact and passed 11/11
  assertions. This is not a full Cargo unit run. The refreshed source snapshots,
  exact helper harness runner, commands, results, and hashes are archived in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-directive-contract-cpp-rust-arm64-20261124-r6/`.
- A final C++/Rust review found that C++ rejected plain `%z` while checking
  only the first character after `%`; colon-modified timezone forms could reach
  implementation-specific `std::get_time` parsing. C++ now scans past validated
  modifiers before rejecting timezone fields, matching Rust's existing rule.
  The new isolated preflight case passed 7/7 assertions and the existing host
  contract case passed 291/291 on native ARM64. The guarded build-graph help
  query loaded the test configuration without executing other cases. Source
  snapshots, commands, results, and hashes are archived in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-parse-modifier-preflight-cpp-rust-arm64-20261124-r7/`.
- This closes only the tested date-time host boundary; it does not establish
  complete date-time format-language parity, service/backend parity,
  performance, or full V1/GA acceptance.

### V1 sixty-first verification cell: native VJBlog public feed JSON contract

- The ordinary interpreter test already exercises the production public feed
  route against a fixed Node-equivalent feed and metadata JSON contract. The
  native backend previously checked only metadata and nullable SQL rows. A new
  atomic Cranelift module reuses the same isolated database schema, rows,
  requests, and expected JSON bytes as the interpreter feed test.
- The native ARM64 integration module passed 1/1 with 78 unrelated cases
  filtered. The existing interpreter test binary passed its matching exact
  test 1/1 with 67 unrelated cases filtered. Each selected test ran in a
  separate process with its own temporary package, SQLite file, cache path,
  workspace source, and loopback port.
- The exact commands, test source snapshot, route source snapshot, producer
  identities, output, and hashes are archived in
  `docs/plan/evidence/runtime-backend-validation/native-vjblog-feed-json-arm64-20261124-r1/`.
- This verifies one public feed/metadata workload and adds one V1 verification
  cell. It does not establish all VJBlog routes, C++ product parity, performance,
  or full V1 completion.

### Build cache budget status

- The initial V0 acquisition declared a 4 GiB combined target-cache budget.
  Later acquisitions grew the stable caches beyond it; those caches remain
  intact for matching-target reuse. This initial budget is historical and is
  not a continuing total-size quota or a reason to retire stable cache data.
  New Cargo acquisitions must budget and record their expected cache growth.
  Direct `rustc --test` runs against matching existing artifacts have no Cargo
  target-cache growth and may proceed under their own temporary-output and
  evidence budgets.
- After the native feed acquisition, the stable Cranelift target directory
  measured 4,383,460 KiB and the interpreter directory 2,063,636 KiB. The
  Cranelift directory was about 3.8 GiB before that acquisition. No cache data
  was removed.
- 2026-11-24 live audit: the stable Cranelift and interpreter target directories
  measure 4,383,304 KiB and 3,143,900 KiB (7,527,204 KiB combined), exceeding
  the initial 4 GiB budget by 3,332,900 KiB. Their `debug/incremental`
  subdirectories account for 307,596 KiB and 748,148 KiB. Removing all
  incremental state would still leave 6,471,460 KiB, so cache retirement is
  not an appropriate way to satisfy the historical budget. No Cargo or build
  process was active during the audit. No cache data was removed.

### Test isolation correction: Rust filesystem temporary roots

- The `filesystem_runtime` tests previously generated the same
  `vj-remove-file-<pid>` directory in two independent tests. When Cargo ran
  those tests concurrently in its unit-test process, both could create or
  mutate the same path.
- The test-only root allocator now combines the process ID with an atomic
  sequence and retries an existing name. Eight concurrent allocations passed
  with eight unique paths. The remove-file, create-directory, and write-bytes
  fixture tests each also passed in separate exact-filtered processes.
- Commands, outputs, and the source snapshot are archived in
  `docs/plan/evidence/runtime-backend-validation/rust-test-root-isolation-arm64-20261124-r1/`.
  This fixes test-fixture isolation only; it adds no V1 acceptance, GA point,
  production behavior claim, or performance result.

### C++ HTTP coordinator allocation-failure cleanup

- `ComponentHttpJobCoordinator::fail` is `noexcept`, but previously recorded
  the first failure through allocating `std::string::assign` and allocating log
  sanitization. An allocation failure while handling an HTTP submission
  failure could therefore escape the `noexcept` boundary and terminate the
  process before request and loop resources were released.
- The C++ coordinator now stores its bounded failure reason in a fixed buffer,
  sanitizes the log field on the stack, and isolates cleanup operations so an
  exception in one cancellation/close step does not skip later cleanup. The
  atomic native ARM64 regression module injected an allocation failure from
  the request-admitted hook and passed 1/1 selected module with 9/9 assertions
  (197 unrelated module cases skipped).
- Evidence, exact source snapshots, command, and hashes are in
  `docs/plan/evidence/runtime-backend-validation/cpp-http-coordinator-noexcept-cleanup-arm64-20261124-r1/`.
- This is a C++ owning-boundary repair, not a Rust Cranelift semantic gap:
  Rust's HTTP submission path returns a `Result` and releases the callback and
  task on failure rather than executing this C++ `noexcept` coordinator path.
  No Rust change is warranted. This scoped regression does not close V1, prove
  C++/Rust backend parity, establish service parity, or make a performance
  claim.

### C++ database close-admission boundary

- The component database owner rejects a second close after close admission
  has begun and rejects a new synchronous query against a closing capability.
  Rust enforces the same admission boundary through `DatabasePool::admit`:
  close removes the capability and marks it closing, while already admitted
  operations retain a lease that close waits to drain.
- The isolated native ARM64 C++ module
  `synchronous_query_is_rejected_after_close_admission` passed 46/46
  assertions. It holds a pool lease, starts close, verifies that a new
  synchronous query is rejected before effects, releases the lease, and
  completes close. Exact source snapshots, command, result, and hashes are in
  `docs/plan/evidence/runtime-backend-validation/cpp-database-close-admission-arm64-20261124-r1/`.
- The separate isolated native ARM64 module
  `duplicate_database_close_is_rejected` passed 38/38 assertions and proves a
  second close cannot be submitted while the first close owns admission. Its
  independent process evidence is in
  `docs/plan/evidence/runtime-backend-validation/cpp-database-duplicate-close-arm64-20261124-r1/`.
- This validates the C++ close/admission boundary against the Rust lifecycle
  contract; it does not add a Rust backend test cell or establish complete
  C++/Rust database parity, V1 completion, or performance.


### C++/Rust UTC calendar-year boundary

- Root cause: the documented date-time contract bounds calendar years to
  `std::chrono::year` (-32767 through 32767), but C++ delegated `%Y` parsing to
  `std::get_time`, which did not accept the signed extended-year syntax that
  Chrono accepts. C library formatting also differed from Chrono for canonical
  signed extended years.
- C++ now parses a single `%Y` field explicitly, delegates its surrounding
  fields to `std::get_time`, emits Chrono-compatible signed extended-year
  output, and rejects years outside the shared range. Rust applies the same
  range to parse and format results.
- The isolated native ARM64 C++ module passed 324/324 assertions. A `rustc`
  harness compiled the exact production Rust helper functions against the locked
  Chrono artifact and passed 11/11 assertions. The full Cargo test target was
  not rebuilt because its existing target cache exceeds the plan budget.
- Evidence and source snapshots are archived in
  `docs/plan/evidence/runtime-backend-validation/datetime-year-bound-cpp-rust-arm64-20261124-r1/`.
  This closes only the tested calendar-year boundary; it adds no V1/GA point
  and makes no complete datetime-parity or performance claim.


### C++/Rust UTC Int64 timestamp error contract

- A production-helper probe found two reachable mismatches. `Int64::MIN` and
  `Int64::MAX` returned `UTC timestamp conversion failed` from C++ libc but
  `UTC timestamp is outside the supported calendar range` from Rust Chrono.
  With an out-of-range timestamp and invalid format, C++ reported the timestamp
  error first while Rust reported the unsupported-format error first.
- C++ now validates the format before converting the timestamp and checks the
  supported calendar interval before libc. The Rust host already had the desired
  behavior; explicit endpoint and error-precedence assertions now pin it in both
  implementations.
- The isolated native ARM64 C++ module passed 333/333 assertions; the exact
  Rust production-helper harness passed 14/14. The full Cargo target was not
  rebuilt because existing target-cache usage exceeds the plan budget.
- Exact source snapshots and results are in
  `docs/plan/evidence/runtime-backend-validation/datetime-int64-range-error-cpp-rust-arm64-20261124-r1/`.
  This closes only the tested timestamp error contract, not full V1, GA, service
  parity, or performance.


### C++/Rust HTTP response validation and file side effects

- Root cause: Rust `build_response` opened and optionally removed a file-backed
  response before validating its status and headers. The C++ transport validates
  the final status and response framing before opening or removing the file, so
  an invalid Rust response could fail after an externally visible file deletion.
- Rust now validates status and all headers before file access, reserves
  `Content-Length` and `Transfer-Encoding` for the transport, and rejects
  caller-supplied values even on HEAD. The current API cannot prove that an
  arbitrary HEAD length matches the corresponding GET representation required
  by RFC 9110 §8.6.
- Response field values must satisfy the HTTP control-byte rules and the VJ
  String UTF-8 invariant. Rust String already guarantees UTF-8; the C++ owner
  validates non-ASCII values with vendored utf8proc before transport encoding.
  This preserves valid Unicode values while rejecting malformed byte strings.
- Both transports now keep response-header validation in a pure owner module
  that runs before file access. Rust normalizes malformed names, values, and
  caller-owned framing fields to `InvalidInput` instead of leaking the lower-
  level `http` parser's generic error kind. C++ validates RFC 9110 token field
  names, UTF-8 validity and field-value control bytes, preserves the rejected
  field index for the existing diagnostic, and derives HEAD length
  from the actual body or opened file. It omits Content-Length on 204 and 304
  responses when this API cannot establish the corresponding representation
  length. Rust now obtains
  the opened file's length for HEAD responses and constructs an empty body with
  that generated length; known text bodies use Hyper's exact body-size path.
- Added isolated regressions for rejected framing headers preserving the file
  and for the 404 status/header/body fallback, plus a focused framing-contract
  test. The current native ARM64 C++ cases passed 3/3 modules and 10/10
  assertions; the direct Rust validator passed 3/3 tests. The isolated C++
  target compiled against vendored utf8proc and the guarded ARM64 product build
  exited 0 with the production HTTP transport call site linked. The matching
  target cache ended at 5.38 GiB, below the 6 GiB hard limit. Rust formatting
  and `git diff --check` passed.
- Exact commands, outputs, frozen source inputs, and SHA-256 manifest for the
  current contract are archived in
  `docs/plan/evidence/runtime-backend-validation/http-response-headers-cpp-rust-arm64-20261124-r2/`.
- The UTF-8 string contract refinement, isolated C++/Rust test outputs, and
  updated source snapshots are archived in
  `docs/plan/evidence/runtime-backend-validation/http-response-header-utf8-contract-arm64-20261124-r4/`.
- Follow-up validation used the existing target-matched Cargo cache without
  cleaning it. All 13 response-builder tests passed in separate processes;
  all 11 `http_runtime` owner tests passed in separate processes, including a
  response-file inspection error that returns generic 500 while the same
  listener remains usable; and the real VJ router HEAD-then-GET integration
  passed after the known-length stream change. Cache growth stayed within each
  focused acquisition's 512 MiB ceiling. See the isolated records under
  `evidence/runtime-backend-validation/http-response-builder-modules-arm64-20261125-r1/`,
  `evidence/runtime-backend-validation/http-response-file-loop-rust-arm64-20261125-r1/`,
  and `evidence/runtime-backend-validation/http-head-file-response-rust-arm64-20261125-r1/`.
- These close the selected response-construction and runtime regressions only;
  broader dispatcher behavior and complete HTTP parity remain unverified.
- This fixes the Rust response boundary to match C++ ordering and framing
  ownership; it does not establish full HTTP parity, V1 completion, GA
  completion, or performance.

### C++/Rust HTTP response file type admission

- Rust previously opened a response path before checking its file type. Opening
  a FIFO can wait indefinitely for a writer, while the C++ transport checks
  `is_regular_file` before opening and returns its normal missing-file response
  for non-regular paths.
- Rust now checks path metadata before opening, maps non-regular paths through
  the same not-found response, and retains a second regular-file check on the
  opened handle before using its length or removing the path.
- A separate Rust owner module test creates an isolated FIFO and verifies that
  the file response rejects it without a writer. The test now runs through the
  process-isolation harness, and the ARM64 Cargo module passed 1/1. The C++
  implementation already rejects non-regular paths before open; no C++
  behavior change was needed. Evidence is in
  `docs/plan/evidence/runtime-backend-validation/http-response-file-type-arm64-20261124-r1/`.
- This closes the non-regular-path open boundary only. It does not establish
  full file-response parity, HTTP runtime integration, V1 completion, or
  performance.
- All 11 Rust `http_runtime` socket/callback tests now execute through the
  process-isolation harness, each with a fresh process, environment, runtime,
  queue, and ephemeral listener. The ARM64 Cargo module passed 11/11. This
  includes the response-file case: a self-referential symlink returns generic
  HTTP 500 without diagnostic leakage or file removal, and the same listener
  then serves a valid request. The independent FIFO regression also passed
  1/1. Evidence and exact source snapshots are in
  `evidence/runtime-backend-validation/http-response-file-loop-rust-arm64-20261125-r1/`.
- This closes the selected Rust response-file error mapping and FIFO guard
  integration paths. It does not claim all response-file errors or complete
  C++/Rust HTTP parity.

### C++/Rust HTTP response body semantics

- The locked Hyper 1.11.1 HTTP/1 server already suppresses response content for
  HEAD on the wire. The C++ transport performs that suppression itself. The
  actual shared defect was status 205: neither owner enforced its zero-content
  semantics, and Hyper's server serializer permits content for that status.
- Added one pure response-body policy owner per implementation. Both now
  suppress content for HEAD, 204, 205, and 304; HEAD reports the known byte
  length of its corresponding representation, 204 and 304 omit a generated
  length, and 205 emits `Content-Length: 0`. The Rust missing-file fallback
  derives its HEAD length from the same `not found` bytes used as the GET body.
  These rules follow RFC 9110 Sections 8.6, 9.3.2, and 15.3.6.
- Three independent C++ modules passed 3/3 modules and 5/5 assertions total. The standalone
  Rust policy module passed 3/3 tests. The guarded native ARM64 product build
  exited successfully and compiled `engine/cpp/src/http_transport.cpp`; its
  cache exceeded the configured hard ceiling during the completed build and
  the guarded script removed that completed cache identity. Formatting and
  `git diff --check` passed.
- Response construction and file streaming now have their own Rust owner in
  `engine/src/http_response_builder.rs`; the transport module retains routing,
  callback dispatch, and request handling. The public `http_runtime::HttpResponse`
  path remains available through a re-export.
- Direct `rustc` tests compiled the actual response builder, response policy,
  header validator, and file owner against the existing locked dependency
  artifacts, avoiding a Cargo rebuild. Nine builder cases passed in separate
  processes, including two loopback HTTP/1 wire tests using the production
  builder and Hyper serializer. Three response-policy cases and the preserved
  public `http_runtime::HttpResponse` re-export check also passed in separate
  processes. During this compile, file metadata exposed a length-type
  mismatch: metadata uses `u64` while the policy used `usize`. The Rust policy
  now models HTTP Content-Length as `u64`; text lengths use a checked conversion.
- The response-builder-to-Hyper wire behavior for text HEAD and 205 is verified;
  the later isolated live-listener module additionally verifies file-backed
  HEAD followed by GET. Broader production listener behavior and complete HTTP
  parity remain unverified. Evidence and source snapshots are in
  `docs/plan/evidence/runtime-backend-validation/http-response-body-semantics-arm64-20261124-r1/`
  and `docs/plan/evidence/runtime-backend-validation/http-response-builder-arm64-20261124-r1/`.
- Follow-up: the Rust file body was an unknown-size stream even though opening
  the file had already captured its representation length. Hyper therefore
  selected chunked framing for file GET responses, while the response owner
  could determine the byte count before sending headers. RFC 9110 Section 8.6
  recommends `Content-Length` when that size is known before headers are sent.
  Rust now emits the captured length for content-bearing file responses, reads
  no more than that many bytes, and reports early EOF as an I/O failure. The
  length-snapshot rule is the chosen deterministic response contract; RFC 9110
  supplies the framing requirement, while the existing C++ file-length path is
  only a cross-implementation check. All 13 Rust response-builder cases
  passed in separate processes. The three new regressions verify that growth
  after open is excluded from `Content-Length` and the body, truncation fails
  with `UnexpectedEof`, and a production-builder/Hyper wire response uses the
  captured length rather than chunked framing. The existing Rust live-router assertion was updated to
  expect the known length. At the time of this acquisition, the production
  listener callback chain still needed a dedicated framing assertion; the
  follow-up module below closes that boundary.
  Evidence and exact source snapshots are in
  `docs/plan/evidence/runtime-backend-validation/http-response-file-length-snapshot-arm64-20261125-r1/`.
- C++ transport file-length snapshot behavior now has isolated native ARM64
  loopback coverage through the production `HttpTransport::respond` and file
  writer. A 32 MiB file is mutated after response open: growth is excluded from
  both the captured `Content-Length` and body, while truncation closes the
  response before the captured length is reached. The three cases in the
  isolated doctest module passed in separate processes (45/45 assertions).
  The runner's per-invocation module count is not an entry in the legacy GA
  ledger. This validates the C++ owner-side snapshot behavior, not
  complete C++/Rust HTTP parity or the full listener/service path. The target
  cache reached 4.06 GiB against its 4 GiB soft limit after the run, so no
  further build was started. Evidence and exact source snapshots are in
  `docs/plan/evidence/runtime-backend-validation/cpp-http-file-length-snapshot-arm64-20261125-r1/`.
- This closes the isolated response-body policy and compiles the native
  transport call site; it does not establish complete Rust HTTP integration,
  full C++/Rust HTTP parity, V1 completion, GA completion, or performance.
- The 13 response-builder tests now each run in a fresh child process with a
  cleared test environment, private temporary directory, and current-thread
  Tokio runtime. The isolated ARM64 Cargo module passed 13/13; it covers file
  lifecycle/length, wire framing, rejected headers, HEAD, 204/205/304, and
  missing-file behavior. No production code changed in this test-isolation
  step. Evidence and source snapshots are in
  `evidence/runtime-backend-validation/http-response-builder-modules-arm64-20261125-r1/`.
- A separate isolated ARM64 module now sends a real loopback request through
  `accept_connections`, fulfills the callback with a production file response,
  and checks the received Content-Length against the exact body bytes while
  rejecting chunked framing. It passed 1/1. The stable Cargo target grew by
  3,072 KiB, from 5,575,560 KiB to 5,578,632 KiB; evidence and source snapshots
  are in
  `evidence/runtime-backend-validation/http-file-length-live-listener-arm64-20261125-r1/`.
- This closes the listener-callback framing path for one regular-file GET. It
  does not establish complete C++/Rust HTTP parity or cover every file-response
  failure mode.


### C++/Rust HTTP text decoding

- Historical acquisition status: the original 2026-11-24 evidence below records
  the ICU-backed C++ implementation and its successful validation at that time.
  It is not the current implementation or dependency contract. The later
  `C++ and Rust UTF-8 replacement decoding contract` section records the
  replacement with pinned simdutf and current ARM64 consumer validation.

- Root cause: C++ decodes request text bodies and multipart text fields with
  UTF-8 replacement semantics while retaining their original bytes separately.
  Rust silently converted an invalid ordinary body to the empty string and
  rejected invalid multipart text, so equivalent requests exposed different
  VJ values and multipart outcomes.
- Rust now strips only the UTF-8 BOM at the start of the complete field, then
  calls the locked `encoding_rs 0.8.42` UTF-8 replacement decoder without
  cross-encoding BOM sniffing. `encoding_rs` was already a locked transitive dependency of
  `multer`; it is now declared directly and shared by ordinary request bodies
  and multipart text fields. Raw `bodyBytes` and multipart `bytes` remain
  unchanged. At the time of the original acquisition, C++ used ICU's safe
  `U8_NEXT_OR_FFFD` replacement macro instead of its handwritten
  validator/decoder. That implementation was subsequently replaced by the
  pinned simdutf-backed owner described below; the historical ICU build
  dependency is no longer the current decoder requirement. The old note that
  the full product link had not been rerun is superseded by the product build
  recorded below.
- Historical native ARM64 evidence compared the production implementations to an
  independent WHATWG oracle. Node `TextDecoder` generated expected bytes for
  71,698 malformed, boundary, and BOM inputs; the then-current C++ ICU decoder
  matched all 71,698 and Rust `encoding_rs` independently matched that table.
  Rust's production decoder module and the corpus differential passed 4/4 in
  one direct `rustc --test` process using the existing locked artifact, without
  a Cargo build. Four focused maximal-subpart/reprocessing boundaries also
  matched Node byte-for-byte and are explicit assertions in both language
  modules. The separate multipart parser test passed 1/1.
- `rustfmt --check` and `git diff --check` passed. Both implementations now
  use established Unicode libraries rather than sharing or porting the previous
  C++ state machine.
- Evidence is in
  `docs/plan/evidence/runtime-backend-validation/http-text-decoding-cross-standard-arm64-20261124-r1/`
  and the original library-decision record at
  `docs/plan/evidence/runtime-backend-validation/http-text-encoding-rs-arm64-20261124-r1/`.
- The isolated C++ ARM64 ICU production-decoder module passed 1/1 case and
  72,205/72,205 assertions at that time, including leading-BOM consumption,
  embedded-BOM preservation, and explicit malformed-subpart outputs. This
  historical result is superseded by the simdutf result below. Its source and
  run output are in
  `evidence/runtime-backend-validation/http-text-decoding-cpp-arm64-20261124-r4/`.
- The historical C++ header enforced ICU 60 as the minimum for WHATWG-aligned
  malformed-subpart consumption. That ICU guard and decoder were removed when
  the implementation moved to simdutf. The old ICU 78 result remains evidence
  for that earlier implementation only; current implementation evidence is
  recorded below. The historical source snapshot and result are in
  `evidence/runtime-backend-validation/http-utf8-icu-floor-cpp-arm64-20261124-r1/`.
- Separate native ARM64 socket tests exercise the C++ production transport to
  request-decoder path and the Rust production listener to callback-reply path;
  both pass for the same BOM-plus-invalid-byte body and retain its exact raw
  bytes. Their boundaries and limitations are recorded in
  `evidence/runtime-backend-validation/cpp-http-socket-text-callback-arm64-20261124-r3/`
  and
  `evidence/runtime-backend-validation/http-runtime-socket-callback-arm64-20261124-r1/`.
  These tests do not yet prove complete interpreter-driven service parity.

### C++/Rust HTTP request-body and header contract

- The accepted HTTP design says multipart handlers consume `multipartParts` and
  exact `bodyBytes`; `Request.body` is the text convenience view and is empty
  for multipart entities. Rust already followed this rule. C++ incorrectly
  decoded a second full copy of each binary multipart entity into `body`; its
  request decoder now leaves that field empty while retaining all raw bytes and
  decoded typed parts.
- C++ rejects duplicate request `Content-Type` fields before parsing multipart.
  Rust previously selected one `HeaderMap` value and could parse an ambiguous
  request. Rust now counts the complete field set, publishes the same duplicate
  error, and does not publish partial multipart fields. Media-type detection
  now compares the exact essence before parameters, so `multipart/form-datax`
  is not mistaken for `multipart/form-data`.
- C++ maps HTTP field octets to Latin-1 scalars so every allowed octet remains
  distinguishable in VJ Strings. Rust previously used `HeaderValue::to_str`,
  which rejected allowed `obs-text` and could turn a request into a transport
  error. Rust now maps request header values and multipart part Content-Type
  metadata through the same octet-preserving conversion. RFC 9110 §5.5 says
  recipients should treat `obs-text` as opaque; the one-to-one Latin-1 scalar
  mapping preserves that information.
- Independent ARM64 modules passed: C++ decoded-request contract 1/1 test and
  14/14 assertions; Rust request-header selector 2/2 tests; Rust HTTP text and
  metadata decoder 3/3 tests; Rust multipart parser 14/14 tests. C++ used
  `./scripts/maintenance/vj_build.sh test-doctest-http-decoded-request` with
  the stable target cache. Rust modules used direct `rustc --test` builds
  against pre-existing locked `http`, `encoding_rs`, `bytes`, `futures_util`,
  `mime`, `multer`, and `tokio` artifacts; no Cargo target rebuild was run.
  `rustfmt --check` and `git diff --check` passed. Detailed producer identities,
  frozen inputs, and receipts are in
  [HTTP request contract evidence](evidence/runtime-backend-validation/http-request-contract-arm64-20261124-r1/).
- This closes only these request conversion boundaries. It does not establish
  live HTTP transport integration, full C++/Rust HTTP parity, V1 completion,
  GA completion, or performance.

### C++/Rust multipart resource limits

- The Rust parser's reachable request contract bounds 512 parts, 256 files,
  256 text fields, and each field/file payload at 10 MiB. C++ previously
  bounded only the overall transport body, 1,000 parts, and per-part header
  bytes. Thus the same body could be accepted by C++ and rejected by Rust;
  limiting only total bytes also left C++ with a much larger per-request object
  count.
- Rust's `multer` parser also caps each part at 32 headers; C++ had no header
  count bound, and its 64 KiB header-byte bound was missing in Rust. Both are
  now explicit parser limits.
- C++ now uses the Rust contract defaults, checks per-part and header-byte
  bounds while framing views, and applies separate file/text-field/header
  counters while decoding. Rust's 10 MiB per-part limit now lives at the
  multipart parser owner and is passed from the HTTP listener there. Limits
  reject the complete multipart result before publishing partial parts.
- The isolated C++ ARM64 module passed 1/1 test and 13/13 assertions. It checks
  contract defaults and independent part, file, field, header-count,
  header-byte, and payload-size limits. The isolated Rust ARM64 parser module
  passed 16/16 tests; it accepts exactly 512 parts, 256 files, 256 fields, 32
  headers, and 64 KiB of part-header bytes, and rejects over-limit inputs.
  `rustfmt --check` and `git diff --check` passed. Evidence and frozen source
  inputs are in
  [multipart limit contract evidence](evidence/runtime-backend-validation/http-multipart-limits-arm64-20261124-r1/).
- This closes these parser resource bounds only. It does not establish live
  transport integration, full request-body parity, V1 completion, GA
  completion, or performance.

### C++/Rust RFC 2046 multipart boundary admission

- Root cause: C++ validates the extracted boundary against RFC 2046 §5.1.1
  before scanning the body, but accepted duplicate parameter names when their
  values were equal. Rust previously used `multer::parse_boundary`, which
  returns the first matching parameter. The two request paths could therefore
  differ on duplicate MIME parameters, including conflicting boundary or
  charset values.
- Both MIME owners now reject any repeated parameter name, including repeated
  equal values. Rust parses the media type with `mime` and performs the same
  duplicate-name check before selecting a boundary or charset. It also
  validates the boundary before body parsing:
  1–70 ASCII `bchars`, allowing internal spaces but forbidding a trailing
  space. Part Content-Type and Content-Disposition receive the same duplicate
  rejection so form field names, filenames, and charsets cannot depend on
  parser-specific duplicate selection. For media-type parameters, this follows
  the registered parameter rule in RFC 6838 §4.3.
- Added the atomic `multipart_boundary_test` process module. It covers empty,
  overlength, illegal-character, and trailing-space rejection, plus the valid
  70-byte boundary and internal-space forms, duplicate boundary names with
  equal and conflicting values, repeated charset values, and repeated
  disposition parameters. The matching ARM64 C++ doctest passed 1/1 module with
  21/21 assertions. The Rust production owner compiled against the existing
  locked ARM64 artifacts, and its exact-filtered child-process regression
  passed 1/1 without invoking Cargo.
  Formatting and `git diff --check` pass.
- C++ inputs, command output, target/cache identity, and SHA-256 manifest are in
  `evidence/runtime-backend-validation/http-multipart-parameter-duplicates-cpp-arm64-20261124-r1/`.
  Rust inputs, exact isolated runner, dependency artifact hashes, command output,
  and SHA-256 manifest are in
  `evidence/runtime-backend-validation/http-multipart-parameter-duplicates-rust-arm64-20261124-r1/`.
- These module results cover duplicate-parameter and boundary admission only;
  end-to-end HTTP multipart transport remains a separate acceptance scope.
- Cargo integration was subsequently verified through the active `mbx 1.31.0`
  target manager. The two exact ARM64 selectors ran as independent commands;
  each passed 1/1 in the parent Cargo harness and its isolated child. The
  shared target remained 25.2 GiB and the configured combined cache budget was
  unchanged. Commands, outputs, source snapshots and manifests are in
  `evidence/runtime-backend-validation/http-multipart-parameter-duplicates-rust-cargo-arm64-20261125-r1/`.

### C++/Rust multipart UTF-8 charset labels

- Root cause: the two multipart owners implemented different label sets for
  `_charset_` and per-part `charset`. Rust rejected `utf8` in `_charset_`,
  while C++ accepted it; neither owner implemented the complete WHATWG UTF-8
  alias table or its leading/trailing ASCII-whitespace rule. The normative
  mapping is the [WHATWG Encoding Standard names and labels table](https://encoding.spec.whatwg.org/#names-and-labels).
- Both owners now accept exactly the six WHATWG labels that map to UTF-8,
  using ASCII case-insensitive comparison after trimming the standard ASCII
  whitespace set. C++ compares without allocating. Rust decodes each text part
  once and delegates label parsing to its existing `encoding_rs` dependency's
  WHATWG implementation, accepting only the returned UTF-8 encoding for the
  decoded `_charset_` field and per-part MIME parameter. Non-UTF-8 labels such
  as `iso-8859-1` remain rejected under this parser's UTF-8-only contract.
  RFC 7578 describes
  `_charset_` as the default charset for text fields; this work does not claim
  support for non-UTF-8 form encodings.
- The isolated ARM64 C++ doctest passed its dedicated UTF-8 label test: 1/1
  case and 18/18 assertions. The isolated Rust production-owner test passed
  1/1 case. Both cover all six aliases, ASCII case folding, whitespace
  trimming for `_charset_` and part-level `charset`, and rejection of a
  non-UTF-8 label. Rust `rustfmt --check` passed. C++ compilation reported two
  `-Wextra-semi` warnings in vendored simdutf source; the test passed.
- Frozen source inputs, exact commands, target/toolchain identity, output, and
  SHA-256 manifests are in
  [C++ evidence](evidence/runtime-backend-validation/http-multipart-utf8-labels-cpp-arm64-20261125-r1/)
  and
  [Rust evidence](evidence/runtime-backend-validation/http-multipart-utf8-labels-rust-arm64-20261125-r1/).
- This closes charset-label admission parity for these two owner modules only.
  It does not establish Cargo-integrated tests, full multipart transport
  parity, support for other encodings, V1 completion, GA completion, or
  performance.

### C++/Rust HTTP request-body hard limit

- Rust accepted `maxRequestBodyBytes` only in `1..=67,108,864`; C++ accepted
  zero and larger values through its host configuration and passed them to the
  transport. This was a reachable acceptance and memory-boundary divergence.
- The request-limit contract now has a small owner module per backend. C++
  validates at the live `ComponentHttpValues::read_config` boundary and again
  at the transport listener; Rust uses the same range at configuration
  decoding and applies the hard cap at body accumulation. Both report the same
  configuration-range error.
- The isolated C++ ARM64 module passed 1/1 test and 6/6 assertions. The
  isolated Rust ARM64 module passed 2/2 tests. The guarded ARM64 product build
  also completed successfully, compiling the changed C++ transport path.
  Evidence and frozen inputs are in
  [request body limit evidence](evidence/runtime-backend-validation/http-request-body-limit-arm64-20261124-r1/).
- This closes only the configured request-body limit boundary. It does not
  establish live HTTP listener integration, full C++/Rust HTTP parity, V1
  completion, GA completion, or performance.

### C++/Rust HTTP/1 request framing admission

- The request callback is the last shared application boundary before either
  implementation reads the body or dispatches a VJ route. uWebSockets invokes
  it after parsing headers but before applying its body-length parser. Its
  header lookup returns the first matching value, so relying on that lookup
  alone could let an ambiguous duplicate `Content-Length` determine the body
  boundary.
- Both backends now inspect the complete parsed header set before body
  accumulation or route effects. They require exactly one non-empty `Host`,
  parse its RFC 3986 `host[:port]` grammar, and reject malformed registered
  names, IP literals, or ports. The C++ path uses the repository's maintained
  libuv IPv6 parser; Rust uses `std::net::Ipv6Addr`, while both apply the same
  explicit registered-name, IPvFuture, and port grammar. They accept at most
  one decimal `Content-Length`, accept only the single
  `chunked` transfer coding supported by both transports, and reject
  `Content-Length` combined with `Transfer-Encoding`. Rejections return 400
  with connection close. Rejecting duplicate or comma-form lengths is an
  explicit shared parser-subset policy; it prevents the C++ first-value parser
  and Rust `HeaderMap` from assigning different body boundaries.
- The new Host-authority owner is registered as its own isolated C++ target
  and Rust module. The C++ Host-authority cases passed 2/2 modules and 17/17
  assertions; the C++ framing integration cases passed 2/2 modules and 13/13
  assertions. Rust Host-authority tests passed 2/2, and the separate framing
  integration module passed 2/2. The shared authority corpus includes valid
  DNS-style names, IPv4, IPv6, IPvFuture, percent-encoded registered names,
  and malformed authority rejection. The guarded ARM64 build compiled the
  production transport call site. Rust was compiled and run directly against
  the existing locked `http` artifact; Cargo was not rebuilt because its
  target cache exceeds the active storage budget.
- RFC 9112 requires one Host field and permits rejecting CL/TE ambiguity only
  when the connection is closed; it identifies the ambiguity as a
  request-smuggling risk. RFC 3986 §§3.2.2–3.2.3 define the Host component's
  host and port grammar. The helper now validates that grammar before body
  accumulation or route effects. A separate live socket cell later verifies
  one invalid Host-port rejection before callback dispatch; it does not claim
  full HTTP/1 parser conformance or socket coverage for every framing error.
- This closes the isolated framing-admission boundary only. It does not
  establish full C++/Rust HTTP parity, V1 completion, GA completion, or
  performance.

#### Follow-up: HTTP method token admission before dispatch

- Root cause: uWebSockets' request-line scanner accepts bytes above SP as a
  method name without enforcing HTTP's `token` grammar. Hyper 1.11.1 passes
  parsed method bytes to the locked `http 1.5.0` `Method::from_bytes`, so
  malformed requests had different admission behavior across the transports.
- The C++ method-token check now belongs to uWebSockets' request-line parser,
  before its request handler and body-data handler. It enforces RFC 9110
  `tchar`, returns parser-level 400 for invalid token bytes/control separators,
  and buffers incomplete request lines instead of misclassifying them as 505.
  The application transport no longer duplicates method grammar. Hyper 1.11.1
  rejects malformed request-line tokens through `httparse` and uses the locked
  `http 1.5.0` `Method::from_bytes` at the corresponding boundary.
- Native ARM64 C++ loopback/parser validation passed 4/4 isolated cases and
  31/31 assertions: malformed `GE[T` with a declared four-byte body and
  `GE\tT` are rejected before dispatch, a valid extension method is accepted,
  a fragmented request line is buffered and completed, and the Host boundary
  remains intact. The Rust test compiled against
  the existing locked `http 1.5.0` artifact and passed 1/1 in its isolated
  parent/child run. Cargo was not rebuilt because its target cache exceeds the
  active storage budget.
- Commands, outputs, target identity, exact source snapshots and hashes are in
  `evidence/runtime-backend-validation/http-method-token-admission-cpp-rust-arm64-20261125-r1/`.
  This closes only malformed method-token admission at the selected parser
  boundary; it does not claim complete HTTP parser parity or service parity.

### HTTP request-target absolute-form and authority normalization

- [RFC 9112 Section 3.2.2](https://www.rfc-editor.org/rfc/rfc9112.html#section-3.2.2)
  requires servers to accept absolute-form request
  targets. When an origin server receives one, it must use the target URI's
  authority instead of the received `Host` value. C++ uWebSockets previously
  rejected every target not beginning with `/`; Rust Hyper parsed absolute
  URIs, but the VJ adapter did not define a matching normalized request view.
- The C++ request-target owner now validates origin-form and HTTP(S)
  absolute-form, checks authority and URI component syntax, and exposes path,
  query, and target authority separately. The parser exposes the normalized
  path to the existing catch-all route before dispatch; the transport replaces
  the application-visible Host with the target authority. Rust uses the
  locked `http::Uri` parser and applies the same mapping and authority checks.
  Asterisk-form remains outside both VJ route-target contracts; the Rust owner
  now rejects it instead of exposing behavior that C++ cannot dispatch.
- Three C++ native ARM64 isolated modules passed 3/3 with 15/15 assertions. The
  production loopback case reached the callback with `/absolute`, `q=1`, and
  `origin.example.test` despite a conflicting received Host. Separate owner
  modules verify that an empty absolute path normalizes to `/` and that
  malformed or unsupported target syntax is rejected. The
  direct Rust owner harness passed all four request-target modules in fresh
  child processes, covering origin-form, absolute-form, malformed/unsupported
  authority, and rejection of the unsupported `*` form. Rust formatting
  passed. Cargo was not rebuilt because its matching
  ARM64 target cache exceeds the active 4 GiB acquisition budget.
- The Rust live-listener absolute-form callback test passed 1/1 in a fresh
  child process. A direct `rustc --test` harness compiled the current
  production `http_runtime.rs`, request-target owner, Hyper listener, and host
  event queue against the matching ARM64 Cargo artifacts. It sent a loopback
  absolute-form request, checked normalized path/query/effective Host at the
  callback, completed the callback, and received HTTP 200. The harness stubs
  interpreter DTOs and multipart parsing; this is listener/callback evidence,
  not full interpreter integration. The Cargo cache remained unchanged at
  4,383,304 KiB, so no Cargo build was run. This closes the selected
  absolute-form parser/adapter/listener defect; it does not establish complete
  HTTP parser parity, server-wide OPTIONS, full service parity, V1 completion,
  GA completion, or performance.
- Commands, current source snapshots, dependency identity, outputs, and hashes
  are archived in
  `evidence/runtime-backend-validation/http-absolute-form-origin-authority-arm64-20261125-r1/`.

#### Follow-up: Rust enforces RFC 3986 path and query octets

- The locked `http::Uri` parser intentionally accepts malformed percent
  sequences such as `%`, `%2`, and `%q1`, and accepts raw UTF-8 in paths. The
  C++ request-target owner rejects those bytes. Passing the Rust `Uri` through
  without a grammar check therefore produced a real cross-runtime admission
  mismatch.
- The Rust request-target owner now validates path and query bytes against the
  RFC 3986 component grammar after structural parsing. It rejects malformed
  percent triplets and raw non-ASCII bytes, while retaining valid percent
  encodings. The existing C++ owner already enforces this contract, so no C++
  change was needed.
- One isolated ARM64 Rust module passed 1/1. It covers malformed percent
  triplets in origin-form and absolute-form paths/queries, raw UTF-8, and valid
  encoded path/query bytes. The direct `rustc --test` harness used the locked
  `http` 1.5.0 artifact; Cargo cache size remained 4,383,304 KiB.
- The focused result is archived in
  `evidence/runtime-backend-validation/http-request-target-rfc3986-rust-arm64-20261125-r1/`.
  This closes the tested request-target octet mismatch only; it does not claim
  complete HTTP parser or service parity.

#### Resolved ingress mismatch: request-target fragments

- Hyper 1.11.1's HTTP/1 parser now rejects a raw `#` in the request-target
  before passing bytes to `http::Uri`, which otherwise truncates fragments.
  This fixes the owning ingress boundary and aligns Rust with the existing C++
  rejection behavior.
- The isolated native ARM64 loopback module
  `ordinary_run_rejects_request_target_fragment_before_route_effects` passed:
  the server returned 400 and the route callback's file-writing effect did not
  occur. The test exercised the production `vj run` listener and Hyper parser.
- After the guard was added, the separate isolated
  `ordinary_run_serves_one_dynamic_http_request_through_vj_router` module also
  passed, confirming a valid encoded path and route callback still work.
- The C++ production owner already parses the full raw target and rejects the
  fragment before callback dispatch. A new isolated native ARM64 socket module
  passed against the production `HttpTransport`: the raw fragment target
  returned 400 and the callback was not invoked. No C++ production change was
  needed; the root defect was Hyper's pre-owner URI normalization.
- The Hyper 1.11.1 source is pinned through the workspace's local patch so the
  narrow check remains before URI normalization. The exact source, Cargo
  resolution, command output, target-cache measurements, and hash manifest are
  archived in
  `evidence/runtime-backend-validation/http-request-target-fragment-rejection-arm64-20261125-r1/`.
- C++ socket command, native target identity, source snapshots, test output,
  cache measurements, and hash manifest are archived in
  `evidence/runtime-backend-validation/cpp-http-fragment-ingress-arm64-20261125-r1/`.
- This closes the fragment-ingress mismatch only; it does not establish full
  HTTP parser, service, or performance parity.

### Rust HTTP listener request and callback response path

- A single native ARM64 socket module now starts the production
  `accept_connections` loop on an ephemeral loopback listener, sends one real
  HTTP/1 request, receives the production host callback event, completes it
  through `HttpDispatcher`, and reads the response serialized by Hyper.
- The request body contains a leading UTF-8 BOM followed by one invalid byte.
  The callback receives U+FFFD in `body` and the exact four input octets in
  `bodyBytes`; the callback reply returns HTTP/1.1 200 with body `ok`.
- The exact production listener, request conversion, event queue, callback
  reply, response builder, and HTTP/1 serializer were compiled directly with
  `rustc --test` against existing locked artifacts. The one filtered test ran
  in its own process and passed 1/1. The harness stubs interpreter DTO
  definitions; a separate acquisition below compiles the production multipart
  parser into the same listener harness. Neither harness exercises interpreter
  callback invocation. The earlier V0 acquisition budget was mistakenly
  treated as a continuing Cargo cache limit; it was not imposed by Cargo or the
  repository policy. The later isolated Cargo acquisition is recorded below.
- Extracting the response builder left an unused `BoxBody` import in the
  listener owner; the direct production-source compile exposed and removed it.
- Source snapshots, dependency identities, command, output, and hash manifest
  are archived in
  `evidence/runtime-backend-validation/http-runtime-socket-callback-arm64-20261124-r1/`.
- The same focused test also passed through the real Cargo test target on native
  ARM64: `cargo test --manifest-path engine/Cargo.toml --lib
  http_runtime::tests::socket_request_uses_text_decoder_and_callback_response_path
  -- --exact --nocapture` passed 1/1, with its isolated child also passing 1/1.
  Rust was `1.98.1` (`aarch64-apple-darwin`). The stable `engine/target` grew
  from 21,999,780 KiB to 22,351,612 KiB (351,832 KiB); available volume space
  remained above 900 GiB. This confirms Cargo integration for this one module,
  not the complete Rust test suite.
- This verifies one Rust listener callback round trip only. It does not
  establish interpreter callback execution, full V1 completion, GA completion,
  or performance.

### Rust standalone HTTP graceful shutdown

- Root cause: the Rust service runtime had no standalone signal owner. Closing
  its command channel aborted every service task, and the HTTP accept loop had
  no way to stop accepting while allowing active callback responses to finish.
- `vj run` now explicitly opts its `ProcessHost` into standalone shutdown.
  Unix SIGINT/SIGTERM installation occurs before the service runtime reports
  startup success; embedded hosts retain signal ownership. On shutdown, the
  service owner closes command admission, processes already queued work, and
  propagates the shutdown state to each HTTP listener. Hyper HTTP/1 connections
  disable keep-alive and finish in-flight responses before callback release.
  An accept failure also closes existing keep-alive connections before the
  listener task returns. Windows remains unsupported, matching the C++ owner.
- Native ARM64 compilation and formatting passed. Two isolated child-process
  modules passed independently: SIGTERM observation (1/1) and an active
  persistent HTTP/1 request drained through its callback and response (1/1).
  Each uses an ephemeral loopback listener and module-owned state. Receipts,
  exact source snapshots, commands, outputs, toolchain and hashes are under
  `evidence/runtime-backend-validation/rust-http-graceful-shutdown-arm64-20261125-r1/`.
- This closes the standalone Unix signal and HTTP/1 drain component gap only;
  it does not establish full VJBlog process behavior, full C++/Rust HTTP parity,
  Windows shutdown, or performance.

### Rust `vj run` HTTP graceful-shutdown integration

- The separate `http_cli_graceful_shutdown::vj_run_sigterm_drains_an_active_http_request`
  module launches the real `vj run` binary with a module-owned package, cache,
  HOME, TMPDIR, marker, loopback port, and child process. Its VJ callback writes
  a marker on entry, waits, and returns `drained`. The test sends SIGTERM only
  after observing that marker, then requires a complete HTTP/1 200 response and
  successful CLI exit.
- Native ARM64 macOS passed 1/1 in 1.69 seconds. This verifies signal ownership
  through the CLI entry point and draining of one active request through the
  VJ callback. Exact source snapshots, command output, toolchain identity, and
  checksums are archived under
  `evidence/runtime-backend-validation/rust-http-cli-graceful-shutdown-arm64-20261125-r1/`.
- This adds real `vj run` process evidence; it does not establish VJBlog
  application deployment behavior, C++/Rust service parity, Windows shutdown,
  or performance.

### C++ HTTP listener request text-decoding boundary

- Historical acquisition status: this socket result is for the ICU-backed
  decoder that was current on 2026-11-24. The current simdutf implementation
  and its socket-consumer validation are recorded in the later
  `C++ and Rust UTF-8 replacement decoding contract` section.

- A separate isolated ARM64 doctest module sends one HTTP/1.1 POST through the
  production `HttpTransport`, runs the received wire request through
  `http_decode_request`, and verifies leading-BOM removal, U+FFFD replacement
  for a malformed trailing byte, retention of the exact `body_bytes`, and a
  status-200 `ok` response on the socket. At the time, C++ used ICU's
  bounds-checked `U8_NEXT_OR_FFFD` primitive and enforced ICU 60+, where
  malformed-subpart consumption aligns with the WHATWG contract. Rust uses
  `encoding_rs`'s
  WHATWG-compatible UTF-8 decoder.
- The module passed 1/1 test case and 13/13 assertions. Its source snapshots,
  exact guarded command, target identity, output, exit code, and SHA-256
  manifest are archived at
  `evidence/runtime-backend-validation/cpp-http-socket-text-callback-arm64-20261124-r3/`.
- Connection and request transmission occur before entering the event loop. A
  bounded receive timeout posts loop shutdown if the server does not respond,
  so a missing callback cannot leave the isolated module waiting indefinitely.
- This proves one C++ listener-to-decoder socket path only. Together with the
  separate Rust listener test above, it does not prove same-input
  cross-backend service parity, interpreter callback execution, full V1
  completion, GA completion, or performance.

### C++/Rust multipart socket integration

- Separate native ARM64 processes send the same loopback multipart request
  through each production listener and request decoder. A text field begins
  with a UTF-8 BOM and contains one malformed byte; both callbacks receive the
  replacement character as text and retain the exact field octets. A binary
  file field retains both bytes including `0xff`, and a quoted submitted path
  is reduced to the basename. Both request-level multipart text views are
  empty, the whole entity bytes remain exact, and the callback returns HTTP/1.1
  200 with body `ok`.
- Rust compiled the production `multipart_runtime.rs` and `http_runtime.rs`
  directly against existing locked ARM64 artifacts; its filtered socket test
  passed 1/1. C++ registered `test-doctest-http-multipart-socket` as a distinct
  guarded module; it passed 1/1 test case and 28/28 assertions. The modules
  own separate processes, ephemeral ports, callbacks, and output state.
- The first Rust request fixture was invalid MIME syntax because an unquoted
  filename token contained `/`; quoting the parameter fixed the fixture. No
  production parser change was required. The acquisition records this initial
  failure and the corrected passing run.
- Evidence, source snapshots, target identity, commands, result, and hashes are
  archived in
  `evidence/runtime-backend-validation/http-multipart-socket-arm64-20261124-r1/`.
- This closes the selected multipart listener integration cell only. It is not
  full HTTP backend parity, interpreter callback execution, V1 completion, GA
  completion, or performance evidence.

### C++/Rust multipart preamble duplicate-header rejection

- RFC 2046 §5.1 permits preamble text before the opening boundary and requires
  parsers to ignore it. The Rust duplicate-header preflight assumed the first
  boundary started at byte zero and returned success when it saw a preamble.
  `multer` then converted duplicate part headers into `HeaderMap` with
  replacement semantics, so the later `Content-Disposition` silently selected
  the field name. C++ already scanned through the preamble and rejected the
  duplicate header.
- Rust now finds the first line-valid opening boundary and slices off the
  permitted preamble before giving the entity to `multer`. This prevents the
  dependency's substring-based initial scan from treating a boundary-like
  substring in preamble text as the opening delimiter. The unique-header
  preflight then scans the same normalized entity that `multer` parses.
- The Rust isolated module verifies that a legal preamble containing a
  boundary-like substring is ignored, the actual field is parsed, and duplicate
  `Content-Disposition` in a preamble-bearing entity is rejected. The same
  duplicate input was rejected by the production C++ `http_decode_request`
  module (1 case, 3 assertions). Rust's preamble regression and existing
  boundary-admission module passed 2/2 in separate processes. Both backends ran
  independently on native ARM64. Rust used existing locked rlibs through direct
  `rustc --test`; Cargo caches remained untouched. The guarded C++ build used
  the stable target cache, which grew from 2.43 GiB to 2.51 GiB, below the
  4 GiB soft limit.
  Evidence, source snapshots, commands, results,
  and hashes are in
  `evidence/runtime-backend-validation/http-multipart-preamble-duplicate-cpp-arm64-20261125-r1/`
  and
  `evidence/runtime-backend-validation/http-multipart-preamble-duplicate-rust-arm64-20261125-r1/`.
- A negative control compiled the pre-fix Rust owner from the recorded HEAD
  snapshot. The same duplicate-header request was accepted and resolved to the
  second field name, confirming the regression test detects the original root
  cause.
- This closes duplicate semantic-header admission when a multipart preamble is
  present; it does not establish broad HTTP parser parity or full V1 completion.

### V1 live VJ multipart callback delivery

- One isolated ARM64 Cargo integration-test process starts the real VJ
  `httpRouter.serve` listener, sends a multipart request over loopback, and
  validates the production VJ handler's request value and response. It checks
  the empty multipart text body, exact entity bytes, BOM/malformed UTF-8
  replacement text, original part octets, content metadata, filename basename,
  binary bytes, and HTTP 200 callback result.
- Result: the single selected test passed 1/1 under native
  `aarch64-apple-darwin`, Rust 1.98.1, with locked offline dependencies. This
  module is independent of the C++ and Rust lower-level socket modules and owns
  its temporary package/cache, VJ process, loopback port, and request state.
- The production package now declares `http` directly because its Rust source
  imports that crate directly; Hyper's transitive dependency was not a valid
  crate dependency boundary. No production HTTP behavior changed in this cell.
- Evidence and source snapshots:
  `evidence/runtime-backend-validation/http-multipart-vj-callback-arm64-20261124-r1/`.
- This validates one live callback path only. It does not establish
  interpreter/Cranelift callback equivalence, full C++/Rust service parity, V1
  completion, GA completion, or performance.

### HTTP UTF-8 decoder comparison against the WHATWG oracle

- Historical implementation record: this section's ICU comparison describes
  the implementation available on 2026-11-24. C++ has since moved to simdutf;
  the later `C++ and Rust UTF-8 replacement decoding contract` section is the
  current implementation and validation record.

- The normative target for HTTP replacement decoding is the WHATWG Encoding
  Standard. The historical comparison used ICU for C++ and `encoding_rs` for
  Rust. A C++/Rust match alone is not treated as proof.
- The previous handwritten C++ decoder is not retained as the Rust design
  template or correctness oracle. Each backend uses a mature implementation
  selected against the WHATWG contract; the external `TextDecoder` corpus is
  the independent behavior check.
- The historical ICU implementation used `U8_NEXT_OR_FFFD` and an ICU 60
  minimum for WHATWG/Unicode-aligned malformed-sequence consumption. That
  implementation and guard are superseded by the pinned simdutf owner below.
- Both production decoders were compared independently with Node.js v26.13.0
  `TextDecoder` on native ARM64. The corpus contained all 65,536 two-byte
  sequences, 1,310,720 restricted-prefix and continuation-boundary
  three/four-byte sequences, and 20,000 deterministic random sequences. Text
  decoding strips a leading BOM; metadata decoding retains it.
- Result for the historical implementations: 1,396,256 cases, zero
  C++/oracle mismatches, zero Rust/oracle mismatches, and zero cross-language
  mismatches. The sampled evidence supported the then-selected ICU and
  `encoding_rs` implementations; it did not claim an exhaustive proof for
  every possible byte string. The later C++ implementation change is recorded
  below with its own acquisition evidence.
- Exact corpus, adapters, command, source snapshots, target identity and result:
  `evidence/runtime-backend-validation/http-text-whatwg-arm64-20261124-r1/`.

### C++/Rust request Content-Encoding contract

- Contract source: RFC 9110 §8.4 defines `Content-Encoding` as the ordered
  coding transformation applied to representation data. A receiver that does
  not support a coding ought to reject with 415 and advertise
  `Accept-Encoding` so the client can distinguish a coding failure. Because
  this server does not decode request content codings, only an absent field or
  one `identity` value is accepted; `identity` is tolerated for compatibility
  although RFC 9110 says it should not be sent in `Content-Encoding`.
- A live request exposed a backend divergence: C++ rejected unsupported coding
  before request admission, but Rust consumed the body and admitted the VJ
  callback. Rust now applies the policy before splitting or polling the body.
  Both owners return 415, `Accept-Encoding: identity`, a plain-text UTF-8
  representation with its content type, and close the connection without
  dispatching a callback. This keeps the early-rejection path from reusing a
  connection whose request body was intentionally left unread.
- Independent live-socket modules send the same mixed-case `Content-Encoding:
  gzip` request through each production listener. The C++ module was moved out
  of the shared product-session test into its own executable and process. It
  checks eight rejected request forms (unsupported codings, empty and repeated
  values, duplicate fields, HEAD, framed and unframed requests) and four
  admitted forms (absent coding, one `identity` value, OWS/case variation, and
  the test's shutdown request). Each rejected request verifies the 415 status,
  response type and length, `Accept-Encoding`, close header, body/HEAD rule,
  and that no callback was admitted; accepted requests exercise the callback.
  The Rust module remains an independent process with its own listener and
  callback state.
- Result: the migrated C++ socket module passed 1/1 test and 79/79 assertions;
  the Rust policy module passed 2/2 tests and its live listener module passed
  1/1. Both backends reject unsupported coding before callback admission and
  return matching 415 representation headers. Evidence is in
  `evidence/runtime-backend-validation/http-content-encoding-cpp-arm64-20261124-r2/`
  and `evidence/runtime-backend-validation/http-content-encoding-rust-arm64-20261124-r1/`.
  The original one-request C++ acquisition remains at
  `evidence/runtime-backend-validation/http-content-encoding-cpp-arm64-20261124-r1/`.
- The expanded C++ module was built within that acquisition's persistent target
  cache. Its cumulative growth reached 531.50 MiB against the declared 512 MiB
  budget, exceeding it by 19.50 MiB. No more build was started; the stable
  target cache remains available for later matching builds.
- This closes only unsupported request content-coding admission and its 415
  representation headers. It does not implement decompression, establish full
  HTTP service parity, close V1/GA, or provide performance evidence.
- Follow-up: the uWebSockets parser lowercases each field name in its
  `consumeFieldName` path before storing the request's header view. The C++
  transport's lowercase comparison therefore relies on a concrete parser
  guarantee. Added live-socket cases prove a mixed-case wire field name is
  rejected for `gzip` before callback admission and accepted for OWS-wrapped
  `identity`. The isolated ARM64 module passed 1/1 with 90/90 assertions; its
  cache ended at 3.96 GiB, below the 4 GiB soft limit. Evidence and exact
  parser/transport snapshots are in
  `evidence/runtime-backend-validation/http-content-encoding-field-name-case-arm64-20261125-r1/`.

### C++/Rust HEAD file-response ownership

- A reachable resource-state defect existed in both listeners: when a response
  used `removeFileAfterOpen=true`, the C++ transport and Rust response builder
  removed the opened file before applying HEAD body suppression. A HEAD probe
  could therefore consume a one-shot download and make the subsequent GET fail.
  RFC 9110 defines HEAD as obtaining representation metadata without transferring
  representation data and classifies safe methods as essentially read-only.
- Both owners now retain the file for HEAD while still deriving the
  representation length. The next GET streams the file and honors
  `removeFileAfterOpen`.
- Two independent ARM64 wire modules passed. The C++ guarded socket module
  passed 1/1 test and 16/16 assertions. The Rust integration module passed 1/1
  through the real VJ router, callback dispatcher, file response builder and
  Hyper HTTP/1 serializer. Each module used its own file, process, listener and
  output evidence.
- Evidence and source snapshots:
  `evidence/runtime-backend-validation/http-head-file-response-cpp-arm64-20261124-r1/`
  and
  `evidence/runtime-backend-validation/http-head-file-response-rust-arm64-20261124-r1/`.
- This closes the one-shot file side effect for HEAD; it does not establish full
  HTTP parity, V1 completion, GA completion, or performance.
- After the Rust response builder captured and emitted the opened file's known
  length, the real VJ route integration was rerun on native ARM64. It passed
  1/1: HEAD preserved the one-shot file and returned no body, then GET returned
  the declared length and exact payload before removing the file. The current
  route, response-builder and file-owner snapshots plus command output are in
  `evidence/runtime-backend-validation/http-head-file-response-rust-arm64-20261125-r1/`.

### Follow-up: bodyless statuses preserve one-shot files

- Root cause: both transports decided whether to consume a one-shot response
  file before applying the response-body suppression policy. HEAD already
  avoided removal, but statuses 204, 205, and 304 also suppress the
  representation; those responses could unlink a file without sending it.
- C++ and Rust now consult their response-body policy before passing
  `removeFileAfterOpen` to the file owner. Existing file validation and missing
  file fallback remain unchanged; only responses that actually send content
  can consume a one-shot file.
- The isolated C++ ARM64 socket module sent HEAD, GET/204, and GET/200 in order.
  The 204 response had no body, the file remained available, and the later 200
  streamed the payload before removing the path: 1/1 case and 20/20 assertions
  passed. The isolated Rust builder module checked the same lifecycle for
  204/205/304: 1/1 test passed. Both used production response policies and
  independent module-owned temporary files.
- Evidence and current source snapshots are in
  `evidence/runtime-backend-validation/http-bodyless-file-consumption-arm64-20261125-r1/`.
  This closes one-shot file consumption for bodyless responses only; it does
  not establish full HTTP parity, V1 completion, GA completion, or performance.

### C++/Rust HTTP/1 framing rejection at the live socket boundary

- Separate native ARM64 processes send the same raw request with a syntactically
  parseable but invalid Host port (`example.test:bad`) through each production
  listener. Both return HTTP 400 with the production framing owner's
  `invalid request framing` body and close the connection before callback
  dispatch.
- The isolated C++ module passed 1/1 test and 7/7 assertions. The exact-filtered
  Rust unit module passed 1/1; its bounded event queue timed out without a host
  callback. The exact error body proves the application framing owner handled
  the request rather than the underlying HTTP parser rejecting it first.
- No production behavior change was needed: both implementations already
  reject this authority at the request-framing boundary. Other framing errors
  remain covered by their independent owner-level tests; this socket cell does
  not claim full HTTP/1 parser conformance.
- Cache growth stayed within the declared 512 MiB acquisition budgets on both
  ARM64 target caches. Commands, outputs, target identities, source snapshots,
  storage records and SHA-256 manifests are in
  `evidence/runtime-backend-validation/http-request-framing-socket-cpp-arm64-20261124-r1/`
  and
  `evidence/runtime-backend-validation/http-request-framing-socket-rust-arm64-20261124-r1/`.
- This verifies one live rejection path only. It does not establish full
  C++/Rust HTTP parity, V1 completion, GA completion, or performance.

### C++/Rust HTTP framing error precedence

- Root cause: after validating each `Content-Length`, Rust classified a
  duplicate or unsupported `Transfer-Encoding` before checking whether both
  framing headers were present. C++ checks the `Content-Length` plus
  `Transfer-Encoding` conflict first. Thus inputs such as
  `Content-Length: 4` with `Transfer-Encoding: gzip` produced different
  internal errors, despite both being rejected before body processing.
- Rust now gives the shared conflict classification precedence whenever both
  framing fields exist, then classifies unsupported or repeated transfer
  codings when they appear alone. C++ behavior and the public 400/close policy
  are unchanged. This aligns the internal error contract without broadening
  either parser's supported framing subset. RFC 9112 §6.3 permits rejecting a
  request containing both fields and requires closing the connection after
  responding; the existing 400/close policy follows that safer option.
- The isolated C++ ARM64 framing modules passed 2/2 with 15/15 assertions.
  The standalone Rust ARM64 harness, compiled with the existing locked `http`
  artifact and no Cargo build, passed 5/5 tests; this includes the two framing
  tests, their authority dependency tests, and the process-isolation runner
  test. Both tests cover unsupported and duplicate transfer codings combined
  with `Content-Length`; both classify them as conflicting framing.
- Exact source snapshots, commands, result summaries, target identity, cache
  accounting, and SHA-256 manifest are in
  `evidence/runtime-backend-validation/http-framing-error-precedence-arm64-20261125-r1/`.
- This closes only the cross-backend internal error-precedence mismatch. It
  does not establish full HTTP/1 parser conformance, complete backend parity,
  V1 completion, GA completion, or performance.

### Native `Task<void>` local and await contract

- Root cause: the Rust Cranelift value ABI already represents task handles and
  encodes a void task result as the canonical null value, but its callable-result
  eligibility predicate omitted `Task<void>`. The real `std.httpRouter.serve`
  path stores the `Task<void>` returned by `serveHttp`, so preflight rejected a
  valid task value before reaching route compilation.
- The callable-result predicate now admits a task whose inner result is `void`.
  The regression lives in `engine/src/native_task_void_test.rs` as one filtered
  test with its own temporary package and runtime state; it creates the task,
  stores it in a local, awaits it, and compares interpreter with Cranelift. No
  ordinary C++ product behavior change follows from this Rust-engine-only gap.
- The exact-filtered ARM64 regression passed 1/1 in its own process; the parent
  test harness also passed 1/1. Direct `rustc --test` compiled the current
  engine against existing Cranelift artifacts into a fresh temporary directory
  with a 1 GiB ceiling. After the shared resume encoder became type-directed,
  this module was rerun and passed 1/1 in the parent harness and isolated child;
  peak temporary compiler output was 92,210,160 bytes and both Cargo target
  directory sizes remained unchanged. Cargo was not invoked. Its command,
  source snapshots, target identities, receipts and verified `SHA256SUMS`
  manifest are in
  `evidence/runtime-backend-validation/native-task-void-arm64-20261124-r1/`.
- This validates the `Task<void>` local/await slice only. It adds no V1 cell or
  performance claim, and does not establish broad backend parity or full
  `httpRouter.serve` service behavior.
- The Cargo-integrated test later exposed a second `Task<void>` boundary defect:
  async completion returns `RuntimeValue::Null`, but the Rust host-result
  encoder accepted null only for optional types and rejected `Builtin(Void)`.
  It now maps a checked void result to canonical `VjValue::null()`. C++ already
  uses `VJ_VALUE_NULL` for `ScalarType::Void` and validates a zero payload, so no
  C++ change was needed. The exact Cargo module passed 1/1 in its parent harness
  and isolated child after the fix; the adjacent Cargo `Task<float>` module also
  passed 1/1. The original failure, passing runs, source snapshots and target
  identities are in
  `evidence/runtime-backend-validation/native-task-void-cargo-root-fix-arm64-20261125-r1/`.

### Native `Task<float>` value ABI round trip

- Root cause: the Rust Cranelift ABI already tags Float values as Float64 and
  validates Float resume payloads, but native callable admission omitted Float
  parameters/results and task-result decoding omitted Float. A valid
  `Task<float>` could therefore be rejected before execution or fail when its
  completed result crossed back into the runtime.
- The Rust boundary now admits Float64 scalar parameters, direct results, and
  `Task<float>` results, and decodes task completion through the ABI's checked
  Float64 accessor. The isolated regression is
  `engine/src/native_task_float_test.rs`; it passes a Float parameter into an
  async function, awaits its `Task<float>`, and compares interpreter and
  Cranelift results.
- The exact-filtered ARM64 test passed 1/1 in both the parent harness and
  isolated child using direct `rustc --test`; peak temporary compiler output
  was 52,115,816 bytes and both Cargo target directory sizes were unchanged.
  Its fixture keeps Float task completion and equality inside the supported
  `main() -> int` entry contract. Cargo-integrated validation subsequently
  passed 1/1 in the parent harness and isolated child with the stable target
  already built; Cargo target size remained unchanged. Direct-harness evidence
  is in `evidence/runtime-backend-validation/native-task-float-typed-resume-arm64-20261124-r1/`,
  and Cargo evidence is in
  `evidence/runtime-backend-validation/native-task-float-cargo-arm64-20261125-r1/`.
- The Float ABI audit also covered async argument encoding, closure signatures
  and closure capture validation. These paths now admit Float64, which uses the
  existing fixed-width payload and needs no managed-handle rooting. A separate
  capture-and-callback differential is isolated in
  `engine/src/native_float_closure_test.rs`; its isolated Float capture and
  callback-parameter differential also passed 1/1 in the parent harness and
  isolated child through direct `rustc --test`. It uses Float equality rather
  than unsupported native Float arithmetic. Its receipt is in
  `evidence/runtime-backend-validation/native-float-closure-typed-resume-arm64-20261124-r1/`.
- The C++ task store uses canonical shape-checked `ValueConstruction` and
  publishes the settled value through the destination's checked shape; this
  Rust Cranelift admission/decoding omission has no corresponding C++ defect.

### Native `Task<Bytes>` local and await contract

- Root cause: Bytes already has an owner-managed heap-handle representation,
  checked resume-value decoding, and a task-result decoder, but the Rust
  Cranelift local-task eligibility predicate omitted `Task<Bytes>`. A valid
  local task could therefore be rejected before its existing ABI path ran.
- The task-result predicate now admits Bytes and optional heap-backed results
  whose encoder, resume validator and completion decoder already agree. The
  isolated regression in `engine/src/native_task_bytes_test.rs` passes Bytes
  through a direct function result and `Task<Bytes>`, stores and awaits the task,
  then observes the returned byte. Its first attempt exposed an isolated-fixture
  defect: the package created an empty standard-library root while importing
  `std.bytes`, and registered no bytes intrinsic. The fixture now reads the
  immutable toolchain standard-library source and registers only the bytes host
  module; it creates a fresh `ProcessHost` for each backend. The module passed
  1/1 in both its parent harness and isolated child process through direct
  `rustc --test`; compiler output peaked at 52,116,360 bytes and both Cargo
  target directory sizes were unchanged. Its command, inputs, receipts and
  verified `SHA256SUMS` manifest are in
  `evidence/runtime-backend-validation/native-task-bytes-arm64-20261124-r1/`.
- After the shared resume encoder was changed to use the checked task result
  type, the Bytes differential was rerun independently and passed 1/1 in both
  harness and child. Peak temporary output was 52,115,816 bytes; target cache
  sizes remained unchanged. The result is in
  `evidence/runtime-backend-validation/native-task-bytes-typed-resume-arm64-20261124-r1/`.
- Optional integer task storage and resumption have a separate isolated
  differential in `engine/src/native_task_optional_int_test.rs`. Its fixture
  had the same missing standard-library/host-module setup and now uses the same
  immutable standard-library input with only the bytes host module registered.
  It passed 1/1 in the parent harness and isolated child process through direct
  `rustc --test`; compiler output peaked at 52,116,360 bytes and both Cargo
  target directory sizes were unchanged. The separate module evidence and its
  verified `SHA256SUMS` manifest are in
  `evidence/runtime-backend-validation/native-task-optional-int-arm64-20261124-r1/`.
- After the shared type-directed resume change, the Optional<Int> differential
  passed again as its own exact-filtered module; peak temporary output was
  52,115,816 bytes and target cache sizes remained unchanged. Evidence is in
  `evidence/runtime-backend-validation/native-task-optional-int-typed-resume-arm64-20261124-r1/`.
- C++ task completion already validates canonical completion and destination
  shapes before publishing through the value store; no matching C++ defect was
  found in this Rust-only local-task admission gap.

### Native `Task` unit-enum result round trip

- Root cause: Cranelift lowers unit-enum variants to checked integer
  discriminants and emits the `Int` result tag, but task completion decoding
  accepted only heap-backed nominal values. The local-store and Task result
  eligibility checks also omitted unit enums. A valid async unit-enum result
  could therefore fail at task completion or when stored before await.
- Task completion now maps only an in-range discriminant whose declared
  variant has no payload back to its checked `RuntimeValue::Enum`; invalid
  discriminants fail as a task result type mismatch. Local and Task result
  admission now includes the same checked unit-enum predicate. The isolated
  regression in `engine/src/native_task_unit_enum_test.rs` covers creation,
  local storage, await, and enum matching against the interpreter. The first
  run found the underlying defect: resumed values were encoded without the
  awaited result type, so the unit enum's integer ABI discriminant was emitted
  as a heap handle. The task owner now uses the checked task result type and
  the shared typed encoder; unit-enum encoding validates declaration, variant,
  and payload shape before emitting the discriminant.
- The exact-filtered differential passed 1/1 in the parent harness and isolated
  child through direct `rustc --test`; the pre-fix malformed-result failure and
  final receipt are preserved in
  `evidence/runtime-backend-validation/native-task-unit-enum-arm64-20261124-r1/`.
  Peak temporary output was 92,210,160 bytes and both Cargo target directory
  sizes remained unchanged. C++ task completion's canonical shape check
  already covers this result category; no corresponding C++ change was needed.

### Native `Task` array and payload-enum result round trips

- Root cause: native value encoding and resume validation already use owned
  heap handles for supported arrays and payload enums, and the completion
  decoder already checked nominal heap values. It did not decode arrays, while
  Task local-result admission omitted arrays and payload enums. These supported
  values could fail between task completion and await.
- Completion decoding now checks array elements against the awaited checked
  type. Task result admission now includes arrays only when their element type
  is recursively supported by the completion decoder; an encodable task handle
  or unit-enum discriminant alone is not enough to prove an array can be
  reconstructed. Async entry signatures also reject unsupported completion
  types during preflight, before native effects. Payload enums remain admitted
  only through the nominal decoder that validates declaration and payload
  shape. Independent package differentials cover `Task<[int]>` and
  `Task<Outcome>` in their own files.
- The isolated `Task<[int]>` and `Task<Outcome>` differentials each passed 1/1
  in their parent harness and child process through direct `rustc --test`.
  Peak temporary compiler output was 52,115,816 bytes for each and target cache
  sizes remained unchanged. Separate receipts are in
  `evidence/runtime-backend-validation/native-task-array-typed-resume-arm64-20261124-r1/`
  and
  `evidence/runtime-backend-validation/native-task-payload-enum-typed-resume-arm64-20261124-r1/`.
  C++ completion continues to validate canonical completion and destination
  shapes; no corresponding defect was found.
- The thirteen focused task/closure/unit-enum regressions now run their test
  body in an exact-filtered child process with module-owned `TMPDIR`, `TMP`,
  and `TEMP`.
  The launcher clears inherited environment variables before starting the child,
  restoring only platform dynamic-library search paths needed to load the test
  executable (and `PATH` plus `SYSTEMROOT` on Windows). It requires both the
  module marker and a distinct recorded parent PID before entering the child
  test body, so an ambient module marker alone cannot bypass process isolation.
  The library test harness only launches each cell; its mutable package and
  runtime state live in that cell's process. A standalone ARM64 `rustc --test`
  smoke harness passed 1/1 and verified distinct parent/child PIDs, the
  per-module temporary directory, and the module marker. Current direct-rustc
  exact-module runs have independently passed for Task<void>, Task<float>,
  Task<Bytes>, Task<int?>, Task<[int]>, Task<Outcome>, unit-enum Task and
  Task<[Theme]>; each result is recorded in its own evidence directory. Other
  Cargo-integrated and full-crate checks remain open because the Cargo target
  directories exceed the acquisition budget.

### Public HTTP router callback after typed Task resume change

- The production `native_backend_runs_public_http_router_callback_path`
  differential was rerun after Task resume values began using the checked
  result TypeId. It passed 1/1 on native ARM64: interpreter and Cranelift
  selected `/users/4%32`, returned the same value and response, and completed
  callback release and server-task lifecycle checks.
- The exact-filtered test ran as its own process using direct `rustc --test`
  and existing target-matched Cranelift dependencies. Peak temporary compiler
  output was 52,115,816 bytes; both Cargo target cache sizes were unchanged.
  Cargo was not invoked because those caches exceed the 4 GiB acquisition
  budget. Source snapshots, command, output, cache measurements, and a verified
  SHA-256 manifest are in
  `evidence/runtime-backend-validation/public-http-router-after-task-abi-arm64-20261125-r1/`.
- This revalidates one public router callback path against the Task ABI change;
  it does not prove listener/socket behavior, full service parity, V1/GA
  completion, or performance.

### Native unit-enum values at typed ABI boundaries

- Root cause: checked Cranelift values represent a payload-free enum as an
  integer discriminant, while the Rust runtime stores it as a declaration- and
  variant-identified `RuntimeValue::Enum`. Several typed ABI boundaries decoded
  or encoded the raw integer without using the expected type, so arrays,
  nominal fields, enum payloads, and closure captures could lose enum identity
  or fail to round-trip.
- Typed value conversion now validates the enum declaration, nonnegative and
  in-range variant index, and zero-payload schema before constructing the
  runtime enum. Encoding validates the same schema before returning the ABI
  discriminant. Array construction, append, indexing, task resume, struct
  construction/field access, enum payload construction/extraction, and closure
  captures use these checked boundaries. Async closure arguments now use the
  same typed decoder rather than maintaining a second discriminant conversion.
- Added independent isolated differentials for `Task<[Theme]>` array round-trip,
  mutable unit-enum array append/index, unit-enum struct field round-trip, a
  unit enum nested in a payload enum, and unit-enum closure capture.
  Each exact-filtered module passed 1/1 in its parent harness and isolated child
  via direct `rustc --test`, with a separate evidence directory and unchanged
  Cargo target caches: `Task<[Theme]>` at
  `evidence/runtime-backend-validation/native-task-unit-enum-array-arm64-20261124-r1/`,
  array append/index at
  `evidence/runtime-backend-validation/native-unit-enum-array-append-arm64-20261124-r1/`,
  struct field at
  `evidence/runtime-backend-validation/native-unit-enum-struct-typed-resume-arm64-20261124-r1/`,
  nested payload at
  `evidence/runtime-backend-validation/native-unit-enum-payload-arm64-20261124-r1/`,
  and closure capture at
  `evidence/runtime-backend-validation/native-unit-enum-closure-typed-resume-arm64-20261124-r1/`.
  C++ uses a distinct tagged-variant layout: checked enum construction
  validates the declaration's discriminant, and component traversal rejects a
  tag outside that declaration. This scalar-discriminant/native-enum mismatch
  is specific to the Rust Cranelift ABI; no C++ change was indicated.
- The six focused modules later passed through the Cargo test target using the
  active `mbx 1.31.0` managed target: `Task<UnitEnum>`, `Task<[UnitEnum]>`,
  unit-enum array append/index, struct field, payload-enum nesting, and closure
  capture. Each exact selector ran separately and passed in the parent Cargo
  harness and isolated child. Evidence, commands, results, source snapshots,
  and hashes are in
  `evidence/runtime-backend-validation/native-unit-enum-cargo-modules-arm64-20261125-r1/`.
  Full-crate validation remains a separate unrun scope.

### Rust Cranelift native entry-result heap-kind validation

- Root cause: `String` and `Bytes` share the native ABI's heap-handle tag. The
  native entry-result decoder resolved the handle but did not verify the
  decoded `RuntimeValue` against the checked result type. A malformed or
  incorrectly produced handle could therefore cross the Cranelift boundary as
  the wrong heap value. The await-resume path already uses the execution
  state's canonical runtime type validator; the entry-result path had omitted
  that check.
- Both String and Bytes entry-result branches now decode the handle and require
  `ExecutionState::native_value_matches_type` to accept the declared type
  before returning the value. The isolated regression checks valid String and
  Bytes round trips and rejects both cross-type handle substitutions.
- On native ARM64, the current Rust test crate compiled with direct `rustc`
  against the existing Cranelift target dependencies. The exact-filtered test
  passed in its own isolated child process; temporary compilation output peaked
  at 52,010,536 bytes and both Cargo target directories remained unchanged.
  The crate was not built through Cargo because the stable target directories
  exceed the recorded 4 GiB budget, so Cargo-integrated validation remains
  open.
- The corresponding C++ synchronous result boundary validates returned values
  against the canonical declared result shape before exposing them. No C++
  change was indicated.
- Cargo integration was subsequently verified on native ARM64 through the
  managed `mbx 1.31.0` target. The exact-filtered module passed in the parent
  harness and isolated child. Its command, output, target, source snapshot, and
  hashes are in
  `evidence/runtime-backend-validation/native-result-boundary-cargo-arm64-20261125-r1/heap-kind/`.
- Command, current source and manifest snapshots, target/cache identities,
  output, and SHA-256 manifest are in
  `evidence/runtime-backend-validation/native-result-heap-kind-arm64-20261124-r1/`.
  This closes one malformed native entry-result boundary only; it does not
  establish Cargo-integrated validation, broad C++/Rust parity, V1 completion,
  GA completion, or performance.

### Rust Cranelift native entry-result Task type validation

- Root cause: the native entry-result decoder resolved `Task<T>` handles but
  did not compare the task record's completion type with the checked `Task<T>`
  result. A valid handle for one task result type could therefore escape under
  another checked Task type. The existing await path already enforced this
  contract.
- The decoder now validates the decoded task with
  `ExecutionState::native_value_matches_type` before returning it. The isolated
  regression creates its valid `Task<Int>` through the native host-call path,
  accepts that declared type, and rejects the same handle as `Task<String>`.
- The regression failed before the fix at the wrong-type assertion, then passed
  after the fix on native ARM64. The parent and isolated child each report 1/1;
  temporary compilation output peaked at 52,012,200 bytes, and both Cargo
  target directories remained unchanged. This used direct `rustc --test` with
  existing target-matched Cranelift dependencies because the Cargo target
  directories exceed the recorded 4 GiB budget; Cargo-integrated validation
  remains open.
- C++ task boundaries were checked: `ComponentTaskStore::validate` checks an
  admitted Task shape against the stored completion shape, and scheduler
  preparation and producer binding call it with their checked shape. No
  corresponding C++ defect was found, so C++ was not changed.
- The Cargo-integrated `native_task_result_rejects_wrong_inner_type` selector
  also passed in the parent harness and isolated child on native ARM64 through
  `mbx 1.31.0`. Its command, output, source snapshot, and hashes are in
  `evidence/runtime-backend-validation/native-result-boundary-cargo-arm64-20261125-r1/task-completion-type/`.
- Pre-fix and post-fix source snapshots, acquisition commands, target/cache
  identities and outputs are recorded in
  `evidence/runtime-backend-validation/native-task-result-type-arm64-20261124-r1-red/`
  and `evidence/runtime-backend-validation/native-task-result-type-arm64-20261124-r2-green/`.
  This validates one Rust native entry-result type boundary only; it does not
  establish broader language parity, product completion, GA completion, or
  performance.

#### Follow-up: unify both Rust native Task return boundaries

- A source audit found a second decoder in `NativeBaselineBackend::run_native_entry`:
  the async-step path had been type-checked, but the ordinary synchronous entry
  path still decoded a `Task<T>` handle without validating `T`. Both were real
  native return boundaries and needed the same rule.
- Both paths now call `decode_native_task_result`, which resolves the owner-issued
  handle and checks the resulting `RuntimeValue::Task` against the checked
  `Task<T>` using `ExecutionState::native_value_matches_type`.
- The atomic ARM64 regression uses a Task created through the native host-call
  contract. It verifies the exact type through both decoder entry points and
  rejects the mismatched inner type through both. The isolated parent and child
  each passed 1/1; temporary compile output peaked at 52,012,216 bytes and Cargo
  target caches remained unchanged. Formatting and `git diff --check` passed.
- A separate isolated same-CFG differential now exercises the production
  `run_native_entry` branch with a synchronous `main() -> Task<int>` returning
  an async child's Task. Interpreter and Cranelift both returned a Task value;
  parent and child each passed 1/1. Its source snapshot and run receipt are in
  `evidence/runtime-backend-validation/native-task-entry-result-arm64-20261124-r1/`.
- The C++ Task owner already validates an admitted Task shape against the
  stored completion shape, so no C++ change was indicated. Current shared-decoder
  source, C++ comparison snapshots, target/cache identities, command, output and
  hashes are in
  `evidence/runtime-backend-validation/native-task-result-type-arm64-20261124-r3-green/`.
- This follow-up closes the duplicate Rust Task return-decoding omission only;
  Cargo-integrated validation, broader backend parity, V1/product completion,
  GA completion and performance remain outside this evidence.

### C++ and Rust UTF-8 replacement decoding contract

- Correctness authority: the WHATWG Encoding Standard UTF-8 decoder, including
  maximal-subpart error recovery. Caller policy controls whether an initial BOM
  is removed. Node's `TextDecoder` is the independent executable reference;
  C++ and Rust agreeing with each other alone is not sufficient evidence.
- C++ now uses one decoder in `engine/cpp/include/vj/text_decoding.hpp` backed
  by the pinned simdutf 9.5.0 single-header distribution. Its documented
  `convert_utf8_to_utf16_with_replacement` API replaces each Unicode maximal
  subpart with U+FFFD. Valid UTF-8 takes the validation-and-copy path; malformed
  input uses the replacement conversion. HTTP body text removes only its
  initial BOM, while URL query values and multipart metadata preserve it.
  Latin-1 metadata conversion remains separate. Rust uses `encoding_rs` for the
  same WHATWG replacement contract and keeps its caller-specific BOM policy.
- Node 26.13.0 `TextDecoder` output for the shared malformed-sequence vectors
  matches the C++ and Rust expected values, including truncated prefixes,
  restricted second bytes, isolated continuation bytes, overlong forms, and a
  non-continuation after a valid multibyte prefix. C++ also asserts both BOM
  policies explicitly.
- Native ARM64 isolated C++ validation passed: UTF-8 decoder (72,211
  assertions), URL path decoding (15), multipart decoding (21), decoded request
  (14 + 4), multipart limits (13), HTTP text socket (7), multipart socket
  (28 + 3), and HTTP server configuration/socket (34 + 13). Each selected
  target ran its own process; the socket and combined doctest targets reported
  their cases as separate invocations. The Rust replacement-decoder test passed
  1/1 using the existing `encoding_rs` dependency. The guarded native ARM64
  product build also completed with simdutf in the production C++ object set.
- The ARM64 target cache ended at 1.91 GiB, below its 4 GiB soft limit.
  Commands, Node reference outputs, module receipts, source snapshots, and
  their manifest are in
  `evidence/runtime-backend-validation/simdutf-whatwg-decoder-arm64-20261125-r1/`.
- After replacing the prior C++ decoder with simdutf, the current production
  C++ and Rust decoder owners were rerun against the same 1,396,256-row frozen
  WHATWG corpus and Node `TextDecoder` oracle. Both had zero oracle mismatches;
  C++/Rust mismatch count was also zero. This closes the previous evidence gap
  where the larger corpus covered the superseded C++ decoder only. Reproduction
  inputs, current source snapshots, commands, toolchain identities, and hashes
  are in
  `evidence/runtime-backend-validation/simdutf-whatwg-exhaustive-arm64-20261125-r1/`.
- Rust now requires and locks `encoding_rs 0.8.44`. That release fixes a
  soundness bug in the optional `simd-accel` partial Latin-1 conversion API.
  The current ARM64 feature tree does not enable `simd-accel`, and VJ's HTTP
  call uses the complete-slice `UTF_8.decode_without_bom_handling` API; the
  update removes the older crate version without changing the decoding API or
  BOM policy. The 0.8.44 production-module snapshot matched Node's WHATWG
  oracle for all 1,396,256 frozen rows. `cargo tree --locked --offline` and
  `cargo metadata --locked --offline --no-deps` both pass for the updated
  manifest and lockfile. A full engine Cargo build was not run; this records
  dependency resolution and decoder behavior evidence, not a fresh engine
  build. Version diff, crate archives, commands, source snapshot, corpus, and
  results are in
  `evidence/runtime-backend-validation/encoding-rs-0844-whatwg-arm64-20261125-r1/`.
- The decoder implementation and its direct URL, multipart, request, and socket
  consumers are validated on native ARM64. This does not claim full HTTP feature
  parity across every execution backend or a performance comparison.
- C++ now uses simdutf's `utf16_length_from_utf8_with_replacement` result as the
  exact UTF-16 output capacity and passes that same result to the replacement
  converter. This removes the locally maintained byte-to-code-unit capacity
  bound and reuses simdutf's validation/error-location pass. The isolated ARM64
  decoder module passed 1/1 case and 72,211/72,211 assertions. The stable target
  cache remained below its 4 GiB soft limit. The exact source snapshot and
  module receipt are in
  `evidence/runtime-backend-validation/simdutf-exact-output-sizing-cpp-arm64-20261125-r1/`.
- This changes buffer sizing only; the decoder contract, Rust implementation,
  oracle corpus result, and BOM policy are unchanged. It adds no performance,
  service-parity, or V1 completion claim.

### C++/Rust HTTP response duplicate-field policy

- Root cause: both response validators checked each field independently and
  then emitted every caller-supplied field line. They therefore allowed
  duplicate singleton fields such as `Content-Type`; C++ also allowed a caller
  `Date` to coexist with the transport-generated `Date` line. Hyper and
  uWebSockets both generate `Date` by default; uWebSockets also added a
  framework-specific `uWebSockets` marker that Hyper does not emit.
- RFC 9110 §5.3 permits repeated field lines only when the field definition
  allows comma-list recombination, with `Set-Cookie` as the established
  non-list exception. The VJ response API does not carry field-definition
  metadata, so both validators now reject duplicate names case-insensitively,
  while retaining multiple `Set-Cookie` lines. Callers must provide list-valued
  fields as one comma-combined line. `Date`, `Content-Length`, and
  `Transfer-Encoding` remain transport-owned and cannot be supplied by callers.
- The C++ HTTP transport disables uWebSockets' default framework marker on its
  event loop, matching Hyper's response surface and avoiding a C++-only
  implementation fingerprint. The `uWebSockets` field is therefore an
  ordinary caller header in both implementations. This keeps the change at the
  shared HTTP transport boundary; no language or standard-library API change is
  needed.
- The C++ and Rust owner validators run before response file handling or wire
  serialization. Four atomic C++ cases passed in separate processes with
  14/14 assertions; all six Rust owner tests now run in separate child
  processes and passed 6/6. Coverage
  includes case-insensitive duplicate `Content-Type` rejection, repeated
  `Set-Cookie` acceptance, reserved transport metadata, and existing framing
  and syntax rejection. Formatting and `git diff --check` passed.
- The guarded ARM64 C++ build completed. Its stable target cache grew from
  2.51 GiB to 3.80 GiB, below the 4 GiB soft limit. Rust tests used the
  existing target-matched `http` crate artifact without changing Cargo caches.
  Commands, test outputs, source snapshots, and SHA-256 records are in
  `evidence/runtime-backend-validation/http-response-header-duplicate-policy-arm64-20261125-r1/`.
- The six Rust validator assertions are also captured with the isolation harness,
  current source, and checksums in
  `evidence/runtime-backend-validation/http-response-header-tests-isolated-arm64-20261125-r1/`.
  The target-matched Cargo cache grew by 192 KiB for this retest, within the
  512 MiB acquisition ceiling; the test-only change did not alter production
  header behavior.
- A follow-up complexity review found that duplicate detection still compared
  each response field against all prior fields, making a large application-built
  header list O(n²). Both owners now sort non-`Set-Cookie` names and compare
  adjacent entries, giving deterministic O(n log n) comparisons without hash
  collision behavior or an arbitrary field-count limit. C++ retains the first
  offending input index; input order and wire order remain unchanged. Each
  isolated owner test validates 4,096 unique fields and rejects an appended
  case-insensitive duplicate. The four C++ modules passed 17/17 assertions and
  the six Rust child-process tests passed 6/6. The guarded native ARM64 build
  succeeded. This acquisition's ARM64 Zig cache grew from 2,439,616 KiB to
  3,639,084 KiB, exceeding its declared 512 MiB per-acquisition growth budget
  by 675,180 KiB while remaining below the existing 4 GiB cache soft limit; no
  cache was deleted. The Rust target grew by 620 KiB. Exact commands, source
  snapshots, toolchain identity, logs, and checksums are in
  `evidence/runtime-backend-validation/http-response-header-duplicate-complexity-arm64-20261125-r1/`.
  These correctness tests do not measure runtime performance or establish a
  measured speedup.
- This establishes the selected response-header owner contract only; it does
  not prove every HTTP field's application semantics, complete C++/Rust HTTP
  parity, V1 completion, GA completion, or performance.
- The follow-up wire check ran separate native ARM64 C++ and Rust HTTP/1
  serializer modules. Both emitted `Date`, neither emitted the uWebSockets
  marker by default, and both accept an explicitly caller-supplied
  `uWebSockets` field at the owner validator. The C++ response module passed
  1/1 with 26/26 assertions; the Rust response-builder wire test passed 1/1.
  The exact current source snapshots, module commands and receipts are in
  `evidence/runtime-backend-validation/http-response-server-header-parity-arm64-20261125-r1/`.

### C++/Rust URL intrinsic semantic owners

- The URL query behavior had multiple orchestration copies: C++ plain-host
  query materialization lived in `url_runtime.hpp`, Component Host repeated
  pair splitting and construction in `component_host_executor.hpp`, and Rust
  kept query and path decoding inside the broad `host.rs` dispatcher. The
  percent-octet behavior was already shared between the two C++ paths; this
  was a source-of-truth and isolation defect, not a demonstrated output bug.
- C++ now has one pure `url_detail::parse_query_pairs` owner used by both host
  paths. Its percent decoder uses a compile-time mode so form decoding returns
  a string while strict path decoding returns an optional, making invalid
  escapes explicit at the type boundary. Rust now owns both operations in
  `url_runtime.rs`; query parsing remains delegated to the locked
  `form_urlencoded` implementation, while host dispatch only wraps runtime
  values. The native driver and regular host route call the same Rust path
  decoder.
- A shared behavioral vector was checked against Node `URLSearchParams`:
  nine ordered pairs cover repeated keys, plus-as-space, malformed UTF-8,
  malformed percent escapes, first-equals splitting, empty items and BOM
  retention. C++ URL-query validation passed 1/1 case and 20/20 assertions;
  strict path-segment validation passed 1/1 and 15/15. The Rust query and path
  tests each passed 1/1 in separate direct `rustc --test` processes against
  the existing locked `form_urlencoded` artifact. The guarded native ARM64
  product build completed after the owner changes.
- The ARM64 Zig target cache ended at 3.84 GiB against its 4 GiB soft limit.
  The existing Rust Cargo target directory measured 19 GiB, above the plan's
  4 GiB Cargo acquisition budget, so the initial URL-owner acquisition did not
  run Cargo. The subsequent current-source public-router retest compiled the
  Rust library and driver through Cargo in the separate, target-matched
  native-baseline cache. This verifies compilation of the Rust `host.rs`
  `call_url` wrapper. A dedicated isolated native ARM64 test now also invokes
  that production wrapper directly and checks its ordered nested String-array
  result for repeated keys, plus decoding, and a valueless key. It passed 1/1.
  No production URL behavior change was needed. No performance claim is made.
- Commands, isolated process receipts, Node reference output, source snapshots,
  and SHA-256 manifest are in
  `evidence/runtime-backend-validation/url-runtime-cross-language-arm64-20261125-r1/`
  and
  `evidence/runtime-backend-validation/url-host-call-adapter-rust-arm64-20261125-r1/`.

### Current-source public HTTP router callback retest

- The exact-filtered `driver::tests::native_backend_runs_public_http_router_callback_path`
  test was rerun on native ARM64 against current source after the Nov 24 source
  manifest had drifted. Interpreter and Cranelift completed the same checked
  production router callback path with matching results and callback/task
  lifecycle assertions; 1/1 test passed.
- The first attempt caught a caller mismatch introduced by the URL owner
  extraction: `parse_query_pairs` returns an owned `Vec`, while `host.rs`
  still called iterator methods directly. The host boundary now calls
  `into_iter()` before mapping the owned pairs. The isolated retest passed
  after this root fix.
- The run used the stable `aarch64-apple-darwin` native-baseline Cargo cache,
  which grew from 4,628,922,368 bytes to 4,813,422,592 bytes and remained
  below its declared 5 GiB limit. It is correctness evidence only: no
  performance measurement, GA score change, denominator change,
  socket/listener acceptance, or full
  service parity claim.
- Current source snapshots, exact command, initial compiler failure, raw test
  output and binary digest are archived in
  `evidence/runtime-backend-validation/actual-router-target-propagation-arm64-20261125-r1/`.

### Live loopback callback through Cranelift and the reference interpreter

- The isolated `ordinary_run_serves_one_dynamic_http_request_through_vj_router`
  integration module was run separately with
  `solution-specialized-interpreter` and `solution-native-baseline`. Each
  configuration launched its own VJ server process on an OS-selected loopback
  port, sent the same `GET /users/4%32` request through the production
  `std.httpRouter.serve` listener, and asserted HTTP 200 with body
  `id=42 path=/users/4%32`. Both passed 1/1 in their Cargo harness and isolated
  child process.
- This supplies the previously missing real listener/socket evidence for one
  dynamic route callback, including the Cranelift async handler path. The two
  backend runs are isolated and use identical source and response assertions;
  they are not one shared checked-CFG differential, nor do they establish
  broad service parity or GA completion. Per-backend commands, outputs, exact
  target, binary and source snapshots, and manifests are in
  `evidence/runtime-backend-validation/http-router-live-callback-interpreter-arm64-20261125-r1/`
  and
  `evidence/runtime-backend-validation/http-router-live-callback-native-arm64-20261125-r1/`.

### Live callback with a capturing async route closure

- Added an independent loopback integration module whose `Route` stores an
  async lambda capturing a String. A real `GET /users/4%32` request must
  receive HTTP 200 and body `captured=42 path=/users/4%32`, exercising closure
  retention, capture transport, async callback execution, dynamic route
  parameters, response materialization, and listener delivery together.
- The module passed separately under `solution-specialized-interpreter` and
  `solution-native-baseline`, each 1/1 in its Cargo harness and isolated child
  process. Each backend has separate source/binary snapshot, command, output,
  target and source manifest under
  `evidence/runtime-backend-validation/http-router-live-capturing-closure-interpreter-arm64-20261125-r1/`
  and
  `evidence/runtime-backend-validation/http-router-live-capturing-closure-native-arm64-20261125-r1/`.
- No implementation defect appeared in this path. This establishes one captured
  async closure route on a real listener for both backends, not general
  callback/closure parity, broad service parity, GA completion, or performance.

### C++/Rust oversized HEAD request-body-limit behavior

- The isolated Rust loopback module and C++ loopback doctest each send a
  three-byte request body with a one-byte configured limit. Both return 413
  for GET and HEAD; HEAD carries the GET representation length but no response
  body on the wire. The Rust server closes the connection after rejecting the
  oversized request body. The C++ doctest passed 1/1 case with 20/20
  assertions; the Rust integration test passed 1/1.
- The C++ transport already had the correct HEAD response branch, and Hyper's
  wire behavior already met the same contract. The suspected mismatch was not
  reproduced, so this investigation required no production implementation
  change. Each test ran in its own process with its own request and server
  state.
- Both runs were native ARM64 correctness checks, not performance data or
  canonical GA score rows. The C++ run's build log contains a Zig
  `failed command` diagnostic for the clang step, but the command exited zero,
  the generated test executable postdates the relevant source files, and the
  executable reported the passing assertions. The diagnostic is retained in
  the raw log rather than omitted.
- The C++ target cache ended at 5,160,058,880 bytes, below its 6 GiB hard cap;
  the Rust target cache ended at 5,063,663,616 bytes, below its 5 GiB cap.
  Acquisition plans, exact commands, test outputs, source snapshots, and
  verified SHA-256 manifests are in
  `evidence/runtime-backend-validation/http-request-body-limit-head-cpp-arm64-20261125-r2/`
  and
  `evidence/runtime-backend-validation/http-request-body-limit-head-arm64-20261125-r1/`.

### C++/Rust HTTP Host authority owner audit

- RFC 9110 defines the HTTP `Host` field as `uri-host` plus an optional port;
  both owners apply the corresponding RFC 3986 syntax checks for reg-name
  percent escapes, bracketed IPv6, IPvFuture, and decimal port text. C++ uses
  libuv for IPv6 parsing, while Rust uses `std::net::Ipv6Addr`; their direct
  source branches otherwise implement the same acceptance rules.
- The existing positive and malformed-input cases passed independently on
  native ARM64: C++ accepted 7/7 and rejected 10/10 assertions, with each
  doctest case forked into its own process and fresh temporary environment;
  Rust's accept and reject cases each passed in separate test-binary processes.
  No cross-language syntax mismatch was found, so neither production owner
  needed a code change.
- This is syntax validation only. It does not resolve DNS, define origin
  authorization policy, or establish complete HTTP-service parity. It adds no
  performance evidence or canonical GA ledger row. Commands, executable
  digests, source snapshots, process outputs, and verified manifests are in
  `evidence/runtime-backend-validation/http-host-authority-cpp-rust-arm64-20261125-r1/`.
- Normative references: [RFC 9110 §7.2](https://www.rfc-editor.org/rfc/rfc9110.html#section-7.2)
  and [RFC 3986 §3.2.2](https://www.rfc-editor.org/rfc/rfc3986.html#section-3.2.2).

### C++/Rust HTTP listener host-literal contract

- `std.httpTypes.ServerConfig.host` is documented as an IPv4 or IPv6 literal.
  Rust enforces that boundary with `std::net::IpAddr`; the C++ service path
  previously forwarded arbitrary nonempty strings to uWebSockets, where a
  hostname could be resolved through `getaddrinfo`. That made listener
  behavior backend-dependent and allowed DNS resolution before binding.
- Both C++ config readers now use one libuv `uv_inet_pton` predicate and reject
  DNS names, bracketed addresses, malformed literals, and embedded NUL before
  service-task creation. Numeric IPv4 and IPv6 literals remain accepted. Rust
  already enforces this public contract and required no implementation change.
- The native ARM64 isolated config case passed 1/1 with 49 assertions, including
  the hostname rejection and IPv4/IPv6 acceptance cases. Its sibling socket
  case passed 1/1 with 13 assertions in a separate process. The component
  config header passed a C++20 syntax-only compile. A direct isolated component
  product session case also passed 1/1 with 7 assertions: it starts the real
  coordinator with `localhost` and verifies rejection before bind, Failed state,
  and port 0. No x86 or performance result applies.
- Acquisition plan, source snapshots, commands, and result are in
  `evidence/runtime-backend-validation/http-server-config-ip-literal-cpp-arm64-20261125-r1/`.

### C++/Rust HTTP/1 status-line separator

- Root cause: `HttpTransport::respond` passed only the numeric status code to
  uWebSockets `writeStatus`. That API writes its argument verbatim, so C++ sent
  `HTTP/1.1 500\r\n` without the mandatory space after the code. The Rust Hyper
  path already emitted a standards-conforming status line.
- C++ now supplies the required separator and leaves the reason phrase empty.
  This is the minimal protocol-correct fix: [RFC 9112 §4](https://www.rfc-editor.org/rfc/rfc9112.html#section-4) makes the separator
  mandatory even when the optional reason phrase is absent, and tells clients
  to ignore the phrase. Rust required no change.
- One isolated ARM64 C++ loopback module passed 1 case / 11 assertions. It
  verifies invalid duplicate response fields map to a request-local 500 with a
  valid status line and fixed JSON body, then verifies the same listener serves
  the next valid request. The existing Rust real-TCP regression passed 1/1 in
  its own process against the same 500/body behavior.
- Evidence, current source snapshots, commands, outputs, executable digests,
  and SHA-256 manifest are in
  `evidence/runtime-backend-validation/http-response-failure-cpp-arm64-20261125-r1/`.
  The local ARM64 target cache grew 335,552,512 bytes, within the declared
  512 MiB acquisition budget and below its 6 GiB hard ceiling. The 20.6 GiB
  Rust target cache was used read-only; no Cargo build or performance test ran.
- This closes only the status-line serialization defect and this selected
  invalid-response recovery path. It adds no performance result or GA ledger
  point.

### C++/Rust HTTP handler failure response contract

- Root cause: the C++ request coordinator returned a fixed JSON 500 for a
  rejected handler task, and Rust's invalid-response fallback used the same
  generic error object. Rust's ordinary handler-rejection and canceled-reply
  branches instead returned a plain-text message. The differing branch was
  product behavior, not an HTTP-standard requirement.
- Rust now routes both failed callback outcomes through the same internal
  error response builder as invalid application responses. Handler diagnostics
  remain on server stderr and are not copied to the HTTP response.
- One isolated native ARM64 TCP module passed 1/1. It completed a request with
  a private handler diagnostic and verified HTTP 500, JSON content type, the
  exact generic error body, and absence of the diagnostic from the wire.
- The result is a product compatibility and error-disclosure fix, not a claim
  that RFCs mandate this JSON shape. It adds no performance evidence or GA
  ledger point. Source snapshots, exact command, dependency digests, output,
  and manifest are in
  `evidence/runtime-backend-validation/http-handler-error-contract-arm64-20261125-r1/`.

### C++/Rust HTTP remote-address text contract

- Root cause: C++ stored uWebSockets `getRemoteAddressAsText()` directly in
  `Request.remoteAddress`; that helper expands all IPv6 groups. Rust stores
  `SocketAddr::ip().to_string()`, which follows RFC 5952 canonical text. The
  same IPv6 peer therefore produced different request values and potentially
  different application rate-limit keys.
- The C++ socket boundary now formats the raw address with libuv
  `uv_inet_ntop`, an existing production dependency whose IPv6 formatter
  applies RFC 5952 compression, tie-breaking, lowercase, and IPv4-mapped text.
  Rust already uses the standard library's RFC 5952 formatter, so its
  production behavior remains unchanged.
- The isolated C++ ARM64 production-socket module passed 1/1 with 11 assertions,
  including an actual `::1` HTTP callback and canonical formatter vectors for
  loopback, `2001:db8::1`, and `::ffff:192.0.2.1`. The isolated Rust ARM64 TCP
  module passed 1/1 and observed `::1` in the real callback request.
- This closes only IPv4/IPv6 peer text canonicalization at the HTTP request
  boundary. The C++ isolated runner reported one module passed; this is a new
  independent result, not a legacy P1–P7 score. It adds no performance
  evidence. RFC reference:
  [RFC 5952](https://www.rfc-editor.org/rfc/rfc5952.html). Commands, exact
  source snapshots, build/test outputs, target identities, and manifests are
  in `evidence/runtime-backend-validation/http-remote-address-cpp-arm64-20261125-r1/`
  and `evidence/runtime-backend-validation/http-remote-address-rust-arm64-20261125-r1/`.
- Follow-up coverage exercised the previously untested four-byte IPv4 branch
  through both real HTTP socket paths. The C++ module now passed 20/20
  assertions with live `127.0.0.1` and `::1` requests, plus formatter vectors;
  the isolated Rust IPv4 callback test passed 1/1. Each process owned its
  listener and queue. The C++ build used 79,272 KiB of additional stable
  target-cache space, within its declared 512 MiB budget and 6 GiB ceiling.
  Exact evidence and manifests are in
  `evidence/runtime-backend-validation/http-remote-address-cpp-arm64-20261125-r2/`
  and `evidence/runtime-backend-validation/http-remote-address-rust-arm64-20261125-r2/`.

### C++/Rust HTTP request-header ordering contract

- Root cause: C++ exposed parser headers in wire order, while Rust built the same
  public VJ `Request.headers` array from `http::HeaderMap` iteration, whose order
  is not stable. Backend choice could therefore change an application-visible
  array even when both servers received the same request.
- Both transports now expose request headers in ascending lowercase field-name
  order. C++ uses a stable sort over parser order; Rust sorts unique names and
  emits each name's values through `HeaderMap::get_all`, which preserves value
  insertion order. This keeps repeated field-line order while removing the
  backends' unrelated cross-name ordering difference.
- The independent C++ ARM64 production-socket module passed 1/1 with 8
  assertions. It sent interleaved `x-zeta` and `x-alpha` fields and verified
  sorted names plus original order for the two `x-zeta` values. The Rust ARM64
  production-socket test passed 1/1 with the same request and expected result.
- Contract references: [RFC 9110, field order](https://www.rfc-editor.org/rfc/rfc9110.html#section-5.3);
  [Rust `HeaderMap::iter`](https://docs.rs/http/latest/http/header/struct.HeaderMap.html#method.iter)
  documents arbitrary iteration order, while
  [`HeaderMap::get_all`](https://docs.rs/http/latest/http/header/struct.HeaderMap.html#method.get_all)
  supplies all values for a field name.
- The C++ focused runner reported `GA test modules passed [+1]`; this is one
  isolated module point only. No performance claim is made. Exact commands,
  source snapshots, dependency identities, process output, cache accounting,
  executable digest, and manifests are in
  `evidence/runtime-backend-validation/http-request-header-order-cpp-arm64-20261125-r1/`
  and `evidence/runtime-backend-validation/http-request-header-order-rust-arm64-20261125-r1/`.

### C++/Rust response-file inspection error classification

- Root cause: C++ treated every `std::filesystem::is_regular_file` error as a
  missing file and returned 404. Rust preserves unexpected I/O errors through
  `open_response_file`; the HTTP runtime maps those construction errors to its
  generic 500 response. A self-referential symlink therefore exposed a
  backend-dependent response status.
- C++ now keeps the existing 404 behavior for missing and permission-denied
  paths, while unexpected filesystem inspection errors become the same generic
  500 response used by Rust. No Rust production change was needed.
- The isolated native ARM64 loopback module passed both cases in independent
  processes: the existing invalid-header recovery case (11 assertions) and a
  new self-referential-symlink case (6 assertions). The guarded command exited
  zero. The target cache grew 130,160 KiB against a 512 MiB acquisition budget
  and remained below its 6 GiB ceiling.
- Exact command, source snapshots, result, diagnostics, cache accounting, and
  executable identity are archived in
  `evidence/runtime-backend-validation/http-response-file-loop-cpp-arm64-20261125-r1/`.
- This closes only the unexpected response-file inspection error mapping. It
  adds no performance evidence, full HTTP parity claim, or legacy P1–P7 score.
- Follow-up source audit found a separate error path: after a regular-file
  inspection succeeds, C++ previously let `ifstream` open, `tellg`, or `seekg`
  failures fall through to the 404 branch. Rust propagates unexpected open or
  metadata I/O failures to the generic 500 response. C++ now keeps expected
  missing/permission failures on the 404 path and converts unexpected open,
  length, or seek failures to the same generic 500 response. Rust required no
  source change. The isolated ARM64 loopback module now fills the process file
  descriptor table only after accepting a request, then attempts to open a
  pre-created regular response file. Its HTTP 500 assertion proves the actual
  unexpected-open failure branch does not become a 404. The open-failure case
  passed with 10/10 assertions; the self-referential-symlink inspection case
  passed 6/6, and request-local 500/listener-recovery passed 11/11. Each case
  ran in its own process. The guarded command exited zero. Cache growth was
  83,872 KiB against the declared 256 MiB budget; the ARM64 cache remained
  below the 6 GiB hard ceiling. Rust source did not need a change. Exact
  source snapshots, output, cache accounting, and checksums are archived in
  `evidence/runtime-backend-validation/http-response-file-open-cpp-arm64-20261125-r2/`.

### Rust HTTP response-body policy test isolation

- The three pure response-body policy tests now invoke the existing
  `isolated_test_process` runner, so each test's assertions execute in its own
  child process with a fresh temporary directory and environment.
- A standalone native ARM64 `rustc --test` harness compiled the exact module
  and isolation-runner snapshots. All three independently spawned test cases
  passed. Cargo was not invoked because the active Cargo target budget remains
  exceeded; this result does not claim Cargo-integrated execution.
- Evidence and checksums are in
  `evidence/runtime-backend-validation/http-response-body-test-isolation-arm64-20261125-r1/`.
- This closes test-process isolation for the response-body policy module only;
  it does not add backend acceptance, HTTP behavior, GA, or performance credit.

### Rust HTTP owner unit-test isolation follow-up

- The request content-encoding, Host authority, fixed-window limiter, request
  framing, content-type selection, request-size limit, route index, and text
  decoding unit tests now run their assertions through the existing isolated
  child-process runner. Production behavior is unchanged.
- A standalone native ARM64 test harness compiled exact source snapshots and
  linked the existing immutable `http` and `encoding_rs` artifacts. All 17
  cases passed independently; the route-index differential retained its
  106,398 reference comparisons. Cargo was not invoked because its stable target
  remains above the active budget; the target directory remained unchanged.
- Evidence and checksums are in
  `evidence/runtime-backend-validation/http-unit-test-isolation-arm64-20261125-r1/`.
- This closes process isolation for these selected unit tests only; it adds no
  behavior, V1 backend-coverage, GA, or performance claim.

### Rust isolated-test relative-path ownership

- The test process was given a unique `TMPDIR` but inherited the parent's
  working directory; it also lacked private HOME/XDG roots and could reuse a
  stale PID/sequence scratch path after an interrupted run. The runner now
  creates a fresh directory (skipping collisions), sets the child working
  directory there, and redirects HOME plus XDG cache/config/data/state/runtime
  directories under it. Unix scratch and XDG runtime directories use mode 0700.
- A standalone native ARM64 regression passed 1/1 in its child. It verifies the
  canonical working directory and all HOME/XDG locations remain inside that
  module's `TMPDIR`, then writes and reads a relative artifact there. The runner
  removes the scratch tree after child exit. Formatting and whitespace checks
  passed; Cargo was not invoked and its target cache remained unchanged.
- Exact source snapshot, command, environment, output, and SHA-256 manifest are
  in `evidence/runtime-backend-validation/rust-isolated-test-working-directory-arm64-20261125-r1/`.
- This repairs the Rust test harness's working-directory boundary. It does not
  claim Cargo integration, runtime behavior, backend parity, GA, or performance.

### Rust CLI integration fixture collision and cache ownership

- `TemporaryPackage` and `TemporaryWorkspaceSource` previously used reusable
  paths: one called `create_dir_all` on a PID/sequence name, and the other
  wrote source files directly into the shared `vjblog/tests` directory. The
  Markdown contract case also used one fixed `/tmp` VJ cache. A stale path or
  concurrent run could therefore reuse mutable fixture or cache state.
- Both fixture helpers now create a fresh directory and skip any existing
  candidate. Workspace source and cache live under one hidden module-owned
  directory below `vjblog/tests`, removed by the fixture owner on drop.
- A standalone Rust harness compiled the exact helper definitions from the
  current CLI test source and verified stale-candidate skipping and cleanup for
  both owners. The native ARM64 product executable independently resolved a
  VJBlog import from a nested fixture directory and returned the expected HTML
  using a cache inside that directory. Formatting and whitespace checks passed.
- Cargo was not run because the stable Cargo target remains above its active
  storage budget. The full `engine/tests/cli.rs` target has not been rebuilt;
  this closes only the stale-path and shared-cache fixture defect, not
  process-isolation coverage for every CLI test. Evidence and source snapshots
  are in `evidence/runtime-backend-validation/cli-workspace-fixture-isolation-arm64-20261125-r1/`.

### Rust engine test-entry process isolation

- All 512 Rust unit and integration test entry points under `engine/src` and
  `engine/tests` now dispatch their assertions through the process-isolation
  runner. Each child receives a fresh working directory, temporary root,
  `HOME`, and XDG directories; the runner removes that module-owned tree after
  the child exits. Integration targets compile the same runner source.
- The new `scripts/quality/check_rust_test_isolation.py` audit passes and
  reports 507 entries wired to the runner. `cargo fmt --check` and
  `git diff --check` pass. A standalone ARM64 `rustc --test` harness compiled
  the current runner and sync/async macros, then passed 3/3 cases for
  synchronous dispatch, asynchronous dispatch, and scratch-directory ownership.
- Cargo test/build was not run: the existing Cargo target directory is still
  over the active storage budget. Therefore this records source-level wiring
  and focused runner smoke evidence, not successful compilation or execution
  of all 507 Cargo-integrated cases.
- This changes Rust test harness behavior only; it adds no product behavior,
  backend parity, GA, or performance credit. Atomicity remains bounded to the
  audited Rust engine tests; other repository test systems require their own
  owner-specific isolation audit. The focused scan of filesystem and socket
  fixture sites found that temporary roots use the child-controlled temp
  directory, the `/tmp/vj-absolute-path` case is lexical-only, and network
  listeners request OS-assigned ephemeral ports.
- Commands, complete Rust source snapshot, outputs, storage accounting, and
  snapshot checksums are archived in
  `evidence/runtime-backend-validation/rust-engine-test-process-isolation-arm64-20261125-r1/`.
- Follow-up root fix: the scratch-directory leaf previously embedded the
  module identity, which contains `::` and is not a valid Windows filename.
  The identity remains exact in the child environment; the directory leaf now
  uses only the parent PID and per-process sequence, with `create_dir` still
  owning collision avoidance. The existing isolated working-directory test
  now asserts that the leaf uses portable filename characters. A standalone
  native ARM64 harness compiled the exact runner snapshot and passed that
  isolated case; the source audit reports 512 isolated test entries. This is
  not a Windows-host execution or a Cargo-integrated run. Evidence and hashes
  are in
  `evidence/runtime-backend-validation/rust-test-runner-portable-scratch-name-arm64-20261125-r1/`.

### C++ component-resource doctest process isolation

- `component_resource_test.cpp` defined Doctest's standalone main, so linking
  the shared isolation implementation did not route cases through it. The
  executable could run its doctest cases in one process.
- Replaced that entry point with `run_doctest_modules` and added the shared
  isolated-doctest implementation to its build target. The guarded ARM64
  `test-component-resource` build and run passed its isolated case: 44/44
  assertions.
- This fixes the test executable's process boundary only. It adds no runtime
  behavior, backend parity, GA optimization score, or performance evidence.
- Exact source snapshots, command output, target/cache identity, and storage
  accounting are archived in
  `evidence/runtime-backend-validation/cpp-component-resource-test-isolation-arm64-20261125-r1/`.
- The `test-isolation` quality check now audits registered C++ engine doctests
  alongside Rust tests. The latest source audit reports 562 cases across 127
  Zig-registered engine sources, including the file-open resource-exhaustion,
  scheduler shutdown, and HTTP transport modules, plus 9 cases in the
  conditionally registered CMake `direct_code_memory_test.cpp` target (run by
  the Linux x86_64 test step). `cfg_safepoints_test.cpp` is the only engine
  doctest source outside the active test build.
- The checker rejects a direct Doctest main and custom mains that bypass the
  shared module runner. `python3 scripts/quality/check_cpp_doctest_isolation.py`
  passed on the current worktree. This checks source registration and runner
  wiring; it does not claim every C++ test in the repository is active.

### V1 eighteenth module: runtime-backend test isolation audit

- The current Rust engine inventory contains 568 unit and integration test
  entries across `engine/src` and `engine/tests`. The source audit reports 567
  entries wired to the process runner; the remaining entry is the runner's own
  contract test, which directly calls that runner. The guarded ARM64 Cargo
  selection passed both the parent and isolated child execution (1 test, 328
  filtered).
- The active C++ engine inventory reports 582 doctest cases across 129
  Zig-registered sources, plus 9 cases in the conditionally registered Linux
  x86_64 CMake source. `cfg_safepoints_test.cpp` is the sole engine doctest
  source outside the active build. The C++ isolation source audit passed; its
  guarded ARM64 runner contract passed 1 case with 4 assertions.
- Both runners give each test a fresh process, working directory, temporary
  root, home, and XDG state. C++ remaps declared output paths per module. Cargo
  and Zig build caches remain shared only by their matching target and
  configuration identity; test-created mutable caches live under each
  module's private environment. C++ continues its sibling loop after a child
  failure. Rust's test harness continues sibling cases in a test binary;
  aggregate Cargo runs must use `--no-fail-fast` so a failed binary does not
  suppress later test binaries.
- No runtime implementation change was warranted: both test owners already
  enforce the required boundary. Neither language's result was used to qualify
  the other.
- Commands and results on native ARM64 macOS (`aarch64-macos.27.2.1`):
  `python3 scripts/quality/check_rust_test_isolation.py` passed with 567
  entries; `cargo test --manifest-path engine/Cargo.toml --lib
  isolated_test_process::tests::relative_files_use_the_module_scratch_directory
  -- --exact` passed parent and child; `python3
  scripts/quality/check_cpp_doctest_isolation.py` passed with the counts above;
  `scripts/maintenance/vj_build.sh test-doctest-isolated-runner` passed 1/1
  case and 4/4 assertions. The module receipt and inventory are archived in
  `evidence/runtime-backend-validation/isolation-audit-arm64-20261126-r1/`.

### C++ HTTP transport doctest isolation

- Registered `http_transport_test.cpp` as the focused `test-doctest-http-transport`
  target and connected it to the shared isolated module runner. The suite's 16
  cases now execute in 16 separate child processes with per-module scratch and
  environment state.
- The first execution exposed stale test expectations: HEAD file responses are
  specified to retain one-shot files because no body is sent, and response
  drain cases were using 8 MiB headers. The fixture now checks file retention
  and uses a 1 KiB header; the separate slow-reader case continues to cover an
  8 MiB response body. No production transport change was warranted by these
  results.
- Native ARM64 correctness run passed 16/16 cases and 4,302/4,302 assertions.
  The source audit passes with the transport file active. This does not add a
  canonical GA score or performance result. Full outputs and source snapshots
  are in
  `evidence/runtime-backend-validation/cpp-http-transport-isolation-arm64-20261125-r3/`.
- The guarded build completed the tests, then reported the target cache at
  6.05 GiB and removed that completed identity for exceeding the 6 GiB hard
  limit. Evidence was already archived; no cache cleanup was run manually.

### C++ component-job scheduler shutdown and reservations

- The isolated async scheduler regression exposed a destructor failure when a
  `Reservation` outlived its scheduler. `shutdown()` attempted to cancel the
  still-`Reserved` slot, but cancellation is defined only for published jobs.
  The destructor then called `std::terminate()` after all test assertions had
  passed.
- `shutdown()` now releases uncommitted reservations at the scheduler owner
  boundary. Releasing advances the slot generation, so a later reservation
  destructor safely observes a stale slot and does nothing. The same module
  also asserts that premature `finish()` leaves the Task Pending and that
  explicit shutdown succeeds for both scheduler instances.
- The guarded native ARM64 `test-component-scheduler-async` build passed all
  nine cases, each in its own process. Its independent host-linker prerequisite
  module also passed. This is scheduler lifecycle correctness evidence only;
  it adds no performance result or GA optimization score.
- Full command output, exact source snapshots, cache accounting, and checksums
  are archived in
  `evidence/runtime-backend-validation/cpp-component-job-async-arm64-20261125-r6/`.

### C++ isolated-module environment ownership

- Root cause: the C++ runner forked each test module and isolated its working,
  temporary, HOME, XDG, and registered output paths, but left every other
  parent environment variable visible to the child. A shell setting could
  therefore change a module's behavior or leak configuration between test
  invocations.
- The child now removes inherited environment entries before restoring the
  runner-owned paths, dynamic-loader search paths, and explicitly declared
  read-only test inputs (`VJ_ARTIFACT_ROOT`, `VJ_VJ_BINARY`, and the Blog API
  fixture inputs). Existing profile and trace outputs continue to be remapped
  under module- and run-specific directories. The clearing implementation uses
  `environ`/`unsetenv`, supported by the native Darwin target.
- The isolated runner contract module passed 1/1 case and 4/4 assertions on
  native ARM64 macOS. It proves an arbitrary parent sentinel is absent, a
  declared fixture input survives, HOME/XDG/TMP remain under the module
  scratch root, and output paths are namespaced to the module. The active C++
  source audit passed for 563 cases across 128 Zig-registered engine sources;
  nine cases in one Linux-only CMake source are conditionally registered, and
  `cfg_safepoints_test.cpp` remains outside the active build.
- The stable ARM64 Zig cache grew from 63,660 KiB to 68,748 KiB, below the
  declared 65,536 KiB acquisition limit. No performance measurement or
  canonical GA score is recorded. Exact source snapshots, hashes, complete
  logs, exit codes, and cache receipts are in
  `evidence/runtime-backend-validation/cpp-isolated-module-environment-arm64-20261125-r2/`.

### Rust Cranelift closure-valued function captures

- The native closure analysis excluded function-typed value captures, and the
  native closure ABI assumed one tag for every value of a function type. That
  lost valid callable targets and rejected closures that captured either
  another closure or a named function. The checked backend now derives the
  capture representation from known targets, supports the direct-function-ID
  and owner-scoped closure-handle representations, and validates captured
  closure signatures at the runtime boundary. Unknown or mixed representation
  targets still fail preflight before effects.
- Four independently executed ARM64 modules passed 1/1 each: closure-valued
  capture, named-function capture, existing capturing-closure field dispatch,
  and existing direct-function field dispatch. Each compares interpreter and
  Cranelift results on the same checked source path. This closes only these
  function-capture cases; it does not establish all indirect-call, async
  closure, or service behavior.
- Cargo was not invoked because the existing ARM64 Cranelift target is 4.2 GiB,
  above the active storage budget. The focused `rustc --test` harness linked
  existing target-matched artifacts and wrote about 55.7 MB of temporary
  compiler output per module; the Cargo target caches were unchanged. The
  immutable source snapshot disables only shutdown-signal registration because
  the cached Tokio artifact lacks that feature; these tests do not exercise
  signal handling. Per-module commands, outputs, cache records, and source
  snapshot hashes are in
  `evidence/runtime-backend-validation/native-closure-function-capture-arm64-20261125-r1/`.
- The defect belongs to the Rust Cranelift owner; no C++ change was indicated.
  The C++ environment store uses its own owner-bound `FUNCTION_ID` namespace
  and validates closure signatures; Rust's native value store uses its own
  owner-bound heap handles and validates the same checked signature at its
  typed boundary. These backend-local values are not transferred between
  runtimes, so their internal tags are not a shared ABI contract. This records
  no GA point and no performance result.

#### Follow-up: mutable function-array assignment and nested replacement dispatch

- C++ checked callable values distinguish closures by their closure-code identity;
  capture count alone does not determine whether a callable is a closure. Rust
  Cranelift previously compared a zero-capture lambda as a named function ID
  when a mutable function array contained multiple possible targets. The
  runtime representation is an owner-managed closure reference, so that
  comparison could not match and the generated dispatch failed.
- Rust dynamic-call lowering now selects closure-identity matching whenever the
  checked target has `closure_code`, including targets with zero captures. The
  native array owner accepts the same function and closure values already
  admitted for array construction; the typed native helper validates the
  checked function signature before storing them.
- A second gap prevented target facts from surviving a function-array field
  update: Rust did not propagate function-array summaries through a struct
  field read, `ArrayReplace`, `StructReplace`, and the later local reload. The
  checked target analysis now carries those field values through the nested
  replacement and seeds self-derived local updates only from known stored
  values.
- Two isolated ARM64 same-CFG modules pass 1/1 in both parent and child
  processes. One assigns a non-capturing lambda to a local function array; the
  other performs the assignment through a nominal struct field, exercising the
  separate `ArrayReplace` path. Interpreter and Cranelift return `42` in both.
  The exact commands, inputs, output logs, and input SHA-256 values are retained
  in
  `evidence/runtime-backend-validation/rust-function-array-assignment-arm64-20261126-r1/`.
  The nested replacement acquisition and its failure diagnostics are in
  `evidence/runtime-backend-validation/rust-nested-function-array-replacement-arm64-20261126-r1/`.
- These close only local and nested function-array assignment and dispatch for
  the tested contracts. They add no ledger point and no performance result.

#### Follow-up: nested closure reachability at native safepoints

- A separate isolated ARM64 regression builds an inner closure capturing an
  integer and an outer closure capturing that callable. It roots only the outer
  closure through the native safepoint map, runs the runtime graph collector,
  invokes the outer closure and checks the result `42`, then removes the root
  and confirms both closures are reclaimed. An unrelated closure is reclaimed
  during the first collection, proving the test also catches leaks.
- The exact-filtered direct `rustc --test` module passed 1/1. Temporary output
  peaked at 101,133,808 bytes; Cargo target caches were unchanged. Cargo was not
  invoked because the target exceeds the active storage budget. The test uses
  the same immutable snapshot exception recorded above for shutdown-signal
  registration; signal handling is outside this test.
- Its per-module command, result, cache receipts, and source manifest are in
  `evidence/runtime-backend-validation/native-nested-closure-roots-arm64-20261125-r1/`.
  This validates one transitive closure-root path only; it adds no GA point,
  cross-language ABI claim, or performance result.

### Historical Rust Cranelift shared-cell capture rejection boundary (superseded)

- The interpreter accepts closures that capture mutable locals by shared cell.
  The Rust Cranelift prototype does not yet implement that capture mode and
  must reject it before entry effects. Its `MakeClosure` preflight previously
  reported the same generic message as a target/signature mismatch, hiding the
  actual unsupported boundary.
- Native preflight now reports `native closure creation does not support
  shared-cell captures` at the closure-creation source span. Other failures
  retain distinct diagnostics for an unresolved static target and a mismatched
  capture layout or function signature.
- One isolated ARM64 module passed 1/1. The source fixture creates a
  test-owned filesystem marker before constructing a closure over a mutable
  integer. The interpreter creates the marker and returns `1`; Cranelift
  rejects the shared-cell capture and the marker remains absent. Its exact
  test runner also verifies that exactly the requested test ran, preventing an
  empty exact-filter selection from being recorded as success.
- The C++ component owner already admits shared-cell captures; its separate
  environment-store suite covers cells, snapshots, tracing, and allocation
  failure. Those tests are not a same-CFG cross-runtime differential, so this
  Rust-only diagnostic repair makes no C++ change and does not claim parity.
  Implementing shared-cell execution in Rust Cranelift remains open. Evidence,
  command, target identity, source snapshot, and cache receipts are in
  `evidence/runtime-backend-validation/native-shared-cell-capture-rejection-arm64-20261125-r1/`.
- This closes only the pre-effect rejection contract for this unsupported
  capture mode; it adds no GA point, service-parity claim, or performance
  result. The implementation status in this historical record was superseded
  by the synchronous and asynchronous shared-cell implementation records
  below; it is not the current Rust boundary.

#### Follow-up: synchronous shared-cell closure execution

- The synchronous Cranelift closure path now represents each captured mutable
  local with one lazily allocated managed `Cell`. Closures that capture the
  same local carry the same cell handle; local loads and stores switch to that
  cell after capture, while safepoint maps keep both the pre-capture value and
  initialized cell alive on their respective paths. Runtime helpers validate
  the cell handle and the declared capture type before reading or writing.
- The isolated ARM64 differential `native_shared_cell_closure_mutations_match_the_interpreter`
  passes 1/1 in its parent and child processes. The fixture aliases a closure,
  mutates the captured integer through the alias, reads it through the outer
  binding, and checks the result `6` against the interpreter on the same
  checked CFG.
- Async shared-cell captures remain an explicit native preflight rejection;
  their task activation and suspension ownership are not implemented by this
  change. No C++ change was needed for this Rust-owned defect, and this result
  establishes neither all closure semantics nor service parity, a GA point, or
  performance. The exact command, outputs, source snapshot and hashes, and
  target-cache receipts are in
  `evidence/runtime-backend-validation/native-shared-cell-closure-mutation-arm64-20261125-r1/`.

#### Follow-up: async continuation preserves shared-cell closures

- Root cause: async suspension preserved live local payloads, but Cranelift's
  mutable-closure state is represented by separate `shared_cell_handles` and
  `shared_cell_initialized` variables. Neither state was part of the
  continuation layout, so an async function could resume with a live closure
  but a lost outer binding-to-cell association. The cell handle also lacked a
  continuation-frame root while the task was suspended.
- The continuation layout now allocates a dedicated spill for each live
  shared-cell local. Suspension writes the cell handle with a GC-visible heap
  tag, or a null tag when the cell has not yet been allocated; resume restores
  both the handle and initialized state. The ordinary local spill clears its
  payload after cell initialization so it cannot retain a stale pre-mutation
  value. This closes shared-cell continuation state for closures created within
  an async function. Async lambdas that capture shared cells across their own
  task boundary are covered by the following separate implementation entry.
- The isolated ARM64 differential
  `native_async_continuation_preserves_shared_cell_closure_state` passes 1/1 in
  the parent and child processes. It mutates a captured integer before
  suspension, awaits a host task, then reads the outer binding after resume;
  the closure is dead at the suspension point, so the frame spill itself must
  preserve the binding-to-cell association. The final value (`11`) matches the
  interpreter on the same checked CFG. The matching Cranelift target cache was
  4,383,304 KiB both before and after acquisition.
- Evidence, immutable source manifest, command, logs, binary identity, and
  storage receipts are in
  `evidence/runtime-backend-validation/native-shared-cell-async-continuation-arm64-20261125-r1/`.
  This closes only the tested async shared-cell continuation path; it does not
  establish complete closure semantics, service parity, a GA point, or
  performance.

#### Follow-up: async lambda shared-cell capture across await

- Root cause: Rust's lambda syntax and typed HIR only constructed synchronous
  closures, and Cranelift preflight rejected `SharedCell` captures for async
  closure calls. The async task ABI also treated a shared-cell capture as its
  underlying scalar type instead of a managed heap handle, so the closure entry
  rejected the capture before executing.
- Rust now parses and type-checks `async (...) => ...` lambdas against a
  contextual function type returning `Task<T>`, preserves the async effect in
  typed HIR, and passes shared cells through the native task ABI as rooted cell
  handles. The isolated ARM64 differential
  `native_async_lambda_preserves_shared_cell_capture_across_await` passes 1/1
  in parent and child processes: both interpreter and Cranelift return `18`
  after a genuinely pending host task settles.
- The ordinary C++ product now parses `async (...) => ...`, preserves the
  async effect through AST cloning/comparison, semantic analysis, checked-body
  transport, and lazy callable publication, and lowers the body through its
  existing async Task ABI. The root cause found during the first execution was
  that lambda signature publication omitted the async flag, so it published
  `Task<T>` as the callable completion identity while the descriptor correctly
  carried `T`. The lambda now uses the same completion publication contract as
  named async functions.
- C++ body-image wire output is version 2 because async-lambda effect is now a
  transported checked fact; the reader keeps version-1 package images valid and
  defaults their absent async flag to false. One isolated ARM64 C++ product
  module awaits an async child while mutating a captured cell and observes the
  final result `18`. A separate isolated codec module verifies v1 decoding,
  v2 roundtrip with the async flag set, 772 malformed wire controls, and 31
  malformed shape controls. A third isolated module verifies v2 images through
  the existing body-catalogue container and its resource limits with 902
  malformed wire controls, 35 malformed shape/resource controls, and three
  declaration-key vectors. This is ordinary C++ product coverage, not a
  same-CFG C++/Rust differential.
- The focused evidence and immutable source snapshot are in
  `evidence/runtime-backend-validation/native-async-shared-cell-lambda-arm64-20261125-r1/`.
  C++ module evidence is in
  `evidence/runtime-backend-validation/cpp-async-shared-cell-lambda-arm64-20261125-r1/`.
  These results close only the tested async shared-cell closure paths; they do
  not establish complete closure semantics, service parity, a GA point, or
  performance.
- Current-source revalidation on 2026-11-26 initially exposed a regression:
  `execute_task_step` treated the valid `VJ_STATUS_PENDING` context value as a
  failure even when the generated task step returned `VJ_STATUS_PENDING`.
  The owner check now treats only `VJ_STATUS_FAILED` as a context failure; the
  generated status still controls the returned/pending outcome. The same
  isolated Rust selector then passed in parent and child processes, with both
  interpreter and Cranelift returning `18`. The failed attempt, passing rerun,
  command, target, and current source files are retained in
  `evidence/runtime-backend-validation/native-async-shared-cell-retest-arm64-20261126-r1/`.
  This fixes the Rust status-boundary regression and adds no ledger point.

### C++/Rust multipart quoted-pair and escaped obs-text contract

- C++ parses the raw `Content-Disposition` parameter bytes, consumes quoted-pairs, then replacement-decodes the resulting field name and path-stripped filename. Rust now follows that order.
- Three isolated ARM64 Rust modules passed 3/3, covering direct parameter parsing, the complete multipart parser entrypoint, and escaped raw `0xFF` replacement. The dedicated C++ production decoder case passed 1/1 with 5/5 assertions on the same raw-octet contract.
- Both owners returned U+FFFD in the name and filename while preserving file payload bytes. No C++ production change was needed. This closes only the tested quoted-pair/obs-text behavior, not complete multipart parity, a GA score, or performance.
- Rust evidence: `evidence/runtime-backend-validation/rust-multipart-quoted-pair-arm64-20261125-r1/`. C++ evidence: `evidence/runtime-backend-validation/cpp-multipart-quoted-pair-arm64-20261125-r1/`.

### Rust multipart quoted-pair parsing

- Root cause: Rust `Content-Disposition` parsing relied on `mime::Mime::params()`, whose quoted-string parsing did not consume escaped quotes as RFC 9110 quoted-pairs. Rust also replacement-decoded the complete header before parsing; an escaped raw `obs-text` byte expanded to multiple UTF-8 bytes, breaking quoted-pair consumption. These differences could reject valid multipart metadata that the C++ MIME parser accepts.
- Rust now parses this header's token and quoted-string parameters from raw field bytes, decodes quoted-pairs, and applies UTF-8 replacement to the resulting `name` and path-stripped `filename`. It rejects malformed syntax and duplicate names and retains the existing `filename*` rejection. C++ already parses quoted-pairs before decoding the field values, so no C++ production change was needed.
- Three isolated ARM64 correctness modules passed 3/3: direct parser, full multipart `parse()` entrypoint, and escaped raw `obs-text` byte. They cover escaped quotes and backslashes as well as replacement decoding after byte-level parameter parsing. The acquisition plan and result, including source and test-binary identities, are in `evidence/runtime-backend-validation/rust-multipart-quoted-pair-arm64-20261125-r1/`.
- This closes only the quoted-pair behavior covered by that module; it does not establish complete multipart parity, a GA point, or performance.

### V1: VJBlog public post-list pagination on interpreter and Cranelift

- The first live route run exposed an unsupported module-level array constant in
  `publicPostListRoutes.vj`. The language's current constant contract is
  scalar-only, so the route now creates its response-local summary-key array
  once per response and passes it to row serialization. It does not widen constant
  semantics or allocate one key array per returned row.
- The isolated test fixture was incomplete for the production query: it lacked
  `site_settings`, `post_trash`, `posts.is_private`, and
  `media.intrinsic_width`. The fixture now includes those query dependencies.
  Its exact expected response also includes `cover_intrinsic_width`, required by
  the VJBlog API contract.
- The real loopback route and SQLite-backed pagination test passed 1/1 through
  Cargo in separate native ARM64 processes under both
  `solution-specialized-interpreter` and `solution-native-baseline`. It checks
  the page upper clamp, duplicate `page` fallback, JSON content type, and exact
  body. No C++ change was indicated: the failure was in VJBlog source use of
  the new language contract and in the test's fixture/expectation.
- Commands, source snapshots, producer hashes, and cache accounting are in
  `evidence/runtime-backend-validation/vjblog-post-list-pagination-arm64-20261125-r1/`.
- This validates one public list endpoint under two Rust execution strategies.
  It does not establish all VJBlog route parity, live Node process parity, full
  C++/Rust parity, GA completion, or performance.

### V1: VJBlog public post and page detail routes on interpreter and Cranelift

- The `import string` collision is a Rust-only type-name-resolution defect:
  C++ already resolves builtins before module bindings. Rust now keeps builtin
  type lookup separate from the value namespace, so the original import and
  `string.echo(...)` value lookup remain intact while `string` annotations
  resolve as the builtin. The isolated Rust regression covers both uses.
- The accepted type-name rule checks active generic parameters before builtins.
  Rust already follows this order; the C++ resolver had the reverse order in
  both general and module-scoped lookup. C++ now checks generic parameters
  first, and its isolated type-checker suite contains a regression that verifies
  a generic parameter named `string` shadows the builtin only within its scope.
  The Rust regression also covers that rule. The C++ isolated ARM64 module
  passed 1/1 case with 6/6 assertions in its own child process. A previous
  guarded attempt exceeded its 131,072 KiB cap; a subsequent 90,000 KiB cap
  stopped at 104,032 KiB of observed growth. The successful continuation reused
  the same target cache, stayed within its 450,000 KiB acquisition budget, and
  grew local/global caches from 4,104,392/76,948 KiB to 4,169,352/76,948 KiB.
  The combined cache is 4,246,300 KiB, below the 6 GiB hard limit. Logs, source
  snapshots, cache receipts, and manifests are in
  `evidence/runtime-backend-validation/cpp-type-parameter-shadow-arm64-20261125-r3/`.
- The route's static dependency graph also uses generic `Result<T, E>` enum
  constructors in `std.env`. Body analysis substitutes enum payload types
  from an expected nominal result type. The existing C++ object-array fixture
  additionally proves payload-based inference without an expected enum type;
  the corresponding Rust behavior is the reopened V1-19 subcase below.
- `publicDiscoveryRoutes.vj` used a module-level array constant despite the
  scalar-only constant rule. `handleSitemap` now creates the immutable path
  array once per request. The isolated detail fixture now includes the trash,
  privacy, SEO, caption, and intrinsic-width columns required by its real SQL
  and asserts the current post/page JSON contract.
- The first Cranelift run identified a Rust native-backend root cause: payload
  enum constructors such as `JsonValue::Object` are compile-time call markers,
  but continuation liveness treated their function-typed SSA values as runtime
  functions and tried to spill them across `await`. The backend now excludes
  these markers from continuation spill/restore and GC safepoint roots. The
  marker's declaration and variant remain in the checked CFG and select the
  enum-construction lowering after resume; ordinary function values retain
  their existing typed spill rules. No C++ defect was reproduced in this path,
  so no C++ source change was warranted.
- `ordinary_run_serves_vjblog_public_post_and_page_details` passed 1/1 in
  separate native ARM64 Cargo processes under both
  `solution-specialized-interpreter` and `solution-native-baseline`. The real
  SQLite-backed listener checks published post detail, published page detail,
  and the missing-post 404 contract. Rust Cranelift cache net growth for this
  acquisition was 6,268 KiB (21,768 KiB peak observed growth). The acquisition plan, immutable source snapshots,
  failed and passing attempts, binary identities, output, and checksums are in
  `evidence/runtime-backend-validation/vjblog-detail-routes-cranelift-arm64-20261125-r1/`.
- This validates the selected detail routes under two Rust execution
  strategies; it does not establish all VJBlog route parity, live Node-process
  parity, complete C++/Rust service parity, GA completion, or performance.

### V1: VJBlog sitemap visibility and XML response on interpreter and Cranelift

- The isolated test exercises the real `publicDiscoveryRoutes`, SQLite-backed
  public-content query, `httpRouter.serve` callback, and loopback HTTP listener.
  It includes published, draft, private, and trashed content plus public and
  hidden taxonomy, then checks the exact XML response and invalid-page contract.
- The first Cranelift request exposed a Rust host-result encoding defect:
  `db.queryOrNull` returns `Optional<[SqlValue]>`, represented at runtime by an
  array for `Some(rows)`. Optional heap values share the payload's heap handle,
  but the encoder matched the outer `Optional` instead of the checked payload
  type and rejected the valid array. The encoder now resolves the optional heap
  payload type before type-checking and encoding strings, bytes, arrays,
  structs, enums, and HTTP route indices; null remains the absent-value handle.
  Scalar results are also checked against their declared type before encoding.
  This is a Rust Cranelift boundary defect; no C++ defect was reproduced here.
- The isolated module passed 1/1 in separate ARM64 processes under
  `solution-specialized-interpreter` and `solution-native-baseline`. Sitemap
  output contains only expected public entries; `page=0` returns the exact 400
  JSON contract. Evidence, snapshots, commands, full logs, and cache accounting
  are in `evidence/runtime-backend-validation/vjblog-sitemap-native-arm64-20261125-r1/`.
- This qualifies only the sitemap visibility/XML slice on the two Rust
  execution strategies. It does not establish all VJBlog route parity, live
  Node-process parity, complete C++/Rust service parity, GA completion, or
  performance.


### V1: VJBlog public search visibility and paging on interpreter and Cranelift

- The first isolated run reached the production handler and returned HTTP 500:
  the test database lacked `site_settings`. Source inspection confirmed the
  fixture also omitted query dependencies (`posts.is_private`, pages, post/page
  trash, and `media.intrinsic_width`) and expected JSON fields that are now part
  of the search response. The production query and serializer were correct for
  their current schema and API contract; no production code change was needed.
- The isolated fixture now covers published public posts and pages, private
  content, drafts, trashed records, and future-scheduled posts. It checks query
  trimming, post/page filtering, oversized-page clamping, empty-query rejection,
  duplicate `q` behavior, and exact response JSON including `kind` and
  `cover_intrinsic_width`.
- The module passed 1/1 in separate native ARM64 processes under
  `solution-specialized-interpreter` and `solution-native-baseline`. Full logs,
  commands, source snapshots, and SHA-256 digests are in
  `evidence/runtime-backend-validation/vjblog-public-search-native-arm64-20261125-r1/`.
- This validates only the selected public-search route and fixture-covered
  visibility and query contract. It does not establish all VJBlog route parity,
  live Node-process parity, complete C++/Rust service parity, GA completion, or
  performance.

### V1: VJBlog public JSON feed and site metadata on interpreter and Cranelift

- Separate ARM64 modules execute the real `/api/feed` and `/api/metadata`
  routes against their own temporary SQLite databases and loopback listeners.
  The feed fixture includes published and due-scheduled posts plus draft and
  future-scheduled posts; the assertions check exact JSON, site-title and
  description fallback, media fields, HTTP status and content type.
- Both the interpreter module and Cranelift module passed 1/1. Full commands,
  output, source snapshots, binary identities, and cache accounting are under
  `evidence/runtime-backend-validation/vjblog-public-feed-native-arm64-20261125-r1/`.
- This qualifies only these JSON feed/metadata responses on the two Rust
  execution strategies. It does not establish live Node-process parity, the
  entire VJBlog application, full C++/Rust service parity, GA completion, or
  performance.
- The separate `native_backend_serves_vjblog_public_feed_metadata_with_nullable_sql_rows`
  module also passed 1/1 on Cranelift. It exercises nullable SQLite results in
  the real metadata and navigation routes after the native nullable-handle root
  fix. Its independent evidence is in
  `evidence/runtime-backend-validation/vjblog-nullable-feed-native-arm64-20261125-r1/`.

### V1: VJBlog public archive visibility and period queries on interpreter and Cranelift

- The isolated SQLite fixture covers published and due-scheduled posts, drafts,
  future-scheduled posts, private published posts, trashed published posts, and
  month/year boundaries. Private and trashed rows are placed in otherwise
  visible periods so a missing public predicate changes both counts and results.
- The test checks the archive index, year and month routes, upper-page clamping,
  decoded/trimmed year values, the exact JSON bodies, and invalid-month HTTP 400.
- The isolated module passed 1/1 in separate native ARM64 interpreter and
  Cranelift processes. Commands, full logs, source snapshots, binary identities,
  and cache accounting are under
  `evidence/runtime-backend-validation/vjblog-public-archive-native-arm64-20261125-r1/`.
- This qualifies only the tested archive routes and public-post visibility
  cases. It does not establish all VJBlog route parity, live Node-process parity,
  complete C++/Rust service parity, GA completion, or performance.

### V1: VJBlog health route and directory readiness on interpreter and Cranelift

- The existing isolated test called `publicHealthRoutes` with three arguments,
  while the production constructor accepts a fourth startup schema-readiness
  proof. Production application assembly passes that proof; the test was stale.
  The fixture's health-count tables and rows already matched the query.
- The test now invokes the real constructor contract and checks the exact HTTP
  200 health response with schema counts, then removes only its own temporary
  content directory and checks the HTTP 500 unhealthy response while database
  schema state remains ready. No production-code or C++ defect was found.
- The exact isolated module passed 1/1 in separate native ARM64 processes under
  `solution-specialized-interpreter` and `solution-native-baseline`. Full logs,
  commands, source snapshots and digests are in
  `evidence/runtime-backend-validation/vjblog-health-native-arm64-20261125-r1/`.
- This qualifies only the tested health response and filesystem-readiness
  transition. It does not establish all VJBlog route parity, live Node-process
  parity, complete C++/Rust service parity, GA completion, or performance.

### V1: VJBlog RSS visibility and XML response on interpreter and Cranelift

- The isolated module drives the real `publicDiscoveryRoutes`, SQLite queries,
  `httpRouter.serve` callback, and loopback listener. Its private database
  contains a public post, due and future scheduled posts, draft, trashed and
  private posts, plus XML-special text, a plus-sign slug, and an image cover.
  It checks exact RSS 2.0 output from `/rss.xml` and its `/feed.xml` alias.
- The second Cranelift request exposed a native root-set defect. The safepoint
  snapshot included a nullable heap-handle sentinel (`tag=heap handle`,
  `payload=0`) and treated it as a live object. `NativeValueStore::sweep_unrooted`
  tried to normalize this sentinel and returned `InvalidHeapHandle`. The C++
  collector already ignores payload-zero heap handles; no C++ defect was found.
- Rust now centralizes the zero-payload sentinel predicate in `VjValue` and
  applies it to native-value sweeping, `NativeTaskActivation` roots, safepoint
  snapshot collection, and the runtime root visitor. This prevents collection
  and task-graph tracing from attempting to resolve an absent optional value;
  nonzero handles still pass through arena and generation validation. Each path
  has an isolated regression.
- The exact RSS route module passed 1/1 in separate native ARM64 processes
  under `solution-specialized-interpreter` and `solution-native-baseline` after
  the fix. The store sweep and continuation-root regression modules each passed
  1/1 under the native-baseline feature. The follow-up safepoint snapshot and
  runtime root visitor regressions also pass independently on ARM64. Evidence
  and final source snapshots are in
  `evidence/runtime-backend-validation/vjblog-rss-native-arm64-20261125-r1/`
  and `evidence/runtime-backend-validation/native-nullable-heap-root-sentinel-arm64-20261125-r1/`.
- This validates the RSS visibility/XML slice and nullable native-root contract.
  It does not establish all VJBlog route parity, live Node-process parity,
  complete C++/Rust service parity, GA completion, or performance.

### V1: Rust VJBlog login route and HMAC host contract

- The first real login-route run exposed a Rust parser incompatibility: C++'s
  match-arm grammar permits adjacent arms without separators (with an optional
  comma), while Rust required a comma, semicolon, or line break. The Rust parser
  now follows the existing grammar contract; its isolated regression accepts
  adjacent arms. The native ARM64 C++ product accepts the same minimal program,
  and the C++ grammar source confirms the optional-comma rule.
- Static linking then exposed a Rust host-registry omission: `std.crypto.vj`
  exports `hmacSha256(Bytes, Bytes) -> Bytes`, but `intrinsic.crypto` lacked both
  its signature and dispatch case. Rust now appends the matching byte-only host
  function without changing existing ordinals and uses the existing `ring`
  dependency's HMAC-SHA256 implementation. The isolated RFC 4231 test case 1
  matches its published 32-byte tag; an isolated VJ program also verifies the
  standard-library call links and returns 32 bytes. The C++ intrinsic provider
  already exposes the same byte contract, so no C++ implementation change was
  warranted.
- The login fixture was stale in two places: it called the route constructor
  with two arguments instead of its current four-argument contract, and omitted
  the `login_ip_failures` table required by the production handler. The fixture
  now supplies its test environment/origin and creates the table using the
  current schema. No production login-route defect was found.
- The first Cranelift login-route run exposed a backend ABI validation gap:
  native internal functions already encode `Void` as the canonical null result,
  but direct-call signature validation rejected non-entry `Void` functions, and
  host-call lowering rejected `Void` despite the native result decoder already
  accepting the null tag. Both owning checks now accept that representation.
  The same route then passed Cranelift without changing the application.
- Four independent native ARM64 Rust modules passed 4/4 under
  `solution-specialized-interpreter`: the RFC HMAC vector, the VJ HMAC ABI call,
  and the real login route with malformed-request, invalid-credential, and
  successful-token response checks. A separate native ARM64 C++ parser check
  accepted the same adjacent-arm construct. The HMAC ABI call and real login
  route also passed 2/2 under `solution-native-baseline`. Commands, logs,
  sources, and binary identities are in
  `evidence/runtime-backend-validation/rust-vjblog-login-auth-arm64-20261125-r1/`.
- The native-baseline follow-up evidence and Cranelift source snapshot are in
  `evidence/runtime-backend-validation/rust-vjblog-login-native-arm64-20261125-r1/`.
- Strengthening the VJ HMAC ABI assertion to check RFC 4231 test case 2's digest
  length and boundary bytes (`91`, `67`) exposed one more Rust Cranelift root
  defect: host-call lowering passed `Void` as `VJ_VALUE_NULL`, while the shared
  `native_value_tag` table omitted `Void`. The table now maps it to the canonical
  null tag. The isolated HMAC module passed on both interpreter and Cranelift;
  the isolated real login route passed on Cranelift after the same fix. No C++
  fault was demonstrated or changed. Logs and source snapshots are in
  `evidence/runtime-backend-validation/native-host-void-tag-arm64-20261125-r1/`.
- The Rust Cargo target directory measured 7,766,710,476 bytes before and after
  this follow-up, exceeding the prior 6 GiB storage cap without growing during
  the two tests. Do not run additional builds or remove artifacts from this
  directory until its storage owner reconciles the stale size record.
- This qualifies only the Rust interpreter login slice, HMAC host contract, and
  corresponding parser grammar behavior on two Rust execution strategies. It
  does not establish all C++/Rust crypto behavior, full VJBlog or Node process
  parity, GA completion, or performance.

### Cross-language defect follow-up: C++ libsodium HMAC initialization

- The Rust type-name resolution defect is in the Rust resolver and is distinct
  from this C++ runtime defect. A separate audit found both C++ HMAC host
  entries reached `crypto_auth_hmacsha256_*` without first calling the required
  `sodium_init()`. Other C++ crypto branches initialized libsodium, but HMAC
  branched before those initialization sites.
- The shared C++ HMAC owner now performs thread-safe, one-time libsodium
  initialization before its first HMAC API call, checks initialization and
  operation results, clears intermediate state, and returns an explicit status
  to both scalar and Cranelift host callers. Rust remains unchanged: its
  `ring::hmac` implementation has no global initialization contract and the
  Rust HMAC vectors and host path already pass.
- Added an isolated C++ HMAC doctest module and registered it as
  `test-doctest-crypto-hmac`. Test-only symbol wrappers confirm initialization
  occurs before each HMAC primitive and the real libsodium implementation
  matches RFC 4231 test case 1. Native ARM64 Clang 21.0.0 with libsodium 1.0.22
  compiled and passed the standalone module (1 case, 4 assertions). The binary
  is kept under the ARM64 target artifact root; command, logs, snapshots, and
  digest are kept in `evidence/runtime-backend-validation/cpp-hmac-initialization-arm64-20261125-r1/`.
- The guarded ARM64 Zig target `test-doctest-crypto-hmac` passes its isolated
  doctest (1 case, 4 assertions). Its target configuration includes the owning
  `engine/include` ABI headers, and the test links the real libsodium library.
  Cache growth was 34,356 KiB with automatic pruning disabled. Command,
  output, target identity, source snapshot, and digests are in
  `evidence/runtime-backend-validation/cpp-hmac-initialization-arm64-20261125-r2/`.
- A separate isolated C++ product module now calls public
  `std.crypto.hmacSha256` through `ComponentProductSession` and the component
  host executor. It runs RFC 4231 test case 2 (`Jefe` / `what do ya want for
  nothing?`) and checks the 32-byte result plus boundary bytes `91` and `67`,
  matching the same Rust public-API workload. One case and 9 assertions pass
  on ARM64. This also compiles the full component host executor in the guarded
  product target, resolving the earlier standalone `bcrypt.h` build limitation
  without changing that unrelated dependency. Its command, output, source
  snapshot, and cache receipts are in
  `evidence/runtime-backend-validation/cpp-hmac-product-call-arm64-20261125-r1/`.
- These checks cover the HMAC helper, public C++ host path, and initialization
  order. They do not establish broad C++/Rust crypto parity, service parity,
  GA completion, or performance.

### Cross-language defect follow-up: C++ type-checker null context

- A source audit found five C++ type-checking paths that tested `!checker` and
  then evaluated `checker->types` while constructing an error return. The two
  public type-name/type-expression resolvers and the public binary/unary result
  helpers now return `nullptr` when no checker exists; invalid operands with a
  valid checker still return that checker's error type. The internal destruct
  assignment path uses the same split. This fixes the guard's owning boundary
  instead of relying on callers to avoid the intended null-input branch.
- The public header now documents the no-context return contract. An isolated
  regression case covers all four public APIs with a null checker and confirms
  the invalid-argument behavior remains an error type when a checker exists.
  Apple Clang 21.0.0 syntax checks passed for the modified implementation and
  test source, and a scoped scan found no remaining identical null-check/error-
  construction pattern in `src/semantic/`.
- Rust's resolver requires borrowed graph and symbol-table references and returns
  structured diagnostics for invalid inputs, so it has no nullable checker
  pointer boundary to mirror; no Rust change is indicated by this defect.
- A bounded isolated-doctest build stopped before running tests when observed
  cache growth reached 174,312 KiB, exceeding its 131,072 KiB acquisition cap;
  the guarded child process was reaped. The exact command and cache receipt are
  in `evidence/runtime-backend-validation/cpp-type-checker-null-context-arm64-20261125-r1/`.
  At that acquisition the matching target cache totaled 4,078,252 KiB, below
  the 4 GiB soft limit by 116,052 KiB. Subsequent acquisitions measured
  4,077,308 KiB before the generic-precedence attempts and 4,246,300 KiB after
  the successful generic-precedence module. That bounded attempt remains
  historical and is not a test failure.
- A later guarded ARM64 acquisition reused the stable target cache with
  automatic pruning disabled. The isolated
  `type_checker_type_resolution_null_context_returns_without_dereference`
  module passed 1/1 with 10/10 assertions. It verifies all four public APIs
  return `nullptr` without a checker and preserve error-type behavior for
  invalid operands with a valid checker. The run used target
  `aarch64-macos.27.2.1...27.2.1-none`; cache growth was 259,368 KiB. Its
  independent command, output, source manifest, and result are in
  `evidence/runtime-backend-validation/cpp-type-checker-null-context-arm64-20261125-r2/`.
- This closes the null-context runtime regression only; it does not establish
  broad C++/Rust type-checking parity, service parity, GA completion, or
  performance.

### Cross-language defect follow-up: C++ libsodium initialization concurrency

- The former private `crypto_sodium_internal.hpp` used a `volatile int` as a
  first-use guard. Concurrent calls read and write it without synchronization,
  which is a C++ data race. Its `static inline` linkage also gave each
  translation unit a separate guard, so callers in the two crypto translation
  units could each initialize libsodium. Initialization is now owned by the
  shared public `include/vj/crypto_sodium_init.hpp`: one external-linkage inline
  definition has an acquire/release atomic fast path and mutex-protected
  initialization. Failed initialization is not cached, so a later call can
  retry.
- The isolated ARM64 test splits eight simultaneous callers across two
  translation units. Both cases ran in separate child processes: concurrent
  first use passed with 9/9 assertions; retry after failure passed with 5/5.
  Two negative controls failed as expected: the baseline `volatile` guard
  entered initialization eight times, while an atomic/mutex helper restored to
  `static inline` entered twice, exposing the per-translation-unit state.
- Native ARM64 Clang 21.0.0 syntax checks passed for `crypto.cpp` and
  `crypto_third_party.cpp`. Fallible sodium-backed operations now return their
  existing failure value when initialization fails. AEAD capacity checks use
  subtraction-based bounds to avoid `size_t` overflow. The focused modules
  passed without growing Zig or Cargo caches; the full guarded crypto doctest
  target was not run. This change is C++-specific: Rust's `ring` path has no
  process-global libsodium initializer to mirror.
- Commands, target identity, binary, source snapshots, test output, negative
  control, and digests are archived in
  `evidence/runtime-backend-validation/cpp-sodium-init-concurrency-arm64-20261125-r1/`.
- The shared owner has now replaced independent `static const int` initializers
  throughout the C++ standard-library crypto files and engine host operations
  (HMAC, scalar crypto, UUID, Ed25519, SHA-256, token generation, and bcrypt).
  The obsolete private helper was removed, and the focused test target no
  longer needs its private include directory. The two-TU concurrent-first-use
  test passed 9/9 assertions and failure-retry test passed 5/5 after this
  migration. The isolated public C++ HMAC product call passed the RFC 4231
  test-case-2 result checks (9/9 assertions) after a full component target
  rebuild. ARM64 commands and output, current source snapshots and hashes, and
  target identity are archived in
  `evidence/runtime-backend-validation/cpp-sodium-init-shared-owner-arm64-20261125-r1/`.
- Rust remains unchanged because it uses `ring::hmac` and has no process-wide
  libsodium initialization state to synchronize. These checks validate the
  shared C++ initializer and the public HMAC product call; they do not establish
  every sodium-backed operation, broad C++/Rust crypto parity, service parity,
  GA completion, or performance.

### Cross-language defect follow-up: empty-input HMAC contract

- C++'s public one-shot HMAC API rejected a null pointer even when its length
  was zero. That is a valid empty byte span and `ring::hmac` accepts the same
  input, so the C++/Rust public behavior differed. The C++ API now rejects only
  null pointers paired with nonzero lengths, normalizes valid empty inputs
  before backend calls, initializes the output to zero on failure, checks
  incremental fallback state before reporting success, and clears output when
  finalization receives an inactive context. The incremental API also
  invalidates and clears its active backend state when a positive-length update
  has a null data pointer, rather than returning a tag for a truncated message.
  Contexts default to an inactive state, and reinitialization disposes of an
  active backend before starting another operation. mbedTLS update/final
  failures release the context and failed one-shot results are zeroed.
- The C++ initialization test previously macro-redefined `sodium_init` while
  including a public inline helper. This made inline definitions differ across
  translation units and caused an independent HMAC test to resolve to a
  concurrency-test stub. Initialization and HMAC test dependencies now use
  explicit template injection, preserving production entry points and allowing
  each isolated module to run independently.
- ARM64 isolated checks passed: the complete C++ empty-input HMAC vector (1
  case, 2 assertions), the C++ public VJ `std.crypto.hmacSha256` product path
  (1 case, 9 assertions), C++ invalid-key reset and invalid-update cases (1
  case each, 3 assertions each), and the Rust `solution-native-baseline` public
  VJ path (1 case, 3 assertions). Both product tests check the 32-byte output
  and boundary bytes `182` and `173`. Commands, logs, target identity, source
  snapshots, and digests are in
  `evidence/runtime-backend-validation/cpp-rust-hmac-empty-input-arm64-20261125-r1/`.
- Because the selected product target omits mbedTLS, an ARM64 syntax-only
  compile separately enabled `VJ_USE_MBEDTLS` for both modified crypto source
  files and completed without diagnostics; the guarded `vj` product build also
  completed successfully.
- Rust production code remains on `ring::hmac`; it already handles this input
  correctly, so no Rust implementation change is indicated. This check covers
  empty-input HMAC semantics only; it does not establish broad crypto parity,
  backend parity for every algorithm, service parity, GA completion, or
  performance.

### V1: Cranelift dynamic closures with captured callable values

- Root cause: dynamic multi-target closure lowering rejected every function-
  typed capture before using the existing owner-managed closure-capture ABI.
  That ABI already decodes captured values against the checked function type,
  and program callable analysis propagates function targets through closure
  captures. The unconditional rejection therefore blocked a supported,
  statically analyzable case without protecting an unsafe boundary.
- Dynamic closure calls now admit by-value callable captures. Runtime capture
  decoding still validates the actual function identity or closure handle
  against the checked signature. Shared-cell callable captures were outside
  this V1 slice and are handled separately in V2 below.
- The isolated ARM64 same-CFG differential
  `driver::tests::native_dynamic_closures_dispatch_with_captured_function_values`
  passed in both parent and child test processes. Interpreter and Cranelift
  each return `23` after dispatching between two closures that capture and
  invoke the same named function. The acquisition plan, output, result, and
  source snapshot are under
  `evidence/runtime-backend-validation/native-dynamic-callable-captures-arm64-20261125-r1/`.
- This closes only by-value callable captures for the tested statically known
  dynamic closure targets. Shared-cell callable captures, arbitrary runtime
  function values, complete closure semantics, service parity, GA completion,
  and performance remain unproven.

### V2: Cranelift dynamic closures with shared-cell callable captures

- Root cause: Cranelift encoded function-typed shared-cell values as bare
  function IDs even when the value was an owner-managed capturing-closure
  handle. The cell's checked type was correct, but its ABI value tag was not;
  a later closure invocation could therefore decode the callable using the
  wrong representation. Shared-cell creation had the same issue for an
  initialized capturing closure.
- Rust now gives every function-typed runtime value one `FUNCTION_ID` ABI tag.
  A reserved callable-payload bit distinguishes owner-managed closure handles
  from named function IDs, so a local or shared cell can hold either identity
  without guessing from the checked type or requiring all possible targets to
  have one representation. Decoding validates the owner arena and checked
  signature; unknown target sets still fail closed.
- Two independent isolated ARM64 same-CFG differentials passed in separate
  modules. `driver::tests::native_dynamic_closures_dispatch_with_shared_cell_function_values`
  exercises the `FUNCTION_ID` representation; interpreter and Cranelift both
  return `21`. `driver::tests::native_dynamic_closures_dispatch_with_shared_cell_capturing_closure_values`
  exercises `HEAP_HANDLE` values by initializing and reassigning the cell with
  capturing closures; both executors return `24`.
- Both modules passed in the parent and child test processes. Each module has
  its own command, output, target, source snapshot and manifest under
  `evidence/runtime-backend-validation/native-dynamic-shared-cell-callable-captures-arm64-20261125-r1/`
  and
  `evidence/runtime-backend-validation/native-dynamic-shared-cell-capturing-closure-captures-arm64-20261125-r1/`.
- This closes the tested statically analyzable shared-cell callable capture
  case only; it does not establish arbitrary dynamic callable values, complete
  closure semantics, service parity, GA completion, or performance.

#### Follow-up: mixed named-function and capturing-closure identity

- The C++ callable owner already gives closure handles and named function
  indices disjoint identities. The Rust defect was in Cranelift value lowering:
  it discarded `VjValue.tag` and carried only the numeric payload, allowing a
  named function ID and a closure handle to be interpreted as the same kind of
  value. No C++ defect reproduced, so the C++ owner was not changed.
- Rust now preserves a disjoint callable identity in its native ABI. Closure
  references use the `FUNCTION_ID` tag with the reserved
  `VJ_NATIVE_CLOSURE_REFERENCE_BIT`; the owning value arena is supplied and
  checked when the reference is decoded or traced. Native-value slots remain
  below the reserved bit, and named-function decoding rejects marked closure
  references.
- The isolated ARM64 same-CFG module
  `driver::tests::native_dynamic_call_dispatches_mixed_function_and_closure_targets`
  runs the same call site once with a capturing closure and once with a named
  function. Interpreter and Cranelift both return `1708`. The ABI identity
  codec, continuation-root conversion, named-function shared-cell dispatch,
  and capturing-closure shared-cell dispatch selectors also passed 1/1 in both
  parent and isolated child processes. Commands and preserved red/green output
  and source snapshots are in
  `evidence/runtime-backend-validation/native-dynamic-mixed-callable-representation-arm64-20261125-r1/`.
- This closes only the tested callable-identity and shared-cell paths. It does
  not establish arbitrary runtime callable support, complete closure
  semantics, service parity, GA completion, or performance.

#### Follow-up: dynamic callables passed through function parameters

- The isolated ARM64 module passes a named function and a capturing closure to
  the same checked `apply(operation, value)` function. Its dynamic call site
  invokes the callable parameter for both inputs; the interpreter and Cranelift
  each return `1708` (`17 * 100 + 8`).
- The exact selector passed 1/1 in the parent and fresh isolated child process.
  The module command, output, result, target, and source manifest are in
  `evidence/runtime-backend-validation/native-dynamic-callable-parameters-arm64-20261125-r1/`.
- This closes only callable-target propagation through the tested function
  parameter and dynamic call. It does not establish arbitrary runtime callable
  support, full closure semantics, service parity, GA completion, or
  performance.

#### Follow-up: checked `any` callable parameters

- The C++ reference path accepts a boxed `any` callable, narrows it to the
  checked function signature, and dispatches through the callable owner. Rust
  body analysis and HIR previously rejected the explicit `any`-to-function
  cast; Cranelift also rejected the `any` parameter ABI and did not publish a
  statically identified closure held in an `any` local as a GC root.
- Rust now lowers only `any` values whose possible callable targets are proven
  from the closed checked call graph and whose every target matches the
  narrowing signature. The existing disjoint callable identity word is
  preserved through parameter passing and safepoints. Unproven values and
  mismatched signatures remain fail-closed; this is not general boxed-`any`
  support.
- The isolated ARM64 module
  `driver::tests::native_cross_module_dynamic_any_callable_parameter_dispatches_captured_closure`
  sends both a named function and a capturing closure through the same
  cross-module `any` parameter, narrows each to `func(int) -> int`, and checks
  the combined result `1307`. Interpreter and Cranelift both pass 1/1 in the
  parent and isolated child processes. The typed-callback control module also
  passes 1/1 in both processes and returns `12`.
- Commands, results, target identity, source snapshot, and hashes are in
  `evidence/runtime-backend-validation/native-cross-module-callable-parameters-arm64-20261125-r1/`.
  This closes only the checked cross-module `any` callable case; it adds no
  performance claim or language-wide parity claim.

#### Follow-up: statically proven callable transport through `any` returns

- The C++ reference fixture
  `tests/misc/testNativeUnknownCalleeAnyClosureEscapeContract.vj` passes a
  capturing closure as `any` through an `any`-returning dynamic caller, narrows
  the returned value to its checked callback signature, and invokes it. The
  Rust Cranelift path previously lacked target propagation across the
  `CallableNarrow` and transparent `any`-return edges.
- Rust callable analysis now propagates only statically proven targets through
  immutable `any` parameters and transparent `any` returns. Native preflight
  verifies that every narrowed target exists and matches the checked signature.
  Mixed known/non-callable inputs, unknown targets, mutable `any` parameter
  storage, and mismatched signatures remain rejected before execution. The
  C++ reference implementation required no change for this comparison.
- Three independent ARM64 correctness modules passed 1/1 in both the parent
  harness and their isolated child: the captured closure survives `any` return
  and returns 12 after narrowing; mixed callable/non-callable inputs are
  rejected; and a known callable narrowed to a different signature is rejected.
- Per-module commands, stdout/stderr, exit codes, target/toolchain identity,
  source snapshots, and hashes are recorded in
  `evidence/runtime-backend-validation/native-dynamic-any-callable-return-arm64-20261125-r1/`.
  These results establish only the tested statically proven `any` paths. They
  add no arbitrary runtime `any`, complete backend parity, GA, or performance
  claim.

### V3: Same-CFG live HTTP callback through async capturing route closure

- The earlier live listener checks ran the interpreter and Cranelift in
  separate product processes, so they did not prove a same-checked-CFG
  differential. The new isolated ARM64 module compiles the package once,
  retains that single checked CFG, and runs it sequentially through the
  interpreter and Cranelift `NativeBaseline` with separate production
  `ProcessHost` instances.
- Each backend handles one real loopback `GET /users/4%32` through
  `std.httpRouter.serve`. The async route lambda mutates a captured shared
  string, awaits the real `std.clock.sleep` host timer for 25 ms, then reads and
  mutates that capture after resumption. Both responses are HTTP 200 with body
  `captured=before:42 captured=before:after: path=/users/4%32`. Stable response
  bytes match after excluding the standard time-dependent `Date` header.
- The exact-filtered module passed in both the parent and its isolated child
  process. Its command, ARM64 target identity, test-binary digest, source
  snapshots, logs, result, and acquisition budget are recorded in
  `evidence/runtime-backend-validation/http-router-same-cfg-native-interpreter-arm64-20261125-r1/`.
- This closes same-CFG, one-request callback parity for the tested async
  shared-cell capture across `await`. It does not establish multi-request
  behavior, all HTTP routes, full runtime/service parity, GA completion, or
  performance.

### V1: Async shared-cell lambda cancellation and session recovery

- An isolated ARM64 same-CFG differential now cancels the root scope while an
  async lambda that captured and mutated a shared cell is suspended on a
  pending host task. Both the interpreter and Cranelift report `Cancelled`,
  then execute a synchronous recovery call in the same session and return 7.
- The requested test passed 1/1 in the parent and isolated child processes.
  The captured value is mutated before suspension, so the case enters the
  async closure task with a live cell capture before cancellation.
- Exact command, outputs, target identity, and source snapshot are in
  `evidence/runtime-backend-validation/native-async-shared-cell-cancel-arm64-20261125-r1/`.
  This closes the tested cancellation and session-recovery boundary only; it
  does not establish all cancellation interleavings, closure semantics, a GA
  point, or performance.

### V1: C++ async shared-cell lambda across a pending timer

- The ordinary C++ component product was rebuilt from the current source with
  an isolated ARM64 cache and ran only
  `cpp_async_lambda_shared_cell_survives_pending_timer_await`. The lambda
  mutates its captured cell, awaits a genuinely pending `std.clock.sleep`,
  resumes, mutates the same cell again, and returns the expected result 18.
- The isolated module passed 1/1 in parent and child processes with 9/9
  assertions. The persistent cache remained intact; the temporary cache was
  removed by the guarded build entrypoint. The cache hard limit was not
  changed.
- Build output, exact command, target identity, source snapshot, and result
  are in
  `evidence/runtime-backend-validation/cpp-async-shared-cell-pending-timer-arm64-20261125-r1/`.
  This establishes only the tested C++ pending-timer capture path; it does not
  establish cross-runtime ABI parity, complete async closure semantics, a GA
  point, or performance.

### V1: C++ async shared-cell lambda cancellation and session recovery

- An isolated ARM64 C++ component product module starts the real async lambda,
  mutates its captured shared cell, and suspends on a pending 60-second
  `std.clock.sleep` task. The test cancels the owning scheduler root before the
  timer settles and verifies the root task reaches `Cancelled`.
- The same runtime then executes a separate synchronous recovery function and
  returns `7`, showing cancellation leaves the scheduler usable and does not
  poison the next root. The isolated selector passed 1/1 case with 17/17
  assertions.
- The test command, target, result, source snapshot, and source hashes are in
  `evidence/runtime-backend-validation/cpp-async-shared-cell-cancel-arm64-20261125-r1/`.
  This closes the tested C++ cancellation and recovery boundary only; it does
  not establish every cancellation interleaving, complete async closure
  semantics, cross-runtime ABI parity, a GA point, or performance.

### V1: Rust Cranelift runtime-heap collection at native allocation safepoints

- Root cause: native helper safepoints published exact Cranelift frame roots
  and swept the native-value store, but did not invoke the shared runtime
  heap/task collector. The interpreter did invoke that collector before
  managed cell/closure allocation. Consequently, unreachable managed cells and
  closures created by long-running native execution could accumulate, while
  treating the array churn in an earlier test as proof of runtime-heap
  collection was insufficient.
- Runtime root traversal, marking, sweeping, and collection-budget updates now
  live on `ExecutionState`, the owner of both native and interpreted runtime
  resources. Native helper safepoints call that shared collector with the
  precise pending allocation count before creating a managed cell or closure;
  active native frame roots and parked task continuations are included.
- An isolated ARM64 same-CFG differential suspends an async lambda holding a
  mutable shared cell while another task creates 2,200 captured closures.
  Both executors collect twice and reclaim managed objects (interpreter: 2,041;
  Cranelift: 2,044), then complete the pending host task and return 2217. The
  exact selector passes in the parent and isolated child processes.
- Independent exact-filter checks also passed for runtime root enumeration,
  closure/cell cycle reclamation, async capture across await, and cancellation
  with same-session recovery. Commands, output, ARM64 target, source snapshots,
  and hashes are retained in
  `evidence/runtime-backend-validation/native-runtime-heap-gc-at-native-safepoints-arm64-20261125-r1/`.
- The same exact selector also passed through the Cargo library test target
  using the installed `mr-boxington 1.31.0` managed target. Parent and isolated
  child both passed; the combined managed-cache receipt decreased by 3,671,010
  bytes. This confirms Cargo feature/dependency/test wiring for the module and
  does not add a second acceptance point. The command, receipts, and Cargo
  source snapshot are in
  `evidence/runtime-backend-validation/native-runtime-heap-cargo-arm64-20261125-r1/`.
- The C++ component runtime has a separate owner and collection path; no C++
  behavior is inferred from Rust's result. This closes the tested Rust native
  helper allocation boundary only; it does not establish complete GC
  semantics, a GA point, or performance.

### V1: C++ environment collection through the scheduler Effect owner

- Root cause: `ComponentJobScheduler::advance_impl` directly completed closure
  and shared-local Effect boundaries before calling its configured EffectHandler.
  That bypassed the product pump's environment-debt check and joint collector,
  so a supported long-running program could exhaust closure/cell capacity even
  though the collector and scheduler roots were available.
- With an EffectHandler, the scheduler now delegates closure/shared-local Effects
  to that owner and preserves the exact pending boundary on a collection retry.
  Product collection therefore runs after scheduler busy is released and marks
  the real continuation roots. Scheduler-only callers without an EffectHandler
  retain their direct completion behavior. Native closure helpers hand off at the
  same uncommitted instruction when collection debt is due.
- The isolated ARM64 capacity-8 module performs 64 iterations that allocate a
  mutable captured cell and capturing closure, then reads the updated cell via
  the closure. It passed 1/1 case and 8/8 assertions, returning 65. The isolated
  suspended shared-cell root regression passed 1/1 case and 33/33 assertions,
  resuming to 18.
- The existing cancellation/session-recovery regression was rerun after the
  scheduler change and passed 1/1 case and 17/17 assertions, returning 7 after
  cancellation. This is regression revalidation, not a second point.
- Evidence, exact selectors/commands, target identity, producer hash, source
  snapshot, and source manifest are in
  `evidence/runtime-backend-validation/cpp-environment-gc-effect-owner-arm64-20261125-r1/`.
  These modules validate only the tested C++ product paths; they do not establish
  complete GC semantics, Rust/C++ ABI parity, service parity, or performance.

### V1: Rust async Task ABI for callable captures

- Root cause: Rust async-call lowering selected the `FUNCTION_ID` tag from the
  checked function type alone, although runtime callables can be either a named
  function ID or an owning closure heap handle. It also treated shared-cell
  captures as if their cell contents, rather than the cell reference, were the
  Task ABI argument. The first isolated shared-cell regression exposed the
  second mismatch before the ABI change was accepted.
- Task lowering now receives the ABI tag and shared-cell-reference bit for each
  argument. It accepts only tags compatible with the checked type; function
  values require callable-target analysis, and unknown targets fail closed
  rather than defaulting to a function ID. Closure handles are decoded against
  the checked signature, while shared-cell slots must be heap handles from the
  current arena.
- Three isolated ARM64 Rust same-CFG modules passed in both parent and child
  processes: named-function capture across await, capturing-closure handle
  capture across await, and callable tags through dynamic async closure
  selection. Interpreter and Cranelift returned the same checked results. The
  shared-cell await, cancellation/recovery, and live HTTP callback modules were
  rerun as regressions and passed.
- Two isolated ARM64 C++ product modules passed 1/1 case and 8/8 assertions
  each: named-function capture and owning closure-handle capture across await.
  The module runner reported +1/1 for each selected module; no aggregate GA
  score was recomputed. No C++ root defect reproduced, so no C++ production
  change was made.
- Per-module plans, commands, outputs, results, source snapshots/manifests, and
  checksums are under `evidence/runtime-backend-validation/` using the
  `native-async-callable-capture`, `native-async-closure-handle-capture`,
  `native-dynamic-async-callable-capture-tags`, `cpp-async-callable-capture`,
  and `cpp-async-closure-handle-capture` ARM64 evidence directories.
- This closes only these statically analyzed callable-capture Task ABI paths.
  It does not establish arbitrary runtime callable support, complete async
  closure semantics, service parity, GA completion, or performance.

#### Follow-up: by-value callable capture during native runtime-heap collection

- Added one isolated same-CFG ARM64 module in which an async lambda retains an
  owning closure across a pending host task while a second task creates 2,200
  captured closures. This specifically checks that the Task-owned callable
  remains reachable while allocation triggers runtime-heap collection.
- The parent and isolated child both passed. Each executor performed one host
  wait and returned 2219; the interpreter collected twice and reclaimed 2,041
  objects, while Cranelift collected twice and reclaimed 2,044.
- The test command, output, source snapshot, and checksums are in
  `evidence/runtime-backend-validation/native-async-callable-capture-gc-root-arm64-20261125-r1/`.
  This proves the exercised suspended-task capture path only and does not close
  arbitrary mixed runtime callable representations.

#### Follow-up: Rust Task value capture across collection

- C++'s owning Task-capture test defines the reference lifecycle: a Task
  captured by value remains reachable while its closure is rooted and becomes
  collectible after the closure releases it. Rust Cranelift previously rejected
  this capture. The first Rust implementation attempt exposed a deeper ABI bug:
  Task arena ownership was left in a payload-only generated activation argument,
  so the closure entry failed before its body ran.
- The Rust owner boundary now normalizes and roots captured Task handles, then
  clears the owner field at the generated-entry ABI boundary; runtime decoding
  restores and validates the current arena.
- One isolated native ARM64 same-CFG module passed in its parent and fresh child
  processes. Interpreter and Cranelift both returned 2217 after one host callback
  wait and collection. The interpreter collected twice and reclaimed 2,042
  objects; Cranelift collected twice and reclaimed 2,045.
- Exact command, target identity, parent/child output, and source snapshots are
  archived in
  `evidence/runtime-backend-validation/rust-native-task-value-capture-arm64-20261125-r1/`.
  The initial failures are retained as separate attempts.
- This validates only the exercised `Task<int>` by-value async-closure capture
  and suspended-task root path. It does not establish arbitrary Task captures,
  full C++/Rust parity, complete service or GA acceptance, or performance.

#### Follow-up: C++ callable and shared-cell capture across collection

- The isolated C++ ARM64 callable-capture selector passed 1/1 case and 35/35
  assertions. It suspends an async lambda that owns a closure handle, collects
  while suspended, resumes the timer, and returns 20.
- The separately selected existing shared-cell collection selector also passed
  1/1 case and 35/35 assertions after extracting their common fixture runner.
  This preserves coverage of the original mutable-cell path while adding the
  owning-callable path. No C++ root-lifetime defect reproduced, so production
  C++ code was not changed.
- Each result is retained in its own module directory under
  `evidence/runtime-backend-validation/cpp-async-callable-capture-gc-root-arm64-20261125-r1/`.
  These are correctness results for the two exercised paths only.

#### Follow-up: Cargo acceptance for Rust Task result ABI modules

- Cargo integration was completed for the isolated `Task<void>`, `Task<float>`,
  `Task<Bytes>`, `Task<int?>`, `Task<[int]>`, and `Task<Outcome>` modules using
  the active `mbx 1.31.0` managed target on native ARM64. Each selector ran as a
  separate Cargo command; the parent test and its fresh isolated child passed.
  The earlier statement that these Cargo checks were blocked by a 4 GiB target
  budget is superseded: the active mbx configuration manages a shared target
  root with its existing 28 GiB combined budget, which was left unchanged.
- The first Cargo run of `Task<Bytes>` failed during native preflight. Its live
  safepoint SSA set contained a statically resolved host callable, but Rust's
  root-tag analysis required every function-typed value to have a user-function
  target. The fix now assigns `VJ_VALUE_HOST_FUNCTION_ID` to statically resolved
  host/prelude callable IDs. They remain immediate ABI identities, and the
  runtime safepoint scanner continues to root only heap and task handles. C++'s
  root-liveness analysis likewise treats host-function-ID loads as scalar
  definitions rather than managed roots; no C++ defect was found.
- The isolated `Task<Bytes>` selector passed in parent and child after the fix.
  The final owner-local safepoint implementation and both the `Task<Bytes>`
  and dependent `Task<int?>` selectors were rerun in parent and child under
  `evidence/runtime-backend-validation/native-task-host-callable-root-final-arm64-20261125-r3/`.
  The original failing output remains preserved under
  `evidence/runtime-backend-validation/native-task-abi-cargo-arm64-20261125-r1/`;
  the earlier passing rerun is under
  `evidence/runtime-backend-validation/native-task-bytes-safepoint-host-callable-arm64-20261125-r2/`.
- The remaining `Task<int?>`, `Task<[int]>`, and `Task<Outcome>` Cargo selectors
  each passed in parent and child as separate ARM64 invocations. Their commands,
  outputs, source snapshots, and checksum manifest are in
  `evidence/runtime-backend-validation/native-task-abi-cargo-arm64-20261125-r2/`.
- These results validate only the six named Task result ABI modules. They do
  not establish arbitrary Task result types, full backend parity, GA completion,
  or performance.

#### Follow-up: Rust integer compound assignment

- C++ checked-CFG lowering supports the five scalar compound operators through
  a checked Place. Rust's body checker and CFG lowering previously rejected
  them. Rust now checks each operation against the local's declared type and
  lowers it as read, binary operation, and write-back; unsupported operators
  remain rejected.
- The isolated same-CFG ARM64 module
  `driver::tests::native_compound_integer_assignments_match_the_interpreter`
  exercised `+=`, `-=`, `*=`, `/=`, and `%=` in sequence. Interpreter and
  Cranelift both returned `3`; the parent and fresh isolated child passed.
- Its contract, command, result note, and current source snapshots are in
  `evidence/runtime-backend-validation/rust-compound-assignment-arm64-20261125-r1/`.
  The first pre-fix failure reported that compound-assignment type checking was
  not implemented; the available record preserves the diagnostic summary but
  not a raw terminal log.
- This validates local integer compound assignment only. Projected Places,
  floating-point assignment, broader C++/Rust parity, service parity, and
  performance remain unqualified.

#### Follow-up: Rust integer array-element compound assignment

- C++ checked-CFG lowering already supports compound operations on array
  projections. Rust's typed HIR rejected the operator after body checking, and
  Cranelift had no mutable-array assignment helper. The Rust path now type
  checks the element operation, lowers read/operate/write-back, and replaces
  the owner-local array handle with a copy-on-write value. The native helper
  validates the declared element type and roots the old array and new value
  while allocating the updated array.
- The frozen isolated same-CFG ARM64 module
  `driver::tests::native_compound_array_element_assignments_match_the_interpreter`
  exercises `+=`, `-=`, `*=`, `/=`, and `%=` on `values[0]`. Interpreter and
  Cranelift returned `3`; parent and fresh child both passed 1/1.
- The acquisition contract, pre-fix lowering failure, passing result, command,
  source snapshots, and checksums are in
  `evidence/runtime-backend-validation/rust-array-compound-assignment-arm64-20261125-r1/`.
- This validates only integer elements of a mutable local array. Struct-field
  projections, nested/non-local arrays, other element types, broader service
  parity, and performance remain open.

#### Follow-up: Rust array compound-assignment copy-on-write

- Added an independent module that aliases a one-element `[int]`, updates one
  binding with `+=`, and returns both values in a single integer. The preserved
  alias must remain `8` and the updated binding must become `15`.
- The isolated ARM64 same-CFG module
  `driver::tests::native_compound_array_assignment_preserves_copied_value`
  passed 1/1 in the parent and fresh child. Both the interpreter and Cranelift
  returned `815`.
- Its pre-run contract, result, source snapshot, command, and checksums are in
  `evidence/runtime-backend-validation/rust-array-compound-assignment-cow-arm64-20261125-r1/`.
- This validates one copied local-array shape only; it does not qualify general
  aggregate ownership or nested projections.

#### Follow-up: Rust integer struct-field compound assignment

- C++ checked-CFG lowering and its executable operator-matrix fixture support
  all five scalar compound operators on a mutable `Box.value` place. Rust
  previously rejected member assignment during body analysis. Rust now checks
  and lowers direct fields on mutable nongeneric nominal locals, and Cranelift
  commits the updated nominal value through its owner-local copy-on-write store.
- The isolated same-CFG ARM64 module
  `driver::tests::native_compound_struct_field_assignments_match_the_interpreter`
  applies `+=`, `-=`, `*=`, `/=`, and `%=`. Interpreter and Cranelift both
  return `1`; the parent and fresh child each pass 1/1.
- The frozen contract, initial body-analysis failure summary, passing result,
  command, source snapshots, and checksums are in
  `evidence/runtime-backend-validation/rust-struct-field-compound-assignment-arm64-20261125-r1/`.
- This validates a direct integer field on a mutable nongeneric local only.
  Generic records, captured receivers, nested projections, other field types,
  broader service parity, and performance remain unqualified.

#### Follow-up: Rust generic struct-field identity

- The C++ type checker substitutes applied struct arguments when resolving a
  field type, and checked-Place lowering accepts the resulting mutable field
  projection. Rust Cranelift rejected every generic nominal struct at native
  eligibility and field-helper boundaries. Its native value store also erased
  type arguments, so simply removing the eligibility rejection would have
  allowed same-declaration instantiations to lose their checked identity.
- Rust now admits closed generic structs only when their concrete checked CFG
  contains a supported matching construction. Native struct handles retain
  type arguments, interning keys include them, and field reads and writes
  compare them against the checked receiver type. Generic enum and array
  eligibility remain unchanged.
- The isolated same-CFG ARM64 module
  `driver::tests::native_generic_struct_field_updates_match_the_interpreter`
  constructs `Box<int>` and `Box<string>` from the same declaration, assigns
  and updates the integer field, and verifies the string field remains
  `keep`. Interpreter and Cranelift both returned `42`; parent and fresh child
  passed the exact selector 1/1.
- The frozen contract, exact input, command output, source snapshots, and hashes
  are in
  `evidence/runtime-backend-validation/rust-generic-struct-field-arm64-20261126-r1/`.
- This is an implementation-parity subcase of V1-05, not a new acceptance row;
  it changes no module score. Open generic parameters, captured
  receivers, nested generic aggregate layouts, service parity, and performance
  remain unqualified.

#### Follow-up: Rust shared-cell captured struct-field assignment

- The C++ nested-capture contract updates `CounterState.count` from a closure
  across repeated calls. Rust's checked-CFG Cranelift path rejected
  `StructSet` whenever the receiver local was stored in a shared cell, although
  its native cell ABI already provided typed load/store operations.
- Rust now reads the captured struct through the checked cell-load ABI, applies
  the field update using the concrete nominal identity, and stores the updated
  struct back through the checked cell-store ABI. Uncaptured locals keep their
  existing local-variable path.
- The isolated ARM64 same-CFG module
  `driver::tests::native_shared_cell_struct_field_assignment_matches_the_interpreter`
  invokes a mutable captured `CounterState` twice. Interpreter and Cranelift
  both return `1317` (updated values 13 and 17); parent and fresh child each
  pass the exact selector 1/1.
- The frozen contract, pre-fix rejection, passing rerun, C++ reference fixture,
  Rust/C++ source snapshots, and checksums are in
  `evidence/runtime-backend-validation/rust-shared-cell-struct-field-arm64-20261126-r1/`.
- This is an implementation-parity subcase of V1-06 and adds no ledger row;
  it changes no module score. Nested captured projections,
  broader service parity, and performance remain unqualified.

#### Follow-up: Rust shared-cell generic struct identity

- Closed generic structs are supported by the direct-field path, and captured
  nongeneric struct fields are supported by the shared-cell path. This isolated
  differential checks that combining those paths preserves the applied type
  identity across cell creation, cell load, field update, and cell store.
- The module
  `driver::tests::native_shared_cell_generic_struct_field_assignment_matches_the_interpreter`
  captures a mutable `Box<int>`, updates its `value` twice, and returns
  `1317`. Interpreter and Cranelift agree; the parent and fresh child each
  pass the exact selector 1/1.
- The frozen contract, exact input, command/result record, source snapshots,
  and checksums are in
  `evidence/runtime-backend-validation/rust-shared-cell-generic-struct-field-arm64-20261126-r1/`.
- This composition check adds no ledger row and changes no module score. Open generic
  parameters, nested generic aggregate layouts, broader
  service parity, and performance remain unqualified.

#### Follow-up: Rust prefix integer increment/decrement

- C++ checked-CFG lowering handles prefix increment/decrement by loading a
  checked mutable Place, applying the scalar update, committing the place, and
  returning the updated value. Rust's parser already recognized prefix `++` and
  `--`, but body analysis rejected them.
- Rust now admits direct mutable local integer operands and lowers prefix
  `++`/`--` through the existing checked compound-assignment path. The isolated
  same-CFG ARM64 differential
  `driver::tests::native_prefix_increment_decrement_match_the_interpreter`
  passed in parent and fresh child; both backends returned `43`.
- The acquisition and initial result records are retained under
  `evidence/runtime-backend-validation/rust-prefix-increment-decrement-arm64-20261125-r1/`;
  the corrected contract, successful result, command, source snapshots, and
  checksums are under the corresponding `-r2/` directory. The first attempt's
  expected-value typo is preserved as evidence, not counted as an implementation
  failure.
- This qualifies prefix integer updates on direct mutable local bindings only.
  Postfix has a separate module. Float updates have their own module; projected
  places, broader service parity, and performance remain unqualified.

#### Follow-up: Rust postfix integer increment/decrement

- C++ checked-CFG lowering returns the old value for postfix `++`/`--` while
  storing the updated value. Rust previously had no postfix expression form.
  The Rust parser now records prefix/postfix position, body analysis enforces a
  mutable local integer operand, and typed HIR lowers postfix as read, update,
  write-back while preserving the original value expression.
- The isolated same-CFG ARM64 module
  `driver::tests::native_postfix_increment_decrement_match_the_interpreter`
  passed in parent and fresh child. Both backends returned `34`, with the
  expected old-value results `3` and `4`.
- Its frozen contract, result, command, source snapshots, and checksums are in
  `evidence/runtime-backend-validation/rust-postfix-increment-decrement-arm64-20261125-r1/`.
- This validates postfix integer updates on direct mutable local bindings only.
  Float updates have a separate module. Projected places, broader service
  parity, and performance remain unqualified.

#### Follow-up: Rust float increment/decrement

- C++ checked-CFG lowering supports integer and float increment/decrement.
  Rust's parser and body checker now accept direct mutable local float operands,
  and typed HIR emits a float unit value. The Cranelift omission exposed by the
  module was missing checked float addition and subtraction; native lowering
  now emits `fadd`/`fsub` for those checked float operations.
- The isolated same-CFG ARM64 module
  `driver::tests::native_float_increment_decrement_match_the_interpreter`
  verifies old-value and updated-value semantics for both prefix and postfix,
  plus final storage. It passed in parent and fresh child; both backends
  returned `1`.
- The frozen contract and first diagnostic records are under r1/r2; the
  corrected contract, final result, source snapshots, and checksums are in
  `evidence/runtime-backend-validation/rust-float-increment-decrement-arm64-20261125-r2/`.
- This qualifies float prefix/postfix updates on direct mutable local bindings
  only. Other float operators, projected places, broader service parity, and
  performance remain unqualified.

#### Follow-up: Rust float compound assignment

- C++ checked-CFG lowering supports `+=`, `-=`, `*=`, and `/=` on float Places.
  Rust's body checker and CFG already admitted these direct-local assignments,
  but Cranelift rejected float multiplication and division during native
  compilation. Native baseline now lowers checked float `+`, `-`, `*`, and `/`
  with Cranelift floating-point instructions.
- The isolated same-CFG ARM64 module
  `driver::tests::native_float_compound_assignments_match_the_interpreter`
  passed in parent and fresh child after applying all four operators; both
  backends returned `1`.
- The frozen contract, initial failure, final result, command, source snapshots,
  and checksums are in
  `evidence/runtime-backend-validation/rust-float-compound-assignment-arm64-20261125-r1/`.
- This qualifies float compound assignment on direct mutable local bindings
  only. Projected Places, modulo, broader service parity, and performance
  remain unqualified.

#### Follow-up: Rust float comparisons

- C++ checked-CFG lowering handles float equality, inequality, and all four
  ordered comparisons. Rust Cranelift already lowered `==` and `!=`, but
  rejected relational comparisons. The native baseline now lowers all six
  comparisons with Cranelift's IEEE-aware `FloatCC` conditions.
- The isolated same-CFG ARM64 module
  `driver::tests::native_float_comparisons_match_the_interpreter` verifies
  finite values and NaN behavior. Parent and fresh child pass; both backends
  return `1`.
- Its contract, initial failure, final result, command, source snapshots, and
  checksums are in
  `evidence/runtime-backend-validation/rust-float-comparison-arm64-20261125-r1/`.
- This qualifies only the exercised float comparisons. Other comparison types,
  broader service parity, and performance remain unqualified.

#### Follow-up: Rust array-element increment/decrement

- C++ checked-CFG lowers prefix and postfix updates through a recursive checked
  Place loader/committer. Rust body analysis previously rejected all projected
  increment/decrement operands. Rust now supports the bounded direct-local
  array-element case: prefix reuses array compound assignment, while postfix
  loads the old element, commits the updated array value, and returns the old
  element.
- The isolated same-CFG ARM64 module
  `driver::tests::native_array_element_increment_decrement_match_the_interpreter`
  passed in the parent and fresh child. Interpreter and Cranelift both returned
  `3553`, encoding old/new values `3`, `5`, `5`, and `3`; the final element is
  `3`.
- Its frozen contract, initial source snapshots, command, environment, output,
  exit code, result, and checksums are in
  `evidence/runtime-backend-validation/rust-array-element-increment-decrement-arm64-20261126-r1/`.
- This qualifies integer array elements rooted in a direct mutable local only.
  Struct-field updates, nested projections, captured/global roots, other
  element types, broader service parity, and performance remain unqualified.

#### Follow-up: Rust struct-field increment/decrement

- C++ checked-CFG updates fields through a checked mutable Place. Rust body
  analysis previously restricted increment/decrement to direct local bindings.
  Rust now admits a field rooted in a direct mutable local nominal struct;
  prefix reuses struct-field assignment, while postfix reads, updates, commits,
  and returns the old value.
- The isolated same-CFG ARM64 module
  `driver::tests::native_struct_field_increment_decrement_match_the_interpreter`
  passed in the parent and fresh child. Interpreter and Cranelift both returned
  `3553`, encoding old/new values `3`, `5`, `5`, and `3`; the final field is
  `3`.
- Its frozen contract, initial source snapshots, command, environment, output,
  exit code, result, and checksums are in
  `evidence/runtime-backend-validation/rust-struct-field-increment-decrement-arm64-20261126-r1/`.
- This qualifies integer fields rooted in a direct mutable local nominal
  struct only. Nested projections, captured/global roots, other field types,
  broader service parity, and performance remain unqualified.
- After adding projected updates, the direct-local integer prefix, direct-local
  integer postfix, and direct-local float increment/decrement modules were each
  rerun as separate isolated regressions; all passed in parent and fresh child.
  Their receipts are preserved in each module's
  `post-implementation-regression/` subdirectory.

### V1 sixty-second verification cell: Rust recursive nested Place differential

- C++ `checked_expression_cfg.hpp` constructs a Place by evaluating projection
  indexes in source order, evaluates the assignment value, then loads the
  current root and commits replacements from the leaf back to the local root.
  Rust previously lacked recursive Place lowering. Its early root load could
  also overwrite root changes made by index or right-side closures, and a plain
  nested assignment omitted the last projection's receiver during commit.
- Rust checked-HIR lowering now records a typed sequence of field and array
  projections. Checked-CFG lowering evaluates index expressions once, reloads
  the current root after assignment value evaluation, reads projected values,
  and rebuilds aggregate owners in reverse order. Interpreter and Cranelift
  implement typed struct/array replacement; native aggregate eligibility
  traverses nested nominal fields without looping on recursive types.
- The isolated module
  `driver::tests::native_nested_projected_place_updates_preserve_copied_value`
  exercises a `Root -> Branch -> [Leaf] -> value` path, root mutations during
  index and right-side evaluation, postfix/prefix update values, compound
  assignment, and preservation of a copied root snapshot. On native ARM64
  (`aarch64-apple-darwin`, Rust 1.98.1), parent and fresh child each passed the
  single selector. Interpreter and Cranelift returned `308170` from the same
  checked CFG.
- Contract, attempts, command, and full test stdout are in
  `evidence/runtime-backend-validation/rust-nested-place-arm64-20261126-r1/`.
- This qualifies the registered nongeneric local-root nested struct/array
  workload only. Projected global Places, Places rooted in captured locals,
  generic aggregate layouts, arbitrary nested types, full language parity, and
  performance remain unqualified. A separate scalar module-global mutation
  comparison is recorded below as an implementation-parity subcase.

### V1-20 — Rust language-throw failure propagation

- **Reference:** C++ `checked_expression_cfg.hpp` lowers a checked non-void
  `throw` operand to `VJ_CPP_TERMINATOR_FAILURE`; the component-job executor
  reports it as `language throw` and does not execute later statements.
- **Rust producer and target:** `vj-engine`, `solution-native-baseline`, native
  ARM64 macOS (`aarch64-apple-darwin`), Rust 1.98.1; one source is checked and
  lowered once, then executed by the interpreter and Cranelift.
- **Input and expected result:**
  `func fail() -> int { throw "expected failure"; return 0; } func main() -> int { return fail(); } func safe() -> int { return 7; }`.
  Both engines must return `RuntimeErrorKind::LanguageThrow` from `main`; the
  following `return 0` must not run. Reusing each engine/session to invoke
  `safe` must return integer `7`.
- **Isolation and cleanup:** the selector uses `crate::isolate_test!`; its
  child owns a fresh process, environment, home/XDG paths, temporary package,
  and scratch directory. No host calls or persistent files are used. The
  child scratch tree is removed by the harness.
- **Cache:** reuse the existing managed Rust target cache; do not create a
  per-module target directory or clean shared build products.
- **Exact command:**
  `python3 scripts/lib/maintenance/with_vj_build_lock.py -- env CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-debug-cranelift cargo test --manifest-path engine/Cargo.toml --target aarch64-apple-darwin --no-default-features --features solution-native-baseline --lib driver::tests::native_language_throw_matches_interpreter_and_session_recovers -- --exact --nocapture`.
- **Result:** accepted. The isolated parent and fresh child passed; interpreter
  and Cranelift both reported `LanguageThrow` and both sessions returned `7`
  from `safe`. Full command output is retained in the module evidence
  directory.
- **Stop rule:** accept only if the isolated parent and fresh child both pass,
  interpreter and Cranelift report `LanguageThrow`, and both sessions return
  `7` from `safe`. On failure, preserve the full output, keep V1-20 at zero,
  and fix the owning semantic/CFG/execution boundary before rerunning this
  selector. No performance measurement is part of this module.
- **Scope:** this covers only the non-void uncaught-throw path and post-failure
  session reuse. It does not claim caught exceptions, `try/catch`, `defer`,
  thrown-value propagation, exhaustive C++/Rust parity, or performance.

### V1-21 — Rust lexical defer cleanup

- **Reference:** the C++ source engine records each `defer` with its lexical
  block depth in `src/ir/ir_builder.cpp` and emits cleanup in reverse
  registration order when a scope exits. Registered source contracts cover
  block exit, return, throw, and loop transfers in
  `tests/misc/testDeferTryFinallyContract.vj`,
  `tests/misc/testReturnStatementNativeContract.vj`,
  `tests/misc/testWhileStatementNativeContract.vj`, and
  `tests/misc/testForStatementNativeContract.vj`.
- **Implementation boundary:** this module validates lexical cleanup in the
  Rust checked-CFG engine. The C++ checked-component reference registers
  cleanup regions and executes them before settling a task cancellation. Rust
  must preserve that ordering for an async task suspended inside a lexical
  `defer` scope. This does not establish ordinary lexical-block parity in the
  separate C++ checked-component path.
- **Rust producer and target:** `vj-engine`, interpreter and
  `solution-native-baseline`, native ARM64 macOS
  (`aarch64-apple-darwin`), Rust 1.98.1. The source is checked and lowered
  once; both backends consume that same checked CFG.
- **Input and expected result:** the synchronous source exercises LIFO cleanup
  at normal block exit, a return value evaluated before cleanup, and cleanup
  on both `continue` and `break` per loop iteration; interpreter and Cranelift
  must return `2203`. A second isolated source suspends `main` in `fetch()` with
  two registered `defer` blocks capturing a live local, then requests
  cancellation from the host wait. Both engines must report `Cancelled`, the
  host cleanup observer must receive `[73, 74]` in LIFO order, and a safe entry
  in the same session must return `7`.
- **Root cause and fix:** Rust settled a cancelled suspended task before
  resuming its continuation, so checked-CFG cleanup was unreachable. The CFG
  now carries an explicit cancellation successor from each suspension; that
  edge runs active lexical cleanups and ends at a `Cancelled` terminator. The
  interpreter and Cranelift restore continuation liveness and enter that edge
  before task settlement. The portable CFG artifact version includes the new
  edge.
- **Isolation and cleanup:** use `crate::isolate_test!`; the child owns a fresh
  process, environment, home/XDG paths, temporary package, and scratch path.
  Only deterministic in-process host stubs are used; there is no network or
  persistent test output. The harness removes the child scratch tree.
- **Cache:** reuse the existing managed Rust target cache; do not create a
  per-module target directory or clean shared build products.
- **Exact command:**
  `python3 scripts/lib/maintenance/with_vj_build_lock.py -- env CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-debug-cranelift cargo test --manifest-path engine/Cargo.toml --target aarch64-apple-darwin --no-default-features --features solution-native-baseline --lib driver::tests::native_defer_cleanup_matches_interpreter_for_scope_exit_return_and_loop_transfer -- --exact --nocapture`.
- **Cancellation command and stop rule:** run the separate selector recorded in
  [the cancellation acquisition contract](evidence/runtime-backend-validation/rust-defer-cancellation-arm64-20261126-r1/acquisition-plan.md).
  The isolated parent and fresh child must both pass; interpreter and Cranelift
  must each return `Cancelled`, observe `[73, 74]` in LIFO order, and remain
  usable.
  On failure, preserve the output and fix the owning Rust CFG/runtime boundary
  before rerunning only this selector. No performance measurement is part of
  this module.
- **Stop rule:** accept only if the isolated parent and fresh child pass and
  both execution backends return `2203`, encoding the LIFO block result `21`,
  preserved return result `7`, and loop cleanup result `33`.
  On failure, preserve output, keep V1-21 at zero, and fix the owning checked
  body/CFG/runtime boundary before rerunning the selector. No performance
  measurement is part of this module.
- **Result:** the isolated parent and fresh child each passed 1/1 on ARM64 with
  interpreter and Cranelift agreeing on synchronous result `2203`; the separate
  cancellation subcase also passed with matching `Cancelled`, cleanup values
  `[73, 74]`, and recovery result `7`. Module-owned logs and the exact async
  input are retained in the cancellation evidence directory.
- **Scope:** this is the synchronous Rust checked-CFG contract for the listed
  paths plus the separately isolated async cancellation subcase. Caught
  exceptions, C++ checked-component lexical-block parity, and exhaustive
  C++/Rust feature parity are not established by this module.

### V1-19 follow-up — generic enum payload inference boundary

- **C++ comparison:** the checked C++ engine does not admit `object` as a
  checked source type. The earlier positive `[object]` expectation therefore
  tested behavior outside this engine boundary; its preserved run failed
  before execution with `source type graph kind is not implemented: 14`.
  The isolated C++ selector now asserts that this input is rejected at checked
  type admission. This is not evidence of dynamic-object support.
- **Shared supported contract:**
  `tests/misc/testGenericEnumArrayPayloadInferenceContract.vj` constructs
  `GenericEnvelope::Values([2, 3])` without an expected enum type, reads both
  values, and exits `0`. C++ already inferred `T = int` from the `[int]`
  payload. Rust previously required an expected applied enum type and rejected
  this constructor before checked-CFG creation. Body analysis now collects
  enum-owned type arguments from matching array and nominal payload structure;
  Cranelift admits concrete generic payload enums while recursively rejecting
  unresolved type variables nested in their type arguments. An isolated
  regression covers a variable under `Optional<Array<T>>`.
- **Acceptance:** the selected C++ Doctest and executable pass; the Rust
  isolated parent and fresh child both pass, with interpreter and Cranelift
  executing the same checked CFG and returning `0`. The separate negative C++
  module passes by observing nonzero compilation and the checked-type-boundary
  diagnostic for `[object]`; the nested unresolved-type regression passes in
  isolated parent and child. V1-19 is accepted for this supported shape; the
  result does not generalize to arbitrary generic payloads or object arrays.
- **Isolation and target:** each selected C++ Doctest case runs in its own
  process with module-owned temporary output; the Rust selector uses
  `crate::isolate_test!` for parent and fresh child processes. Target is native
  ARM64 macOS, correctness-only, with no performance measurements.
- **Acquisition contract and evidence:** exact inputs, commands, source
  identities, positive and negative outputs, and preserved initial failures
  are in [the V1-19 generic enum acquisition](evidence/runtime-backend-validation/rust-generic-enum-inference-arm64-20261126-r1/acquisition-plan.md).

#### Follow-up: Rust mutable module-global storage

- The C++ checked-CFG engine accepts assignment to mutable module declarations
  and lowers global reads and writes through its checked storage boundary. Rust
  previously rejected such assignments during body analysis, had no typed-HIR
  assignment form, and rejected native programs containing globals before
  compilation.
- Rust now checks mutable module-name assignments against their declaration,
  represents them as typed global assignments, lowers them to `LoadResolved`
  and `StoreGlobal`, and validates global values against their checked type in
  the execution state. Cranelift global helpers resolve the declaration and
  type from the checked program on every access; module initializers remain
  owned by the existing interpreter initialization path. Native global storage
  admits scalar `Int`, `Bool`, `Float`, `string`, and `Bytes`, supported
  nominal structs, and the array representations already supported by the
  native value ABI. Optional String globals now use that nullable heap-handle
  representation; optional null loads and stores preserve the zero-payload
  sentinel instead of treating it as a live handle. Rust contextual checking
  accepts String where the expected type is `string?`, matching the C++ checked
  assignment conversion contract. Other global types remain fail-closed;
  nominal and generic
  array global storage eligibility is implemented but only `[Int]` is covered
  by the isolated projected-global differential so far.
- The isolated ARM64 module
  `driver::tests::native_mutable_module_global_matches_interpreter_across_invocations`
  initializes `counter` to `40`, applies `counter += 1`, and invokes `main`
  twice in one interpreter session and one Cranelift session. Both return
  `[41, 42]`; the exact selector passed in the parent and fresh child.
- The existing isolated module
  `execution::tests::executes_checked_module_initialization_calls_branches_and_integer_rules`
  also passed 1/1 in the parent and fresh child, verifying that module constant
  reads and initialized globals continue to work after adding global lookup.
- Contract and command output are in
  `evidence/runtime-backend-validation/rust-module-global-storage-arm64-20261126-r1/`.
- A separate isolated ARM64 module verifies mutable global `string` persistence
  across repeated interpreter and Cranelift calls. The same checked CFG returns
  `[1, 2]`; both parent and fresh child pass. Evidence is in
  `evidence/runtime-backend-validation/rust-global-string-storage-arm64-20261126-r1/`.
- A separate isolated ARM64 module verifies mutable global `Bytes` persistence
  across repeated interpreter and Cranelift calls using a module-owned host
  stub for byte construction and length. The same checked CFG returns `[1, 2]`;
  both parent and fresh child pass. Evidence is in
  `evidence/runtime-backend-validation/rust-global-bytes-storage-arm64-20261126-r1/`.
- A separate isolated ARM64 module transitions a mutable global `string?` from
  null to `"after"` and back to null across two calls. Interpreter and Cranelift
  both return `[1, 2]`; parent and fresh child pass. It verifies the contextual
  optional assignment and native nullable-sentinel load/store paths. Evidence is
  in `evidence/runtime-backend-validation/rust-global-optional-string-arm64-20261126-r1/`.
- This is an implementation-parity subcase, not a new ledger row or point. It
  does not qualify captured
  projected roots, optional global payloads beyond String, global
  nominal/generic arrays beyond the tested `[Int]` case, other unsupported
  global runtime types, complete Rust/C++ parity, service parity, or performance.

#### Follow-up: Rust global struct-field and array-element Places

- C++ `checked_place` and `commit_place` accept a mutable module global as the
  root of a projected Place, load each checked projection, rebuild the
  aggregate, and store the updated value through the global slot. Rust's
  projected HIR/CFG path now represents both local and global roots and
  reloads the root after RHS side effects before committing the rebuilt value.
- Rust's native global ABI eligibility had admitted scalar values and nominal
  structs but omitted String, Bytes, and array values even though the native ABI and
  their lowering already supported these representations. The eligibility
  predicate now admits the native `string` and Bytes handles and existing
  native `[Int]`, `[String]`, nominal-array, and supported generic-array
  representations.
  Global initialization remains in the existing execution state; native
  helpers validate declaration identity, mutability, and checked type while
  rooting heap values across allocation-capable loads.
- Isolated ARM64 same-CFG modules cover a nominal struct field and an `[Int]`
  element. In each, the compound-assignment RHS mutates the same global root;
  interpreter and Cranelift return `[42, 44]` over two calls in one session.
  Both tests pass in the parent and fresh child. Evidence is in
  `evidence/runtime-backend-validation/rust-global-struct-place-arm64-20261126-r1/`
  and `evidence/runtime-backend-validation/rust-global-array-place-arm64-20261126-r1/`.
- These are implementation-parity subcases, not new ledger rows or points.
  Captured projected roots, optional
  global payloads beyond String, global nominal/generic arrays beyond the
  tested `[Int]` case,
  other unsupported global runtime types, full language parity, service parity,
  and performance remain unqualified.

#### Follow-up: Rust callable-target propagation through mutable struct fields

- C++ checked-Place lowering accepts direct and nested record mutation through
  `checked_place` and `commit_place`. Rust Cranelift already lowered
  `StructSet` and `StructReplace`, but its indirect-call target analysis only
  collected callable targets from struct construction. Assigning a closure to
  a field after construction, or replacing a nested field, therefore left a
  reachable indirect-call target unresolved before execution.
- Rust target analysis now propagates summaries through both mutation forms.
  Replacement results seed an empty aggregate summary so local-load and
  replacement flows can converge instead of waiting cyclically on each other.
- Two isolated same-CFG ARM64 modules exercise closure dispatch after direct
  field assignment and nested field replacement. Interpreter and Cranelift
  both return `42`; the exact-filtered selector passed in the parent and fresh
  child for each module. The regression selectors are
  `driver::tests::native_backend_dispatches_closure_field_assigned_after_struct_construction`
  and
  `driver::tests::native_backend_dispatches_closure_after_nested_struct_field_replacement`.
- The isolated ordinary VJBlog entry test also passes against the current
  paginated category response, health route, CORS behavior, preflight, and rate
  limit contract. Its stale category-body expectation was updated to the
  response currently produced by the product route; the runtime started and
  served the requests successfully.
- These are correctness regressions within the accepted V1 service/runtime
  scope, not new ledger rows or points. They establish only the exercised
  closure-summary and product-entry shapes, not blanket Rust/C++ parity,
  service parity, or performance.

#### Follow-up: Rust Cranelift closure-capture roots across repeated VJBlog requests

- A fresh ARM64 VJBlog process previously failed on request 948
  (`/api/metadata`) with HTTP 500 and no `X-Content-Type-Options: nosniff`.
  The native-value-store trace identified a closure handle that had been
  extracted from a captured closure but was absent from the collector's live
  root set when a later capture helper ran. Closure-capture helper results are
  temporary native SSA values, so ordinary CFG liveness did not publish them
  as roots.
- Rust Cranelift now appends each extracted capture to the current linked
  safepoint root set until the enclosing CFG call finishes. Root-buffer
  capacity includes the maximum capture count among the call's analyzed
  targets, covering direct synchronous, direct asynchronous, and dynamic
  multi-target calls. The safepoint count is cleared after the instruction,
  including calls whose ordinary live-root set was empty. Decode validation
  and collection policy are unchanged.
- The independent ARM64 retest passed all 2,048 sequential warm-up responses
  against the frozen status, header, and body contracts: `/health` 683,
  `/api/posts` 683, and `/api/metadata` 682. Each API response carried one
  `nosniff` header. The service exited cleanly, and its fixture database SHA-256
  remained
  `3783e98c923a23ece01e924418c956eaec1c580ed6eaa1883c4a0c9b4e1ac218` before
  and after the run. No timing or performance result was collected.
- The acquisition plan, exact producer command, isolated inputs, receipt, and
  service logs are in
  `evidence/runtime-backend-validation/rust-cranelift-vjblog-repeated-response-headers-arm64-20261126-r8/`.
  This is a correctness repair retest within existing service/runtime scope; it
  has no separate canonical ledger row and does not change the frozen 26-module
  denominator. This subcase is recorded only as supporting evidence; progress
  is computed from the single frozen acceptance-module register.

### V3-05 diagnostic follow-up (R99)

R99 tested whether avoiding repeated content hashing for checked-CFG string
literals improves ARM64 Rust Cranelift public-read CPU. The generated code
identified each literal site by its stable function and CFG value identity; the
execution owner cached and pinned the interned handle separately from dynamic
safepoint roots. Three isolated correctness modules passed, including a sweep
between repeated site lookups.

The frozen five-pair service screen did not meet the CPU keep line: candidate /
control CPU per response was 0.9977 (paired 95% interval 0.9886–1.0517), versus
the required median <= 0.95 and interval upper < 1.00. Throughput median was
0.9691; startup, p95, and RSS medians remained within their frozen regression
limits. The candidate was rejected and its implementation was restored. The
acquisition, response replay, producer identities, and failure-to-improve result
remain retained under
`evidence/runtime-backend-validation/vjblog-rust-native-literal-site-cache-arm64-20261127-r99/`.

This narrows the Rust/C++ performance gap investigation: literal-text hashing
inside the helper is not a material standalone cause on this workload. The
earlier profile's large Rust helper share and this null result are consistent
with helper-transition volume mattering more than this helper's content hash,
but do not yet quantify the transition cost causally. Further work should
isolate repeated generated-code/runtime-helper boundary overhead or its
operation fusion while retaining safepoint ownership. R99 is diagnostic only;
V3-05 remains 0/1 and the sole ledger remains **28/29 (96.55%)**. See [R99
result](evidence/runtime-backend-validation/vjblog-rust-native-literal-site-cache-arm64-20261127-r99/result.md).

### V3-05 diagnostic follow-up (R100)

R100 kept R99's checked-CFG literal-site cache, then tested whether its pinned
handle fast path could bypass the generic native-helper safepoint wrapper. Three
isolated ARM64 correctness modules passed, including a sweep between repeated
site lookups. Cache misses retained UTF-8 validation, the generic root/safepoint
path, and owner publication; only a previously pinned literal site took the
fast return.

The frozen five-pair ARM64 public-read screen did not meet the CPU keep line:
CPU per response was 1.0193 candidate/control (paired 95% interval
0.9915–1.0442), versus the required median <= 0.95 and interval upper < 1.00.
Median peak RSS was 1.0163 and throughput 0.9626. The candidate was rejected and
its implementation restored. Full response replay, producer identities, and
paired measurements remain under
`evidence/runtime-backend-validation/vjblog-rust-native-literal-fast-return-arm64-20261127-r100/`.

R99 and R100 rule out content hashing and per-literal safepoint-wrapper work as
standalone CPU causes on this workload. R97's async-resume attribution for
`handlePosts` and `healthResponse` is the next diagnostic lead, not yet a causal
finding. R100 changes no denominator; V3-05 remains 0/1 and the sole ledger
remains **28/29 (96.55%)**. See [R100 result](evidence/runtime-backend-validation/vjblog-rust-native-literal-fast-return-arm64-20261127-r100/result.md).

### V3-05 diagnostic follow-up (R101)

R101 tested whether the native host adapter's per-call
`collect::<Vec<RuntimeValue>>()` heap buffer was a measurable part of the
Cranelift/Rust helper cost. The candidate used `SmallVec<[RuntimeValue; 4]>` so
calls with up to four decoded arguments stay inline and larger calls retain the
same heap spill. It changed no decoding, host-call, result-encoding, or ownership
semantics. Separate ARM64 tests passed for a one-argument host call and a
five-argument call through the spill path.

The frozen five-pair ARM64 public-read screen showed no CPU improvement:
CPU/response candidate/control median was 1.0001 (paired 95% interval
0.9454–1.0091), versus the required median <= 0.95 and interval upper < 1.00.
Throughput median was 0.9876. The candidate was rejected and its implementation
was restored. Full response replay, producer identities, and paired measurements
remain under
`evidence/runtime-backend-validation/vjblog-rust-native-host-args-smallvec-arm64-20261127-r101/`.

This rules out per-call decoded-argument buffer allocation as a standalone
performance cause on this workload. The evidence still prioritizes runtime
helper work over generated-code instruction cost, but does not identify one
causal helper. Further diagnosis should pivot to the dominant native-value and
safepoint paths measured by R96/R97 instead of continuing allocator-local
micro-optimizations. R101 changes no denominator; V3-05 remains 0/1 and the sole
ledger remains **28/29 (96.55%)**. See [R101
result](evidence/runtime-backend-validation/vjblog-rust-native-host-args-smallvec-arm64-20261127-r101/result.md).

### V3-05 diagnostic follow-up (R102)

R102 tested one measured Rust/C++ capacity mismatch in the SQLite service path:
Rust's on-disk pool allowed 32 connections while C++ uses eight database
workers/connections. R96 had sampled 16 active SQLx workers under the Rust
configuration. The isolated candidate changed only
`DEFAULT_SQLITE_MAX_CONNECTIONS` from 32 to 8; the control was the retained R95
Rust producer. Both ran the same ARM64 public-read workload in five alternating
pairs, with 4,096 warmup and 4,096 measured requests per process.

The candidate passed the frozen causal screen. Candidate/control CPU per
validated response was 0.8394 (paired 95% interval 0.8222–0.8455), a 16.06%
median reduction. Throughput was 1.0342 (1.0235–1.0999); startup 1.0104
(1.0014–1.0135); p95 latency 0.9978 (0.9158–1.0293); peak RSS 0.9905
(0.9809–1.0069). All ten isolated processes replayed every response body and
header, preserved database state, and shut down cleanly. The single-variable
change is retained in `engine/src/database_runtime.rs`.

This identifies pool overprovisioning as a causal cost in the Rust public-read
workload and addresses the leading measured host/runtime-helper boundary. It
does not establish Rust/C++ parity: R102 is diagnostic only, V3-05 remains 0/1,
and the sole ledger remains **28/29 (96.55%)**. See the [R102 result](evidence/runtime-backend-validation/vjblog-rust-sqlite-pool-capacity-arm64-20261127-r102/result.md)
and [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-sqlite-pool-capacity-arm64-20261127-r102/acquisition-plan.md).

### V3-05 diagnostic follow-up (R103)

R103 attributed the post-R102 Rust Cranelift public-read CPU profile. All
65,536 measured response bodies and headers passed replay, response equivalence
passed, database state was unchanged, and shutdown was graceful. Of 4.948 s of
exclusive sampled CPU weight, Rust engine accounted for 51.43%, SQLite/SQLx
23.91%, host async runtime 23.02%, generated Cranelift PCs 1.62%, and unresolved
PCs 0.02%. The 1.62% exclusive generated-PC share distinguishes direct JIT
instruction cost from R70's inclusive generated-entry timer, which contains
nested runtime-helper work.

R103 does not identify a single dominant helper. It supports investigating the
Rust checked-CFG helper-call boundary against C++'s admitted non-allocating
operation batches, but does not establish a causal performance change. R103
changes no denominator; V3-05 remains 0/1 and the sole ledger remains **28/29
(96.55%)**. See the [R103 result](evidence/runtime-backend-validation/vjblog-rust-native-current-sqlite-profile-arm64-20261127-r103/result.md)
and [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-native-current-sqlite-profile-arm64-20261127-r103/acquisition-plan.md).

### V3-05 diagnostic follow-up (R104)

R104 compared aggregate-cloning control and borrowed-read candidate binaries
built from one frozen ARM64 source snapshot. Five alternating-order pairs
completed, with all 10 isolated service processes passing response replay,
database-state, and graceful-shutdown checks. Candidate/control CPU per
response was 0.9873 [0.9806, 1.0094], a 1.27% lower median that crosses parity
and misses the frozen 5% improvement requirement. Throughput was 0.9978
[0.9469, 1.0078]; startup, p95, and peak-RSS medians remained inside their
limits. Full aggregate cloning is not the principal measured Cranelift gap on
this workload; the candidate is rejected as a material optimization and its
control behavior is restored. R104 adds no point or denominator: V3-05 remains
0/1 and the only ledger remains **28/29 (96.55%)**. Continue diagnosis at the
Rust runtime-helper call boundary compared with C++ synchronous operation
batches. See the [R104 result](evidence/runtime-backend-validation/vjblog-rust-native-aggregate-read-borrows-arm64-20261127-r104/result.md)
and [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-native-aggregate-read-borrows-arm64-20261127-r104/acquisition-plan.md).


### V3-05 current-producer re-acquisition (R105)

R105 rebuilt the Rust interpreter from the current worktree and used the R104
Cranelift control producer whose source manifest matches the current worktree.
The frozen V3-04 C++ reference and workload remained unchanged. All 30 isolated
processes passed 4,096-request warm-up and measured response replay, equivalence,
unchanged database state, and graceful shutdown. The ten-triplet ARM64 result
shows interpreter throughput 1.3890 [1.3539, 1.4035], startup 0.9416
[0.9346, 0.9554], p95 0.7878 [0.7673, 0.8143], CPU/response 1.6574
[1.6467, 1.6629], and peak RSS 0.4127 [0.4118, 0.4172] relative to C++.
Cranelift throughput is 1.1510 [1.1436, 1.1652], startup 17.6176
[17.2250, 17.7953], p95 0.9347 [0.9127, 0.9796], CPU/response 1.7461
[1.7369, 1.7621], and peak RSS 0.8082 [0.8052, 0.8110]. The intervals show
that CPU/response still fails for both Rust backends and startup still fails
for Cranelift; all other bounds pass. V3-05 therefore remains 0/1, and the
sole register remains **28/29 (96.55%)**. R105 supersedes R66 for current
producer comparison but does not identify a single causal helper. The
preflight identity failure is retained separately; it launched no application
process. See [R105 result](evidence/runtime-backend-validation/vjblog-rust-cpp-current-producers-arm64-20261127-r105/result.md)
and [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-cpp-current-producers-arm64-20261127-r105/acquisition-plan.md).

### V3-05 diagnostic follow-up (R106)

R106 retained five of six planned ARM64 CPU-owner profiles; the first Rust
profile failed before sampling because its module-owned sample directory was
missing. The two complete Rust/C++ profile pairs passed response replay,
database-state and shutdown checks, with 3,677–6,758 samples and 61.4–75.4%
request-phase coverage. Rust Cranelift samples consistently place 50.5–52.9%
in Rust engine helpers, 23.7–24.8% in SQLite/SQLx, and 22.0–23.2% in the host
async runtime. The corresponding C++ samples place 35.6–37.6% in generated
component code and 20.3–20.8% in the C++ engine, with 14.4–15.2% unresolved.
Within Rust native task-step stacks, `native_host_call_thunk` is 5.16–5.37% of
sampled process CPU; string interning is 4.35–4.57%, and native-value sweeping
is 3.61–3.83%. R107 and R110 subsequently show that string interning and the
slot-mark sweep are not material parity causes. The stable evidence points to
the Rust checked-CFG/task activation and helper boundary relative to C++ fused
async frame execution; it does not yet prove one causal change. No R106
aggregate is claimed because one profile failed. See the [R106 result](evidence/runtime-backend-validation/vjblog-rust-cpp-current-cpu-owner-profile-arm64-20261127-r106/result.md)
and [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-cpp-current-cpu-owner-profile-arm64-20261127-r106/acquisition-plan.md).
An inclusive stack-membership drilldown of the two complete Rust traces places
`advance_native_task_with_owner` at 40.97–41.99% of running CPU and
`execute_task_step` at 39.88–41.16%, while activation-root enumeration is only
0.47–0.52%; root-vector scanning is not a material candidate. This narrows the
next causal investigation to task-step execution and its runtime/helper
transitions, not root collection.

### V3-05 diagnostic follow-up (R107)

R107 tested the profiled dynamic-string interning mismatch using ten isolated ARM64 triplets of frozen C++, R105 Rust Cranelift control, and the direct-insertion candidate. All 30 processes passed response replay, unchanged-database, and graceful-shutdown checks. Candidate/control CPU per response was 0.9920 [0.9676, 1.0084], so a CPU reduction is not demonstrated; Rust/C++ CPU remained 1.7254 [1.7074, 1.7493]. This is not the dominant performance cause. Throughput and p95 improved, while peak RSS rose 2.8%. R107 adds no score: V3-05 remains 0/1 and the sole ledger remains 28/29 (96.55%). R108 replaced the outer per-command Tokio task with a panic-isolated future in the same service loop. Five isolated ARM64 pairs passed all response, database-state, and shutdown checks. CPU/response was 0.9854 [0.9839, 1.0203] candidate/control, a 1.46% lower median whose interval crosses 1 and misses the frozen 5% materiality rule; the outer task wrapper is not the main CPU cause and its production change was restored. V3-05 remains 0/1 and the ledger remains 28/29 (96.55%). Continue at the inner SQLite path: SQLx handle locking through `Handle::block_on` inside `spawn_blocking` versus the C++ bounded direct worker queue. See [R107 result](evidence/runtime-backend-validation/vjblog-rust-cpp-string-concat-direct-insert-arm64-20261127-r107/result.md), [R108 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-service-futures-arm64-20261127-r108/result.md), and [R108 frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-cranelift-service-futures-arm64-20261127-r108/acquisition-plan.md).


### V3-05 diagnostic follow-up (R109)

R109 compared the raw SQLite stepping query path with SQLx `query().fetch_all()`
through the existing blocking worker boundary. All ten isolated ARM64 processes
passed response replay/equivalence, database-state and shutdown checks. The
candidate regressed throughput to 0.4675 [0.4583, 0.4795], p95 to 2.5798
[2.5611, 2.6288], and CPU per response to 6.0577 [5.7213, 6.1846] times
control; startup and peak RSS stayed within their non-regression bounds. The
candidate is rejected and the pre-candidate query path is restored. This rules
out the SQLx worker conversion as a performance fix but does not identify why it
is slower. It is not a Rust/C++ parity comparison and adds no module point:
V3-05 remains 0/1 and the sole ledger remains **28/29 (96.55%)**. See [R109
result](evidence/runtime-backend-validation/vjblog-rust-cpp-sqlx-worker-query-arm64-20261127-r109/result.md)
and [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-cpp-sqlx-worker-query-arm64-20261127-r109/acquisition-plan.md).

### V3-05 diagnostic follow-up (R110)

R110 replaced the per-sweep Rust root `HashSet` with prevalidated per-slot marks,
targeting `NativeValueStore::sweep_unrooted`'s 3.60% exclusive CPU attribution
in R103. Its isolated invalid-root/mark-atomicity regression passed, and all ten
ARM64 service processes passed response replay/equivalence, unchanged-database,
and graceful-shutdown checks. Candidate/control CPU per response was 0.9964
[0.9891, 1.1076], a 0.36% median reduction that does not meet the 5% materiality
rule. The candidate was restored; slot marking is not a material cause of the
remaining gap. The runner applied stricter confidence-interval no-regression
checks than the frozen plan's median wording; that discrepancy does not affect
the CPU-rule rejection. R110 adds no point: V3-05 remains 0/1 and the sole ledger
remains **28/29 (96.55%)**. See [R110 result](evidence/runtime-backend-validation/vjblog-rust-native-slot-mark-sweep-arm64-20261127-r110/result.md)
and [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-native-slot-mark-sweep-arm64-20261127-r110/acquisition-plan.md).

### V3-05 diagnostic follow-up (R111)

R111 tested fusing a parked Cranelift async child's continuation with its
waiting parent on native ARM64. All three isolated pairs passed response replay,
unchanged-database, and graceful-shutdown checks. Candidate/control CPU per
response was 0.9964 [0.9834, 1.0038], only a 0.36% median reduction; its interval
crosses 1 and it misses the frozen 5% causal screen. Throughput was 1.0260
[0.9628, 1.0360], startup 1.0052 [1.0041, 1.0074], p95 0.9740 [0.9554, 1.0307],
and peak RSS 1.0018 [0.9843, 1.0161], all within their median regression caps.
Reject parked-parent wakeup fusion as a material optimization for this workload.
R106/R72 evidence instead directs diagnosis inside repeated generated Cranelift
entry execution and its checked-CFG operation path. R111 adds no point or
denominator: V3-05 remains 0/1 and the sole ledger remains 28/29 (96.55%). See
[R111 result](evidence/runtime-backend-validation/vjblog-rust-native-fused-continuations-arm64-20261127-r111/result.md)
and its [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-native-fused-continuations-arm64-20261127-r111/acquisition-plan.md).

### V3-05 diagnostic follow-up (R112)

R112 paired two isolated ARM64 Rust-interpreter/C++ trace runs on the same
65,536-response VJBlog workload. All four accepted modules passed response,
database-state, and shutdown checks, with full phase coverage. Diagnostic
process CPU/response ratios were 1.466x and 1.413x Rust/C++; R105 remains the
formal ten-pair acceptance result (1.6574x interpreter and 1.7461x Cranelift).
The new thread partition shows Rust consistently assigning 22.7–23.0% of
sampled CPU to `vj-host-services`, 23.3–23.4% to Tokio blocking workers, and
12.7–13.4% to SQLx SQLite workers; C++ assigns 17.9–18.4% to its worker pool
and 81.6–82.1% to the main thread. The Rust SQLite path executes
`spawn_blocking` → `Handle::block_on(connection.lock_handle())` → synchronous
cached-statement stepping, while SQLx connection workers coordinate the
connection; C++ uses one native worker queue for the SQLite operation. This
locates a multi-layer Rust task/service/SQLite scheduling boundary, but does
not quantify its causal share of the full performance gap. R106 Cranelift
traces show the same extra Tokio/SQLx worker topology. The prominent
`intern_native_string` hash samples are not the root: R107's causal screen
showed no material CPU gain. R108, R109, and R111 have likewise rejected the
outer command task, high-level SQLx `fetch_all`, and one parked-continuation
fusion as material fixes. R112 adds no point: V3-05 remains 0/1 and the sole
ledger remains 28/29 (96.55%). The next causal screen must isolate one inner
checked-CFG/task or SQLite scheduling boundary while holding the workload and
all other producers fixed. See the [R112 trace result](evidence/runtime-backend-validation/vjblog-rust-cpp-interpreter-owner-profile-arm64-20261127-r112/result.md)
and its [frozen acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cpp-interpreter-owner-profile-arm64-20261127-r112/acquisition-plan.md).

### V3-05 diagnostic follow-up (R113)

R113 fixed the Rust interpreter's nominal-record access path at its checked-CFG
boundary. Typed HIR already carries declaration-order field indices, but the
interpreter retained struct-literal order and repeatedly searched fields by
name for reads and writes. It now normalizes constructed fields by the checked
index and uses that index for `StructField`, `StructSet`, and `StructReplace`,
while preserving initializer evaluation order and checking index/name
consistency. The isolated native ARM64 checked-CFG module passed reversed-order
construction, reads, direct update, and nested replacement. C++ already passes
record indices at the checked aggregate boundary; no C++ change was indicated.
This correctness result does not establish a material service-performance gain
and does not exercise the Cranelift helper path. R113 adds no point or
denominator: V3-05 remains 0/1 and the sole ledger remains **28/29 (96.55%)**.
See the [R113 result](evidence/runtime-backend-validation/vjblog-rust-interpreter-struct-field-index-arm64-20261127-r113/result.md)
and [frozen contract](evidence/runtime-backend-validation/vjblog-rust-interpreter-struct-field-index-arm64-20261127-r113/acquisition-plan.md).

### V3-05 diagnostic follow-up (R114)

R114 drilled the R106 Cranelift `kevent` samples to their caller stacks.
`mio::Waker::wake` contributes 44.5–44.8% of `kevent` weight; callers include
SQLx worker commands, database submission, blocking-query completion, and HTTP
response oneshot completion. A single-variable ARM64 screen switched only the
host-service Tokio runtime from current-thread to multi-thread with one worker.
All five paired processes passed response replay/equivalence, unchanged DB
state, and graceful shutdown, but CPU/response regressed to 1.0867 of control
(95% CI 1.0838–1.1120); throughput, startup, and p95 were unchanged. The
candidate was rejected and current-thread runtime restored. This rules out
runtime type selection as a fix and directs the next causal change to the
cross-thread database/completion handoffs themselves. R114 adds no point or
denominator: V3-05 remains 0/1 and the sole ledger remains **28/29 (96.55%)**.
See the [R114 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-host-runtime-wake-arm64-20261127-r114/result.md)
and its [frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-host-runtime-wake-arm64-20261127-r114/acquisition-plan.md).

### V3-05 diagnostic follow-up (R115)

R115 isolated the query-side blocking-pool handoff seen in the R106/R112 trace.
The existing query path entered `spawn_blocking`, then synchronously drove
`SqliteConnection::lock_handle()` with `Handle::block_on`, before executing the
same cached raw SQLite query. A candidate that acquired the handle asynchronously
and ran that unchanged query on the host-service runtime passed response,
database-state, shutdown, and targeted query-cancellation/reuse checks in five
isolated ARM64 pairs. It reduced CPU/response by 16.70% (median ratio 0.8330,
95% interval 0.7942–0.8391) and RSS by 4.17% (0.9583, 0.9352–0.9653). However,
p95 was 1.0058 (0.9688–1.0712), failing the frozen 1.05 upper bound. The change
was reverted. This establishes a material local cost and a scheduler-tail
tradeoff, not the complete Rust/C++ root cause or parity. R115 adds no point or
denominator: V3-05 remains 0/1 and the sole ledger remains **28/29 (96.55%)**.
The next causal screen should isolate the service-scheduler capacity needed by
the inline query candidate; do not combine this result with R114's separate
runtime-only candidate. See the [R115 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-inline-sqlite-query-arm64-20261127-r115/result.md)
and its [frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-inline-sqlite-query-arm64-20261127-r115/acquisition-plan.md).

### V3-05 diagnostic follow-up (R116)

R116 held R115's inline SQLite query constant and increased the service runtime
from one to two Tokio workers. All five isolated ARM64 pairs passed response,
database-state, shutdown, and producer checks. CPU/response worsened by 29.57%
(median 1.2957, 95% interval 1.2714–1.5484); p95 was 1.0471
(0.9988–1.3624), throughput 0.9877 (0.8348–1.0103), startup 0.9923
(0.9867–1.0701), and RSS 1.0115 (0.9851–1.0597). The candidate was rejected.
Together with R114, this rules out runtime worker count/type as a standalone
fix. R115's CPU reduction is real for its query boundary but placing SQLite
work inline blocks the service reactor; the next implementation must keep that
work off the reactor while eliminating the redundant worker handoff. R116 adds
no point or denominator: V3-05 remains 0/1 and the sole ledger remains
**28/29 (96.55%)**. See the [R116 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-inline-sqlite-two-worker-arm64-20261127-r116/result.md)
and [frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-inline-sqlite-two-worker-arm64-20261127-r116/acquisition-plan.md).

### V3-05 diagnostic follow-up (R117)

R117 kept the R115 async-handle/direct-query implementation and ran its
synchronous SQLite section inside Tokio `block_in_place` on a one-worker
multi-thread service runtime. The isolated cancellation/reuse test passed and
all five ARM64 service pairs passed response replay, database-state, shutdown,
and producer checks. Performance failed: CPU/response worsened 34.01% (median
1.3401, 95% interval 1.2034–1.4604), throughput was 0.9667 (0.7415–1.2156),
p95 1.0829 (0.6004–1.8847), startup 1.0090 (0.9724–1.0312), and RSS 0.9939
(0.9806–1.0187). The candidate was rejected and no production change retained.
R114, R116, and R117 together rule out Tokio runtime flavor, worker count, and
`block_in_place` as a standalone repair. R115 still proves a local CPU cost in
the current `spawn_blocking`/`Handle::block_on(lock_handle())` query path, but
the direct query must move off the service scheduler without restoring the
redundant handoff. Investigate an owned bounded SQLite execution owner against
the existing SQLx worker composition, including cancellation, statement
caching, transaction, and retirement semantics. R117 adds no point or
denominator: V3-05 remains 0/1 and the sole ledger remains **28/29 (96.55%)**.
See the [R117 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-block-in-place-arm64-20261127-r117/result.md)
and [frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-block-in-place-arm64-20261127-r117/acquisition-plan.md).

### V3-05 diagnostic follow-up (R118)

R118 implemented a bounded synchronous command on SQLx's existing SQLite
connection worker and routed the cached public-read query through that owner,
removing the additional Tokio blocking worker and raw-handle ownership transfer.
All 33 isolated `database_runtime` tests passed, including cancellation and
connection reuse, authorizer/cache reuse, query validation, and retirement.
Five isolated ARM64 Cranelift pairs against frozen R105 all passed response,
database-state, shutdown, and producer checks. CPU/response fell 11.11%
(median candidate/control ratio 0.8889, 95% interval 0.8776–0.8914). Startup
was 1.0038 (1.0009–1.0079), p95 1.0074 (0.9412–1.0098), throughput 0.9845
(0.9799–1.0375), and peak RSS 1.0153 (0.9930–1.0616). The causal CPU rule
passed; the non-regression rule failed only peak RSS because its upper interval
exceeded the frozen 1.05 bound. R118 therefore confirms the extra
Tokio-blocking/SQLx handle-transfer topology as a material request-CPU cause,
but this candidate is rejected and no production source change is retained.
This does not establish the sole Rust/C++ performance cause or close V3-05.
An offline decomposition of the retained per-process RSS records shows that
the upper confidence endpoint is dominated by pair 04's readiness baseline:
the candidate was already at 202,506,240 bytes at readiness versus 190,054,400
for its control, before measured query load. From readiness to peak, that
candidate added 3,162,112 bytes; its paired control added 3,686,400 bytes.
Across all five pairs, candidate peak-minus-readiness growth stayed between
3,162,112 and 3,915,776 bytes, comparable to the controls' 3,375,104–3,686,400
bytes. The candidate/control peak median remains 1.0153, while pair 04 is
1.0616. This localizes the observed RSS outlier to pre-load process footprint,
not query-phase growth, but the archived records do not identify why that one
candidate process started higher. Keep the frozen RSS decision as failed; do
not attribute the outlier to the owner-command query or change the threshold.
R118 adds no point or denominator: V3-05 remains 0/1 and the sole ledger
remains **28/29 (96.55%)**. See the [R118 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-command-arm64-20261127-r118/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-command-arm64-20261127-r118/acquisition-plan.md),
and [isolated correctness receipt](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-command-arm64-20261127-r118/correctness-tests.json).

### V3-05 diagnostic follow-up (R119)

R119 removed two unused `String`/scope clones immediately shadowed by the
effective query clones in Rust `database_runtime::query_with_admission` and
compared frozen ARM64 Rust Cranelift control/candidate producers over five
isolated VJBlog public-read pairs. All ten processes passed response replay,
database-state, graceful-shutdown, and producer-identity checks. Candidate vs
control CPU/response was 0.9749 (95% paired bootstrap interval 0.9484–0.9997),
which does not meet the frozen 5% material improvement rule. Throughput was
1.0211 (1.0115–1.0566), startup 1.0117 (0.9278–1.0194), p95 0.9788
(0.9334–0.9880), and peak RSS 1.0092 (0.9620–1.0418); all non-regression
bounds passed. The dead clones are not a material root of the backend parity
gap. R119 adds no point or denominator: V3-05 remains 0/1 and the sole ledger
remains **28/29 (96.55%)**. See the [R119 result](evidence/runtime-backend-validation/vjblog-rust-sql-query-dead-clones-arm64-20261127-r119/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-sql-query-dead-clones-arm64-20261127-r119/acquisition-plan.md),
and [isolated correctness receipt](evidence/runtime-backend-validation/vjblog-rust-sql-query-dead-clones-arm64-20261127-r119/correctness-tests.json).

### V3-05 diagnostic follow-up (R120)

R120 routed the cached public-read query through SQLx's existing SQLite
connection worker and passed all 33 isolated `database_runtime` tests. Five
isolated ARM64 pairs against frozen R119 passed response, database-state,
shutdown, and producer checks. CPU per response fell 11.36% (median candidate/
control ratio 0.8864, 95% interval 0.8723–0.9608), meeting the frozen material
CPU rule. Throughput was 0.9830 (0.9356–0.9943), failing its 0.95 lower bound;
p95 was 1.0015 (0.9872–1.0615), failing its 1.05 upper bound. Startup was 0.9983
(0.9977–1.0034) and peak RSS 0.9864 (0.9678–1.0081), both within their frozen
bounds. R120 is rejected and its production source changes were restored to the
R119 control snapshots. The aggregate benchmark does not distinguish owner-queue
wait, SQLite execution, or async scheduling as the p95 cause; R121 captures
isolated ARM64 traces of the same frozen producers to attribute those nodes.
R120 adds no point or denominator: V3-05 remains 0/1 and the sole ledger remains
**28/29 (96.55%)**. See the [R120 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-command-r120-arm64-20261127/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-command-r120-arm64-20261127/acquisition-plan.md),
and [raw acquisition](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-command-r120-arm64-20261127/acquisition/measurement-01/summary.json).

### V3-05 trace follow-up (R121)

R121 traced three isolated R119/R120 ARM64 pairs. Every process validated
65,536 response bodies and headers and shut down normally; captures contained
5,350–6,525 in-phase Running samples and 63.47–72.18% request-phase coverage.
The traces repeatedly show SQLite `stat → unixAccess → pager/transaction
begin → sqlite3_step → SQLx CachedSqliteStatement::step`, plus Mio/Tokio
poll/wake and SQLx oneshot completion stacks. Median exclusive CPU shares move
from R119 to R120 as follows: Rust engine 51.20%→57.92%, SQLite/SQLx
24.66%→22.34%, host async 22.77%→18.10%, generated-code PC 1.57%→1.82%;
inclusive `execute_task_step` membership is 40.14%→46.80%. These are sampled
CPU compositions, not per-response costs. R120's independent benchmark reduced
CPU/response 11.36% but failed throughput and p95 acceptance, so R121 does not
prove the tail-latency cause. Combined with R106-R2, evidence still points to
the Rust checked-CFG task/runtime and async/SQLite boundary versus C++ generated
component execution, rather than one helper or application route. The next
root-cause step must measure scheduler runnable/wake delay and directly compare
the per-step/helper boundary; do not make a production change from this trace.
R121 adds no point or denominator: V3-05 remains 0/1 and the sole ledger
remains **28/29 (96.55%)**. See the [R121 trace result](evidence/runtime-backend-validation/vjblog-rust-sqlite-owner-queue-trace-arm64-20261127-r121/result.md)
and its [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-sqlite-owner-queue-trace-arm64-20261127-r121/acquisition-plan.md).

### V3-05 scheduler-state diagnostic (R122, partial)

One isolated R119 System Trace completed and validated 65,536 response bodies
and headers with normal shutdown. Its 3.303565-second trace overlaps 61.46% of
the measured request phase. During the 2.928-second overlap, `Main Thread` was
Running 2.891 seconds (98.74%); `vj-host-services` was Running 1.562 seconds
(53.34%), Runnable 0.276 seconds (9.43%), and Blocked 0.587 seconds (20.04%).
Each SQLx worker was Running about 0.130 seconds (4.45%) and Blocked about
2.657 seconds (90.75%). These per-thread intervals overlap and are not
additive. This single sample does not establish request-correlated delay or
rule out per-request SQLite lock/queue latency; no R120 state trace was
collected.

Together, R106-R2 and R121 identify the dominant measured mismatch at the
Rust checked-CFG/native-runtime boundary: Rust Cranelift profiles spend
51.0–51.7% of Running CPU in the Rust engine and only 1.5–1.7% in generated
code, while C++ profiles spend 20.3–21.5% in the C++ engine and 35.4–36.5% in
generated component code. The Rust cost is distributed across native host-call
dispatch, string interning, value sweeping, and other helpers; no single
function accounts for the gap. R122 further shows that the SQLite worker
threads are not continuously CPU-bound in its R119 capture. A concrete Rust
versus C++ mismatch worth a causal test is repeated native string-literal
materialization and content hashing in Rust versus the owner-rooted,
literal-site `ComponentLiteralPool` in C++. No production change is accepted
until an isolated same-CFG intervention demonstrates a material gain without
correctness, p95, throughput, or memory regression.

The R122 collector enforced its 64 MiB module limit only after recording; its
first raw trace reached 1,200,179,962 bytes (17.88 times the limit). The
acquisition stopped after this R119 module; the derived 597,854,110-byte
thread-state XML was removed after its hash and compact summary were recorded.
R122 is partial diagnostic evidence only. It adds no point or denominator:
V3-05 remains 0/1 and the sole ledger remains **28/29 (96.55%)**. See the
[R122 result](evidence/runtime-backend-validation/vjblog-rust-sqlite-owner-queue-system-trace-arm64-20261127-r122/result.md)
and [acquisition amendment](evidence/runtime-backend-validation/vjblog-rust-sqlite-owner-queue-system-trace-arm64-20261127-r122/acquisition-amendment-01.md).

### V3-05 trace follow-up (R106-R2)

The corrected R106-R2 ARM64 acquisition contains three valid isolated profiles
per backend. Each of the six processes validated 65,536 responses, preserved
database state, and shut down cleanly; the Rust profiles contain 6,605–6,643
in-phase samples and the C++ profiles 4,478–4,595. Rust's exclusive owner
partitions place 51.0–51.7% in the Rust engine, 23.0–23.9% in SQLite/SQLx, and
23.3–24.0% in the host async runtime; generated-code PCs account for 1.5–1.7%.
C++ generated-code PCs account for 35.4–36.5%, the C++ engine 20.3–21.5%, and
SQLite/SQLx 10.2–10.6%. Rust `execute_task_step` inclusive stacks occupy
40.4–40.8% of sampled process CPU; no individual Rust helper exceeds 5.8%.
This identifies the Rust task-step/checked-CFG runtime boundary and SQLx/SQLite
path as the main measured owner mismatches, not one standalone callback,
function, or GC root scan. The C++ counterpart admits async children as fused
frames under the existing frame owner. This is trace attribution, not a causal
proof of frame-fusion savings. R118's 11.11% SQL-path CPU reduction failed the
RSS limit and R119's 2.51% reduction missed its 5% materiality line; neither
alone closes the R105 1.7461 Cranelift/C++ CPU-per-response ratio. The trace
adds no point: V3-05 remains 0/1 and the sole ledger remains 28/29 (96.55%).
See the [R106-R2 trace result](evidence/runtime-backend-validation/vjblog-rust-cpp-current-cpu-owner-profile-arm64-20261127-r106-r2/result.md)
and [frozen/amended capture plan](evidence/runtime-backend-validation/vjblog-rust-cpp-current-cpu-owner-profile-arm64-20261127-r106-r2/acquisition-plan.md).

### V3-05 safepoint due-check causal follow-up (R123)

R123 compared the repeated native-helper collection checks with one frozen due
decision per helper on native ARM64. All five isolated pairs passed 4,096
response replays per process, database-state preservation, and graceful
shutdown. CPU/response was 0.9944 candidate/control (95% paired interval
0.8266–1.0304), so the change missed the frozen 5% material-improvement line
and the interval crossed parity. Throughput, startup, p95, and peak-RSS medians
remained within their frozen non-regression bounds. This rejects duplicated
safepoint due predicates as a standalone material cause of the service CPU
gap; the candidate was removed. R123 adds no point or denominator: V3-05
remains 0/1 and the sole ledger remains **28/29 (96.55%)**. See the [R123
result](evidence/runtime-backend-validation/vjblog-rust-native-safepoint-due-check-causal-arm64-20261127-r123/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-native-safepoint-due-check-causal-arm64-20261127-r123/acquisition-plan.md),
and [five-pair summary](evidence/runtime-backend-validation/vjblog-rust-native-safepoint-due-check-causal-arm64-20261127-r123/acquisition/measurement-01/summary.json).

### V3-05 caller/helper attribution follow-up (R124)

The isolated native ARM64 public-read diagnostic replayed 8,192 measured
responses with matching bodies and headers, unchanged database state, and
graceful shutdown. At the retained 10,000-completion snapshot, Rust Cranelift
recorded 96,708 native task steps. `applyApiPolicies`, `handle`, `handlePosts`,
`healthResponse`, and `dispatch` account for 26.88%, 23.09%, 20.77%, 11.02%, and
10.12% respectively of native task-step elapsed time. Counters expose repeated
helper work, including 400,192 native string-literal intern calls in
`applyApiPolicies`, 220,104 nominal struct-field reads in that function, and
93,296 native array appends in `handlePosts`. Host intrinsic bodies account for
82.7 ms and native-value sweeps for 62.3 ms within the 1.186 s task-step timer;
these timings are nested. Helper elapsed time is sampled once per 64 calls and
is not an exact cost partition.

The literal path is already excluded as a material standalone cause by R99's
site-cache screen (CPU/response 0.9977 [0.9886, 1.0517]) and R100's pinned-handle
fast-return screen (1.0193 [0.9915, 1.0442]); R82 also rejected reachable
literal pre-interning. R124 counted 2,983,494 native helper calls at its
10,000-completion snapshot. Every-64th-call samples produce a rough weighted
estimate of 386.8 ms, but deterministic sampling and overlap with task-step
timers prevent treating this as an exact CPU partition. Source inspection
narrows the remaining root hypothesis to the aggregate operation boundary:
Rust materializes nominal structures and generic arrays in `NativeValueStore`
and invokes an extern helper per checked aggregate operation, while C++ keeps
records in typed frame words and exposes an admitted `synchronous_batch` path
for contiguous nonallocating operations. Reaggregation of the retained per-helper
samples shows the cost is distributed: native literal interning is estimated at
69.2 ms, nominal struct-field reads at 67.2 ms, nominal struct construction at
58.2 ms, string concatenation at 40.7 ms, native value-array indexing at 34.7
ms, and array append at 26.9 ms. These are deterministic one-in-64 sample
extrapolations, not exclusive CPU savings. No single helper is a credible
standalone fix; the causal target must remove work across the operation boundary
while preserving generational-handle ownership and safepoint roots. This
identifies the next causal test, not yet the proven cause of the full service
gap. R124 adds no point or denominator; V3-05 remains 0/1 and the sole ledger
remains **28/29 (96.55%)**.
See the [R124 result](evidence/runtime-backend-validation/vjblog-rust-native-caller-helper-attribution-arm64-20261127-r124/result.md)
and [frozen contract](evidence/runtime-backend-validation/vjblog-rust-native-caller-helper-attribution-arm64-20261127-r124/acquisition-plan.md).

### V3-05 diagnostic follow-up (R126)

R126 used the existing R106-R2 ARM64 trace to isolate SipHash in Rust's native
string intern table as one falsifiable hot leaf. Five isolated ARM64 pairs
compared standard `RandomState` with AHash in that table; all ten processes
passed response replay, unchanged-database, and graceful-shutdown checks.
Candidate/control CPU per response was 1.0016 [0.9917, 1.0144], failing the
frozen requirement of median <=0.95 and interval upper <1.00. Throughput was
1.0468 [1.0049, 1.0591]; startup, p95, and peak-RSS medians met their
non-regression bounds. The hasher change was rejected and removed. The trace therefore does not support hashing as the service CPU root. Source comparison confirms the next boundary: Rust emits individual checked-CFG helper calls from Cranelift locals, while C++ batch execution consumes admitted nonallocating operation ranges over typed frame words. A Rust batch needs an explicit operand/result ABI; allocating array append must remain on its rooted helper path. R106-R2's broad
`execute_task_step` concentration and R124's checked-CFG aggregate/helper
boundary remain the next causal target; neither is yet a proven single cause.
R126 adds no point or denominator: V3-05 remains 0/1 and the sole ledger
remains **28/29 (96.55%)**. See the [R126 result]
(evidence/runtime-backend-validation/vjblog-rust-native-string-ahash-causal-arm64-20261127-r126/result.md).

### V3-05 scalar struct-field batch causal follow-up (R127)

R127 tested whether Rust Cranelift could amortize the native helper boundary
for up to 16 contiguous checked-CFG scalar `StructField` reads, allowing only
pure `LoadLocal` instructions between reads. The isolated interpreter/Cranelift
differential passed on one checked CFG, including `Int` and `Bool` fields. All
five ARM64 pairs validated 4,096 response bodies and headers per process,
preserved each database copy, and shut down gracefully. Candidate/control
CPU-per-response was 1.0138 (paired 95% interval 1.0043–1.0670); the candidate
was 1.38% slower at the median and failed the frozen 0.95 improvement line.
Throughput, startup, p95, and peak-RSS medians met their frozen non-regression
limits. The runtime change was removed. This rejects scalar struct-field helper
batching as a standalone service optimization; it does not reject the broader
checked-CFG/runtime-helper boundary hypothesis. R127 adds no point or
denominator: V3-05 remains 0/1 and the sole ledger remains 28/29 (96.55%).
The next trace-guided experiment must target an operation boundary whose
measured share is large enough to plausibly change service CPU, rather than
repeating this narrow scalar-field path. See the [R127 result]
(evidence/runtime-backend-validation/vjblog-rust-native-scalar-struct-field-batch-arm64-20261127-r127/result.md),
[frozen protocol](evidence/runtime-backend-validation/vjblog-rust-native-scalar-struct-field-batch-arm64-20261127-r127/acquisition-plan.md),
and [five-pair acquisition](evidence/runtime-backend-validation/vjblog-rust-native-scalar-struct-field-batch-arm64-20261127-r127/acquisition/measurement-01/summary.json).

### V3-05 nominal-struct insertion scratch-allocation follow-up (R128)

R128 tested the trace-visible `NativeValueStore::insert_nominal_struct`
allocation path: R124 counted 276,936 nominal-struct creations per 10,000
completions. The candidate removed each temporary `HashSet` by checking up to
64 prior field names with a bounded prefix scan, preserving duplicate rejection
and insertion order. Its isolated duplicate-rejection and interpreter/Cranelift
nominal-struct modules passed. All ten ARM64 measurement processes replayed
4,096 response bodies and headers, preserved their database copies, and shut
down cleanly. Candidate/control CPU-per-response was 1.0391 (paired 95% interval
0.9079–1.1289); the candidate was 3.91% slower at the median and did not
demonstrate improvement. The throughput and p95 intervals were wide because
pair three's control result deviated sharply; the frozen protocol disallows
replacing that pair or adding samples. The change was removed. This rejects
per-struct scratch allocation as a demonstrated standalone service CPU cause,
not the broader Rust checked-CFG aggregate representation/runtime boundary.
R128 adds no point or denominator: V3-05 remains 0/1 and the sole ledger
remains 28/29 (96.55%). See the [R128 result]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-insert-noalloc-validation-arm64-20261127-r128/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-native-struct-insert-noalloc-validation-arm64-20261127-r128/acquisition-plan.md),
and [five-pair acquisition](evidence/runtime-backend-validation/vjblog-rust-native-struct-insert-noalloc-validation-arm64-20261127-r128/acquisition/measurement-01/summary.json).

### V3-05 archived trace function-stack follow-up (R106-R3)

R106-R3 re-attributed inclusive function frames from the six existing isolated
ARM64 profiles; it collected no new samples. Rust
`advance_native_task_with_owner` appears in 41.09–41.84% of request-phase
Running stacks and `NativeBaselineBackend::execute_task_step` in
40.41–40.79%; C++ `ComponentBaselineCode::run` appears in 55.72–57.45%.
`Interpreter::settle_task` and `advance_task` appear in 25.84–26.67% and
25.59–26.34%, but those inclusive frames enclose the ready-queue pump and task
execution, so they do not represent standalone scheduler cost. The Rust native
struct-field helper appears in 4.66–5.00% of stacks, while the owner lookup
`ExecutionState::native_struct_field` appears in only 0.24–0.33%. This rules
out struct-field lookup as the single dominant node and narrows the measured
owner to the complete Rust native-task step with distributed helper work.
Inclusive stack weights identify ownership, not causal CPU savings; the
aggregate/helper representation remains an unproven architectural hypothesis.
`native_create_task` appears in 17.8–18.3% of request stacks, but R76 directly
timed task creation at only 2.17% of native invocation time; this inclusive
membership is not task-construction self-time. The largest isolated helper
frames are also distributed (`native_host_call_thunk` 6.62–6.99%,
`native_struct_literal` 5.21–5.66%, and `native_struct_field` 4.66–5.00%), so
none is a standalone fix target. Continue at the combined checked-CFG
operation/runtime boundary and require a causal ARM64 intervention before
claiming root-cause repair.
R106-R3 adds no point or denominator: V3-05 remains 0/1 and the sole ledger
remains 28/29 (96.55%). See the [function-stack report]
(evidence/runtime-backend-validation/vjblog-rust-cpp-current-cpu-owner-profile-arm64-20261127-r106-r2/inclusive-frame-attribution.json),
[reproducible analyzer](evidence/runtime-backend-validation/vjblog-rust-cpp-current-cpu-owner-profile-arm64-20261127-r106-r2/analyze_inclusive_frames.py),
and [R106-R2 result](evidence/runtime-backend-validation/vjblog-rust-cpp-current-cpu-owner-profile-arm64-20261127-r106-r2/result.md).

### V3-05 native safepoint-root buffer follow-up

Source inspection of the traced Rust task-step boundary found that each
`advance_native_task_with_owner` call collected the activation's managed handles
into a new `Vec`, then dropped that allocation when the safepoint ended. An
immediately fulfilled dependency repeated the same collection for its parent
activation. The isolated buffer-reuse assertion, active-helper-root collection
case, and suspended nested-closure GC case passed on native ARM64. The frozen
five-pair service comparison then measured CPU/response ratio 1.0078 with a 95%
interval of [0.9419, 1.2157], failing the predeclared keep rule (median <= 0.95
and interval upper endpoint < 1.00). Throughput, startup, p95, and peak RSS
medians stayed within the non-regression limits, but no material CPU improvement
was demonstrated. The candidate was rejected and the exact control source
restored. This rules out root-vector reuse as a sufficient cause of the service
gap; it does not rule out other costs within task advancement. V3-05 remains
0/1 and the sole ledger remains 28/29 (96.55%). See the [R130 result]
(evidence/runtime-backend-validation/vjblog-rust-native-safepoint-root-buffer-reuse-arm64-20261127-r130/result.md),
[frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-native-safepoint-root-buffer-reuse-arm64-20261127-r130/acquisition-plan.md),
and [five-pair measurements](evidence/runtime-backend-validation/vjblog-rust-native-safepoint-root-buffer-reuse-arm64-20261127-r130/acquisition/measurement-01/summary.json).
R82 had already rejected reachable-literal pre-interning (CPU/response median
ratio 1.0285, 95% interval [1.0060, 1.0429]), so neither string-literal
materialization nor safepoint-vector allocation is a demonstrated parity fix.
R79's isolated counters recorded 96,708 native task steps, 50,041 suspensions,
46,703 task creations, and zero inline resumes for 10,000 completions. These
counts prove repeated transitions, not that transition scheduling is their
causal CPU cost. R111 subsequently tested parked-parent wakeup fusion and
measured only a 0.36% lower CPU median (95% interval 0.9834–1.0038), so that
narrow transition is not a material fix. R130 likewise rejected safepoint-root
vector reuse. The stronger remaining trace-backed mismatch is the aggregate-
operation boundary: R106-R2 places only 1.5–1.7% of Rust Running samples in
generated code versus 35.4–36.5% for C++, and R124 counted 2,983,494 Rust
runtime-helper calls per 10,000 completions. R127 tested only scalar
struct-field batching, an operation class the C++ emitter explicitly excludes
from its generic batch, and did not improve CPU; R128 tested only
struct-insertion scratch allocation and also did not improve CPU. Do not repeat
these narrow candidates. R131 completed the requested checked-CFG inventory:
`applyApiPolicies` has 83 blocks and `handlePosts` 24, but neither has an
adjacent pair of aggregate helper operations in one block. The only adjacent
pairs in `dispatch` and `healthResponse` are `make-struct`/`make-array`
allocations, which are not eligible for C++'s admitted nonallocating batch.
Therefore a generic Rust operation-batch port is not the next candidate. The
inventory maps R124's hot functions to their exact operation kinds, result
types, terminators, and safepoint live roots; it remains static evidence, not a
dynamic cost estimate. Combined with R106-R2 and R97, the strongest remaining
root is boundary fragmentation in Rust's native task-step and aggregate-value
paths, rather than one helper. R97 measured 9.668 Rust native steps and 5.000
resumed steps per completion; R71 measured about 4.669 C++ fused async entries
per configured response pass. Those counters use different scopes, so they
localize repeated continuation entry but do not prove the full causal cost. The
owning Rust code now avoids cloning the containing `RuntimeValue` in nominal
field reads. That clone was shallow because the struct owns `Arc` fields;
R106-R2 attributes only 0.24–0.33% of sampled CPU to
`ExecutionState::native_struct_field`, so this cleanup is not a credible
standalone service optimization and no five-pair screen is warranted. The
direct structural candidate was to reduce repeated native entry across an actual
awaited call chain while preserving Task publication, cancellation,
continuations, and roots. R133 implemented CFG-proven cleanup-free tail-await
forwarding and passed isolated interpreter/Cranelift success, failure, and
cancellation comparisons. On the frozen ARM64 public-read screen it reduced the
CPU/response median by only 1.10% (candidate/control 0.9890, paired 95% CI
0.9834–1.0317), below the predeclared 5% keep line with the interval crossing
parity. The candidate was removed; it is not a demonstrated service root fix.
R131’s inventory and R106/R132 traces continue to place the larger cost across
checked-CFG task execution and runtime/helper boundaries. The next candidate
must intervene on that shared owner and be tested causally under the same ARM64
contract. The queue-order screen (R73) and parked-parent wakeup screen (R111)
are not that change. The [R131 result](evidence/runtime-backend-validation/vjblog-rust-checked-cfg-hot-operation-inventory-arm64-20261127-r131/result.md)
contains the cross-dimensional evidence and its causal limits. R79/R97/R106/R124/R131 remain diagnostic inputs, not
performance acceptance evidence. The [R79 diagnostic]
(evidence/runtime-backend-validation/vjblog-rust-native-runtime-helpers-arm64-20261127-r79/acquisition/measurement-05/result.json),
[R82 rejection](evidence/runtime-backend-validation/vjblog-rust-native-reachable-literal-pool-arm64-20261127-r82/result.md),
[R111 result](evidence/runtime-backend-validation/vjblog-rust-native-fused-continuations-arm64-20261127-r111/result.md),
[R124 result](evidence/runtime-backend-validation/vjblog-rust-native-caller-helper-attribution-arm64-20261127-r124/result.md),
[R127 result](evidence/runtime-backend-validation/vjblog-rust-native-scalar-struct-field-batch-arm64-20261127-r127/result.md),
[R128 result](evidence/runtime-backend-validation/vjblog-rust-native-struct-insert-noalloc-validation-arm64-20261127-r128/result.md),
[R130 result](evidence/runtime-backend-validation/vjblog-rust-native-safepoint-root-buffer-reuse-arm64-20261127-r130/result.md),
[R131 result](evidence/runtime-backend-validation/vjblog-rust-checked-cfg-hot-operation-inventory-arm64-20261127-r131/result.md),
and [R133 result](evidence/runtime-backend-validation/vjblog-rust-native-tail-await-forwarding-arm64-20261127-r133/result.md)
remain diagnostic evidence only.

### V3-05 shared Rust owner trace follow-up (R134)

To distinguish Cranelift-specific cost from the execution path shared by both
Rust backends, R134 captured the R105 Rust Interpreter on the same native
ARM64 VJBlog `public-read` workload. Two of three isolated profiles met the
frozen sample minimums (5,629 and 5,820 Running samples; 65.8% and 67.5%
request-phase coverage) and validated all 65,536 response bodies and headers
with graceful shutdown. The first profile is preserved but excluded because
its coverage was 35.9%; the protocol does not permit a retry or extended
capture. The two valid profiles attribute 47.1–48.7% to Rust engine code,
27.1–27.5% to SQLx/SQLite, and 23.8–25.6% to the async runtime. These ranges
closely match R106-R2's Cranelift profile (51.0–51.7%, 23.0–23.9%, and
23.3–24.0%). The CPU gap is therefore not mainly Cranelift-specific. R105
requires 39.7% lower Interpreter CPU/response and 42.7% lower Cranelift
CPU/response to reach C++; R106-R2 shows the Rust owner shares in engine and
SQLx/async runtime are larger than their corresponding C++ owners. This
localizes the remaining root to shared checked execution and host/database
boundaries, but owner samples do not quantify causal savings. R102's accepted
pool-capacity change reduced CPU/response by 16.06%; R118's SQLx connection
owner command reduced it by 11.11% but failed the frozen peak-RSS bound, and
R119's dead-clone removal reduced it by only 2.51%. No single remaining fix
has yet closed the measured gap. A post-acquisition attribution of the
archived `kevent` stacks found Rust caller weight concentrated in the Tokio
reactor park (48.6–56.2%), SQLx completion wakes (19.3–25.1%), database command
submission wakes (7.6–9.6%), and HTTP completion wakes (5.4–9.2%). Rust's
`kevent` share is 9.45–10.69% of Running samples, too small to be the sole
explanation for the 39.7–42.7% CPU reduction required; the checked-execution
helper path remains in scope. These are diagnostic sample shares, not causal
savings. See the [caller analysis](evidence/runtime-backend-validation/vjblog-rust-interpreter-cpu-owner-trace-arm64-20261127-r134/result.md#post-acquisition-syscall-caller-attribution)
and [attribution data](evidence/runtime-backend-validation/vjblog-rust-interpreter-cpu-owner-trace-arm64-20261127-r134/kevent-callers.json).
R134 adds no point or denominator: V3-05
remains 0/1 and the sole ledger remains **28/29 (96.55%)**. See the [R134
result](evidence/runtime-backend-validation/vjblog-rust-interpreter-cpu-owner-trace-arm64-20261127-r134/result.md),
[acquisition plan](evidence/runtime-backend-validation/vjblog-rust-interpreter-cpu-owner-trace-arm64-20261127-r134/acquisition-plan.md),
and [module manifest](evidence/runtime-backend-validation/vjblog-rust-interpreter-cpu-owner-trace-arm64-20261127-r134/modules.json).

### V3-05 checked-CFG struct construction causal follow-up (R135)

R135 tested whether repeating a `HashSet` field-name uniqueness check at each
native struct construction was a material cost after checked-CFG type analysis
had already rejected duplicate initializers. The optimization was restricted
to the checked `MakeStruct` call site; runtime-value re-materialization retained
the generic validator. The three isolated ARM64 correctness modules passed.
Across five alternating VJBlog ARM64 pairs, CPU/response median was 0.9656
(3.44% lower) with a paired 95% interval of 0.8817–1.0236. It missed the frozen
5% materiality line and the interval crossed parity, so the candidate was
removed. Throughput, startup, p95, and peak RSS stayed within their median
non-regression limits. The complete acquisition and rejected source variant
are preserved in
[R135 evidence](evidence/runtime-backend-validation/vjblog-rust-native-checked-cfg-struct-field-uniqueness-arm64-20261127-r135/result.md).

R135 rules out duplicate-name validation as a material standalone cause. The
next strongest causal evidence remains R118: moving SQLite work from an extra
Tokio blocking worker and SQLx handle transfer onto the existing SQLx connection
owner cut CPU/response by 11.11%, but missed the frozen peak-RSS confidence
bound (upper endpoint 1.0616 vs. 1.05). A follow-up must reduce the generic
command's allocation overhead while preserving connection ownership, statement
cache, request authorization, cancellation, and shutdown. No helper-level
change closes the measured gap yet. V3-05 remains 0/1; the sole ledger remains
**28/29 (96.55%)**.

### V3-05 repeated aggregate-receiver inventory (R136)

R136 extended the checked-CFG inventory for the four R124 hot functions to
record each aggregate operation's SSA receiver. The isolated native ARM64
capture found 52 aggregate reads and no receiver value read more than once in
the same block or function. This rejects multi-field/index batching keyed by
the same checked value for these functions; it does not estimate dynamic helper
cost or cover repeated runtime values represented by different SSA values.
Do not implement a receiver-grouped helper on this evidence. Continue the
causal investigation at the task/activation lifecycle and broader
operation/value boundary, preserving native handle ownership and safepoint
roots. R136 is diagnostic only: V3-05 remains 0/1 and the sole ledger remains
**28/29 (96.55%)**. See the [R136 result](evidence/runtime-backend-validation/vjblog-rust-checked-cfg-repeated-receiver-inventory-arm64-20261127-r136/result.md)
and [acquisition contract](evidence/runtime-backend-validation/vjblog-rust-checked-cfg-repeated-receiver-inventory-arm64-20261127-r136/acquisition-plan.md).

### V3-05 archived ARM64 leaf-stack reaggregation

To avoid another acquisition, the three retained R106-R2 ARM64 time-profile
captures were reaggregated by sampled leaf frame. Rust Cranelift has 19,928
Running samples (11.270 s total sample weight); its largest leaf is SipHash
(`Sip13Rounds::Hasher::write`) at 1.024 s (9.09%). The next leaves are allocator
free (4.53%), `memmove` (4.14%), allocator malloc (3.40%), and
`runtime_value_matches_type` (1.29%). SipHash was the largest leaf in all three
profiles (336–349 ms each), so it is a stable hot node, not a one-capture
artifact. Its callers are distributed across native string interning,
`NativeValueStore` insertion/sweeping, enum/type metadata lookup, and task/value
maps. R126 changed only the native string-intern table's hasher and measured
CPU/response at 1.0016 [0.9917, 1.0144]; it did not improve the service. Thus
SipHash itself is not an actionable single-table root fix.

The C++ profiles have 13,634 Running samples (10.434 s sample weight), with
`pthread_self` at 3.78%, `memmove` at 3.74%, allocator free at 2.06%, and
`ComponentJobFrames::NativeMachineContext::synchronous` at 1.20%. No single
Rust frame accounts for the measured 39.7–42.7% CPU reduction needed for
parity. Combined with R124's 2,983,494 Rust helper calls per 10,000 completions
and R131's lack of hot same-block aggregate runs, the supported root remains
the execution representation/boundary: Rust routes many checked operations
through generic runtime-value helpers, while C++ executes more work in its
typed frame operation path. This is localization, not a causal proof that one
replacement will close the gap. Do not chase another isolated leaf; the next
implementation must reduce work across the shared operation/value boundary
and then pass the frozen ARM64 service gate. The archived captures and the
single-table R126 result are the evidence; this reaggregation adds no module,
score, or denominator change. V3-05 remains 0/1 and the sole ledger remains
**28/29 (96.55%)**.

### V3-05 R124 sampled helper-family decomposition

The retained R124 `result.json` was regrouped by helper family; no new process
or measurement was run. In 10,000 completions, the largest call families were
native string-literal interning (821,693 calls), nominal-struct field reads
(331,016), nominal-struct construction (276,936), string concatenation
(110,079), and generic value-array indexing (133,332). R124 samples one call in
64. Scaling the recorded sample times by 64 gives diagnostic estimates of
69.19 ms, 67.22 ms, 58.24 ms, 40.67 ms, and 34.71 ms respectively. These
estimates are attribution signals, not additive CPU measurements or a service
partition; they cannot be used as performance claims.

The sampled work is spread across several high-frequency aggregate operations;
the largest scaled family estimate is 69 ms against 1,186 ms of inclusive
native task-step time (about 5.8%). Sampling and nested timers prevent treating
that ratio as an exact CPU partition, but it does not support one helper as the
sole root of the 39.7–42.7% CPU/response reduction needed for parity. Prior
causal screens already rejected the literal-site and fast-return changes
(R99/R100), scalar struct-field batching (R127), generic
array single-validation (R87), and struct scratch-allocation removal (R128).
Those results rule out repeating these local variants. Together with R106-R2,
R124, R134, and R136, the root is the repeated Rust checked-value conversion
and helper boundary versus C++ typed-frame aggregate execution, not one slow
helper or one application function. The corrective implementation must change
that shared representation/operation boundary while preserving the checked-CFG
contract, generational ownership, root tracing, and value semantics; test-only
fast paths or another isolated helper tweak do not address the root.

This archived-data reaggregation adds no module, score, or denominator change.
V3-05 remains 0/1 and the sole ledger remains **28/29 (96.55%)**. Source:
[R124 retained attribution](evidence/runtime-backend-validation/vjblog-rust-native-caller-helper-attribution-arm64-20261127-r124/acquisition/measurement-02/result.json)
and [R124 interpretation](evidence/runtime-backend-validation/vjblog-rust-native-caller-helper-attribution-arm64-20261127-r124/result.md).

### V3-05 source-level aggregate projection root

The source comparison narrows the aggregate mismatch beyond “many helpers.” In
the C++ baseline, `ComponentBaselineCode::run` handles `RecordRead` by reading
the field index and copying the admitted child's words directly from the
typed frame layout (`engine/cpp/src/component_baseline_code.cpp`,
`RecordRead` case). Rust Cranelift lowers each checked `StructField` to
`vj_native_struct_field`; that helper reads a `RuntimeValue::Struct` field,
then re-encodes strings, closures, enums, and heap-backed values for the native
activation (`engine/src/native_baseline.rs`, `CfgInstructionKind::StructField`
lowering and `native_struct_field`). Struct construction has the reverse
boundary: `native_struct_literal` decodes each native field descriptor into a
`RuntimeValue` before insertion in `NativeValueStore`.

This distinction explains why R127 does not test the C++ mechanism: R127
batched repeated Rust field-helper calls but retained handle-backed
`RuntimeValue::Struct` storage and per-read decoding/encoding. Its regression
rejects that helper batch; it does not reject direct typed aggregate
projection. The root-level candidate is to make checked nominal aggregates
retain an owner-validated field representation that the native activation can
project directly, with GC roots and continuation spills preserving every
referenced value; materialize `RuntimeValue` only at an actual interpreter or
host boundary. This is a representation change, not a new batch helper, and it
must preserve struct identity, generic arguments, mutation-by-new-value,
closure/task reachability, and cancellation/suspension roots. R137 tested only
a narrower direct-payload projection while retaining both the `RuntimeValue`
and native descriptor representations; it did not implement the full
representation change. Its causal service screen rejected that candidate, so
the production change was removed. R127, R137, and this source comparison add
no point or denominator: V3-05 remains 0/1 and the sole ledger remains
**28/29 (96.55%)**.

### V3-05 nominal-struct payload projection candidate (R137)

The rejected candidate retained checked native field descriptors and their
`TypeId`s beside each newly constructed nominal struct. A field read validated
the struct declaration, generic arguments, index, and field type, then returned
the original native payload instead of cloning and re-encoding its
`RuntimeValue`. It retained `RuntimeValue` for interpreter and host boundaries
and still materialized it during construction. Native-value sweeping followed
descriptor-backed heap and closure handles, while mutation created a new struct
without stale descriptor metadata. The candidate was removed after the causal
screen failed to show service improvement.

Seven isolated ARM64 correctness processes passed: descriptor projection and
child-handle reclamation; integer nominal structs across calls; string fields
across host safepoints; nominal struct arrays; direct noncapturing and capturing
closure fields; and closure dispatch after nested-field replacement. The exact
Cargo selectors were:

```text
native_values::tests::native_nominal_struct_fields_project_original_handles_and_trace_children
driver::tests::native_backend_owns_nominal_int_structs_across_calls_and_matches_interpreter
driver::tests::native_backend_preserves_nominal_string_fields_across_host_safepoints
driver::tests::native_backend_constructs_and_indexes_nominal_struct_arrays
driver::tests::native_backend_dispatches_noncapturing_closure_fields_in_nominal_structs
driver::tests::native_backend_dispatches_capturing_closure_fields_in_nominal_structs
driver::tests::native_backend_dispatches_closure_after_nested_struct_field_replacement
```

Each Cargo invocation used `--lib --no-default-features --features
solution-native-baseline` with one exact test selector. Five alternating
candidate/control ARM64 pairs then completed; all ten processes validated 4,096
responses, unchanged database state, and graceful shutdown.

| Candidate/control metric | Median | Paired 95% interval | Frozen requirement | Result |
|---|---:|---:|---|---|
| Throughput | 0.9770 | 0.7372–1.0861 | lower endpoint >= 0.95 | **Fail** |
| Startup | 1.0069 | 0.9950–1.0166 | upper endpoint <= 1.05 | Pass |
| p95 latency | 0.9917 | 0.6234–1.8776 | upper endpoint <= 1.05 | **Fail** |
| CPU per response | 1.0101 | 0.9637–1.1045 | median <= 0.95 and upper < 1.00 | **Fail** |
| Peak RSS | 1.0114 | 0.9980–1.0173 | upper endpoint <= 1.05 | Pass |

The candidate showed no CPU improvement: its median CPU/response was 1.01x
control, and the interval crossed parity. Its throughput and p95 intervals
also failed non-regression. The dual representation's extra descriptor storage
therefore has no demonstrated service benefit and the production change was
removed. R137 does not refute the broader aggregate-boundary root: it retained
construction-time decoding, generic runtime-value storage, and per-operation
helpers outside struct reads. It does rule out keeping this local projection
variant as a performance fix. No point or denominator changes: V3-05 remains
0/1 and the sole ledger remains **28/29 (96.55%)**. Full paired reports,
response replays, producer identities, and source manifest are in [R137
evidence](evidence/runtime-backend-validation/vjblog-rust-native-aggregate-projection-arm64-20261127-r137/).

### V3-05 full native-struct descriptor causal screen (R138)

R138 replaced the duplicate `RuntimeValue::Struct` storage on the Rust native
path with owner-local native slots containing checked field `VjValue`s. Direct
field projection returned those payloads, and tracing followed nested handles
and closure references. Three isolated ARM64 correctness modules passed:
native-struct projection/root reclamation, nominal-struct array construction
and indexing, and nested-field replacement followed by captured-closure
dispatch.

Five alternating ARM64 VJBlog source-lane pairs completed; all ten processes
validated 4,096 measured responses, unchanged database state, and graceful
shutdown. Candidate/control ratios were throughput 0.9540 [0.9477, 1.0328],
startup 0.9995 [0.9963, 1.0076], p95 1.0437 [0.8984, 1.0654], CPU/response
0.9939 [0.9401, 1.0079], and peak RSS 1.0267 [1.0217, 1.0347]. The candidate
failed the frozen CPU-improvement line (median <= 0.95 and interval upper <
1.00), and failed the throughput, p95, and RSS non-regression bounds. It is
not a demonstrated performance fix and does not qualify parity.

Inspection found that `native_struct_literal` still decoded every checked
field to a full `RuntimeValue` and immediately discarded that value before
storing the original ABI payload. The helper already checks ABI tags against
checked `TypeId`s; the checked CFG/producer gate constrains value provenance,
while owner and root validation protect referenced heap values. Removing this
redundant conversion is a separate causal hypothesis. Do not retune R138 or
claim that descriptor-backed storage alone addresses the request-CPU gap.
R138 adds no point or denominator change: V3-05 remains 0/1 and the sole ledger
remains **28/29 (96.55%)**. See the [R138 result]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-descriptor-arm64-20261127-r138/result.md)
and [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-descriptor-arm64-20261127-r138/acquisition-plan.md).

### V3-05 direct checked-ABI struct validation causal screen (R139)

R139 removed the throwaway full `RuntimeValue` materialization from native
struct construction. The candidate validates the ABI value directly against
the checked `TypeId` and owner metadata, then stores the original descriptor
value. It preserves canonical primitive encodings, unit-enum ranges, callable
signatures, nominal identity, nullable sentinels, handle ownership/generation,
and root publication.

The isolated contract test rejects a malformed Boolean, an invalid unit-enum
discriminant, and a nominal handle used as the wrong nominal type. Six isolated
Cranelift/interpreter modules pass for integer nominal fields, strings across
host safepoints, struct arrays, direct and capturing closures, and nested-field
replacement followed by closure dispatch.

Five alternating ARM64 service pairs completed; all ten processes validated
4,096 responses per producer, unchanged database state, and graceful shutdown.
Candidate/control ratios were throughput 1.0031 [0.9609, 1.0148], startup
0.9974 [0.9750, 1.0023], p95 1.0066 [0.9787, 1.0316], CPU/response 0.9921
[0.9767, 1.0169], and peak RSS 0.9968 [0.9824, 1.0062]. All non-regression
bounds passed. CPU/response improved only 0.79% by median; its interval crosses
parity and misses the frozen 5% materiality line. The change is not a
performance fix and does not qualify parity. R139 adds no point or denominator
change: V3-05 remains 0/1 and the sole ledger remains **28/29 (96.55%)**. See
the [R139 result]
(evidence/runtime-backend-validation/vjblog-rust-native-checked-struct-no-materialize-arm64-20261127-r139/result.md)
and [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-checked-struct-no-materialize-arm64-20261127-r139/acquisition-plan.md).

### V3-05 native task-result handoff causal screen (R140–R142)

R140 attempted to carry a validated Cranelift task-result ABI value directly
into a waiting native activation while preserving the decoded `RuntimeValue`
for interpreter waiters. The first ARM64 public-read pair stopped before
candidate readiness with `native resumed with a malformed task result`. R141
canonicalized absent optional heap values to ABI `NULL`, but its first
candidate pair stopped with the same error. These first-pair failures are
preserved and were not retried.

The source-level cause was the generated-register heap ABI: native heap values
may have `auxiliary=0`; result decoding normalizes a copy through the
owner-local arena, while the direct waiter path had retained the raw value.
`native_resume_value` requires an arena-qualified handle. R142 attached the
validated owner arena to non-null heap results and canonicalized optional nulls.
Its isolated module exercised both cases through the real resume validator;
the HTTP response, string, and nullable nested-array modules also passed.

Five alternating R142 ARM64 public-read pairs completed all response replay,
database-immutability, shutdown, and producer-identity checks. Against the
frozen R139 control, CPU/response was 1.0087 [0.9415, 1.1701], throughput was
0.9966 [0.6648, 1.0676], startup was 1.0021 [0.9984, 1.0185], p95 was 0.9955
[0.8869, 2.7666], and peak RSS was 0.9952 [0.9635, 0.9968]. CPU improvement
and the throughput and p95 non-regression rules failed. The direct handoff
candidate was removed from the working source; no point or denominator change.
This result rejects task-result decode/encode elimination as a material
standalone CPU cause. R140/R141 identify a candidate-only ownership defect,
not a regression in the previous re-encoding implementation.

The current-worktree ARM64 R132 refresh now has an exclusive-step refinement
(measurement-11; producer SHA-256
`5cb67474ef52a17f2f858c723944e291495410ff5a2dd28accd0f449fbb4015c`). It
replayed 8,192 measured responses with body/header equality, unchanged database
state, and graceful shutdown. The trace records 16,388 callbacks, 158,427 native
task steps, and 76,479 task creations. After subtracting nested child-step
elapsed time, `handlePosts` accounts for 3.298 s (31.3% of the 10.546 s sum of
exclusive step timers), `applyApiPolicies` 2.942 s (27.9%), and
`healthResponse` 1.621 s (15.4%). These instrumented wall-time shares are not
CPU shares. `handle` falls from 3.734 s inclusive to 0.656 s exclusive, proving
that its earlier high attribution mostly reflected nested child execution;
the independently high exclusive times in `applyApiPolicies` and `handlePosts`
show that nesting alone does not explain the hot path. See the [measurement-11
result](evidence/runtime-backend-validation/vjblog-rust-native-async-call-edge-trace-arm64-20261127-r132/acquisition/measurement-11/result.md),
[raw counters](evidence/runtime-backend-validation/vjblog-rust-native-async-call-edge-trace-arm64-20261127-r132/acquisition/measurement-11/result.json),
and [trace contract](evidence/runtime-backend-validation/vjblog-rust-native-async-call-edge-trace-arm64-20261127-r132/acquisition-plan.md).

The broader performance root remains the combined Rust per-operation
runtime/helper and separate async-activation boundary compared with C++
typed-frame operations and fused async frames. The R132 exclusive trace
identifies the current call-chain nodes but, like R105/R106/R131, does not prove
that one change or this boundary alone explains the full CPU delta. R118
isolated one material cost in the SQLite owner-transfer topology: CPU/response
fell by 11.11%, but that candidate failed the frozen peak-RSS bound and was not
retained. R102 also measured a 16.06% CPU/response reduction from lowering
SQLite pool capacity and retained that configuration. A root fix for the
remaining gap must target the operation/value or query-owner boundary and pass
the frozen ARM64 service screen. V3-05 remains
0/1 and the sole ledger remains **28/29 (96.55%)**. See the [R140 result]
(evidence/runtime-backend-validation/vjblog-rust-native-task-result-handoff-arm64-20261127-r140/result.md),
[R141 result]
(evidence/runtime-backend-validation/vjblog-rust-native-task-result-handoff-arm64-20261128-r141/result.md),
and [R142 result]
(evidence/runtime-backend-validation/vjblog-rust-native-task-result-handoff-arm64-20261128-r142/result.md).

### V3-05 native struct construction metadata causal screen (R143–R144)

R143's three isolated correctness modules passed, and its five ARM64 public-read
pairs passed response, database-state, shutdown, and producer checks. Its frozen
R139 control nevertheless differed from the candidate's pre-patch worktree in
`execution.rs`, `native_baseline.rs`, and `native_values.rs`; therefore R143's
0.9866 [0.8371, 1.0731] CPU/response ratio is non-causal and cannot accept or
reject the candidate. Its raw data remains archived without causal claims.

R144 rebuilt the control from the matching pre-candidate source state and
verified the archived three-file source delta. All five isolated pairs passed
correctness and cleanup. Candidate/control CPU/response was 1.0108
[0.8919, 1.0334], failing the frozen material-improvement rule (median <= 0.95,
upper endpoint < 1.00); its median is 1.08% higher. Non-regression passed:
throughput 0.9923 [0.9679, 1.0157], startup 1.0011 [0.9444, 1.0097], p95
0.9731 [0.9349, 1.0403], and peak RSS 1.0142 [1.0084, 1.0165]. The candidate
remains reverted; this experiment does not prove zero effect, but does not
support retaining it as a material service optimization. No repeated acquisition
is planned for this candidate.

R124/R131/R132 still point to distributed checked-CFG operation/value boundary
and async resume/entry costs rather than one route or helper: the two largest
request functions have no eligible adjacent nonallocating helper batch, and
sampled CPU ownership is spread across the Rust engine, SQLx, and host async
runtime. This remains a root-cause localization, not a causal account of the
full 1.7461x CPU/response gap. V3-05 remains 0/1; the sole ledger remains
**28/29 (96.55%)**. See the [R143 acquisition]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-field-name-owner-interning-arm64-20261128-r143/result.md),
[R144 result]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-field-name-owner-interning-arm64-20261128-r144/result.md),
and [R144 frozen contract]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-field-name-owner-interning-arm64-20261128-r144/acquisition-plan.md).

### V3-05 async-entry representation mismatch

Current source comparison identifies a concrete representation difference, but
does not establish it as the full performance root. Rust
`lower_native_task_call` lowers supported async calls through
`vj_native_create_task`. That helper creates a separate `NativeActivation` and
task record, then starts the child immediately. If the child suspends, the
parent stores its continuation as waiting on the child. C++ direct async calls
use `run_native_direct_call` and `enter_admitted_fused_async_call` to keep the
child frame in the same execution owner while publishing the Task result
contract.

The measured limits matter: R74 attributed only 2.18% of inclusive native-code
invocation time to task creation, while R73's queue-order candidate regressed
CPU/response and R111's parked-parent wake candidate improved its median by
only 0.36%. Those results rule out task allocation, queue order, and that wake
transition as sufficient fixes. R132 measured 9.67 Rust native task steps per
completion; C++ R71 counted about 4.67 fused entries per configured response
pass, but these event definitions differ and cannot be treated as a direct
cost ratio. The async representation difference is therefore a testable
candidate boundary, not a proven explanation for the service gap.

The Rust JIT ownership model constrains a correct frame-owner redesign:
`NativeCompiledFunction` owns a separate `JITModule` for each async entry, and
`NativeBaselineSession` keeps those modules alive through its compiled-entry and
task-entry maps. Replacing `vj_native_create_task` with a direct JIT call is not
a local lowering change: target code must remain reachable for every saved
continuation, and safepoint tracing must cover caller and child frames while
the child runs. A root-level implementation must establish a stable session
async-entry ownership/dispatch boundary, then move child-frame advancement and
continuation rooting under that owner. Do not add a call path that bypasses
Task publication, cancellation, or root tracing.

The broader root remains the combined Rust checked-CFG task-entry path and
per-operation runtime-value boundary. R106-R2 attributes 51.0–51.7% of Rust
Cranelift running samples to the Rust engine and only 1.5–1.7% to generated
code; R124 counts about 2.98 million helper calls per 10,000 completions, spread
across host calls, strings, aggregates, and arrays. R131 found no eligible
adjacent nonallocating helper batch in the dominant hot functions. The evidence
localizes the cost to this repeated execution boundary, but does not yet show
which redesign removes enough work to meet the frozen 42.7% CPU reduction
requirement. The next implementation must target that shared boundary, preserve
Task identity, cancellation, GC roots, and failure propagation, and be judged
by isolated correctness plus the frozen ARM64 causal service screen. Until that
screen and the full parity gate pass, V3-05 remains **0/1** and the sole ledger
remains **28/29 (96.55%)**. Source references: `engine/src/native_baseline.rs`
(`lower_native_task_call`, `native_create_task`), `engine/src/execution.rs`
(`start_native_task_immediately`, `advance_task_inner`),
`engine/cpp/include/vj/component_job_frames.hpp`
(`run_native_direct_call`, `enter_admitted_fused_async_call`), and the [R131
cross-dimensional assessment](evidence/runtime-backend-validation/vjblog-rust-checked-cfg-hot-operation-inventory-arm64-20261127-r131/result.md).

### V3-05 same-block local nominal-struct scalarization causal screen (R145)

R145 tested whether removing both a non-escaping same-block nominal-struct
construction and its direct field-projection helpers reduced VJBlog request
CPU. The candidate was gated on same-block-only uses, exact field-index/type
matches, and no intervening safepoints. Three isolated ARM64 correctness
processes passed, followed by five alternating ARM64 service pairs. Response
body/header replay, immutable database state, shutdown, and producer identity
passed for all ten service processes.

The candidate/control CPU-per-response ratio was **0.9978 [0.9475, 1.0148]**,
which fails the frozen material-improvement rule of median <= 0.95 and upper
endpoint < 1.00. Throughput was 1.0051 [0.9724, 1.0487], startup 1.0083
[0.9741, 1.0258], p95 1.0051 [0.9046, 1.0193], and peak RSS 0.9921
[0.9777, 1.0128]; all passed non-regression. The candidate was removed after
the screen. This rules out the local scalar-replacement case as a sufficient
service fix.

The result strengthens the existing localization: savings do not come from
eliminating a small subset of aggregate allocations. The measured request gap
remains in the broader Rust checked-CFG task-entry and per-operation value
boundary, with costs distributed across engine execution, helper crossings,
and async/database owners. No single local leaf candidate has demonstrated the
required 42.7% CPU reduction. V3-05 remains **0/1**, and the sole ledger remains
**28/29 (96.55%)**. See [R145 result](evidence/runtime-backend-validation/vjblog-rust-native-local-struct-scalar-replacement-arm64-20261128-r145/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-native-local-struct-scalar-replacement-arm64-20261128-r145/acquisition-plan.md),
and [source manifest](evidence/runtime-backend-validation/vjblog-rust-native-local-struct-scalar-replacement-arm64-20261128-r145/acquisition/measurement-01/source-manifest.json).

### V3-05 Cranelift startup code-generation cost (R146)

R51 attributed 934/935 sampled pre-readiness stacks to Cranelift
`Context::compile`. R146 changed only Cranelift `opt_level` from `speed` to
`none`, then completed three isolated ARM64 correctness modules and five
alternating public-read service pairs. Startup improved to 0.8471 candidate /
control (paired 95% interval 0.8165–0.9921), confirming optimizer work is a
causal startup cost. The candidate failed non-regression: throughput lower
bound 0.8335, p95 upper bound 1.7861, CPU/response upper bound 1.1490, and peak
RSS upper bound 1.0714. The production setting was restored to `speed`.

This closes the startup attribution question for the tested setting, not the
startup gap: the candidate is not retained and cannot satisfy the full V3-05
parity gate. The remaining steady-state cost still spans checked-CFG execution,
runtime-value operations, and async/database owners. Further work must reduce
synchronous code-generation work without failing the service non-regression
rules or moving compilation into the measured request path. V3-05 remains 0/1;
the sole ledger remains **28/29 (96.55%)**. See the [R146 result]
(evidence/runtime-backend-validation/vjblog-rust-native-codegen-opt-level-arm64-20261128-r146/result.md)
and [frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-codegen-opt-level-arm64-20261128-r146/acquisition-plan.md).

### V3-05 duplicate native task-boundary validation causal screen (R147)

R147 moved recursive task argument validation to the checked caller/native ABI
boundary and removed the repeated argument/capture scan from task insertion.
Four isolated correctness modules passed, including captured-cell lifetime
across suspension and collection. Five alternating ARM64 public-read pairs
passed response body/header replay, response equivalence, unchanged-database,
and graceful-shutdown checks. Candidate/control CPU per validated response
was **0.9992 [0.9745, 1.0032]**, failing the frozen materiality rule of median
<= 0.95 and interval upper endpoint < 1.00. Throughput, startup, p95, and peak
RSS met their frozen non-regression bounds. The candidate was not retained.

This excludes duplicate recursive validation during task insertion as the
primary CPU cause for this workload. The first runner invocation stopped
before launching a producer because its output path already existed; the
completed five-pair acquisition used a fresh, isolated measurement-02 path,
and the preflight failure remains archived. R147 adds no score: V3-05 remains
0/1 and the sole ledger remains **28/29 (96.55%)**. See the [R147
result](evidence/runtime-backend-validation/vjblog-rust-native-task-boundary-recheck-arm64-20261128-r147/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-native-task-boundary-recheck-arm64-20261128-r147/acquisition-plan.md),
and [five-pair acquisition](evidence/runtime-backend-validation/vjblog-rust-native-task-boundary-recheck-arm64-20261128-r147/acquisition/measurement-02/summary.json).

### V3-05 current-owner trace and array-append causal screen (R148–R149)

R148 replayed 8,192 warmup and 8,192 measured requests with full response
equivalence, unchanged database state, and graceful shutdown. The trace counted
158,427 native task steps and 76,479 task creations. Exclusive task-step time
was distributed across `handlePosts` (31.3%), `applyApiPolicies` (27.9%), and
`healthResponse` (15.4%); no single VJ function or sampled helper dominated.
R148 also exposed that the existing task-create boundary timer includes
argument decoding, initial child execution, and safepoint cleanup. It is not a
pure creation-cost measurement and will not be used for that inference.

R149 tested the narrower hypothesis that cloning a persistent array and then
appending can cause two allocations when `Vec::push` grows. The candidate
preallocated the final length and preserved copy-on-write value semantics. Two
isolated correctness modules and all ten service response/database/shutdown
checks passed. However, the five-pair causal screen failed: CPU/response was
1.0027 [0.9896, 1.4192], throughput 1.0056 [0.6259, 1.0200], and p95
0.9932 [0.9664, 2.0338]. The extreme fifth-pair outlier cannot be discarded
under the frozen no-replacement rule. The candidate was reverted and is not
evidence that array append is the root performance cause.

The next diagnostic splits task argument decoding, activation/root setup,
record insertion, first execution, safepoint cleanup, and result encoding. This
corrects the R148 timer boundary before selecting another causal implementation
candidate. R148 and R149 do not change the score or denominator: V3-05 remains
0/1 and the sole ledger remains **28/29 (96.55%)**. See [R148 result]
(evidence/runtime-backend-validation/vjblog-rust-current-owner-boundary-trace-arm64-20261128-r148/result.md),
[R149 result]
(evidence/runtime-backend-validation/vjblog-rust-native-array-append-capacity-arm64-20261128-r149/result.md),
and [R149 frozen contract]
(evidence/runtime-backend-validation/vjblog-rust-native-array-append-capacity-arm64-20261128-r149/acquisition-plan.md).

### V3-05 native task creation phase trace (R150)

R150 corrected R148's mixed task-creation timer by separately measuring
argument decoding, activation/root setup, record insertion, immediate initial
execution, safepoint cleanup, and result encoding. In one isolated ARM64 run,
all 8,192 measured responses replayed exactly, the DB remained unchanged, and
shutdown was graceful. Over 76,479 native task creations, decoding took
196.36 ms, activation/root setup 45.29 ms, record insertion 73.50 ms, initial
execution 9,920.75 ms, safepoint cleanup 3.10 ms, and result encoding 3.14 ms.
Thus task-record insertion averaged 0.96 µs per task and was 0.72% of the old
boundary; the old 10.25 s timer mostly measured executing the child, not
creating it. Initial execution is inclusive of nested child starts and cannot
be added to task-step or code-invoke totals.

This rules out task-record allocation, argument decoding, and activation setup
as the dominant causes inside that boundary. The remaining measured cost lies
in actual checked-CFG native entry/resume work. The architectural difference
from C++ fused frames is now a concrete causal hypothesis, not yet a proven
service fix. R150 does not change the score or denominator: V3-05 remains 0/1
and the sole ledger remains **28/29 (96.55%)**. See [R150 result]
(evidence/runtime-backend-validation/vjblog-rust-task-creation-phase-trace-arm64-20261128-r150/result.md),
[frozen contract]
(evidence/runtime-backend-validation/vjblog-rust-task-creation-phase-trace-arm64-20261128-r150/acquisition-plan.md),
and [raw diagnostic producer]
(evidence/runtime-backend-validation/vjblog-rust-task-creation-phase-trace-arm64-20261128-r150/acquisition/measurement-01/producer.json).

### V3-05 SQLx owner-boundary caller trace (R151)

R151 captured one isolated ARM64 profile each for the frozen R119 control and
R120 SQLx-owner candidate, with 65,536 response replays, unchanged database
state, graceful shutdown, and full measured-phase trace coverage. Rust engine
samples were 50.61%/56.53%, SQLite/SQLx 24.76%/23.79%, host async runtime
22.97%/17.92%, and generated-code PCs 1.61%/1.68% for control/candidate.
This matches R106-R2's cross-backend boundary: Rust task-step/runtime work
dominates its profile while generated component code dominates substantially
more of the C++ profile. R120 replaces Tokio blocking-thread execution with the
SQLx owner worker, but does not remove the dominant checked-CFG execution cost.

Caller stacks locate repeated Rust string interning (`SipHash →
RandomState::hash_one<Arc<str>> → intern_native_string`) at 6.42%/7.04% of
sampled CPU. SQLite `stat` samples repeatedly pass through
`unixAccess → sqlite3PagerSharedLock → btreeBeginTrans → sqlite3VdbeExec`.
SQLx worker park/wake stacks are also present. These identify concrete code
paths, not causal p95 cost: Time Profiler samples Running CPU and does not
measure queue residence. String hashing alone is too small to explain the
backend gap, and the profile does not justify removing SQLite filesystem
checks. The next causal implementation targets repeated Rust native
task-step/helper work against the C++ component-execution boundary, preserving
Task and root-lifetime semantics. Add queue timestamps only if the measured
tail still requires SQLx latency attribution. R151 changes no score: V3-05
remains 0/1 and the sole ledger remains **28/29 (96.55%)**.

The archived `kevent` leaf was then attributed back to its thread and caller.
The control has 816 ms sampled weight, of which 460 ms (56.4%) belongs to
`vj-host-services`; the candidate has 785 ms, of which 436 ms (55.5%) belongs
to that same owner. The dominant caller is Tokio's
`mio::Poll::poll → Driver::turn → current_thread::park_internal` path (443 ms
control, 420 ms candidate), equal to 5.25%/5.62% of total Running-sample weight.
This confirms a service-thread polling node, but it is too small to explain the
required 42.7% reduction and does not prove that changing the runtime improves
service performance. No runtime change is justified from this trace. See the
[control attribution](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-boundary-trace-arm64-20261128-r151/acquisition/modules/control-r119/kevent-thread-attribution.json),
[candidate attribution](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-boundary-trace-arm64-20261128-r151/acquisition/modules/candidate-r120/kevent-thread-attribution.json),
and [attribution tool](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-boundary-trace-arm64-20261128-r151/support/attribute_kevent_threads.py).

See [R151 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-boundary-trace-arm64-20261128-r151/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-boundary-trace-arm64-20261128-r151/acquisition-plan.md),
and [offline analysis amendment](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-boundary-trace-arm64-20261128-r151/offline-analysis.md).

### V3-05 shared interpreter/native execution-owner source comparison

The source comparison rules out native-only async-frame fusion as the complete
Rust/C++ CPU root. Rust's interpreter already keeps an async child frame on
`Interpreter::run_frame_until_suspend`'s active dispatcher stack and moves it
into the child task only when it suspends (`ExecutionState::active_callers`,
`create_running_interpreted_task`, and `restore_async_caller`). The Cranelift
path instead creates a separate `NativeActivation` and `RuntimeTask` in
`native_create_task`, then starts the child through
`start_native_task_immediately` and `advance_native_task_with_owner`.

Despite that execution-owner difference, R105 measures the Rust interpreter at
1.6574x C++ CPU per response (95% interval 1.6467–1.6629), and R134 finds its
Rust-engine, SQLx/SQLite, and async-runtime owner shares close to Cranelift's.
Therefore native-task frame fusion may improve Cranelift, but cannot by itself
close the common Rust/C++ gap. The shared root to target is the Rust checked
execution/value boundary and host/database path; the C++ direct typed-frame
operations provide the comparison point. Keep the independently measured
SQLite owner-transfer cost separate from this shared engine root. Do not
advance the ledger or treat this source comparison as a causal performance
result.

An ARM64 probe built from the current Rust source measured `RuntimeValue` and
`Option<RuntimeValue>` at 56 bytes each, versus 16 bytes for the native ABI's
`VjValue`. `DenseValueSlots` stores the former for every checked-CFG value ID,
including scalar IDs; the C++ component frame stores shape-sized 64-bit words.
This is a concrete frame-footprint mismatch, but it is not the whole root:
R112 attributes only 2.55% of interpreter samples to `RuntimeValue::clone` and
1.77% to its drop glue, while the interpreter is 1.6574x C++ CPU/response.
The layout is therefore a plausible interpreter-specific contributor, not a
sufficient explanation or an accepted optimization target by itself.

The causal evidence instead bounds the remaining issue to accumulated execution
and service-owner work. R112 finds Rust CPU split across the interpreter,
Tokio/SQLx workers, and the host service thread, while C++ concentrates more
work in its component runner and uses one SQLite worker layer. R150 shows that
native task-record insertion is only 0.72% of the old task-create interval;
96.77% is immediate child execution. Together these traces rule out
task-record allocation or one helper as the primary explanation. R147's
removal of duplicate recursive task-boundary validation measured CPU/response
at 0.9992 [0.9745, 1.0032], excluding that check as a material standalone
cause. These results do not measure the cost of the interpreter's wide slots.
The next fix must target repeated Rust checked-operation/task-owner work or a
trace-confirmed unnecessary service scheduling boundary, and be judged by the
frozen paired ARM64 service screen. The task-record allocation result does not
resolve the possible cache cost of the wide interpreter slots. Until a causal
candidate passes the screen, the exact performance contribution of these
accumulated boundaries remains unresolved.

This comparison changes no module, score, or denominator: V3-05 remains 0/1
and the sole ledger remains **28/29 (96.55%)**. Source references:
`engine/src/execution.rs` (`run_frame_until_suspend`,
`create_running_interpreted_task`, `restore_async_caller`,
`start_native_task_immediately`, and `advance_native_task_with_owner`),
`engine/src/native_baseline.rs` (`native_create_task` and
`lower_native_task_call`), and the [R105 producer comparison]
(evidence/runtime-backend-validation/vjblog-rust-cpp-current-producers-arm64-20261127-r105/result.md)
and [R134 owner comparison]
(evidence/runtime-backend-validation/vjblog-rust-interpreter-cpu-owner-trace-arm64-20261127-r134/result.md).

### V3-05 CPU-counter diagnostic limit (R152)

R152 attempted to distinguish instruction-side from data-access bottlenecks
with Xcode Instruments CPU Counters on the frozen ARM64 R119 producer. The VJ
service itself passed all 65,536 response replays, preserved its database, and
shut down cleanly. The Instruments attachment grew to 9,722,652,888 bytes
against the frozen 67,108,864-byte per-module limit; no counter table was
exported, and the R105 C++ module was not started after the total budget was
exceeded. Thus R152 provides no CPU-counter diagnosis and no performance
comparison.

The acquisition runner's budget-stop path was also defective: its SIGINT wait
timeout escaped before the capture record could report the overrun or reliably
reap the recorder. The runner now escalates through terminate/kill and records
`failed-budget-exceeded`. Do not retry this Instruments template or raise its
budget. Preserve the captured failure record and oversized trace as evidence.
R151's bounded Time Profiler remains the latest valid trace; it localizes the
Rust/C++ mismatch to the checked-CFG task-step/runtime versus generated
component-execution boundary, but does not establish a finer CPU bottleneck.
No production fix is justified by R152. V3-05 remains 0/1 and the sole ledger
remains **28/29 (96.55%)**. See the [R152 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-cpu-counters-arm64-20261128-r152/result.md)
and [frozen contract]
(evidence/runtime-backend-validation/vjblog-rust-cpp-cpu-counters-arm64-20261128-r152/acquisition-plan.md).

### V3-05 SQLx owner-thread lifecycle follow-up (R153)

R153's five ARM64 pairs measured a current-tree comparison against the frozen
R105 Cranelift binary. CPU/response was 0.9020 (95% interval 0.7960–0.9236),
startup 0.9949 (0.9684–1.0078), p95 1.0146 (0.7913–1.0641), throughput 0.9595
(0.9383–1.1061), and peak RSS 1.0099 (0.9884–1.0257). CPU and RSS bounds pass;
throughput and p95 bounds fail, so the frozen keep rule does not pass.

The source manifest changed in seven production files relative to R118 (five
engine files and both SQLx owner files), including runtime and CFG execution.
These measurements therefore
cannot isolate the owner-thread lifecycle change and are retained as current-tree
diagnostics only. Do not use them to attribute the measured CPU reduction or
tail/throughput results to that change. The 34 isolated database-runtime
correctness modules passed, including a new caller-future-drop connection-lease
case. No V3-05 point or denominator change: the sole ledger remains
**28/29 (96.55%)**. See the [R153 result]
(evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-lifecycle-arm64-20261128-r153/result.md),
[frozen contract]
(evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-lifecycle-arm64-20261128-r153/acquisition-plan.md),
and [paired records]
(evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-lifecycle-arm64-20261128-r153/acquisition/measurement-01/summary.json).


### V3-05 matched-source SQLite owner-boundary causal comparison (R154-R155)

R154 is retained as an incomplete acquisition: its control binary could not start because the acquisition worktree containing its compile-time standard-library path had been removed. No comparison data from R154 are used. R155 kept the matched control worktree available for the entire run and completed all five paired ARM64 acquisitions.

The matched-source comparison differs only in the three SQLite owner-boundary files. All ten producer runs validated 4,096 responses and passed the unchanged database-state and graceful-shutdown assertions. CPU per response improved by 12.01% at the paired median (candidate/control 0.8799, 95% CI [0.8734, 0.9583]); throughput [0.9715, 1.0030], startup [0.9936, 1.0107], and RSS [0.9775, 1.0223] satisfy their frozen bounds. The p95 interval [0.9471, 1.0883] exceeds the 1.05 upper limit, so the complete causal rule fails. Pair 5 coincides with host-wide CPU busy rising from 38.8% to 49.1%; this does not establish the source of the tail. Do not remove the pair, alter thresholds, or award a point.

R151's Time Profiler trace and R155's matched-source result together establish the SQLite owner handoff as a material CPU sub-cost, not the dominant remaining parity gap. The leading supported gap remains Rust checked-CFG task-step/runtime helper work versus C++ component execution. V3-05 remains 0/1; the sole ledger remains **28/29 (96.55%)**. See the [R155 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-matched-arm64-20261128-r155/result.md), [frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-matched-arm64-20261128-r155/acquisition-plan.md), [paired records](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-matched-arm64-20261128-r155/acquisition/measurement-01/summary.json), and [R151 trace](evidence/runtime-backend-validation/vjblog-rust-cranelift-sqlite-owner-boundary-trace-arm64-20261128-r151/result.md).

### V3-05 helper root-list allocation causal screen (R156)

R156 replaced the heap-allocated one- or two-value root vectors in native
array append, array set, and nominal-struct set with fixed stack arrays.
Isolated ARM64 correctness checks for snapshot preservation, safepoint roots,
copy-on-write assignment, and struct-field assignment passed. Five matched,
alternating ARM64 pairs replayed all 4,096 responses per process and passed
database immutability and graceful shutdown. CPU/response improved 1.47% at
the median (candidate/control 0.9853, 95% CI [0.9729, 1.0122]), below the
frozen 5% materiality line and with the interval crossing parity. Throughput
and p95 bounds failed because pair 2 had a candidate-side outlier concurrent
with host-wide busy CPU rising to 47.59% from 33.08% for control; this does not
prove the source of the outlier. The pair remains included. Startup and RSS
bounds passed. R156 therefore removes a real but small allocation without
demonstrating a material performance improvement.

R156 does not alter the root-cause boundary: R150's 158,427 task steps and
4,851,777 helper calls remain distributed across checked-CFG aggregate and
string operations, while R106-R2 shows no single helper dominating the Rust
profile. The supported root remains accumulated Rust checked-CFG operation
and runtime-helper work versus C++ typed component execution. No scheduler,
safepoint, or type-check behavior is removed by R156. It adds no score or
denominator change: V3-05 remains 0/1 and the sole ledger remains **28/29
(96.55%)**. See the [R156 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-helper-stack-roots-arm64-20261128-r156/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-helper-stack-roots-arm64-20261128-r156/acquisition-plan.md),
and [paired summary](evidence/runtime-backend-validation/vjblog-rust-cranelift-helper-stack-roots-arm64-20261128-r156/acquisition/measurement-01/summary.json).

### V3-05 typed checked-array representation causal screen (R157)

R157 moved generic checked arrays from repeated `RuntimeValue` expansion and
re-encoding to typed native `VjValue` storage, preserving copy-on-write and
heap/closure/task root tracing. The isolated nested-array index, append/set
snapshot, store reclamation, and existing string-array host-path checks passed.
All five ARM64 pairs passed response replay, producer identity, database
immutability, and graceful shutdown. CPU/response was 1.0058 at the paired
median (95% CI [0.9896, 1.0567]), so material reduction was not demonstrated.
Throughput [0.9673, 0.9747], startup [0.9981, 1.0066], and peak RSS
[1.0168, 1.0272] met their bounds; p95 [0.9964, 1.0760] missed the 1.05 upper
bound. Keep all pairs; no attribution to noise is established.

R157 exposed a source-level inefficiency in its own implementation: element
type probing and access each repeated arena/slot validation. R158 removes that
duplicate lookup using a single type-checked store operation before another
measurement against the same frozen control and workload. R157 adds no point
or denominator change: V3-05 remains 0/1, and the sole ledger remains
**28/29 (96.55%)**. See the [R157 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-checked-array-values-arm64-20261128-r157/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-checked-array-values-arm64-20261128-r157/acquisition-plan.md),
and [paired summary](evidence/runtime-backend-validation/vjblog-rust-cranelift-checked-array-values-arm64-20261128-r157/acquisition/measurement-01/summary.json).

### V3-05 checked-array single-lookup causal screen (R158)

R158 combines typed-array element validation with each read/update in a single
store lookup, addressing the duplicate arena/slot validation found by source
inspection in R157. Five isolated ARM64 pairs passed response replay, producer
identity, database immutability, and graceful shutdown. Against the unchanged
R156 control, CPU/response was 1.0194 [0.9972, 1.0323], so material reduction
was not demonstrated. Throughput [0.9372, 0.9743], p95 [1.0049, 1.0903], and
peak RSS [1.0284, 1.0702] failed their frozen non-regression bounds; startup
[0.9991, 1.0305] passed. Retain all pairs. This combined screen does not
isolate the marginal effect of R158's lookup change from R157's typed
representation, and neither candidate qualifies as a service-parity fix.

R158 confirms that array representation/lookup is not the dominant remaining
cause. The strongest measured localization remains R106-R2's 1.5–1.7% Rust
generated-code CPU share versus C++ 35.4–36.5%, with 40.4–40.8% of Rust
samples in the inclusive native task-step path; R150 shows task-record
insertion is only 0.72% of its prior timing interval while immediate child
execution is 96.77%. This points to repeated Rust checked-CFG entry/resume and
runtime-operation work versus C++ fused component frames, but does not yet
prove a causal fix. Next isolate one task-entry/resume transition and measure
its effect on the same service workload and non-regression metrics. R158 adds
no point or denominator change: V3-05 remains 0/1 and the sole ledger remains
**28/29 (96.55%)**. See [R158 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-checked-array-values-arm64-20261128-r158/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-checked-array-values-arm64-20261128-r158/acquisition-plan.md),
and [paired summary](evidence/runtime-backend-validation/vjblog-rust-cranelift-checked-array-values-arm64-20261128-r158/acquisition/measurement-01/summary.json).

The generated-code owner contrast was source-audited after R158: R106-R2
classifies only raw-address leaf PCs below the Rust task-step or C++ component
runner frame. The C++ runner invokes the generated entry through a function
pointer, confirming the reported C++ samples represent generated code rather
than its ordinary dispatch loop. See the source-level verification in the
[R158 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-checked-array-values-arm64-20261128-r158/result.md).

### V3-05 current-source ARM64 re-acquisition (R159)

R159 rebuilt both Rust producers from the current worktree and compared them
with the frozen C++ producer using the unchanged V3-05 protocol. All ten
triplets (30 isolated processes) passed response replay, database-state
preservation, and graceful shutdown. Interpreter ratios were throughput 1.3734
[1.3688, 1.3888], startup 0.9245 [0.9169, 0.9297], p95 0.7824
[0.7539, 0.7910], CPU/response 1.4331 [1.4262, 1.4439], and peak RSS
0.4174 [0.4152, 0.4420]. Cranelift ratios were throughput 1.0751
[1.0629, 1.0794], startup 17.7454 [17.5527, 18.1766], p95 0.9803
[0.9486, 1.0131], CPU/response 1.6059 [1.5925, 1.6186], and peak RSS
0.8231 [0.8209, 0.8263]. The required bounds fail for interpreter
CPU/response and Cranelift startup, p95, and CPU/response. V3-05 remains 0/1;
the sole ledger remains **28/29 (96.55%)**.

This current-producer comparison confirms the gap but does not by itself prove
its cause. R106-R2 locates 40.4–40.8% of Rust CPU samples in the inclusive
native task-step path while only 1.5–1.7% of Rust leaf samples are generated
code, compared with 35.4–36.5% generated-code leaf samples for C++. R150
counted 158,427 Rust task steps and 4,851,777 runtime-helper calls across
8,192 responses: 19.34 task steps and 592 helper calls per response. Together
with the source-level contrast between repeated Rust checked-CFG task-step and
runtime-helper work and C++ typed component frames, the leading supported
root-cause class is accumulated Rust task-entry/resume and runtime-operation
overhead, not a single helper. This remains a localization, not causal proof.
The next causal experiment is to isolate task-entry/resume work against the
same service workload and retain all frozen non-regression bounds.

Measurement 01 was interrupted after three triplets because its UTC timestamps
were mistaken for stale data; those partial observations are retained but
excluded. Measurement 02 completed the frozen ten-triplet protocol with the
same producers and thresholds. No partial result was combined, and no score or
denominator changed. See the [R159 result](evidence/runtime-backend-validation/vjblog-rust-cpp-current-producers-arm64-20261128-r159/result.md),
[frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-cpp-current-producers-arm64-20261128-r159/acquisition-plan.md),
[complete paired summary](evidence/runtime-backend-validation/vjblog-rust-cpp-current-producers-arm64-20261128-r159/acquisition/measurement-02/summary.json),
and [interruption record](evidence/runtime-backend-validation/vjblog-rust-cpp-current-producers-arm64-20261128-r159/measurement-01-incident.md).


### V3-05 await-boundary causal screen (R160)

R160 screened a root-level Cranelift change that routes an already-settled task
through its checked resume edge in the current generated entry and spills
continuation values only when the task is genuinely pending. The isolated
correctness module passed pending/resume, immediate fulfillment, and immediate
failure propagation. All five ARM64 VJBlog pairs (10 isolated processes) passed
response replay, database-state, producer-identity, and shutdown checks.
Candidate/control CPU per response was 0.9953 [0.9923, 1.0134], so the frozen
5% material CPU reduction was not demonstrated. Throughput was 1.0027
[0.9870, 1.0069], startup 1.0072 [0.9957, 1.0093], p95 0.9930
[0.9833, 1.0326], and peak RSS 1.0179 [1.0094, 1.0262]; these meet the
screen's non-regression bounds. The candidate is rejected as a performance fix
and its source change is reverted. This rules out same-entry handling of
already-settled awaits as a material service CPU fix. R124 counted zero
`native_task_inline_resumes` over 10,000 completions on the same workload;
that older diagnostic indicates the candidate's settled-dependency condition
was not exercised, though it is not an exact R160 branch counter. Do not repeat
this await fast-path direction. Continue at the measured Rust task-step and
runtime-helper path, where R106-R2/R124 place the distributed cost. R160 adds no score or denominator:
V3-05 remains 0/1 and the sole ledger remains 28/29 (96.55%). See the
[R160 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-inline-ready-await-arm64-20261128-r160/result.md).

### V3-05 task-step safepoint root-buffer reuse causal screen (R161)

R161 tested reuse of the live-handle vector built at every native task-step
safepoint. The isolated storage-reuse module passed, as did the GC active-root
test that proves values remain live through collection and become reclaimable
after scope exit. All five paired native ARM64 service runs completed with
response replay, database immutability, producer identity, and graceful
shutdown passing. CPU/response was 1.0003 [0.9863, 1.0425]; the frozen 5%
material-reduction rule failed. Throughput [0.9924, 1.0599], startup
[0.9718, 1.0003], p95 [0.9405, 1.0080], and peak RSS [0.9774, 1.0299] met
their non-regression bounds. The production change was reverted; source now
matches the R159 control snapshot.

This rules out task-step root-vector allocation as a material standalone CPU
cause despite the 158,427 task steps counted by R150. R160's ready-await
optimization also targeted a branch that the workload did not exercise. Do
not repeat either local direction. The strongest remaining supported root
class is the cumulative Rust checked-CFG aggregate/helper boundary versus C++
typed component execution: R124 counted 2,983,494 helper calls over 10,000
completions and R151 attributes recurring native-helper CPU, while R127's
narrow scalar struct-field batch did not reduce CPU. The next causal change
must reduce this broader operation-boundary cost rather than retune one
scratch allocation or one helper. R161 adds no score or denominator change:
V3-05 remains 0/1 and the sole ledger remains **28/29 (96.55%)**. See the
[R161 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-root-buffer-reuse-arm64-20261128-r161/result.md),
[frozen acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-root-buffer-reuse-arm64-20261128-r161/acquisition-plan.md),
and [five-pair summary](evidence/runtime-backend-validation/vjblog-rust-cranelift-root-buffer-reuse-arm64-20261128-r161/acquisition/measurement-01/summary.json).

### V3-05 native struct field-name ownership causal screen (R162)

R162 tested owner-local sharing of immutable native struct field names. Its
three isolated ARM64 correctness modules and all five isolated VJBlog pairs
passed response replay, database immutability, producer identity, and graceful
shutdown. The candidate was rejected: CPU/response was 1.0158 [1.0054, 1.0189],
so it regressed CPU and failed the frozen material-reduction rule. Throughput
was 0.9936 [0.9820, 0.9958], startup 1.0000 [0.9958, 1.0061], p95
1.0306 [1.0067, 1.0443], and peak RSS 1.0089 [0.9933, 1.0228]; all met their
non-regression bounds. The source change was reverted. At that reversion point
the affected files matched the R159 control snapshots; R163 later made a
separate `execution.rs` correctness repair. Do not repeat field-name sharing
as a performance direction.

R162 rules out per-instance struct field-name allocation as a material
standalone cause. Traces still support a distributed task-step/runtime
operation boundary: R106-R2 attributes 40.4–40.8% of Rust request-phase
samples to the inclusive native task-step stack, while no individual helper
exceeds 5.8% exclusive sampled CPU; R124 counted 2,983,494 native helper calls
per 10,000 completions; R150 counted 592 helper calls per response in a
separate acquisition. R106 measured host-call time at 12.81% of native-code
invocation time; R73 found no individual async function above 24.61% of
task-step time. These separate scopes do not identify a single node large
enough to explain the full gap. This is root-cause localization, not causal
proof. Further work must attribute and test the broader checked-CFG task-step
and aggregate-operation boundary rather than another single allocation or
helper. No score or
denominator change: V3-05 remains 0/1 and the sole ledger remains **28/29
(96.55%)**. See [R162 result](evidence/runtime-backend-validation/vjblog-rust-native-struct-field-name-sharing-arm64-20261128-r162/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-native-struct-field-name-sharing-arm64-20261128-r162/acquisition-plan.md),
and [five-pair summary](evidence/runtime-backend-validation/vjblog-rust-native-struct-field-name-sharing-arm64-20261128-r162/acquisition/measurement-01/summary.json).

### V1-06 current-source shared-cell generic struct repair (R163)

The recorded generic shared-cell struct case regressed in the current worktree:
the isolated selector failed with `InvalidStructValue`. The root cause was an
owner-boundary representation mismatch. `native_cell_load` returns a
runtime-backed `RuntimeValue::Struct`, but `set_native_struct_field_abi` only
accepted the `NativeStruct` storage variant. The setter now preserves the
NativeStruct path and updates RuntimeValue structs after checking declaration,
applied type arguments, field bounds, existing field type, and replacement
type. The helper's existing root scope protects receiver and replacement across
the immutable value insertion.

After the repair, the isolated generic captured-cell selector, the non-generic
captured-cell selector, and the direct generic struct update selector all
passed on native ARM64; the generic captured-cell selector also passed after
the final field-type check. The repair restores the documented V1-06 subcase
and adds no ledger row or score. It does not affect V3-05: the sole ledger
remains **28/29 (96.55%)**. See the [R163 result](evidence/runtime-backend-validation/rust-shared-cell-generic-struct-runtime-owner-arm64-20261128-r163/result.md)
and [isolated test contract](evidence/runtime-backend-validation/rust-shared-cell-generic-struct-runtime-owner-arm64-20261128-r163/acquisition-plan.md).

### V3-05 root-cause synthesis from ARM64 traces (R164)

The latest formal current-producer comparison, R159, puts Cranelift CPU per
response at 1.6059× C++; reaching parity therefore requires a 37.73% reduction
from the Rust value. R106 measured host-call time at 12.81% of native-code
invocation time; R73 measured no individual async function above 24.61% of
task-step time. These are separate diagnostic acquisitions and neither
identifies a single node large enough to explain the current gap. R106-R2
places 40.4–40.8% of Rust request-phase stacks inside the
inclusive native task-step path. R124 counted 2,983,494 native helper calls
over 10,000 completions, while R151 attributes 50.61% of control samples to
the Rust engine and 1.61% to generated-code PCs. These are overlapping owner,
stack, and call-count views; they must not be added as disjoint costs.

Source comparison identifies the leading structural mismatch: C++ admits
eligible async child calls into the current component owner with
`enter_admitted_fused_async_call`, while Rust creates a child Task and
`NativeActivation`, then re-enters its generated entry through
`start_native_task_immediately` and `execute_task_step`. R73 changed runnable
queue order, not this call-frame boundary, and regressed CPU/response by 1.77%;
it does not test true frame fusion. The additional Rust SQLx/SQLite owner share
is 24.76% in R151; R155 causally reduced CPU/response 12.01% but failed the p95
confidence bound. SQLx is a real sub-cost, not the remaining root by itself.

The strongest supported performance root is therefore accumulated Rust
checked-CFG task-entry/continuation and aggregate-helper execution versus C++
fused component frames. This is a structural localization, not causal proof;
no current experiment demonstrates that frame fusion alone can recover 37.73%.
The next useful performance candidate must change the native task/call-frame
boundary itself and be screened against the frozen VJBlog metrics. Do not
repeat runnable-queue ordering, isolated field-name sharing, scratch-buffer
reuse, or single-helper tuning as substitutes. R164 adds no ledger point or
denominator change: the sole ledger remains **28/29 (96.55%)**, with V3-05
still **0/1**.

### V3-05 current ARM64 task-step root trace (R167)

R167 captured both current producers on the same isolated VJBlog public-read
workload. Each processed 65,536 measured and 65,536 warm-up requests; all
response bodies/headers and replay equivalence passed, each database copy
remained unchanged, and both processes exited gracefully. The traces covered
100% of measured request time (7,775 Rust and 5,591 C++ Running samples). Rust
exclusive owner shares were 58.86% Rust engine, 17.83% host async runtime, and
1.66% generated-code PCs under `execute_task_step`; C++ shares were 20.50% C++
engine and 35.93% generated-code PCs under `ComponentBaselineCode::run`.
Inclusive frame membership was 47.25% for the Rust task-step stack and 56.43%
for the C++ component-run stack. These views overlap and are not additive; this
diagnostic is not a producer performance comparison.

The trace localizes the leading root to the Rust checked-CFG execution boundary:
per-operation helper/runtime crossings, aggregate value materialization, and
nested task-step entry accumulate in one broad engine path. C++ instead executes
eligible contiguous nonallocating operations through its typed component frame
and `synchronous_batch`. R150 shows argument normalization/decode is only
1.92% of the measured task-creation interval, while immediate child execution
is 96.77%; parameter decoding alone cannot close the gap. R131 found no eligible
adjacent nonallocating helper runs in the two largest hot functions, so copying
the C++ contiguous-operation batch is not a broad fix. The source representation
contrast is deeper: C++ `RecordBuild` publishes a value into its typed frame's
flat word layout; Rust `native_struct_literal` creates an owner-heap
`NativeStruct` and returns a handle for later helper-based access. The next
causal implementation should use a typed frame-local representation for
nonescaping checked aggregates and materialize owner-heap values only at actual
escape/suspension boundaries, preserving type checks, roots, allocation,
cancellation, exceptions, and quantum handoff. It does not yet prove this will
restore parity; judge on the frozen ARM64 VJBlog acceptance metrics. See the [R167 result](evidence/runtime-backend-validation/vjblog-rust-cpp-current-task-step-trace-arm64-20261128-r167/result.md)
and [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-cpp-current-task-step-trace-arm64-20261128-r167/acquisition-plan.md).
R167 is diagnostic only and does not change the sole ledger: **28/29 (96.55%)**;
V3-05 remains **0/1**.

### V3-05 native-value GC mark-set causal screen (R168)

R168 tested the hash-based live-handle set in Rust `NativeValueStore::sweep_unrooted`
against a generation-checked slot mark-epoch candidate. All 17 isolated
`native_values` tests passed, including nested roots, invalid-root failure,
generation reuse, and budget reclamation. Three alternating native ARM64
service pairs each validated 4,096 warm-up and 4,096 measured public-read
responses per producer; all six processes passed body/header replay,
equivalence, unchanged-database, and graceful-shutdown checks.

Candidate/control CPU per validated response was **0.9825 [0.9697, 0.9883]**.
The candidate's CPU median was statistically lower, but its 1.75% reduction
did not meet the frozen 5% material-improvement threshold. Throughput was
1.0261 [1.0069, 1.0379], startup 1.0048 [1.0032, 1.0081], p95
1.0019 [0.9312, 1.0035], and peak RSS 0.9711 [0.9619, 1.0044]. The GC hash
set is a real sub-cost, not the dominant Rust/C++ performance root. The
mark-epoch production candidate was reverted under the predeclared retention
rule; its isolated generation-reuse regression test remains. Do not repeat the
GC sweep candidate as a parity fix. See the [R168 result]
(evidence/runtime-backend-validation/vjblog-rust-native-value-gc-slot-mark-epochs-arm64-20261128-r168/result.md),
[frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-value-gc-slot-mark-epochs-arm64-20261128-r168/acquisition-plan.md),
and [paired measurements]
(evidence/runtime-backend-validation/vjblog-rust-native-value-gc-slot-mark-epochs-arm64-20261128-r168/acquisition/measurement-01/summary.json).
R168 adds no ledger point or denominator change: the sole ledger remains
**28/29 (96.55%)**, with V3-05 still **0/1**.

### V3-05 frame-local checked-struct causal screen (R169)

R169 tested the R167 typed-frame hypothesis by keeping nonescaping checked
structs in SSA across blocks, rooting their fields at native safepoints, and
materializing owner-heap values only for escapes or suspension. Both isolated
correctness selectors passed. The focused CFG forced native-value collection
after 1,024 distinct string allocations before reading its projected field;
interpreter and Cranelift results matched. Five alternating ARM64 service pairs
validated 4,096 warm-up and 4,096 measured public-read responses per producer.
All ten processes passed response replay, database-state and graceful-shutdown
checks.

Candidate/control CPU per validated response was **0.9982 [0.9829, 1.0195]**,
only a 0.18% median reduction, below the frozen 5% material-improvement rule;
the interval also crosses parity. Throughput was 1.0040 [1.0003, 1.0113],
startup 1.0132 [0.9779, 1.0167], p95 0.9863 [0.9790, 1.0304], and peak RSS
0.9879 [0.9815, 1.0114]. The non-regression bounds passed, but the production
candidate was reverted because its measured CPU effect was immaterial. R169
shows this eligible aggregate optimization is not a material public-read CPU
fix. R167 already showed the path is reached: `native_struct_literal` accounts
for 1.57% of measured task-step owner samples. R169 therefore rejects this
aggregate representation change as the material root. The nested-task call-frame
boundary remained a source-supported candidate at this point, not a demonstrated
root: Rust creates and starts each child `TaskRecord`/`NativeActivation` through
another `execute_task_step`, while C++ enters admitted async children within its
component-frame owner. R170 later rules out excess call volume and task-record
insertion as material standalone causes. Per-entry frame cost remains unproven;
do not treat it as performance acceptance.
See the [R169 result]
(evidence/runtime-backend-validation/vjblog-rust-native-frame-local-struct-roots-arm64-20261128-r169/result.md),
[frozen contract]
(evidence/runtime-backend-validation/vjblog-rust-native-frame-local-struct-roots-arm64-20261128-r169/acquisition-plan.md),
and [paired measurements]
(evidence/runtime-backend-validation/vjblog-rust-native-frame-local-struct-roots-arm64-20261128-r169/acquisition/measurement-01/summary.json).
R169 adds no ledger point or denominator change; the sole ledger remains
**28/29 (96.55%)**, with V3-05 still **0/1**.

### V3-05 normalized async-call topology cross-check (R170)

R170 re-aggregated existing R150 Rust and R71 C++ counters over their complete
warm-up and measured request counts. Rust recorded 76,479 native task creations
across 16,384 requests (4.6689 per request); C++ recorded 38,247 fused async
entries across 8,192 requests (4.6688 per request). The target functions and
route distribution also align. The apparent twofold raw-count difference is
only the twofold request denominator in R150; excess Rust child-task creation
is not the performance root.

R150 separately measured 73.50 ms of task-record insertion over a 10.252 s
task-creation boundary (0.72%), while immediate child execution consumed
9.921 s (96.77%). Argument decoding was 1.92% of that boundary. This rules out
record allocation, task count, and argument decoding as material standalone
fixes. R167 also partitions database-owner samples: Rust SQLx/SQLite accounts
for 21.50% of its in-phase sample weight (1.672 s), while C++ SQLite accounts
for 10.86% (0.607 s) across the same 65,536 measured requests. Normalized
sampled weights are 25.51 and 9.26 microseconds per request, respectively.
Rust host-async-runtime weight is 17.83% (1.386 s), versus 12.98% system-runtime
weight for C++ (0.726 s). These are trace-localized sampled weights, not direct
CPU/response measurements; they identify a second candidate family in the
database/async host boundary. R155 already tested that boundary with matched
sources: removing the blocking-worker plus `Handle::block_on(lock_handle())`
handoff reduced median CPU/response by **12.01%**, but its p95 interval upper
bound was **1.0883** against the frozen **1.05** limit, so the module was not
accepted. This establishes a material database sub-cost, not the dominant
remaining root or a completed release optimization.

Together with R167's 58.86% Rust-engine owner share and 1.66% generated-code
PCs, versus C++'s 20.50% engine share and 35.93% generated-code PCs, the
evidence does not establish one root node. It narrows the remaining work to two
separable source boundaries: broad per-entry Rust checked-CFG helper/value
work, and Rust SQLx/async host work relative to the C++ SQLite path. Within the
first family, no helper dominates (the largest task-step helper share is
5.61%); R126 rejected changing the native string table's hasher, R168 rejected
GC mark-set replacement as a material fix, and R169 rejected frame-local
aggregate scalarization. Within the second family, existing owner samples do
not yet distinguish query preparation, worker/channel scheduling, row decode,
or SQLite execution. R170's symbolized Rust stacks map the samples to
`ConnectionWorker`, the SQLx flume command queue, VJ's
`database_runtime::sqlite_batch::query`, SQLite VM stepping, and pager locking.
Rust's query path uses `run_on_worker` and `with_cached_statement`; C++ calls
`SqliteConnection::query_with_admission` on its owned connection. R155's matched
source comparison causally confirmed the worker handoff as a material
sub-cost, but rejected it on p95; do not repeat that candidate. The dominant
remaining evidence is the Rust engine share (58.86% versus C++ 20.50%) and the
small Rust generated-code share (1.66% versus C++ 35.93%). Together with the
distributed per-step helper/value owners, this localizes the unresolved root
class to Rust's checked-CFG execution representation and per-operation
runtime/value boundary, rather than task count or one helper. No single helper
dominates, and R169's narrow scalar-struct change was immaterial. The next
causal experiment must target the repeated checked-CFG-to-runtime/value
boundary as a whole, preserve typed ownership and suspension semantics, and
meet the frozen ARM64 CPU and p95 rules. Do not combine owner shares into an
additive percentage or claim the root fixed before that experiment passes.
These diagnostic views are not V3-05 acceptance evidence. R170 adds no
module, score, or denominator change; V3-05 remains 0/1 and the sole ledger remains
**28/29 (96.55%)**. See the [R150 task-creation result](evidence/runtime-backend-validation/vjblog-rust-task-creation-phase-trace-arm64-20261128-r150/result.md),
[R150 raw task-edge trace](evidence/runtime-backend-validation/vjblog-rust-task-creation-phase-trace-arm64-20261128-r150/acquisition/measurement-01/rust-cranelift-async-call-edge-trace/work/blog-public-read-4gd50z/source-c16-r1/diagnostics.json),
[R71 C++ fusion result](evidence/runtime-backend-validation/vjblog-cpp-async-fusion-counters-arm64-20261126-r71/result.md) (unavailable),
and [R167 task-step trace](evidence/runtime-backend-validation/vjblog-rust-cpp-current-task-step-trace-arm64-20261128-r167/result.md).

### V3-05 static-literal helper causal screen (R171)

R171 compared the existing static-string helper path with a candidate that
loaded pinned literal handles directly from the session-owned value store.
Five alternating ARM64 pairs passed response, database-state, shutdown, and
producer-identity checks. The candidate regressed CPU per response by **3.19%**
and throughput by **6.94%**, while p95 regressed **12.07%**. Startup and RSS
improved, but the frozen CPU and non-regression criteria failed; the candidate
was removed. The helper call count identified frequency, not material cost.
R171 adds no module or score: the sole ledger remains **28/29 (96.55%)** and
V3-05 remains **0/1**. See the [R171 result]
(evidence/runtime-backend-validation/vjblog-rust-native-static-literal-direct-handles-arm64-20261128-r171/result.md).

### V3-05 archived database-work accounting (R172)

R172 re-counted the immutable R167 response captures against the current
`/health`, `/api/posts`, and `/api/metadata` handler query contracts. Both
65,536-request captures have the same route counts (21,846 / 21,845 / 21,845),
the same two returned posts per `/api/posts`, and the same source-derived total:
**87,381 SQLite queries and 109,226 result rows** per producer. This rules out
unequal request, query, and returned-row volume as the cause. These are
source-derived counts rather than runtime SQLite counters; SQLx scheduling,
per-query execution cost, SQLite work, and row decoding remain distinct
unresolved costs. R167's Rust SQLx/SQLite owner samples are localization, not
time attribution. The leading supported parity root therefore remains the
broad Rust checked-CFG task-step/runtime-value boundary versus the C++ typed
component frame; no single residual node has been causally shown to close it.
R172 adds no module, score, or denominator change. The sole ledger remains
**28/29 (96.55%)**, with V3-05 still **0/1**. See the [R172 accounting result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-sql-workload-accounting-arm64-20261128-r172/result.md)
and its [reproduction script]
(evidence/runtime-backend-validation/vjblog-rust-cpp-sql-workload-accounting-arm64-20261128-r172/analyze_sql_workload.py).

### V3-05 current-source native helper attribution (R173)

R173 ran the isolated current-source Rust Cranelift ARM64 source lane over
8,192 warm-up and 8,192 measured public-read requests at concurrency 16. All
16,384 requests passed body/header validation and replay equivalence; the
database remained unchanged, shutdown was graceful, and final counters were
present. The trace recorded 4,851,777 runtime-helper calls over 16,388 task
completions (about 296 calls per completion). Every 64th call was timed. The
largest sampled helper-time shares were array append 14.6%, nominal
struct-field access 14.4%, nominal struct construction 11.2%, string-literal
interning 10.8%, and string concatenation 9.7%. These instrumented helper
samples include root-management work and instrumentation overhead; they
localize owners but are not CPU attribution or an additive performance result.

Sampled helper time was distributed across `handlePosts` (31.8 ms),
`applyApiPolicies` (22.1 ms), and `healthResponse` (11.6 ms). No single helper
dominates. Combined with R167's current-producer traces and the source paths,
R173 strengthens the root-class diagnosis: checked-CFG aggregate and string
operations repeatedly leave Cranelift-generated code through extern helpers
for Rust owner/type/root/value-store processing, while C++ admitted operations
can operate on typed frame spans and flat record layouts. This is an owning
backend representation/dispatch boundary, not a task-count issue or a single
helper. R169's narrow nonescaping-struct scalarization did not materially
change service CPU and does not remove the broader boundary. R173 does not
identify which sub-operation causes the remaining gap and does not prove a
performance fix. The next causal change must target the checked operation
representation coherently and preserve owner/generation checks, GC roots,
suspension, exceptions, and cancellation; acceptance remains the frozen ARM64
V3-05 CPU and p95 contract.

R173 adds no module or score: the sole ledger remains **28/29 (96.55%)**,
with V3-05 still **0/1**. See the [R173 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-root-node-diagnostic-arm64-20261128-r173/result.md),
[frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-cpp-root-node-diagnostic-arm64-20261128-r173/acquisition-plan.md),
and [full helper diagnostics]
(evidence/runtime-backend-validation/vjblog-rust-cpp-root-node-diagnostic-arm64-20261128-r173/acquisition/measurement-01/rust-cranelift-root-node-diagnostic/work/blog-public-read-Oekgef/source-c16-r1/diagnostics.json).

### V3-05 parameter-struct projection root-liveness screen (R174)

The R174 prologue-hoisting candidate exposed a precise GC-rooting defect in
that candidate: it materialized immutable parameter `StructField` results
before the checked-CFG liveness positions from which native safepoint roots
were derived. An earlier collection could therefore omit a projected heap
handle and reclaim it before its original CFG use. The corrected experimental
candidate conservatively retained projected results through subsequent
safepoints. An isolated interpreter/Cranelift regression with 2,200 string
concatenations between field reads and use passed with result `42` on both
backends.

The candidate was not suitable for production. Five alternating ARM64 service
pairs completed with all response replay, database-state, shutdown, and
producer checks passing. CPU/response median ratio was **1.0483** (95% CI
1.0311–1.1267) against the required median at most 0.95 and CI upper below
1.00. Throughput was **0.9351** (0.8455–0.9515), startup **1.0860**
(1.0713–1.0930), p95 **1.0689** (1.0248–1.2366), and peak RSS **1.0511**
(1.0316–1.0634); each violated its frozen non-regression bound. The projection
optimization was removed. The measurements reject this candidate but do not
identify which added operation caused its regression or prove that projections
explain the overall Rust/C++ gap.

R174 adds no module, score, or denominator change: the sole ledger remains
**28/29 (96.55%)**, with V3-05 still **0/1**. R173/R167/R174 narrow the
unresolved performance root class to repeated checked-CFG execution and Rust
runtime/value-helper boundaries; a single causal operation has not yet been
established. The next screen must test a coherent repeated checked-operation
boundary against the frozen ARM64 CPU and p95 contract, without reviving the
rejected prologue-hoisting candidate. See the [R174 result]
(evidence/runtime-backend-validation/vjblog-rust-native-parameter-struct-projection-root-liveness-arm64-20261128-r1/result.md),
[frozen acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-native-parameter-struct-projection-root-liveness-arm64-20261128-r1/acquisition-plan.md),
and [paired measurement summary]
(evidence/runtime-backend-validation/vjblog-rust-native-parameter-struct-projection-root-liveness-arm64-20261128-r1/acquisition/measurement-02/summary.json).

### V3-05 native nominal-layout sharing causal screen (R176)

R176 tested sharing one immutable field layout per nominal `TypeId` while
storing only field values in each native struct instance. Three isolated ARM64
correctness modules passed for interpreter/native value semantics, child-root
retention through GC, and owner sweep/layout identity. The five alternating
ARM64 public-read service pairs each validated 4,096 responses, preserved the
seed database, and shut down normally.

The candidate did not demonstrate CPU improvement: CPU per validated response
was **1.0005** (95% CI **0.9881–1.0159**) against the median ≤0.95 and upper
CI <1.00 rule. Throughput was **0.9964** (0.9789–1.0282), startup **0.9855**
(0.9693–0.9983), p95 **1.0134** (0.9476–1.0358), and peak RSS **1.0133**
(0.9694–1.0546); peak RSS's upper interval exceeded its 1.05 bound. The
layout-sharing implementation is rejected and was removed. The result rules
out per-instance nominal layout storage as a material standalone explanation
for the measured service CPU gap; the broader checked-CFG operation/helper
boundary remains unresolved, and R176 does not establish its root node.

R173 traced 4,851,777 native helper calls over 16,388 task completions and
spread sampled helper time across array append (14.6%), nominal field read
(14.4%), nominal struct construction (11.2%), string literal interning
(10.8%), and string concatenation (9.7%). R176 found no service CPU reduction
when changing the per-instance layout representation. The evidence supports
the shared checked-operation-to-Rust-helper boundary and aggregate/value-store
work as the remaining root class; it does not isolate a causal leaf operation.

After candidate removal, the existing isolated
`native_struct_projection_preserves_child_handles_until_owner_sweep` module
passed against the restored owner representation.

R176 adds no module, score, or denominator change. V3-05 remains **0/1** and
the sole ledger remains **28/29 (96.55%)**. See the [R176 result]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-layout-sharing-arm64-20261128-r176/result.md),
[frozen contract]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-layout-sharing-arm64-20261128-r176/acquisition-plan.md),
and [five-pair summary]
(evidence/runtime-backend-validation/vjblog-rust-native-struct-layout-sharing-arm64-20261128-r176/acquisition/measurement-01/summary.json).

### V3-05 native array-append validation causal screen (R177)

R177 tested whether avoiding the owned `RuntimeValue` decode in the native
typed-array append path materially reduced service CPU. Five isolated ARM64
public-read pairs completed with response replay, database immutability, and
graceful shutdown passing. The candidate failed the frozen performance rule:
CPU/response ratio **1.0370** (95% CI **1.0016–1.0638**), throughput **0.9367**
(**0.9201–0.9423**), startup **1.0368** (**1.0090–1.0885**), p95 **1.0646**
(**1.0007–1.1043**), and peak RSS **0.9943** (**0.9346–1.0561**). The
performance-only change was removed.

R177 rejects this single append-conversion bypass as a causal fix. Together,
R167/R173 traces still point to the repeated checked-CFG/runtime-value
execution boundary: 58.86% of Rust samples were attributed to Rust engine
owners and 1.66% to generated-code PCs, versus 20.50% and 35.93% for C++;
R173 counted 4,851,777 Rust helper calls over 16,388 task completions, with
sampled work distributed across aggregate and string operations. The root is
therefore broader than one helper. A coherent execution-boundary change must
reduce repeated operation exits/materialization without weakening type and
owner checks, GC roots, suspension, exceptions, or cancellation. R177 adds no
module or score: V3-05 remains **0/1**, and the sole ledger remains **28/29
(96.55%)**. See the [R177 result]
(evidence/runtime-backend-validation/vjblog-rust-native-array-append-validation-arm64-20261128-r177/result.md),
[frozen contract and acquisition result]
(evidence/runtime-backend-validation/vjblog-rust-native-array-append-validation-arm64-20261128-r177/acquisition-plan.md),
and [paired summary]
(evidence/runtime-backend-validation/vjblog-rust-native-array-append-validation-arm64-20261128-r177/acquisition/measurement-02/summary.json).

### V3-05 native store slot-validation causal screen (R178)

R178 tested whether duplicate slot/generation validation between native handle
normalization and the immediately following `NativeValueStore` lookup was a
material service cost. All five isolated ARM64 public-read pairs completed
with response replay, unchanged database state, and graceful shutdown. The
candidate failed the frozen screen: CPU per response **1.0265** (95% CI
**1.0013–1.1286**), throughput **0.9716** (**0.8824–1.0352**), startup
**1.0002** (**0.9749–1.0256**), p95 **1.0369** (**0.9383–1.1804**), and peak
RSS **0.9996** (**0.9917–1.0122**). The candidate is rejected and its code
change was removed; the working tree source matches the frozen control source.

This rules out the adjacent duplicate slot-validation as a useful standalone
performance cause. It does not rule out the broader checked-CFG/runtime-value
boundary. R167/R173 continue to show Rust task-step work in engine-owned
execution, with helper cost distributed across aggregate and string families;
there is still no demonstrated single dominant leaf. Continue causal work at
the operation-exit/materialization boundary without weakening owner/type
validation, GC roots, suspension, exception, or cancellation semantics. R178
adds no module or score: V3-05 remains **0/1**, and the sole ledger remains
**28/29 (96.55%)**. See the [R178 result]
(evidence/runtime-backend-validation/vjblog-rust-native-store-slot-validation-arm64-20261128-r178/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-native-store-slot-validation-arm64-20261128-r178/acquisition-plan.md),
[producer provenance](evidence/runtime-backend-validation/vjblog-rust-native-store-slot-validation-arm64-20261128-r178/producer/provenance.json),
and [paired summary](evidence/runtime-backend-validation/vjblog-rust-native-store-slot-validation-arm64-20261128-r178/acquisition/measurement-01/summary.json).

R178 confirms that further work must change the Rust execution representation
at its owning boundary. The accepted implementation direction is the
[Rust native typed-frame refactor](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md):
derive typed ranges from checked CFG, execute nominal value operations against
those ranges, and use the same layout for continuation storage and GC roots.
This replaces the Rust native representation rather than adding another helper
bypass or selector. It is a direction for the existing V3-05 work, not a new
ledger module or a performance claim.

### V3-05 typed-frame implementation check (2026-11-28)

The typed-frame implementation slice adds a deterministic nominal layout
registry from checked CFG constructors and authoritative external nominal
schemas in `TypeStore`, then consumes it in Cranelift preflight/lowering
validation. It records nested word offsets, widths, and scalar/reference/tagged
positions, classifies pointer/task ABI values as tagged, rejects recursive
inline records, and checks constructor and known projection shapes before
execution. The isolated external-schema layout test also passes on native
ARM64, along with the previously recorded nested-layout, nominal closure-field,
and VJBlog public-feed checks.

The slice does not yet move records into activation-owned frame storage: record
construction still allocates a native owner handle and field access still calls
the owner helper. Host-owned nominal types without a registered schema remain
on the existing owner-managed path. This
implementation check earns no V3-05 point: V3-05 remains **0/1**, and the sole
ledger remains **28/29 (96.55%)**. See the [typed-frame layout result]
(evidence/runtime-backend-validation/native-typed-frame-layout-arm64-20261128-r1/result.md)
and [refactor boundary](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md).

### V3-05 typed-frame continuation storage check (2026-11-28)

Rust native continuation storage now uses parallel payload-word and ABI-tag
arrays, with generated spill/reload, ABI v4, and GC/safepoint root reconstruction
updated at the owning runtime boundary. Six isolated ARM64 correctness checks
cover ABI layout, activation spill/resume, managed roots, async suspension, and
helper safepoints; C and C++ header syntax checks also pass. The subcheck does
not yet inline nominal record operations or qualify performance. It adds no
module or point: V3-05 remains **0/1**, and the sole ledger remains **28/29
(96.55%)**. See the [continuation-storage result]
(evidence/runtime-backend-validation/native-typed-frame-continuation-slots-arm64-20261128-r1/result.md)
and [typed-frame refactor](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md).

### V3-05 nested scalar-record return frame check (2026-11-28)

The synchronous typed-return ABI now consumes the recursive layout registry for
nested scalar-only records. The isolated differential adds `Inner` and
`Outer { inner: Inner, extra: int }`: `makeOuter` constructs and returns the
nested record through a caller-owned flattened result frame, the caller
projects `outer.inner`, and passes that subframe to the statically selected
`nestedTotal` parameter. Selection couples the parent and nested frame roots;
an invalid use of either invalidates the related frame view. Cranelift copies
the complete checked word span on construction and return, while nested field
projection returns the verified subframe address.

The same isolated module passed on native ARM64 with interpreter and Cranelift
both returning `48`; it also preserves the existing owner-form dynamic-entry
result of `22` and one host audit per backend. Exact command and fixed module
contract are in the [V3-05 scalar-record return result]
(evidence/runtime-backend-validation/native-inline-scalar-record-direct-return-frame-arm64-20261128-r1/result.md).
This adds no ledger point: V3-05 remains **0/1**, and the sole ledger remains
**28/29 (96.55%)**. Owner-form nested argument materialization, nested
copy-on-write updates, reference-bearing values, service acceptance, and
performance remain unqualified.

### V3-05 synchronous typed scalar-record return check (2026-11-28)

Static synchronous callees that return scalar-only nominal records can now
write directly into a result frame owned by the caller. The callee receives a
hidden output pointer after the runtime context and copies each checked scalar
word into that buffer on successful return. The caller uses the same buffer as
the call result, so no pointer into the callee stack escapes. Admission removes
a candidate if any return value or any direct call result is not selected by
the existing inline-record escape analysis; entry, async, dynamic, and
reference-bearing cases retain the owner ABI. The code-reuse identity includes
the return ABI bit.

The isolated fixture adds `makePair() -> Pair`, stores its returned record, and
passes it to a projection-only synchronous callee. It asserts that the
selector admits `makePair` for the typed-return ABI, then compares interpreter
and Cranelift results (`42`); the subsequent same-session dynamic entry still
returns `22`, and each backend performs one host audit. The test uses the
isolated-test subprocess with fresh HOME/XDG/TMP directories and a unique
temporary package, which is removed at process completion. It ran on native
ARM64 (`aarch64-apple-darwin`) with the stable matching Cargo test cache. The
exact command is:

```sh
cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline --lib native_backend_owns_nominal_int_structs_across_calls_and_matches_interpreter -- --nocapture
```

This is a correctness subcheck only; it supplies no performance measurement and
does not qualify general or reference-bearing typed returns. No ledger row or
point is added: V3-05 remains **0/1**, and the sole ledger remains **28/29
(96.55%)**. See the [isolated result]
(evidence/runtime-backend-validation/native-inline-scalar-record-direct-return-frame-arm64-20261128-r1/result.md)
and [typed-frame refactor](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md).

### V3-05 scalar record branch/Phi projection check (2026-11-28)

Closed scalar-only records can now pass through a checked Phi join when every
incoming value has a proven inline origin and all uses remain direct scalar
field projections. A second isolated ARM64 differential makes one origin in
each join escape through a real function call while the other would otherwise
be inline; the selector rejects all origins in each mixed group, and both
condition directions use the owner-managed representation. Both engines return
**65**. The standalone two-branch projection case returns **42**, and the
selector escape/Phi and cross-`await` spill/restore checks pass.

This is bounded no-suspension Phi evidence, not general aggregate Phi support;
multi-origin values live across suspension remain conservatively owner-managed.
General copies, call/return, reference-bearing layouts, service acceptance, and
performance parity remain open. It adds no ledger row or point: V3-05 remains
**0/1**, and the sole ledger remains **28/29 (96.55%)**. See the [isolated
result](evidence/runtime-backend-validation/native-inline-scalar-record-phi-arm64-20261128-r1/result.md)
and [typed-frame refactor](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md).

### V3-05 scalar record local-copy check (2026-11-28)

A closed scalar-only record now remains in typed frame storage when copied
through single-assignment local slots initialized in the entry block before all
reads. The selector resolves each alias to its checked constructor origin and
uses one stack-slot representation for the chain. The isolated ARM64
interpreter/native test verifies two selected local slots share that origin
and both engines return **42**.

This does not cover reassignment, branch-defined copies, mutation,
reference-bearing records, or escaping aliases. It adds no ledger row or point:
V3-05 remains **0/1**, and the sole ledger remains **28/29 (96.55%)**. See the
[isolated result](evidence/runtime-backend-validation/native-inline-scalar-record-local-copies-arm64-20261128-r1/result.md)
and [typed-frame refactor](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md).

### V3-05 closed scalar record frame check (2026-11-28)

Rust Cranelift now constructs closed nominal records with scalar-only checked
layouts in explicit stack slots and lowers field projections to direct loads at
the checked word offsets. Its initial admission rule rejected all non-projection
uses, including Phi inputs, and values live across suspension; the runtime root
publisher omits these non-heap addresses. An isolated selector test covers local
escape, Phi escape, and suspension rejection. An interpreter/native differential
test crosses an allocating safepoint before reading the fields. Existing
cross-call integer-record and host-safepoint string-record regressions continue
to pass.

This is one bounded implementation subcheck, not complete typed-frame support:
general record copies, unsupported branch/Phi joins, call/return,
reference-bearing layouts, service acceptance, and performance parity remain
unaccepted. It adds no ledger row or point; V3-05 remains **0/1**, and the sole ledger remains **28/29
(96.55%)**. See the [isolated result]
(evidence/runtime-backend-validation/native-inline-scalar-record-projection-arm64-20261128-r1/result.md)
and [refactor design](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md).

### V3-05 inline scalar record continuation check (2026-11-28)

The scalar-only local-record path now spills checked fields into typed
activation payload/tag slots and restores them into a fresh stack slot after
`await`. No stack pointer is written into the task activation. Cancellation
states are unique per suspension site and share one state calculation between
the activation map and generated dispatcher. Isolated ARM64 tests pass for
scalar spill/restore, heap-string root survival, cancellation at the second
suspension with site-specific liveness, and post-cancellation session recovery.
The existing source lowering emits a distinct cancellation block for each
`await`; a separate state-identity unit test covers multiple suspension sites.

This is a Rust typed-frame implementation subcheck informed by the C++ typed
frame ownership model, not full representation parity or a performance result.
General record copies, unsupported branch/Phi joins, direct call/return,
reference-bearing inline layouts, the frozen service workload, and performance
parity remain unaccepted. No module or point is added: V3-05 remains **0/1**, and the sole
ledger remains **28/29 (96.55%)**. See the [continuation result]
(evidence/runtime-backend-validation/native-inline-scalar-record-continuation-arm64-20261128-r1/result.md)
and [typed-frame refactor](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md).

### V3-05 aliased scalar record update fallback check (2026-11-28)

The scalar update fixture creates two locals from one record value and mutates
one alias. Its checked CFG uses `StructSet`, not `StructReplace`. The selector
must keep the mutated local owner-managed because both locals share the same
record origin; admitting either local as an independent inline frame would
break copy-on-write value semantics. The isolated selector assertion now
requires that the mutated slot is absent from the inline-local map. The
interpreter/native differential returns `62`, proving the original and updated
values remain observably distinct.

The previous receipt incorrectly described this aliasing fixture as an inline
`StructReplace` check; it did not assert that contract. The corrected receipt
records the owner-managed fallback actually exercised. A separate isolated
check now covers a unique flat reference-bearing mutable local whose update is
proven safe for its own inline frame. General aggregate copies, multiple
aliases, updates crossing suspension, service acceptance, and performance
parity remain unaccepted. No module or point is added: V3-05 remains **0/1**,
and the sole ledger remains **28/29 (96.55%)**. See the [isolated fallback
result](evidence/runtime-backend-validation/native-inline-scalar-record-cow-update-arm64-20261128-r1/result.md),
[unique-local update result](evidence/runtime-backend-validation/native-inline-reference-record-local-update-arm64-20261128-r1/result.md),
and [typed-frame refactor](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md).

### V3-05 scalar record parameter frame check (2026-11-28)

A synchronous callee now copies a checked scalar-only nominal record parameter
from its incoming owner handle into a per-invocation frame at the checked CFG
entry. The incoming handle remains the local value on helper failure edges;
the local changes to the stack address only after all field reads succeed. The
selector test verifies the parameter root is registered as an inline local, so
safepoint publication does not mistake the stack address for a heap handle.
The isolated `total(Pair)` differential returns `42` in both interpreter and
Cranelift and preserves the single host-audit call. Rust review found no
reachable ownership or representation mismatch. This is callee-side frame
materialization. At this earlier check, direct calls still passed the owner
handle; the later synchronous typed-frame argument check below advances that
boundary. Typed returns remain unimplemented.

This subcheck does not cover async or reference-bearing parameters, service
acceptance, or performance. It adds no module or point: V3-05 remains **0/1**
and the sole ledger remains **28/29 (96.55%)**. See the [isolated result]
(evidence/runtime-backend-validation/native-inline-scalar-record-parameter-frame-arm64-20261128-r1/result.md)
and [typed-frame refactor](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md).

### V3-05 synchronous typed-frame argument check (2026-11-28)

For a statically known synchronous callee whose selected scalar-record
parameter is projection-only, Cranelift now declares that argument as a frame
pointer. A caller that already owns an inline scalar frame passes its address
directly; an owner-form value is materialized into a checked caller stack frame
before the call. Admission is per concrete CFG call-argument use, so the same
SSA value is not implicitly authorized at unrelated call sites. Entry, async,
dynamic-target, and unsupported-shape calls retain the owner-value ABI. The
compiled-code reuse key now includes the selected frame-parameter indices, so
the same declaration cannot be imported under a different reachable-graph
ABI. Eligible parameter facts propagate to a fixed point through statically
known synchronous calls, allowing a projection-only record frame to pass
through `main → forward → total`. The isolated differential verifies that
two-level forwarding (`42`), mixed frame/owner arguments preserving the owner
result, and a same-session second entry whose dynamic target changes the
function back to owner-handle ABI (`22`). Both engines return `42` for the first
entry, and the independent host audit count remains `1` in each engine.

This remains a bounded implementation subcheck: it does not cover typed
returns, async frame passing, reference-bearing layouts, service acceptance,
or performance parity. It adds no ledger row or point; V3-05 remains **0/1**
and the sole ledger remains **28/29 (96.55%)**. See the [isolated result]
(evidence/runtime-backend-validation/native-inline-scalar-record-direct-call-frame-arm64-20261128-r1/result.md)
and [typed-frame refactor](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md).

### V3-05 nested scalar-frame projection and owner materialization checks (2026-11-28)

Nested scalar-record projections now copy the complete checked child word range
into their own caller stack frame. This replaces the prior interior-pointer
view, so a nested record local has value semantics and can cross suspension
without retaining a pointer into another frame. The isolated
`native_async_nested_projection_value_survives_suspend` test verifies selector
admission and liveness at the suspension, then compares resumed interpreter
and Cranelift results (`42`). The isolated second-suspension cancellation test
also verifies flattened multiword spill/restore, per-site cancellation, and
that the first record is dead while the second remains live at the second
suspension. See the [projection result]
(evidence/runtime-backend-validation/native-inline-nested-projection-suspend-arm64-20261128-r1/result.md)
and [cancellation result]
(evidence/runtime-backend-validation/native-inline-nested-cancel-arm64-20261128-r1/result.md).

For an owner-form async result, checked nested field reads now recursively
materialize scalar words into caller-owned frame storage before a static
projection-only typed-frame call. Its isolated test asserts the callee's frame
parameter ABI and the exact call-site admission, then confirms both engines
return `42`. See the [owner-to-typed-call result]
(evidence/runtime-backend-validation/native-inline-owner-nested-call-arm64-20261128-r1/result.md).

These are implementation subchecks within the existing V3-05 module. They add
no ledger row or point: V3-05 remains **0/1**, and the sole ledger remains
**28/29 (96.55%)**. Reference-bearing/general aggregate frames, full service
acceptance, and performance parity remain unaccepted.

### V3-05 checked source nominal frame-layout check (2026-11-28)

The native layout registry now consumes source nominal field schemas bound by
`TypeDefinitionTable` to the exact semantic `TypeId` instantiation. A source
record used only as a function parameter therefore receives a checked native
layout even when the CFG contains no `MakeStruct`; CFG constructors remain a
consistency check. Two isolated ARM64 tests passed: the no-constructor fixture
asserts declaration-ordered scalar/reference fields, and the type-store test
rejects a conflicting schema rebinding. Exact commands and isolation contract
are in the [checked source nominal layout result]
(evidence/runtime-backend-validation/native-source-nominal-frame-layout-arm64-20261128-r1/result.md).

This implementation subcheck adds no ledger row or point: V3-05 remains
**0/1**, and the sole ledger remains **28/29 (96.55%)**. It closes the schema
discovery gap only; frame-owned reference-bearing records, full service
acceptance, and ARM64 performance parity remain open.

### V3-05 portable source-frame schema check (2026-11-28)

Checked source nominal layouts now survive CFG artifact caching. Artifact format
v10 stores each schema against its type-table index and declaration identity,
validates unique nominal indices and in-range field type references, then
rebinds the schema to the restored `TypeStore`. An isolated ARM64 roundtrip
fixture with a source struct parameter and field projection—but no
`MakeStruct`—confirmed the restored native layout retains declaration-ordered
scalar and reference fields. Separate isolated tests reject source/external
layout conflicts in either registration order. Exact contracts and results
are in the [portable source-layout artifact result]
(evidence/runtime-backend-validation/native-source-layout-artifact-roundtrip-arm64-20261128-r1/result.md)
and [checked source nominal layout result]
(evidence/runtime-backend-validation/native-source-nominal-frame-layout-arm64-20261128-r1/result.md).

This remains an implementation subcheck, not a GA point: V3-05 is **0/1** and
the sole ledger is **28/29 (96.55%)**. Full reference-bearing frame ownership,
service acceptance, and native ARM64 performance parity are still open.

### V3-05 checked frame-word metadata ownership (2026-11-28)

The native checked-layout registry now stores the flattened source `TypeId` for
each frame word alongside its storage kind. Scalar lowering and continuation
spill consumers use this metadata instead of independently flattening nested
schemas, keeping offsets, word kinds, and source types under one checked layout
owner. The isolated layout test verifies nested field order, the per-word type
mapping, and rejection of a scalar-only view when a managed reference is
present. Exact command and result are in the [checked frame-word metadata
result](evidence/runtime-backend-validation/native-checked-frame-word-metadata-arm64-20261128-r1/result.md).

This implementation subcheck adds no ledger row or point: V3-05 remains
**0/1** and the sole ledger remains **28/29 (96.55%)**. Reference-bearing frame
root publication, general aggregate calls/returns, full service acceptance,
and performance parity remain open.

### V3-05 flat reference-frame roots and continuation check (2026-11-28)

The Rust native checked layout now exposes per-word managed-reference offsets
for flat records composed only of scalar and reference words. Safepoint maps
expand an inline record into its actual heap-handle leaves instead of treating
the stack-frame address as a root. Continuation spill and restore use the
checked source type's ABI tag for every word and reject a mismatched stored tag.
Flat scalar/reference parameter and return frames are admitted for synchronous
statically resolved direct calls. A unique, non-escaping local may also use a
checked entry-block `StructSet` when selector analysis proves its ownership and
load ordering. Nested reference records with only scalar/reference flattened
words are admitted for checked construction, projection, synchronous typed
parameter passing, and caller-owned synchronous return frames. Async values,
tagged fields, aliased or otherwise unproven updates, dynamic calls, and
escaping records retain the owner-managed path.

Seven atomic ARM64 checks passed in fresh isolated test processes: checked
reference offsets/layout metadata; interpreter/native survival of a string
field through 2,200 allocating concatenations and native safepoints; and
interpreter/native survival of a reference-bearing record across `await`;
second-suspension cancellation; a synchronous typed direct-call parameter
that exercises both owner-to-frame materialization and direct passing of an
inline caller frame; and a cache-identity contract that rejects code reuse
when a direct callee's parameter or return frame ABI changes; and a
reference-bearing factory return into caller-owned frame storage. The parameter
module returns `59`, the return module returns `42`, and selector assertions
confirm the checked frame contracts. Exact commands and assertions are in the [isolated
reference-frame result]
(evidence/runtime-backend-validation/native-inline-reference-frame-roots-arm64-20261128-r1/result.md).

### V3-05 unique flat reference-record local update check (2026-11-28)

Checked entry-block `StructSet` lowers into a local's typed inline frame only
when selector analysis proves one local owns one flat scalar/reference record
origin, initialization dominates every local load, the checked field
index/name/type match the frame layout, and no shared-cell capture can observe
the local. Lowering stores the right-hand-side payload at the checked field
offset; managed reference words remain individual safepoint roots. Aliased
`StructSet` locals are rejected from inline selection, preserving the existing
owner-managed copy-on-write semantics.

The isolated ARM64 interpreter/native differential updates a string field in a
`Request` record, performs 2,200 concatenation allocations, and then reads both
its string and integer fields. The selector requires exactly one `StructSet`
and confirms the updated local is inline; both engines return `42` after the
allocation pressure. A separate isolated scalar alias case requires the
mutating slot to stay owner-managed; both engines return `62`. Exact contracts,
commands, and results are in the [unique-local update result]
(evidence/runtime-backend-validation/native-inline-reference-record-local-update-arm64-20261128-r1/result.md)
and the [alias fallback result]
(evidence/runtime-backend-validation/native-inline-scalar-record-cow-update-arm64-20261128-r1/result.md).

This implementation subcheck adds no ledger row or point: V3-05 remains
**0/1**, and the sole ledger remains **28/29 (96.55%)**. Aliased inline
mutation, general aggregate copy-on-write, updates across suspension, the
frozen service workload, and native ARM64 performance parity remain open.

### V3-05 nested reference-record frame projection check (2026-11-28)

The typed-frame selector and lowering now admit a nested record when its
recursive checked layout contains only scalar and managed-reference words.
Parent construction copies the checked child range into the parent's flattened
range; nested projection materializes the child into its own frame slot rather
than exposing an interior pointer. The existing checked `word_types`, word
kinds, field offsets, and reference offsets remain the single source for
construction, projection, and safepoint roots. By-value cycles fail during
layout construction; tagged shapes remain rejected.

The isolated ARM64 interpreter/native fixture places `Request` at word offset
1 in `Envelope` and `Request.label` at word offset 1 in that child. It projects
the nested value and passes it to a statically resolved synchronous callee
through typed-frame parameter ABI. The parent is not used after the call; the
callee allocates 2,200 concatenated strings before reading its reference field.
Selector assertions require the parent and nested projection to be inline and
callee parameter 0 to use the typed-frame ABI. The post-run native-value sweep
state confirms the allocation threshold was serviced; both engines return
`42` after native safepoints.
The exact acquisition contract and result are in the [nested
reference-frame result]
(evidence/runtime-backend-validation/native-inline-nested-reference-records-arm64-20261128-r1/result.md).

This is a bounded implementation subcheck, not a ledger point: V3-05 remains
**0/1** and the sole ledger remains **28/29 (96.55%)**. Unproven nested
parameter/return shapes, tagged fields, reference-bearing copy-on-write, and
the frozen service/performance gate remain unaccepted beyond this checked
scalar/reference child-record shape.

### V3-05 nested reference-record direct return check (2026-11-28)

The synchronous return selector and lowering now admit a checked recursive
record layout when every flattened word is a scalar or managed reference. The
callee copies those words into the caller-owned output frame; the ABI does not
expose a callee stack address or materialize an owner handle between the call
and frame use.

The isolated ARM64 interpreter/native fixture returns an `Envelope` containing
a nested `Request` with a managed string. The caller allocates 2,200 strings
before reading the returned nested string and scalar fields. Selector analysis
requires `makeEnvelope` to use the typed-frame return ABI, and the post-run
native-value collection state confirms the safepoint sweep threshold was
serviced. Both engines return `42`. Exact acquisition contract and result are
in the [nested reference-return result]
(evidence/runtime-backend-validation/native-inline-nested-reference-return-arm64-20261128-r1/result.md).

This remains an implementation subcheck, not a ledger point: V3-05 remains
**0/1**, and the sole ledger remains **28/29 (96.55%)**. Tagged returns,
asynchronous return frames, general aggregate copies, the frozen service
workload, and ARM64 performance parity remain open.

### V3-05 flat reference-frame synchronous parameter check (2026-11-28)

Synchronous statically resolved callees now admit flat checked record
parameters containing scalar words and managed-reference handles. The caller
passes an already-inline frame directly or materializes an owner-form value
into caller-owned stack storage using checked field reads. The callee publishes
the embedded handle leaves at safepoints. The selector still rejects nested
reference records, tagged fields, async/dynamic calls, unproven updates, and
escapes from this boundary.

An isolated ARM64 interpreter/native differential covers both the owner-form
factory result and a direct inline constructor in calls to the same typed-frame
callee; it returns `59` in both engines and asserts parameter frame index `0`.
A separate isolated cache-contract module proves compiled callers are reused
only when each direct callee's parameter and return frame ABI is unchanged.
This adds no ledger point: V3-05 remains **0/1**, and the sole ledger remains
**28/29 (96.55%)**. Commands and results are in the [reference-frame result]
(evidence/runtime-backend-validation/native-inline-reference-frame-roots-arm64-20261128-r1/result.md).

### V3-05 flat reference-frame synchronous return check (2026-11-28)

Synchronous statically resolved callees now admit flat checked record returns
whose words are scalar values or managed-reference handles. The caller owns the
output frame and the callee copies each checked return word into it; no pointer
to callee stack storage escapes. The selector remains closed to nested
reference records, tagged fields, async/dynamic calls, unproven updates, and
escaping results.

An isolated ARM64 interpreter/native differential calls a typed-frame factory,
then projects both its string and integer fields. The selector admits the
factory's return ABI, and both engines return `42`. This adds no ledger row or
point: V3-05 remains **0/1**, and the sole ledger remains **28/29 (96.55%)**.
The exact command and evidence are in the [reference-frame result]
(evidence/runtime-backend-validation/native-inline-reference-frame-roots-arm64-20261128-r1/result.md).

### V3-05 nested reference-record projected update check (2026-11-28)

Rust typed-frame lowering now implements nested `StructReplace` using the
checked flattened field ranges: it copies the receiver words into a distinct
result frame, then copies the replacement's complete child range into the
selected field. It admits only scalar/reference word layouts and validates the
field's identity, type, offset, width, and checked word metadata. This follows
the C++ `RecordUpdate` copy-then-replace contract while preserving the old
record value.

The selector also admits off-entry loads after multiple stores when every
store occurs in the entry block. All such stores execute before control leaves
that block, so a later block observes the final assignment generation. Stores
in non-entry blocks remain outside this inline boundary.

An isolated ARM64 interpreter/native fixture updates `holder.envelope.request`
through two nested projected replacements. It keeps the original value,
creates the replacement string, performs a second 2,200-concatenation pressure
loop after the update, then verifies the old and new reference leaves. Both
engines return `42`; the selector admits both nested updates and their
replacement values, and native-value collection debt is cleared. The nested
module and the existing flat scalar copy-on-write regression both pass. See the
[nested projected-update result]
(evidence/runtime-backend-validation/native-inline-nested-reference-record-replace-arm64-20261128-r1/result.md)
and its [fixed acquisition contract]
(evidence/runtime-backend-validation/native-inline-nested-reference-record-replace-arm64-20261128-r1/acquisition.md).

This implementation subcheck adds no ledger row or point: V3-05 remains
**0/1**, and the sole ledger remains **28/29 (96.55%)**. General aggregate
copy-on-write, tagged records, suspension/resume, and the frozen service and
ARM64 performance gates remain open.

### V3-05 nested reference-record continuation check (2026-11-28)

The checked continuation layout spills every flattened scalar/reference word
of an admitted inline record under its source ABI tag. Safepoint root maps
publish the record's managed-reference leaves, not its stack-frame address.
The isolated ARM64 fixture holds `Envelope { request: Request { score, label
} }` across `await fetch()`, performs 2,200 allocating string concatenations
after resume, and then reads both nested fields. Selector assertions require
the reference-bearing `Envelope` local to remain inline and live across the
suspension; interpreter and Cranelift both return `22`. The test runs in its
own process with a fresh package, host, environment, and scratch directory.

This confirms only the bounded single-origin scalar/reference continuation
path. Tagged layouts, multi-origin suspended Phi values, general aggregate
copy-on-write, the frozen service workload, and ARM64 performance parity remain
open. The subcheck adds no ledger point: V3-05 remains **0/1**, and the sole
ledger remains **28/29 (96.55%)**. See the [nested reference continuation
result](evidence/runtime-backend-validation/native-inline-nested-reference-continuation-arm64-20261128-r1/result.md)
and [acquisition contract](evidence/runtime-backend-validation/native-inline-nested-reference-continuation-arm64-20261128-r1/acquisition.md).

### V3-05 full VJBlog ProcessHost route and callback check (2026-11-28)

A fresh ARM64 isolated module runs the complete VJBlog application route
constructor with its real database, schema readiness, JWT setup, API policy,
origin/discovery and media-style inputs, web ingress, and production `ProcessHost`.
Interpreter and Cranelift each serve `/health`, `/api/posts`, and `/api/metadata`
over loopback, return HTTP 200 JSON, and shut down through the host's graceful
signal path. The private database is restored before each engine and remains
byte-for-byte equal to the immutable seed after shutdown.

The earlier Cranelift failure was a mismatched frame decision: lowering used
callable targets and frame-return facts to inline a `RuntimeConfig` local, but
continuation layout recomputed selection without those facts. It therefore
spilled a stack-frame address as a heap handle. The invalid payload was
`0x435f474f4c424a56`, the first eight bytes of `VJBLOG_CLIENT_DIST`. The fix
computes one checked inline-record selection per declaration and feeds that
same result to continuation layout and Cranelift lowering. The isolated module
now passes after this correction. Its startup wait also has a 30-second bound
and sends graceful shutdown on failure, so a slow cold start cannot leave the
isolated process hanging.

This is a correctness and lifecycle subcheck, not the frozen ten-triplet
`vjblog/api.vj` acquisition. It awards no point and changes no denominator:
V3-05 remains **0/1**, and the sole ledger remains **28/29 (96.55%)**. See the
[isolated acquisition contract](evidence/runtime-backend-validation/vjblog-full-process-host-route-callback-arm64-20261128-r1/acquisition.md)
and [result](evidence/runtime-backend-validation/vjblog-full-process-host-route-callback-arm64-20261128-r1/result.md).

### V3-05 async typed-parameter frame screen (R185, 2026-11-29)

The isolated one-pair ARM64 screen passed response replay, database-state,
producer-identity, and graceful-shutdown checks. It did not pass performance:
Rust Cranelift/C++ ratios were throughput **0.2316**, startup **16.7976**, p95
**3.5853**, CPU/response **4.1896**, and peak RSS **0.8908**. The first four
metrics fail even this diagnostic screen; one pair cannot establish the final
confidence bounds. Rust interpreter ratios were 1.3778 throughput, 1.1954
startup, 0.6583 p95, 1.4294 CPU/response, and 0.4265 peak RSS; its startup and
CPU/response remain below the required parity.

The paired 65,536-request profile records 1,186 nested native task-creation
occurrences among 1,711 Cranelift task-tree samples, plus 556
`native_struct_field` and 548 `sweep_native_values_if_due` sample occurrences.
These stack counts overlap. Source comparison confirms that Rust recursively
starts async children inside `native_create_task`, whereas C++ appends child
typed frames to the active job and advances the deepest frame iteratively.
This is the next root-level scheduler boundary to refactor; the profile does
not prove it is the only performance cause. The acquisition and complete
diagnostic report are preserved in
[`R185 evidence`](evidence/runtime-backend-validation/vjblog-rust-cpp-async-typed-parameter-frame-arm64-20261129-r185/).
R185 adds no acceptance row or point: V3-05 remains **0/1** and the sole ledger
remains **28/29 (96.55%)**.

### V3-05 explicit Rust async activation stack and formal ARM64 re-acquisition (R186)

Rust Cranelift async calls now return a child activation boundary to an
iterative owner loop instead of recursively advancing the child through the
native-call helper. The owner preserves parent continuation frames, cancellation
scope, and safepoint roots while it drives the child; the native ABI status is
version 5 and explicitly identifies this activation boundary. Isolated tests
cover call ordering, heap roots over suspension, resumed child chains, a
256-deep async chain, and the shared C ABI layout.

The frozen ten-triplet ARM64 V3-05 re-acquisition passed replay and shutdown
for nine complete pairs. Pair 10 failed at the C++ process observer with
`Invalid task accounting or Mach timebase`, leaving the required RSS sample
unavailable. R186 is therefore incomplete and earns no point. The nine-pair
descriptive medians show that the refactor alone is insufficient: Cranelift
ratios were throughput 0.2276, startup 19.0719, p95 4.5452, and CPU/response
4.2666; interpreter CPU/response was 1.4254. These are not confidence
intervals and do not meet V3-05. The exact failure, raw measurements, and
evidence budget are recorded in the [R186 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-async-frame-parity-arm64-20261129-r186/result.md).
The sole ledger remains **28/29 (96.55%)**, with V3-05 **0/1**.

### V3-05 current ARM64 hot-path diagnostic (R187)

R187 replayed 65,536 public-read responses per producer in one isolated ARM64
triplet and captured native samples from all three processes. Its descriptive
Rust/C++ ratios were: interpreter throughput 1.1614, startup 0.8622, p95
1.0211, CPU/response 1.2836, and peak RSS 0.4152; Cranelift throughput
0.3194, startup 17.8520, p95 3.2417, CPU/response 4.4420, and peak RSS
0.8778. This one-pair diagnostic does not establish the frozen V3-05
confidence bounds, and the observed Cranelift performance remains below the
required parity.

R187 confirms nested `native_create_task -> start_native_task_immediately ->
advance_native_task_with_owner` stacks remain on the Cranelift request path.
The Rust compiler currently emits resumable call continuations only for async
callers, so an async child called from a synchronous native function is driven
recursively before its caller continues. C++ instead appends the async child
frame to its active job. A synchronous helper cannot safely use only the
existing async-task continuation: its function identity and live state are not
owned by the outer task activation. The required Rust change is an explicit
checked-CFG call-frame stack, so both synchronous calls and async child
activations are advanced by one iterative owner while retaining typed return
destinations and per-frame live roots. The [R187 acquisition contract and
result](evidence/runtime-backend-validation/vjblog-rust-cpp-current-hotpath-arm64-20261129-r187/)
contain the isolated samples and replay evidence. R187 adds no point or module;
the sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.

### V3-05 production route callback continuation typing (R190)

The isolated ARM64 VJBlog route callback test now passes for both the Rust
interpreter reference and Cranelift. It exercises the real `compileRoutes` and
`dispatch` route flow, callback delivery, task completion, and response
assertions. The root cause was that dynamic-call continuation result
restoration required exactly one known synchronous activation target. The real
router has multiple checked synchronous activation candidates sharing the
same result contract; lowering now admits this path only when every candidate
is a checked synchronous activation, preserving the checked nested task result
type through resume.

The isolated module command and raw output are recorded in the [R190
acquisition](evidence/runtime-backend-validation/vjblog-rust-response-await-handle-arm64-20261129-r190/).
This is a correctness subcheck, not a performance measurement or ledger point.
The sole ledger remains **28/29 (96.55%)** and V3-05 remains **0/1**; its
frozen ARM64 performance thresholds still have to pass for both Rust
producers.

### V3-05 current ARM64 hot-path diagnostic (R191)

R191 acquired one isolated C++/Rust interpreter/Rust Cranelift triplet on the
65,536-request public-read source workload. Response replay and graceful
shutdown passed for all producers. Rust interpreter/C++ ratios were 1.1514
throughput, 0.8936 startup, 1.0362 p95, 1.3018 CPU/response, and 0.4129 peak
RSS. Rust Cranelift/C++ ratios were 0.3189, 21.6186, 2.8515, 4.6022, and
1.1913 respectively. One pair is diagnostic only and does not meet the frozen
ten-pair confidence-bound gate.

The Cranelift process sample attributes 661 request-path samples to per-capture
Rust helper extraction and re-encoding, and 564 to nominal-field helper access;
these stack counts overlap. The C++ reference borrows closure captures once and
publishes them directly into a typed child frame, while Rust calls a helper for
each capture and round-trips each through `RuntimeValue`. Batched, checked
capture publication is the next causal refactor candidate. The field-helper
path remains a separate measured cost. Full metrics, producer identities, and
samples are recorded in the [R191 result](evidence/runtime-backend-validation/vjblog-rust-cpp-current-hotpath-arm64-20261129-r191/result.md)
and its acquisition directory. R191 adds no module or point: the sole ledger
remains **28/29 (96.55%)**, V3-05 **0/1**.

### V3-05 batched closure capture implementation and checks (R192–R194)

R192 replaces per-capture helper crossings with one checked batch extraction
for each captured closure invocation. Four isolated ARM64 correctness modules
pass: dynamic function-array closure dispatch, route closure capture of a
database value, shared-cell identity/mutation, and a Task capture retained over
GC and resumed. The GC check observed 2 collections in each backend, reclaiming
2,042 interpreter values and 2,045 Cranelift values. These checks cover only
their registered contracts.

R194's one-triplet public-read source-lane screen completed response replay and
graceful shutdown. Cranelift/C++ ratios were throughput 0.3314, startup
18.1200, p95 2.7950, CPU/response 4.2677, and peak RSS 1.1837. Against the
separate R191 one-triplet observation, all five values moved in the favorable
direction, but cross-run single samples cannot attribute causality or satisfy
the frozen confidence bounds. The candidate remains far from C++ on the
workload; interpreter CPU/response is 1.2495x C++. The ten-pair ARM64 V3-05
gate remains mandatory for both Rust producers. R192–R194 add no module or
point; the sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**. See
[R192](evidence/runtime-backend-validation/vjblog-rust-native-batched-closure-captures-arm64-20261129-r192/result.md),
[R193](evidence/runtime-backend-validation/vjblog-rust-native-batched-closure-capture-lifecycle-arm64-20261129-r193/result.md), and
[R194](evidence/runtime-backend-validation/vjblog-rust-native-batched-closure-captures-arm64-20261129-r194/result.md).

### V3-05 flattened owner-record materialization checks (R195)

Rust Cranelift now resolves a complete nested owner-record tree through one
checked helper batch before publishing scalar and reference leaves into the
caller-owned typed frame. The helper validates each record owner identity,
parent-output edge, field index, field type, and returned ABI tag. Three
isolated ARM64 modules pass: flat reference-bearing call arguments, a nested
record passed after async resume, and reference-field survival through 2,200
allocating concatenations inside the typed-frame callee. These modules validate
correctness and GC visibility only. They add no V3-05 point; the sole ledger
remains **28/29 (96.55%)**, V3-05 **0/1**. See the [R195 result]
(evidence/runtime-backend-validation/vjblog-rust-native-batched-record-fields-arm64-20261129-r195/result.md).

### V3-05 flattened owner-record materialization ARM64 screen (R196)

The isolated public-read triplet completed response replay, database-state, and
clean-shutdown checks for 65,536 requests per producer. Cranelift/C++ ratios
were throughput 0.3199, startup 22.5384, p95 2.8683, CPU/response 4.5909, and
peak RSS 1.2255. Interpreter/C++ ratios were 1.1441, 0.9355, 1.0454, 1.2987,
and 0.4181. This single pair is diagnostic, not statistical acceptance or
causal attribution. Its native ARM64 sample places the next actionable cost at
closure-capture extraction and `encode_host_result` conversion (715 and 709
nested samples; counts overlap); the record-tree helper is not a dominant
sampled frame. Continue from the C++ typed capture-to-frame ownership path.
R196 adds no module or point: the sole ledger remains **28/29 (96.55%)** and
V3-05 remains **0/1**. See the [R196 result](evidence/runtime-backend-validation/vjblog-rust-native-batched-record-fields-arm64-20261129-r196/result.md)
and its frozen acquisition plan and raw profiles.

### V3-05 native-value sweep-budget formal ARM64 re-acquisition (R292–R293)

R292 compared one isolated Rust Cranelift sweep-budget candidate with its
previous Rust Cranelift producer over three ARM64 pairs. Raising the minimum
allocation-debt floor from 1,024 to 8,192 reduced CPU per response by 16.50%
(median ratio 0.8350, 95% interval [0.8256, 0.8382]) while peak RSS remained
within the screen's 1.05 upper bound. The candidate passed its isolated
correctness and response/resource checks. This is a causal improvement against
the prior Rust Cranelift producer, not C++ parity or a V3-05 acceptance.

R293 completed the frozen ten-triplet comparison of C++, the current Rust
interpreter, and the R292 Rust Cranelift candidate. All 30 runs validated
4,096 response bodies and headers, preserved the seed database and row counts,
shut down gracefully, and used unique per-run mutable environment and output
paths. The evidence archive was 196,482,441 bytes, below its 512 MiB cap.
Against C++, Rust interpreter ratios (median, paired 95% interval) were:
throughput 1.3452 [1.3228, 1.3551], startup 0.9293 [0.9173, 0.9696], p95
0.8175 [0.7726, 0.8416], CPU/response 1.4413 [1.4279, 1.4670], and peak RSS
0.4214 [0.4205, 0.4220]. It failed only the CPU/response bound. Cranelift
ratios were throughput 1.0494 [1.0421, 1.0620], startup 1.6003 [1.5078,
1.6332], p95 1.1687 [1.1039, 1.1890], CPU/response 1.6110 [1.5916, 1.6293],
and peak RSS 0.6463 [0.6439, 0.6475]; it failed startup, p95, and CPU/response.
The sweep-budget change is retained for its bounded local benefit, but the
formal results do not justify further interval tuning. Keep Rust collection
ownership, root discovery, and memory caps unchanged. Next, profile these exact
producers in isolated native ARM64 runs and attribute remaining CPU cost across
shared runtime helpers and backend-specific execution before selecting another
causal change; handle Cranelift startup as a separate compilation boundary.
No C++ change is justified by this comparison. R293 adds no module or point;
the sole ledger remains **28/29 (96.55%)**, with V3-05 **0/1**. See the
[R292 architecture and acquisition records](evidence/runtime-backend-validation/vjblog-rust-native-sweep-budget-arm64-20261130-r292/architecture-plan.md),
[R292 causal result](evidence/runtime-backend-validation/vjblog-rust-native-sweep-budget-arm64-20261130-r292/result.md),
[R293 frozen comparison contract](evidence/runtime-backend-validation/vjblog-rust-native-sweep-budget-formal-arm64-20261130-r293/acquisition-plan.md),
and [R293 formal result](evidence/runtime-backend-validation/vjblog-rust-native-sweep-budget-formal-arm64-20261130-r293/result.md).

### V3-05 current-source ARM64 correctness stop (R265)

The frozen ten-triplet acquisition stopped during pair 1 when Rust Cranelift
failed the `/api/posts` response contract: `x-content-type-options: nosniff` was
missing. C++ and the interpreter completed their 4,096-response runs, but no
triplet completed, no confidence interval was computed, and the unpaired values
are not parity evidence. The stop rule was honored: zero complete pairs and
26,379,825 retained bytes, below the 512 MiB limit. R265 was not retried.

An isolated callback reproduction identified the owner-boundary cause. Rust's
synchronous typed-frame parameter selector admitted a `Route` containing a
tagged callable `handler`; the owner-form materializer cannot flatten callable
tagged leaves. The route callback failed before response generation. See the
[R265 result](evidence/runtime-backend-validation/vjblog-rust-cpp-current-post-r264-arm64-20261130-r265/result.md),
[frozen acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cpp-current-post-r264-arm64-20261130-r265/acquisition-plan.md),
and [raw summary](evidence/runtime-backend-validation/vjblog-rust-cpp-current-post-r264-arm64-20261130-r265/raw/summary.json).

### V3-05 callable record parameter ABI selector/materializer alignment (R266-02)

Rust parameter selection now requires the entire record shape to be supported
by owner-form materialization. A callable tagged leaf therefore keeps the
checked owner ABI instead of receiving a typed-frame parameter ABI that only
works when the caller value happens to be inline. C++ already passes this route
value through its owner-managed record contract, so no C++ source change was
needed.

The isolated selector regression asserts that a nested callable `Envelope` is
not selected for typed-frame parameters and that interpreter/Cranelift return
the same integer from the same checked CFG. The real VJBlog `/api/posts` HTTP
callback test also passes, including native Task entry, continuation, response,
and owner-retirement checks. R266-02 is a correctness subcheck only; it adds no
ledger row or point. The sole ledger remains **28/29 (96.55%)**, and V3-05
remains **0/1**. R267 completed the unchanged ARM64 V3-05 workload with the
rebuilt post-fix producers; all ten triplets passed functional and cleanup
checks, but the frozen performance gates did not pass. Interpreter failed only
CPU/response at 1.439x C++; Cranelift passed only RSS, with throughput 0.197x,
startup 1.568x, p95 5.125x, and CPU/response 4.850x C++. The thresholds, sample
count, and stop rules remain those frozen in R245. R267 adds no ledger point:
the sole ledger remains **28/29 (96.55%)**, and V3-05 remains **0/1**.

See the [R266-02 module plan](evidence/runtime-backend-validation/vjblog-callable-record-parameter-fallback-arm64-20261130-r266-02/module-plan.md)
and [result](evidence/runtime-backend-validation/vjblog-callable-record-parameter-fallback-arm64-20261130-r266-02/result.md).

See the [R267 acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cpp-callable-abi-fixed-arm64-20261130-r267/acquisition-plan.md)
and [quantitative result](evidence/runtime-backend-validation/vjblog-rust-cpp-callable-abi-fixed-arm64-20261130-r267/result.md).

The active formal parity entry points now acquire one host-wide ARM64 comparison
lease before setup and hold it until the complete acquisition exits. The base,
R265, and R267 scripts use the same OS advisory lock; the lock implementation
is included in each source manifest, and a concurrent-process test confirms the
measured sections do not overlap. A waiting comparison begins only after the
current comparison releases the lease. This gate serializes these comparison
scripts with one another; it does not treat unrelated user activity as a test
failure.

### V3-05 current-source ARM64 performance result and next root-cause split (R267–R268)

R267 is the first complete ten-triplet comparison after the Rust route ABI fix.
All 30 runs passed replay, response/body/header validation, database-state
preservation, and graceful shutdown. The Rust interpreter passed throughput,
startup, p95, and RSS but missed CPU/response at 1.439x C++. Cranelift passed
RSS only: throughput was 0.197x C++, startup 1.568x, p95 5.125x, and
CPU/response 4.850x. The evidence is a performance failure, not a measurement
or correctness failure; no threshold or denominator changed.

R268 attempted current-source request attribution on the exact R267 Cranelift
binary. Its first isolated 65,536-request run completed response replay,
database preservation, and graceful shutdown, and retained a valid ARM64
`sample` output. The diagnostic acquisition is nevertheless **failed**: its
R256 owner analyzer requires a code map that the current producer does not
emit, so the planned three-profile aggregation did not run. The retained
single-profile stack places 694/2,254 main-thread samples in
`native_struct_field`, including 562/2,254 below native-value sweep and runtime
graph marking. This is a preliminary boundary signal, not a stable estimate,
causal result, or V3-05 acceptance.

Current-source inspection gives a concrete Rust/C++ boundary to fix and
validate. Rust Cranelift emits `native_struct_field` when a checked field
projection is outside the admitted inline layout; the owner helper enters the
safepoint/root path and may mark the runtime graph. The C++ component's
admitted `RecordRead` projects the checked child span from its typed frame. The
audited C++ projection has no identified semantic defect. Preserve that
corrected contract and fix Rust at its owning representation boundary, rather
than changing GC cadence or weakening owner/root checks. R256 remains historical
context only because it predates R266-02 and does not account for inclusive
runtime frames.

The chosen architecture is already frozen in R258: one immutable checked frame
plan owns flattened value layout, call/return ABI, continuation spill/restore,
root publication, and code-cache identity. The next code slice resumes that
plan by tracing which public-read checked record projections still choose the
owner helper, then extending the canonical frame representation only where the
complete value, escape, and root contract is proven. Retain owner materialize-
and-validate behavior at actual host, dynamic-call, or externally retained
boundaries. Reuse existing isolated semantic and lifetime receipts; add a
module only for a newly admitted contract. A separate startup attribution is
still required before changing startup compilation policy, but it does not
block work on this request-path boundary.

The architectural comparison informs the investigation without dictating a
transplant: C++ emits native code for a checked component function on first
entry and executes it over typed frame spans; Rust's Cranelift producer
retains the interpreter task scheduler, schedules a catalog compiler, defers
function lowering, and enters generated code through task-step/runtime
boundaries. Cranelift compiles functions independently, while mature runtimes
such as Wasmtime explicitly trade compilation latency against generated-code
speed. The Go GC guide's transferable principle is lifetime-based stack/frame
storage for non-escaping values, not its collector or pacing policy. Those
references support isolating compilation, dispatch, representation, and GC
costs; they do not prove a VJ root cause.

See the [R267 current-source result](evidence/runtime-backend-validation/vjblog-rust-cpp-callable-abi-fixed-arm64-20261130-r267/result.md),
the [R268 acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-request-attribution-arm64-20261130-r268/acquisition-plan.md),
and the [R268 retained diagnostic result](evidence/runtime-backend-validation/vjblog-rust-cranelift-request-attribution-arm64-20261130-r268/result.md).

### V3-05 Rust native execution-frame architecture freeze (R258)

Before further implementation, R258 freezes the next architecture: replace
Rust Cranelift's scalar-only/owner-handle aggregate path with one immutable
checked typed-frame plan shared by lowering, synchronous call/return, async
continuation spill/restore, safepoint roots, and code-cache identity. Keep
identity-bearing objects in their owners; keep
non-escaping nominal records in typed frame words; materialize owner values only
at real host, dynamic-call, or external-retention boundaries. Current Rust
source already contains an iterative task owner and sync-activation
classification, so R187's recursion finding is historical evidence; the exact
current call paths must be audited before changing that owner. The C++
typed-frame path is a structural and behavioral reference, not an unquestioned
oracle: its layout admission, copy/update, rooting, and failure semantics must
be checked against the language contract and interpreter, and any discovered
C++ defect is fixed at its owning boundary before Rust adopts the corrected
contract.

The choice follows the measured broad helper/aggregate boundary in R167/R173,
the distributed exact-owner attribution in R256, and the rejection of narrow
scalar-record optimization in R169. R185/R187 remain historical scheduler
diagnostics until their call path is matched to the current source. It does not
repeat R257's collection-cadence experiment. Go escape
analysis/stack placement and Rust's compiler-generated async state machine with
executor-owned polling support these lifetime/ownership principles; V8's
generational/concurrent collector is not transplanted because it relies on
moving/concurrent collection machinery and barriers that do not fit the current
stable-handle safepoint runtime. R258's frozen implementation boundaries,
isolated correctness modules, ARM64 causal screen, formal five-metric gate, and stop rules are in the [R258 architecture plan]
(evidence/runtime-backend-validation/vjblog-rust-typed-frame-architecture-arm64-20261129-r258/architecture-plan.md).

The R258 architecture freeze added no ledger row or point. The sole ledger
remains **28/29 (96.55%)**, and V3-05 remains **0/1**. Its first isolated
owner-contract subcheck,
R258-01, has since passed for immediate sync-to-async child settlement on the
same checked CFG in the Rust interpreter and Cranelift. It adds no point; the
remaining call/return audit cases, C++ comparison, typed-frame implementation,
and formal V3-05 performance gate remain open. See the [R258-01 receipt]
(evidence/runtime-backend-validation/vjblog-rust-sync-activation-eager-settlement-arm64-20261129-r258-01/result.md).

R258-02 adds one frozen isolated pending-child subcheck. A sync leaf and parent
continue after the async child reaches its first pending await; after the root
awaits it, the child resumes. The Rust interpreter and Cranelift both returned
the expected event/result encoding `13452042`. This closes only that current
owner path and adds no point. Dynamic targets, cancellation/error propagation,
GC-root lifetime, the remaining C++ audit, and typed-frame implementation stay
open. The reviewed C++ record-projection and root-pruning paths have no
identified defect so far; that partial source review does not establish full
C++ correctness. See the [R258-02 receipt]
(evidence/runtime-backend-validation/vjblog-rust-sync-activation-suspension-arm64-20261129-r258-02/result.md).

R258-03 passed the isolated cancellation slice: a suspended async child created
through a sync leaf/parent chain returns `Cancelled`, executes its registered
defer exactly once, and leaves both interpreter and native sessions able to run
a recovery function. R258-04 passed the statically collected multi-target async
call case through the same sync activation chain; both producers selected the
second target and returned the frozen value `2041`. These subchecks add no
ledger points. See the [R258-03 receipt]
(evidence/runtime-backend-validation/vjblog-rust-sync-activation-cancellation-arm64-20261129-r258-03/result.md)
and [R258-04 receipt]
(evidence/runtime-backend-validation/vjblog-rust-sync-activation-dynamic-target-arm64-20261129-r258-04/result.md).

R258-05 fixed the tagged continuation root-map contract at its owning frame
layout boundary: optional-string headers use a non-root integer slot and their
nullable payloads use heap-handle slots. Its isolated ARM64 module verifies the
layout mapping, async projection admission, and present/absent root behavior.
Generated spill/restore across an actual suspension remains unverified, so this
subcheck adds no ledger point. See the [R258-05 receipt]
(evidence/runtime-backend-validation/vjblog-rust-tagged-continuation-frame-arm64-20261129-r258-05/result.md)
and [module plan]
(evidence/runtime-backend-validation/vjblog-rust-tagged-continuation-frame-arm64-20261129-r258-05/module-plan.md).

R258-06 then exercised the real async parameter owner path: a source-defined
`Request.message: string?` parameter was selected as a tagged projection root,
crossed one `await fetch()`, and yielded the same frozen result `42` in the
interpreter and Cranelift on the same checked CFG. This passes only the exact
parameter-rematerialization case; tagged locals and generated general spill/
restore remain open. No ledger point is added. See the [R258-06 receipt]
(evidence/runtime-backend-validation/vjblog-rust-async-tagged-record-parameter-arm64-20261129-r258-06/result.md)
and [module plan]
(evidence/runtime-backend-validation/vjblog-rust-async-tagged-record-parameter-arm64-20261129-r258-06/module-plan.md).

R258-07 made the current per-function frame plan the shared input to eager and
deferred lowering and compiled-code reuse. It now owns the immutable checked
layout registry, current direct-call/return ABI, suspension and call
continuation maps, inline-record selection, rematerialized parameters, and
safepoint roots; reuse rejects any unequal plan. Its isolated cache-identity
module passed for identical plans and for changed parameter ABI, return ABI,
and continuation layout. This is only the plan/cache consistency slice: the
scalar-only value selector is still present, and generated spill/restore,
broader typed-frame semantics, and C++ audit remain open. No V3-05 point is
added. See the [R258-07 receipt]
(evidence/runtime-backend-validation/vjblog-rust-function-frame-plan-cache-arm64-20261129-r258-07/result.md)
and [module plan]
(evidence/runtime-backend-validation/vjblog-rust-function-frame-plan-cache-arm64-20261129-r258-07/module-plan.md).

R258-08 and R258-09 verified that Cranelift lowering consumes the unified
direct-call frame ABI on real checked CFGs: `Request { score, label }` passes
through the selected frame parameter and returns `59`; `Response { code,
message }` passes through the selected frame return and returns `42`. The
interpreter and Cranelift agree in both independent processes. These cover only
the specific statically resolved parameter and return paths. They add no
V3-05 points. See [R258-08]
(evidence/runtime-backend-validation/vjblog-rust-direct-record-parameter-arm64-20261129-r258-08/result.md)
and [R258-09]
(evidence/runtime-backend-validation/vjblog-rust-direct-record-return-arm64-20261129-r258-09/result.md),
each with its own frozen module plan and raw output.

R258-10 passed an independent ARM64 local-frame lifecycle module: absent and
present `string?` record fields survived one pending await and 2,200
post-resume string allocations; interpreter and Cranelift both consumed the
completion event and returned `42`. The typed-frame selector, constructor,
continuation map, root publication, and projection now share this supported
tagged layout. This is one shape only and adds no ledger point. See the
[R258-10 receipt]
(evidence/runtime-backend-validation/vjblog-rust-local-tagged-record-suspend-arm64-20261129-r258-10/result.md)
and [module plan]
(evidence/runtime-backend-validation/vjblog-rust-local-tagged-record-suspend-arm64-20261129-r258-10/module-plan.md).

R258-11 passed an independent ARM64 unique-local update module. A local
optional-string record was updated through present, absent, and present values,
then retained through 2,200 string allocations; interpreter and Cranelift both
returned `42`. The change is limited to an unaliased local with checked
ownership and update ordering: its two-word tagged field is written as a
nullable handle payload plus the canonical heap-handle header. This does not
cover shared or aliased mutation, nested tagged records, or general
copy-on-write, and adds no ledger point. See the [R258-11 receipt]
(evidence/runtime-backend-validation/vjblog-rust-local-tagged-record-update-arm64-20261129-r258-11/result.md)
and [module plan]
(evidence/runtime-backend-validation/vjblog-rust-local-tagged-record-update-arm64-20261129-r258-11/module-plan.md).

R258-12 passed an independent ARM64 direct-return module. Two synchronous
factories return a flat record with optional-string values present and null; the
caller retains both through 2,200 string allocations. Interpreter and Cranelift
return `42`, and selector assertions confirm both return through caller-owned
typed frames. The C++ `finish_call` path authenticates the result shape and
publishes non-scalar values through `publish_return_value`; no defect was found
in that reference contract. The Rust path copies the complete checked tagged
word range and uses the caller root map. This covers only flat optional-string
returns and adds no ledger point. See the [R258-12 receipt]
(evidence/runtime-backend-validation/vjblog-rust-tagged-record-direct-return-arm64-20261129-r258-12/result.md)
and [module plan]
(evidence/runtime-backend-validation/vjblog-rust-tagged-record-direct-return-arm64-20261129-r258-12/module-plan.md).

R258-13 passed the isolated ARM64 tagged-parameter direct-call module. Two
synchronous calls pass present and null optional-string records into the same
flat formal parameter; each callee allocates 2,200 strings before reading the
fields. The selector chose parameter 0 for typed-frame passing, and the
interpreter and Cranelift both returned `42`. C++ freezes direct call sites
after checking argument count and exact formal shape, then transfers the
authenticated frame value; no mismatch was found in this contract. This covers
only flat optional-string parameters and adds no ledger point. See the
[R258-13 receipt]
(evidence/runtime-backend-validation/vjblog-rust-tagged-record-direct-parameter-arm64-20261129-r258-13/result.md)
and [module plan]
(evidence/runtime-backend-validation/vjblog-rust-tagged-record-direct-parameter-arm64-20261129-r258-13/module-plan.md).

R258-14 passed the isolated ARM64 copied-record update module. It copies a flat
record containing an integer and `string?`, replaces only the copied local's
optional-string field, and keeps both values live across 2,200 string
allocations. The original retains `"kept"`, the copy remains null, both local
slots are selected for typed frames, and the interpreter and Cranelift each
return `42`. The Rust selector previously compared the root record's SSA ID to
the raw `StoreLocal` input ID, rejecting a copy whose input was a proven
`LoadLocal` origin; local stores also reused that input frame address. It now
accepts only the proven origin mapping and gives each selected local its own
checked frame storage, copying all checked words before binding the local.
C++'s corresponding `RecordUpdate` authenticates source/destination shape and
word count, stages a copy, then replaces the checked field span; no defect was
found in this bounded C++ contract. Existing scalar local-copy and
copy-on-write modules also pass after this selector change. The initial
selector failures and final passing run are retained in the [R258-14 evidence
directory](evidence/runtime-backend-validation/vjblog-rust-tagged-record-copy-on-write-arm64-20261129-r258-14/).
This is a V3-05 subcheck, not a new ledger row: the sole ledger remains
**28/29 (96.55%)**, and V3-05 remains **0/1**.

R258-15 passed the isolated ARM64 copied-record array-value module. After
copying a flat record with an array field and updating the copied scalar field,
the workload retained both records through 2,200 string allocations and then
updated the source array binding. Both record fields kept the original array
value, while their scalar values remained independent; interpreter and
Cranelift returned `42`. This matches Rust `Arc::make_mut` and C++
`ValueStore::array_set`, which allocate an updated array value for the changed
binding. The earlier identity-based expectation was invalid for VJ arrays and
is retained in the attempt logs; no runtime discrepancy was found. See the
[R258-15 receipt]
(evidence/runtime-backend-validation/vjblog-rust-record-array-value-semantics-arm64-20261129-r258-15/result.md)
and [module plan]
(evidence/runtime-backend-validation/vjblog-rust-record-array-value-semantics-arm64-20261129-r258-15/module-plan.md).
This adds no ledger point: the sole ledger remains **28/29 (96.55%)**, and
V3-05 remains **0/1**.

### V3-05 nested tagged parameter across suspension and collection (R259-01)

The isolated ARM64 module admitted a recursively flattened `Request` parameter
containing a nested `string?`, suspended once on a host event, then created and
discarded 2,200 captured closures to exercise managed-heap collection before
reading the nested payload. The checked liveness facts marked the parameter
slot live across suspension. Interpreter and Cranelift each waited for exactly
one event, returned **42**, and recorded **2 collections / 2,043 reclaimed
objects**. This validates the bounded nested tagged parameter spill/root path;
it does not cover arbitrary nested tagged records, mutation, returns, complete
typed-frame migration, or performance parity. C++ inspection found no defect
in its corresponding checked shape/root handling for this contract, so no
change was warranted. See the [R259-01 result]
(evidence/runtime-backend-validation/vjblog-rust-nested-tagged-record-frame-arm64-20261129-r259-01/result.md)
and [module plan]
(evidence/runtime-backend-validation/vjblog-rust-nested-tagged-record-frame-arm64-20261129-r259-01/module-plan.md).
R259-01 is a V3-05 subcheck and adds no ledger point: the sole ledger remains
**28/29 (96.55%)**, with V3-05 **0/1**.

### V3-05 nested tagged local across suspension and collection (R260-01)

The isolated ARM64 module constructed a nested tagged `Request` local inside
the async function, suspended once, then allocated and discarded 2,200 captured
closures before reading `Request.note.message`. Selector assertions confirmed
the local uses the typed frame; async liveness confirmed its slot crosses the
suspension. Interpreter and Cranelift each waited for exactly one host event,
returned **42**, and recorded **2 collections / 2,043 reclaimed objects**.
This closes the bounded local lifecycle slice alongside R259-01's parameter
slice; it does not establish arbitrary nested tagged layouts, updates, returns,
complete typed-frame migration, or performance parity. See the [R260-01 result]
(evidence/runtime-backend-validation/vjblog-rust-nested-tagged-local-frame-arm64-20261130-r260-01/result.md)
and [module plan]
(evidence/runtime-backend-validation/vjblog-rust-nested-tagged-local-frame-arm64-20261130-r260-01/module-plan.md).
R260-01 adds no ledger point: the sole ledger remains **28/29 (96.55%)**, with
V3-05 **0/1**.

### V3-05 C++/Rust callable-field ownership audit (R261)

The C++ checked layout classifies function values as reference-bearing words.
`ComponentValueAccess` reconstructs them with the owning value arena, and
`ComponentCollection` resolves closure references through the joint
environment owner and walks captures using their checked layouts. The scoped
record-update and callable-root source audit found no C++ contract defect.
Rust uses its own compatible callable ABI: function tag, zero auxiliary word,
and a closure-reference marker in the payload; safepoint decoding restores the
owner handle before collection. Rust's checked frame registry already assigns
two words to function fields. At the time of this source audit, inline
projection admitted optional strings but not callable values. This was an
incomplete Rust representation boundary, not evidence of incorrect closure
lifetime behavior. R261-01 below implements and verifies one synchronous local
path; R261-02 adds one async continuation spill/restore case, and R261-03 adds
one unique synchronous local field update. Task values remain owner-managed
until their separate arena identity is represented. No C++ code change is
justified by this audit.

R261 is a source audit, not a correctness or performance module; it adds no
ledger row or point. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.
The detailed architecture comparison is recorded in
[`vj-rust-native-typed-frame-refactor-2026-11-28.md`](../design/vj-rust-native-typed-frame-refactor-2026-11-28.md#cross-runtime-architecture-check).

### V3-05 synchronous callable-field typed-frame and GC-root subcheck (R261-01)

Rust now admits a bounded synchronous local record containing a callable field
to the typed-frame path. Construction writes the checked function tag and
payload, projection reads the callable payload, and safepoint root publication
decodes closure references through the existing owner handle representation.
Task-valued records, async spills, callable field updates, and direct
parameter/return ABIs remain outside this admission. The C++ representation was
left unchanged because the source audit found its checked callable-root path
correct.

The isolated ARM64 module asserts that the callable record is selected for the
typed frame, constructs a capturing closure, allocates 2,200 additional
capturing closures, then projects and invokes the retained handler after
collection. Interpreter and Cranelift both return **42** and each performs
**2 collections**, reclaiming **2,042 objects**. The exact command and the
module's bounded acceptance contract are in the [R261-01 module plan]
(evidence/runtime-backend-validation/rust-callable-field-frame-arm64-20261130-r261-01/module-plan.md);
the [result receipt]
(evidence/runtime-backend-validation/rust-callable-field-frame-arm64-20261130-r261-01/result.md)
records the native target and measured counts.

R261-01 is a V3-05 correctness subcheck, not a ledger module or performance
claim. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.

### V3-05 async callable-field spill and root subcheck (R261-02)

Rust continuation spill tags now preserve callable record fields as an integer
metadata header followed by a `FUNCTION_ID` payload. The activation root
enumerator already recognizes closure-reference markers in that payload, so
the suspended frame retains closure ownership without treating header metadata
as a root. Selection admits the callable-containing local across suspension
only on the checked typed-frame path; Task fields and callable parameter,
return, and update paths remain owner-managed.

The isolated ARM64 module confirmed the `HandlerSlot` local is selected for a
typed frame and live across its single await. The workload allocated 2,200
additional captured closures after resume before invoking the retained
handler. Interpreter and Cranelift each waited for one host event, returned
**45**, and recorded **2 collections / 2,042 reclaimed objects**. The exact
command, frozen criteria, and measured result are in the [R261-02 module plan]
(evidence/runtime-backend-validation/rust-async-callable-frame-arm64-20261130-r261-02/module-plan.md)
and [result receipt]
(evidence/runtime-backend-validation/rust-async-callable-frame-arm64-20261130-r261-02/result.md).

R261-02 is a V3-05 correctness subcheck, not a ledger module or performance
claim. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.

### V3-05 callable-field typed-frame update and GC-root subcheck (R261-03)

The Rust local-record selector now uses the checked tagged-layout predicate
that admits callable locals when proving a unique local `StructSet`. The update
lowering writes the ABI tag derived from the checked field type, followed by
the callable payload. The previous owner-backed result came from the selector
calling the narrower optional-string projection predicate and from update
lowering hard-coding the heap-handle tag. No defect was found in the C++
callable ownership path.

The isolated ARM64 module constructs a mutable `HandlerSlot`, replaces its
capturing handler, allocates 2,200 captured closures, then invokes the updated
handler after managed-heap collection. The checked CFG contains the expected
`StructSet`, the selector chooses the local typed frame, and interpreter and
Cranelift both return **45** with **2 collections / 2,041 reclaimed objects**.
The exact contract and command are in the [R261-03 module plan]
(evidence/runtime-backend-validation/rust-callable-field-update-arm64-20261130-r261-03/module-plan.md);
the [result receipt]
(evidence/runtime-backend-validation/rust-callable-field-update-arm64-20261130-r261-03/result.md)
records the ARM64 run.

R261-03 is a V3-05 correctness subcheck, not a ledger module or performance
claim. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.

### V3-05 callable-record synchronous parameter frame subcheck (R262-01)

The checked-frame parameter selector now receives the static callable-target
facts available for each function. Previously it discarded those facts during
both parameter passes, causing its synchronous-call safety check to reject
statically resolved calls as unknown. The caller selector also omitted a
tagged local record whose only use was an already-proven direct-frame argument.
The bounded admission now requires that proven frame use and a supported
checked layout; lowering permits callable fields only for a selected direct
frame argument. Owner-form materialization remains unchanged, and async
parameter restrictions remain in force.

The isolated native ARM64 workload passed: `inspect` parameter 0 and the
caller's record argument were both selected for the checked direct-call frame.
While the captured callable remained in the record, the workload allocated
2,200 additional captured closures. Interpreter and Cranelift both returned
**45**, with **2 collections / 2,042 reclaimed objects** each. The existing
synchronous optional-string parameter and async tagged-parameter suspension
modules also passed independently. See the [R262-01 result receipt]
(evidence/runtime-backend-validation/rust-callable-record-parameter-arm64-20261130-r262-01/result.md)
and [module plan]
(evidence/runtime-backend-validation/rust-callable-record-parameter-arm64-20261130-r262-01/module-plan.md).

R262-01 is a V3-05 correctness subcheck, not a ledger module or performance
claim. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.

### V3-05 callable-record synchronous return frame subcheck (R263-01)

The checked direct-return ABI accepts a nominal record with a callable field.
Return eligibility uses a checked-layout predicate that admits callable
tag/payload words and recursively validates nested record fields. The
caller-owned typed frame receives the closure payload and publishes it through
the safepoint root decoder. R263-01 exercises the flat shape; R264-01 covers a
two-level nested shape. These checks do not establish arbitrary aggregate
returns.

The isolated native ARM64 module selected `makeSlot` for the direct-return ABI,
then kept its captured closure live while allocating 2,200 additional captured
closures. Interpreter and Cranelift both returned **45**, with **2 collections /
2,042 reclaimed objects** each. The existing optional-string return,
callable-record parameter, callable-field update, and async callable spill/root
modules passed independently. See the [R263-01 result receipt]
(evidence/runtime-backend-validation/rust-callable-record-return-arm64-20261130-r263-01/result.md)
and [module plan]
(evidence/runtime-backend-validation/rust-callable-record-return-arm64-20261130-r263-01/module-plan.md).

R263-01 is a V3-05 correctness subcheck, not a ledger module or performance
claim. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.

### V3-05 nested callable-record synchronous return frame subcheck (R264-01)

The recursive tagged-record layout predicate validates nested fields against
the same scalar/reference/tagged-leaf contract instead of reapplying the
optional-string-only predicate at each nested boundary. Constructor and field
projection origin tracking preserve the parent/child relation so the
caller-owned return selection includes the nested callable record. Tagged
header/payload words remain flattened and are decoded by the existing
safepoint root-publication path.

The isolated native ARM64 module returns an `Envelope` containing a
`HandlerSlot` with a captured closure. The caller retains the outer record
while allocating 2,200 additional closures, then invokes the nested closure.
Interpreter and Cranelift both return **45**, each with **2 collections / 2,042
reclaimed objects**. The flat callable-record return and nested
reference-record-return modules passed independently after this change. See
the [R264-01 result receipt]
(evidence/runtime-backend-validation/rust-nested-callable-record-return-arm64-20261130-r264-01/result.md)
and [module plan]
(evidence/runtime-backend-validation/rust-nested-callable-record-return-arm64-20261130-r264-01/module-plan.md).

R264-01 is a V3-05 correctness subcheck, not a ledger module or performance
claim. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**. The C++
`publish_return_value` path already validates and publishes structured values
through shared component value access; this audit found no C++ defect to repair
for this boundary.

R258-03 passed the isolated cancellation slice: a suspended async child created
through a sync leaf/parent chain returns `Cancelled`, executes its registered
defer exactly once, and leaves both interpreter and native sessions able to run
a recovery function. This adds no ledger point. The evidence is in the
[R258-03 receipt]
(evidence/runtime-backend-validation/vjblog-rust-sync-activation-cancellation-arm64-20261129-r258-03/result.md).

### V3-05 formal Rust/C++ ARM64 parity acquisition (R253)

The unchanged formal ten-triplet workload completed on native ARM64 for the
C++ component runtime, Rust specialized interpreter, and retained R252 Rust
Cranelift candidate. All 30 isolated producer runs passed response replay,
seed-database immutability, graceful shutdown, and producer identity checks.
The 196,185,588-byte archive is below the 536,870,912-byte limit.

| Rust producer | Throughput ratio [95% CI] | Startup ratio [95% CI] | p95 ratio [95% CI] | CPU/response ratio [95% CI] | Peak RSS ratio [95% CI] | Gate |
|---|---:|---:|---:|---:|---:|---|
| Specialized interpreter | 1.37486 [1.35632, 1.41089] | 0.92282 [0.83642, 0.97439] | 0.80785 [0.71678, 0.82230] | 1.41174 [1.30255, 1.44364] | 0.41160 [0.40897, 0.41642] | Fail: CPU/response |
| Cranelift | 0.19796 [0.19426, 0.20766] | 1.55669 [1.40379, 1.59300] | 5.00052 [4.66014, 5.35931] | 4.82211 [4.49910, 4.84668] | 0.60899 [0.60328, 0.61292] | Fail: throughput, startup, p95, CPU/response |

The gate demands all five bounds for both Rust producers. It remains
**unpassed**: V3-05 **0/1** and the sole ledger **28/29 (96.55%)**. R253 shows
the R252 change was not the full cause: the remaining Cranelift CPU cost is
4.82x C++, with p95 5.00x and throughput 0.198x. R251's current-owner profile
predates R252; it cannot select the next source change. Capture fresh isolated
ARM64 profiles against the exact R252 binary and pinned C++/interpreter controls
before deciding the next implementation architecture. See the [R253 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r253/result.md),
[frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r253/acquisition-plan.md),
and [raw acquisition summary](evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r253/raw/summary.json).

### V3-05 owner-attribution method correction (R254–R255)

R254 completed one isolated ARM64 diagnostic triplet with request replay,
database immutability, and clean-shutdown checks, but did not identify a
comparable CPU owner: C++ generated-code samples remained unresolved because
the producer's existing JIT code-range profile sink was not enabled. R254 also
copied the host environment into the profiler process; the trace metadata
captured sensitive inherited environment data. The raw trace bundles were
purged, the metadata environment sections were removed, and only value-free
purge receipts and nonsensitive derived evidence remain. R254 is invalid for
owner selection and adds no ledger point.

R255 completed three fresh rotating triplets under that frozen method. The
conservative bounds selected Rust Cranelift generated execution in all three
triplets: its excess lower bounds were 277,035.1, 277,064.7, and 278,216.6
ns/response against the 169,773.9 ns/response half-gap line; each exceeded
the largest competing owner upper bound (27,855.0–28,505.5 ns/response).
Rust interpreter execution was not selected. This establishes the broad
Cranelift execution owner but does not identify a particular generated
function. The retained TOCs have their environment sections removed and raw
trace bundles are absent. No production optimization has been selected or
implemented. R254 and R255 add no module or score: the sole ledger remains
**28/29 (96.55%)**, and V3-05 remains **0/1**. See the [R254 result]
(evidence/runtime-backend-validation/vjblog-rust-execution-cpu-ownership-arm64-20261129-r254/result.md),
[R255 architecture](evidence/runtime-backend-validation/vjblog-rust-execution-cpu-ownership-arm64-20261129-r255/architecture-plan.md),
the [R255 acquisition contract](evidence/runtime-backend-validation/vjblog-rust-execution-cpu-ownership-arm64-20261129-r255/acquisition-plan.md),
and [R255 quantitative result](evidence/runtime-backend-validation/vjblog-rust-execution-cpu-ownership-arm64-20261129-r255/result.md).

### V3-05 exact Cranelift function-owner attribution (R256)

R256 records exact Cranelift JIT function-body intervals from finalized
function pointers and their compiled code-buffer lengths, bound to checked CFG
declaration identities. The isolated ARM64 exact-range unit test and release
build pass. Its first service capture passed response replay, database
immutability, graceful shutdown, clock, and redaction checks, but showed that
only 127 ms of 17.297 s (0.7342%) of Cranelift task-step leaf-PC weight falls
inside exact JIT bodies. The remaining samples include native Rust helpers and
symbolized code outside the JIT, so a JIT-only coverage requirement cannot
answer the ownership question. R256 froze a three-profile method that
classifies exact JIT bodies, the exact producer `__TEXT` image, symbolized
outside-owned PCs, and unresolved weight without nearest-address guesses. All
three revised isolated profiles passed workload replay, database immutability,
clean shutdown, clock alignment, redaction, identity-set agreement, phase
coverage, and weight conservation. Candidate attribution coverage was 100%
in each profile; no PC was unresolved or ambiguously mapped. The same exact
JIT declaration or producer function did not exceed 50% of complete candidate
weight across all profiles, so R256 found distributed ownership and selected
no single root function. Exact JIT bodies accounted for 0.603–0.687%;
producer-image symbols 73.437–74.332%; unsymbolized producer-image PCs
9.373–10.067%; and symbolized PCs outside owned code 15.608–16.185%. The
largest repeatable exact producer symbols were `SipHasher::write`-family code
(16.02–16.25% per profile) and `hashbrown::HashMap::insert`
(9.84–10.16%). Source and stack attribution independently tie the latter to
`ExecutionState::mark_runtime_graph`; this is a measured cost location, not
proof of end-to-end savings from changing it. R256 is diagnostic only; the
sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**. See the
[R256 quantitative result](evidence/runtime-backend-validation/vjblog-rust-cranelift-function-owner-arm64-20261129-r256/result.md),
[R256 architecture](evidence/runtime-backend-validation/vjblog-rust-cranelift-function-owner-arm64-20261129-r256/architecture-plan.md),
[R256 acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cranelift-function-owner-arm64-20261129-r256/acquisition-plan.md),
and [R255 quantitative result](evidence/runtime-backend-validation/vjblog-rust-execution-cpu-ownership-arm64-20261129-r255/result.md).

### V3-05 native-value collection cadence (R257)

R256 passed attribution, but its distributed call tree still assigns
3.06–3.31% of complete Cranelift task-step candidate weight directly to
`NativeValueStore::sweep_unrooted`; the sweep invokes the full runtime-graph
root walk before it can reclaim native values. The source comparison shows a
policy mismatch: Rust's native-value minimum interval is 1,024 allocations,
while the current C++ product `ComponentHeap` has 262,144 entries and requests
a joint collection at `max(1,024, entries / 8)`, or 32,768 heap allocations.
The per-store adaptive Rust live-count term remains in place. R257 tested one
causal candidate: raise only the native-value minimum interval to the directly
corresponding C++ 32,768-allocation debt window. It does not change mark
algorithms, TaskArena/ManagedHeap policies, root enumeration, handle
validation, the collection ABI, or reclamation semantics. The exact bounds,
memory-risk handling, correctness modules, and causal stop rule are in the
[R257 architecture plan](evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/architecture-plan.md)
and [R257 acquisition contract](evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/acquisition-plan.md).
R201/R202 already rejected Task/Heap visited-set replacement and direct
heap-sweep reuse; R257 does not repeat either. The candidate passed all three
isolated correctness modules, but failed the R252 three-pair causal retention
screen: CPU per response improved by **39.5%** (candidate/control median
**0.6050**, 95% CI **[0.5715, 0.6095]**), throughput rose **76.2%** (median
**1.7621**, **[1.6715, 1.7742]**), and p95 fell **24.3%** (median **0.7572**,
**[0.6455, 0.8924]**). Peak RSS rose **6.2%** (median **1.0615**,
**[1.0118, 1.0672]**), exceeding the frozen **1.05** upper-bound limit. The
failure matches the policy tradeoff: delaying sweeps retains more uncollected
allocations. The rejected candidate is not retained; Rust's minimum interval
remains **1,024**. The frozen stop rule prohibits retuning this candidate or
proceeding to the unchanged ten-pair R253 V3-05 gate. R257 adds no ledger
point: the sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**. See the
[R257 result](evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/result.md),
[architecture plan](evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/architecture-plan.md),
and [acquisition contract](evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/acquisition-plan.md).

### V3-05 Rust/C++ ARM64 re-acquisition after cold-entry strategy change (R232)

The frozen ten-triplet public-read acquisition completed on native
`aarch64-apple-darwin`. All 30 producer processes exited successfully, each
replayed and validated 4,096 measured responses, preserved the seeded database
state, and completed graceful shutdown. The five paired candidate/C++ median
ratios and 95% bootstrap intervals were:

| Metric | Rust interpreter / C++ | Rust Cranelift / C++ | Required bound |
|---|---:|---:|---:|
| Validated throughput | 1.3964 [1.3593, 1.4340] | 0.1487 [0.1469, 0.1501] | lower bound >= 1.00 |
| Startup | 0.8682 [0.8308, 0.9103] | 1.8260 [1.7232, 2.0553] | upper bound <= 1.00 |
| p95 latency | 0.8048 [0.7638, 0.8348] | 6.9266 [6.6608, 7.1594] | upper bound <= 1.00 |
| CPU per response | 1.4152 [1.3999, 1.4597] | 6.2125 [6.0040, 6.2530] | upper bound <= 1.00 |
| Peak RSS | 0.4235 [0.4227, 0.4251] | 0.6114 [0.6079, 0.6271] | upper bound <= 1.00 |

Absolute per-producer medians were: C++ 13,686 requests/s, 127.03 ms startup,
1.469 ms p95, 0.08947 CPU ms/response, and 237,371,392 peak RSS bytes; Rust
interpreter 19,089 requests/s, 110.23 ms, 1.186 ms, 0.12726 CPU ms/response,
and 100,638,720 bytes; Rust Cranelift 2,042 requests/s, 228.49 ms, 10.223 ms,
0.55497 CPU ms/response, and 145,752,064 bytes. The ratios, rather than these
unpaired absolute medians, determine acceptance.

The interpreter passes throughput, startup, p95, and peak RSS, but fails CPU
per response; Cranelift fails all five bounds. V3-05 remains **0/1**, and the
sole ledger remains **28/29 (96.55%)**. The result does not pass performance
acceptance.

Source comparison found the material strategy mismatch at baseline publication.
C++ crosses the native-promotion threshold, schedules compilation of a single
component-wide catalog in the background, and atomically publishes it while
the checked interpreter continues. Rust's R231 path instead invokes
`ensure_native_declaration_compiled` synchronously for one declaration from the
request callback after the same threshold; each additional cold declaration
can enter that per-function compilation path independently. Matching the
threshold alone did not match the execution tier's availability or publication
contract. The next implementation target is the Rust runtime owner's
component-wide background compile and safe atomic publication boundary, with
checked execution retained while compilation is pending. Preserve the R232
failure and do not rerun performance until that boundary has independent
correctness evidence and a new acquisition contract is frozen.

See the [R232 result](evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r232/result.md),
[frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r232/acquisition-plan.md),
and [raw paired summary](evidence/runtime-backend-validation/vjblog-rust-cpp-parity-arm64-20261129-r232/raw/summary.json).

### V3-05 C++-aligned cold-entry and native promotion strategy (R231)

The Rust native-baseline session now performs the complete reachable native
preflight and creates its retained Cranelift compilation owner before
application effects, then starts the cold application through the checked
interpreter. It no longer emits the entry wrapper and entry machine code on the
readiness path. Each native callback declaration accumulates its own invocation
count; the first eight invocations remain interpreted, and later invocations
may compile and publish that declaration before the callback body begins. A
failed or unavailable compilation therefore leaves the current callback on the
interpreter path without replaying effects. The existing Cranelift task,
closure-capture, and continuation ABIs remain in use after promotion.

The isolated VJBlog `/api/posts` module sends nine independent requests through
the real route and callback path. It passed response equivalence, database
observations, callback release, and server completion; the ninth hot callback
produced a native task entry. The isolated async shared-cell continuation
module and reachable-Template pre-effect rejection module also passed. The
solution-native-baseline library check passed. This is a strategy and
correctness subcheck only: startup improvement and all five V3-04 performance
metrics remain unmeasured on this source, so R231 adds no ledger point. The sole
ledger remains **28/29 (96.55%)**, and V3-05 remains **0/1**.

### V3-05 static literal preflight and backend compilation-boundary audit (R229)

The reachable native preflight now validates static literal facts before any
native effect: String type and addressable length, integer parse/type, float
parse/type, Bool type, and supported Optional heap type for null. The same
shared unary/binary capability predicates remain authoritative for both
preflight and lowering. The native-baseline library check and the isolated
template-before-host-effect, optional-null operand-order, and String-literal
differentials passed. `git diff --check` passed.

The ARM64 strategy comparison confirms that C++ baseline creates an
allocation-only owner and emits each function on its first `run()`, whereas
Rust currently defers non-entry functions but lowers and publishes the entry
before execution. This timing difference remains material to startup and
first-request comparisons; R222 is still the last complete formal baseline,
not a measurement of the current source. The remaining pre-effect rejection
surface includes checked operand/type shapes, call targets, frame layout,
helper ABI, terminators, and machine-code publication. No performance data was
collected for R229. It adds no ledger row or point; the sole ledger remains
**28/29 (96.55%)**, and V3-05 remains **0/1**.

### V3-05 exhaustive checked-CFG instruction preflight (R230)

The reachable instruction preflight now explicitly handles every current
`CfgInstructionKind` variant. Unsupported `MakeObject` and `Template`
instructions and unsupported literal/operator shapes retain their rejection
branches; currently supported variants have explicit acceptance branches.
There is no wildcard acceptance, so adding a CFG instruction now requires an
explicit native preflight decision at compile time.

The native-baseline library check passed, and the isolated
`native_preflight_rejects_reachable_template_before_execution` test confirmed
the unsupported reachable instruction is rejected before its preceding host
effect. `git diff --check` and `cargo fmt --check` passed. This closes the
instruction-kind default-acceptance gap only; function-wide lowering,
publication, and Rust/C++ scheduling remain unaligned. R230 adds no ledger row
or point; the sole ledger remains **28/29 (96.55%)**, and V3-05 remains **0/1**.

### V3-05 stable direct-call dispatch prerequisite (R215)

The Rust baseline backend now resolves checked synchronous direct-call targets
through a declaration-keyed runtime entry table and invokes them with the
callee's checked native ABI. Five isolated ARM64 differentials pass: scalar
direct calls, nominal-record frame calls, async child-task delivery, mixed
named-function/captured-closure dispatch, and multiple captured-closure
targets. Interpreter and Cranelift return identical expected values in every
case. These checks cover dispatch and frame ABI correctness only. The current
table contains functions already emitted by the existing eager compile path.
It does not yet implement C++-style first-entry compilation or separate
complete fail-closed preflight from code generation. Startup, throughput, p95,
CPU/response, and RSS were not measured.
R215 adds no V3-05 point and no ledger row: the sole ledger remains **28/29
(96.55%)**, with V3-05 **0/1**. See the [R215 result]
(evidence/runtime-backend-validation/vjblog-rust-native-direct-call-dispatch-arm64-20261129-r215/result.md)
and its isolated acquisition contract.

### V3-05 Cranelift compilation-level ARM64 screen (R208)

R208 tested whether replacing Cranelift `opt_level=speed` with `none` could
reduce the eager-compilation startup cost. All 12 isolated ARM64 producer runs
completed 65,536 validated responses, response-equivalence checks, database
immutability checks, and graceful shutdown. The candidate failed its frozen
retention screen: R208/R207 throughput was **0.9893 [0.9350, 0.9955]**,
startup **0.9515 [0.7466, 0.9580]**, p95 **1.0432 [1.0193, 1.1617]**,
CPU/response **1.1372 [1.0248, 1.1844]**, and peak RSS **1.0363 [0.9891,
1.0505]**. Startup missed the median bound, while p95, CPU/response, and RSS
missed their interval bounds. Against C++, R208 remains at throughput **0.9445**,
startup **18.3972**, p95 **1.2602**, CPU/response **1.6805**, and peak RSS
**0.9653**. The `none` candidate was rejected; `opt_level=speed` is restored.
This diagnostic adds no module or point: the sole ledger remains **28/29
(96.55%)**, V3-05 **0/1**. See the [R208 result]
(evidence/runtime-backend-validation/vjblog-rust-native-cranelift-opt-none-arm64-20261129-r208/result.md),
[frozen screen contract](evidence/runtime-backend-validation/vjblog-rust-native-cranelift-opt-none-arm64-20261129-r208/acquisition-plan.md),
and [ARM64 acquisition](evidence/runtime-backend-validation/vjblog-rust-native-cranelift-opt-none-arm64-20261129-r208/acquisition/profile-01/summary.json).

The current source confirms the startup scheduling mismatch: Rust
`NativeBaselineSession::run_application` compiles the entry and recursively
compiles its discovered async dependencies before calling `run_native_entry`;
C++ `ComponentBaselineCode::run` calls `ensure_compiled` for the function being
entered. This agrees with the R48/R51 startup attribution, while R208 shows
that changing machine-code optimization level is insufficient. A Rust
per-function lazy-codegen refactor must retain full reachable-CFG rejection
before user effects; deferring the existing combined analysis-and-codegen call
would move backend errors past that boundary. The next implementation boundary
is therefore to separate native preflight from machine-code emission, then
dispatch admitted functions through the scheduler so code generation can occur
on first entry. This source comparison adds no module or point and is not a
performance result.

### V3-05 async request parameter frame ARM64 screen (R211)

R211 retained activation-owned async request parameters and rematerialized the
checked tagged record into the step-local frame. Its two isolated correctness
modules passed, and all 12 ARM64 producer runs validated 65,536 responses,
preserved the seed database, and shut down cleanly. The three-pair candidate /
R207 ratios were throughput **0.99308 [0.98383, 0.99558]**, startup **1.03033
[1.02990, 1.04241]**, p95 **1.00724 [0.99014, 1.02146]**, CPU/response
**0.99721 [0.99632, 1.01141]**, and peak RSS **0.99574 [0.96068, 0.99604]**.
The candidate failed its frozen CPU screen (median <= 0.95 and interval upper
< 1.00); a 0.28% median reduction is not material evidence of the required
improvement.

Against C++ R186, R211 medians remain throughput **0.92925**, startup
**20.28149×**, p95 **1.22587×**, CPU/response **1.52674×**, and peak RSS
**0.92430×**. The screen therefore rejects this change as a performance fix.
The canonical ledger remains **28/29 (96.55%)**, V3-05 **0/1**. See the
[R211 result](evidence/runtime-backend-validation/vjblog-rust-native-async-request-parameter-frame-arm64-20261129-r211/result.md),
[frozen contract](evidence/runtime-backend-validation/vjblog-rust-native-async-request-parameter-frame-arm64-20261129-r211/acquisition-plan.md),
and [ARM64 acquisition](evidence/runtime-backend-validation/vjblog-rust-native-async-request-parameter-frame-arm64-20261129-r211/acquisition/profile-01/summary.json).

### V3-05 current hot-path diagnostic profile (R212–R213)

R212 stopped at producer identity preflight: the inherited runner resolved a
mutable Cargo target to R203 instead of the frozen R211 binary. It launched no
application process and contributes no measurement. R213 corrected the input
to the immutable R211 evidence binary and completed one isolated ARM64
C++/Rust-interpreter/Rust-Cranelift triplet. The diagnostic Cranelift/C++
ratios were throughput **0.90453**, startup **20.60873**, p95 **1.25348**,
CPU/response **1.60443**, and peak RSS **0.92560**. The sample showed 841 of
1,484 main-thread samples in the native activation/task-step path, including
297 unsymbolized JIT samples; its helper frames were distributed across task
completion, value/aggregate operations, and GC graph tracing. Inclusive counts
are not causal shares. R177 and R201/R202 already rejected isolated array
append and collector-only changes, respectively. The results support the
existing typed-frame/continuation execution-boundary refactor, not another
leaf-helper optimization. Eager Cranelift code generation remains a separate
startup root; lazy emission requires a complete fail-closed preflight before
effects. R213 is diagnostic only: the sole ledger remains **28/29 (96.55%)**,
V3-05 **0/1**. See the [R213 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-current-hotpath-arm64-20261129-r213/result.md),
[frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-cpp-current-hotpath-arm64-20261129-r213/acquisition-plan.md),
and [ARM64 profile](evidence/runtime-backend-validation/vjblog-rust-cpp-current-hotpath-arm64-20261129-r213/acquisition/profile-01/summary.json).

### V3-05 current-source formal ARM64 re-acquisition (R214)

R214 completed all ten isolated current-source ARM64 triplets. All responses,
database immutability, producer identities, resource observations, and graceful
shutdown checks passed. Interpreter/C++ ratios (95% intervals) were throughput
**1.31367 [1.12111, 1.37965]**, startup **0.89786 [0.88235, 0.90813]**, p95
**0.80641 [0.65892, 0.91311]**, CPU/response **1.41862 [1.24002, 1.52469]**,
and peak RSS **0.42232 [0.41527, 0.42274]**. Cranelift/C++ ratios were throughput
**0.90731 [0.71186, 1.01679]**, startup **19.73099 [19.06891, 20.09848]**,
p95 **1.11828 [0.61586, 1.51443]**, CPU/response **1.70171 [1.45296, 1.97236]**,
and peak RSS **0.92615 [0.92113, 0.93437]**. Both Rust producers remain below
C++ under the frozen V3-05 gate: interpreter fails CPU/response; Cranelift fails
startup, CPU/response, and throughput lower bound. R214 confirms the eager
Cranelift code-generation path remains the largest measured startup opportunity;
R48 had attributed it to pre-ready code generation and AArch64 lowering/register
allocation. Source comparison confirms a compiler-strategy mismatch: C++
`ComponentBaselineCode::compile` defaults to `eager=false`, and runtime
`run()` calls `ensure_compiled(function)` only when that function is entered;
Rust `NativeBaselineSession::run_application` compiles the entry's reachable
functions and asynchronous dependencies before invoking the entry, and each
`NativeCompiledFunction` defines those functions and finalizes its JIT module.
This is not a missing one-for-one helper: Rust couples whole-program
fail-closed analysis to eager machine-code emission. Any redesign must retain
complete rejection checks before effects, compile reusable functions on demand,
and measure first-request latency as well as readiness so work is not hidden by
the warm-up window. Rust currently binds direct calls to function IDs in the
same JIT module, while `NativeCompiledFunction` owns that module for native
continuations. Therefore lazy emission also needs stable per-function call
resolution and code-owner lifetime across suspended tasks; merely moving the
existing compile loop would leave unresolved calls or dangling entry pointers.
Cranelift JIT finalization requires every referenced local definition to exist,
so unresolved same-module calls cannot serve as lazy entries; calls need stable
per-function dispatch. The selected boundary is a typed `call_indirect` whose
target is returned by a runtime `ensure_compiled` helper. The helper resolves
the checked declaration, compiles it on first entry, and publishes its function
pointer. Async task creation resolves the task-step entry through the same
registry. The registry is session-owned and shared with `ExecutionState`, so
runtime adapters can resolve calls without borrowing the active module; it
retains every JIT owner until tasks, closures, and continuations release their
entries. Preflight must build and verify every reachable function plan before
effects, independently of machine-code emission. Resource failure at a call
boundary must hand off to checked execution without replaying caller effects.
The existing `solution-tiered-jit` call path is not that boundary: it admits
only synchronous, uncaptured Int-returning functions with integer arguments
and invokes them through the standalone `NativeCompiledFunction::call` ABI;
it cannot own VJBlog async tasks, closure captures, or native continuations.
The redesign must still satisfy the full p95 and CPU gates. R214 adds no point:
the sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.
See the [R214 result](evidence/runtime-backend-validation/vjblog-rust-cpp-current-source-arm64-20261129-r214/result.md),
[frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-cpp-current-source-arm64-20261129-r214/acquisition-plan.md),
and [ten-pair summary](evidence/runtime-backend-validation/vjblog-rust-cpp-current-source-arm64-20261129-r214/acquisition/formal-01/summary.json).

### V3-05 per-function lazy Cranelift compilation ARM64 re-acquisition (R216)

R216 aligned Rust native-baseline compilation policy with C++ `ensure_compiled`:
reachable checked functions are preflighted, while native bodies are emitted
and published on first runtime dispatch. Direct calls, nominal struct calls,
async child task arguments, mixed function/closure dispatch, multiple closure
targets, and the VJBlog `/api/posts` callback each passed their isolated ARM64
correctness module. The formal ten-pair VJBlog comparison passed response replay,
response equivalence, database immutability, resource observation, and graceful
shutdown for all three producers.

Cranelift/C++ median ratios (95% intervals) were throughput **1.28540
[1.27121, 1.30526]**, startup **2.43766 [2.40872, 2.47558]**, p95 **0.86225
[0.82446, 0.87503]**, CPU/response **1.46408 [1.44899, 1.47346]**, and peak RSS
**0.49874 [0.49771, 0.49990]**. Interpreter/C++ ratios were throughput
**1.35176 [1.34217, 1.36121]**, startup **0.92843 [0.88599, 0.94095]**, p95
**0.81830 [0.79089, 0.83043]**, CPU/response **1.44646 [1.43834, 1.46002]**, and
peak RSS **0.41899 [0.41084, 0.41904]**. Relative to R214, Cranelift startup
median fell from 19.73099x to 2.43766x; CPU/response remains about 45–46% above
C++ for both Rust producers. The frozen V3-05 gate therefore still fails on
Cranelift startup and CPU/response for both producers. R216 adds no point; the
sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**. See the [R216 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-lazy-native-function-arm64-20261129-r216/result.md),
[frozen acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cpp-lazy-native-function-arm64-20261129-r216/acquisition-plan.md),
and [ten-pair summary](evidence/runtime-backend-validation/vjblog-rust-cpp-lazy-native-function-arm64-20261129-r216/acquisition/formal-01/summary.json).

### V3-05 host callback reachability and ARM64 re-acquisition (R219)

R218 had shown that actual VJBlog callback tasks were still interpreted: the
first-entry compiler existed, but the native compilation owner's pending-body
catalog omitted callbacks retained as arguments by `intrinsic.http.serveHttp`.
R219 adds the statically proven handler argument to checked-CFG reachability and
shares that host-call identification with async-dependency collection. It keeps
pre-effect native eligibility checks and Cranelift per-function first-entry
code generation. The isolated `/api/posts` callback differential passes and
asserts the live execution state has native task entries beyond `main` and
`schemaReady`, so interpreter fallback cannot satisfy the regression test. A
separate function-level diagnostic records native task steps for `handlePosts`,
`dispatch`, `applyApiPolicies`, and `queryPage`.

The ten-pair ARM64 VJBlog acquisition passes response replay/equivalence,
database immutability, resource observation, producer identity, and graceful
shutdown for every producer. Interpreter/C++ ratios (95% intervals) are
throughput **1.35970 [1.33757, 1.37203]**, startup **0.91477 [0.90435,
0.93322]**, p95 **0.80970 [0.78203, 0.83311]**, CPU/response **1.42752
[1.39661, 1.45040]**, and peak RSS **0.41656 [0.41627, 0.41902]**. Cranelift/C++
ratios are throughput **0.89353 [0.88964, 0.90514]**, startup **5.08004
[5.05216, 5.15078]**, p95 **1.17859 [1.14222, 1.21304]**, CPU/response
**1.72949 [1.71765, 1.74242]**, and peak RSS **1.18468 [1.18256, 1.18982]**.
The interpreter fails CPU/response; Cranelift fails all five frozen metrics.
R219 adds no ledger point: the sole ledger remains **28/29 (96.55%)**, V3-05
**0/1**. See the [R219 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-host-callback-reachability-arm64-20261129-r219/result.md),
[frozen acquisition contract](evidence/runtime-backend-validation/vjblog-rust-cpp-host-callback-reachability-arm64-20261129-r219/acquisition-plan.md),
and [ten-pair summary](evidence/runtime-backend-validation/vjblog-rust-cpp-host-callback-reachability-arm64-20261129-r219/acquisition/formal-01/summary.json).

### V3-05 callback diagnostic and compilation-boundary audit (R220)

R220 is an incomplete diagnostic acquisition and adds no module point. The
instrumented Cranelift process closed before its profile sample completed; the
collector recorded `ECONNREFUSED` after 28,595 callbacks. Its partial C++ and
interpreter samples cannot be compared with a missing Cranelift sample, and
the execution-diagnostics build is not performance evidence.

The source audit found that Rust's current path is only lazy at machine-code
emission. `compile_with_aggregate_inputs` still visits every reachable body,
calls `lower_function`, constructs and verifies Cranelift IR, and retains each
pending `Context` before the application entry starts. `ensure_declaration_compiled`
later calls `define_function` for that already-lowered context. C++
`ComponentBaselineCode::ensure_compiled` obtains the checked function plan and
performs baseline code generation when that function is entered. Therefore the
Rust implementation still does whole-reachable-graph Cranelift lowering at
startup; calling it per-function lazy compilation overstates the alignment.
R219's callback expansion makes this boundary especially relevant, but R216
and R219 are not a controlled single-variable comparison, so their startup
difference does not establish the size of this cause.

The next implementation boundary is to keep complete checked-CFG capability
preflight before effects while moving Cranelift-specific body lowering and
verification to first entry. The preflight must be independent of `lower_function`
and must preserve the existing rejection contract for direct calls, closures,
host callbacks, task entries, frames, safepoints, and resume states. The entry
and callback compilation owner must retain every published code allocation
through task suspension and resumption. A source-level audit alone cannot pass
V3-05: verify the pre-effect rejection and native callback path in isolated
modules, then run the frozen ARM64 comparison against C++ for both Rust
producers. The sole ledger remains **28/29 (96.55%)**, with V3-05 **0/1**.
See the [R220 acquisition plan]
(evidence/runtime-backend-validation/vjblog-rust-cpp-native-callback-profile-arm64-20261129-r220/acquisition-plan.md)
and [incomplete profile summary]
(evidence/runtime-backend-validation/vjblog-rust-cpp-native-callback-profile-arm64-20261129-r220/acquisition/profile-01/summary.json).

### V3-05 Cranelift verification timing and service re-acquisition (R221–R222)

R221 measured the same isolated VJBlog callback test before and after moving
Cranelift IR verification from startup to first function code generation. The
pre-change diagnostic reported 220 reachable/lowered functions, 367,847,249 ns
lowering, 512,488,627 ns verifier time, and 1,107,466,834 ns total compile
time. The candidate still lowered all 220 functions, but enabled Cranelift's
verifier and reported `verification=on-demand`; total diagnostic compile time
was 612,141,500 ns. The candidate also passed the isolated real VJBlog HTTP
callback module and `native_any_callable_parameters_reject_mixed_known_and_unknown_inputs`.
These are debug/test-process attribution and correctness results, not release
startup or service-performance acceptance.

R222 completed all ten ARM64 triplets against the same pinned C++ producer and
the same source workload, response contract, seed, sample count, concurrency,
bootstrap method, and V3-05 thresholds as R219. The current-source Rust
producer hashes and full source manifest are captured in R222. All 30 producer
runs replayed 4,096 measured responses, preserved database state, and exited
gracefully. Interpreter ratios (median [95% CI]) were throughput 1.32045
[1.21177, 1.36666], startup 0.93988 [0.90298, 0.95578], p95 0.79643
[0.75581, 0.84353], CPU/response 1.43033 [1.38115, 1.47131], and peak RSS
0.41671 [0.41235, 0.42174]; CPU/response is the only interpreter failure.
Cranelift ratios were throughput 0.90350 [0.83197, 0.91382], startup 3.94096
[3.83361, 4.00027], p95 1.08946 [1.06560, 1.18170], CPU/response 1.70269
[1.66734, 1.80577], and peak RSS 1.20756 [1.20669, 1.21118]; all five
Cranelift metrics fail. R219 and R222 are different source snapshots (three
Rust engine files changed after R219), so the lower Cranelift startup ratio is
descriptive and not a controlled causal delta.

R222 confirms that first-entry machine-code generation and verification do not
close V3-05. Startup remains 3.94x C++; the isolated compiler diagnostic still
reports lowering all 220 reachable CFG bodies before entry. The next root
boundary is separating a side-effect-free native capability preflight from
Cranelift IR lowering, while retaining rejection of unsupported reachable
code before application effects. Keep V3-05 at **0/1** until both Rust
producers pass every frozen metric. R221/R222 add no ledger rows or points;
the sole ledger remains **28/29 (96.55%)**.

See the [R221 diagnostic summary]
(evidence/runtime-backend-validation/vjblog-rust-native-compile-phases-arm64-20261129-r221/summary.json),
[R221 real callback correctness result]
(evidence/runtime-backend-validation/vjblog-rust-native-compile-phases-arm64-20261129-r221/candidate-correctness/native_backend_serves_vjblog_posts_route_through_http_callback/summary.json),
[R221 callable preflight correctness result]
(evidence/runtime-backend-validation/vjblog-rust-native-compile-phases-arm64-20261129-r221/candidate-correctness/native_any_callable_parameters_reject_mixed_known_and_unknown_inputs/summary.json),
and the [R222 acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-cpp-native-compile-verifier-arm64-20261129-r222/acquisition-plan.md),
and [R222 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-native-compile-verifier-arm64-20261129-r222/result.md).

### V3-05 current Cranelift runtime attribution (R223)

R223 sampled the exact R222 Cranelift release producer on native ARM64 with
65,536 validated warmup requests, a two-second settle, and 65,536 measured
VJBlog public-read requests at concurrency 16. All response bodies and headers
replayed, database state remained unchanged, and shutdown was graceful. The
five-second sample completed; the isolated acquisition retained 20,969,122
bytes under its 512 MiB budget. Its descriptive single-run results were 7,642.57
requests/s, 5.849 ms p95, 0.138924 CPU ms/response, 290,881,536 peak RSS bytes,
and 457.65 ms application-ready time. These are profile context, not paired
gate evidence.

The Rust sample repeatedly traverses `NativeActivation::invoke`, native heap
value decode/encode, string intern, root-graph marking, and native-value sweep.
The archived R220 sample of the pinned C++ producer follows its component
machine-code call and checked job-frame path. This identifies the Rust runtime
value/ownership path for the next causal investigation; sample counts do not
prove an exclusive or causal cost. R222 remains the paired comparison before
the planned preflight/lowering separation. V3-05 remains **0/1**, and the sole
ledger remains **28/29 (96.55%)**.

Source inspection narrows the required dispatch change. Under the native
baseline feature, ordinary direct calls already go through
`native_resolve_function`, which asks the owning execution state to compile
the checked declaration on demand. The entry wrapper is the bootstrap edge
that directly references a function ID; its entry body and wrapper must remain
available together before execution starts. Deferred lowering can retain these
existing call and task-entry contracts without introducing a second function
call ABI. The remaining implementation boundary is to replace the retained
Cranelift `Context` for every reachable body with per-function lowering inputs,
while an independent checked-CFG capability preflight rejects every
unsupported reachable body before application effects. See
`engine/src/native_baseline.rs::native_resolve_function` and
`NativeCompiledFunction::ensure_declaration_compiled`.

See the [R223 acquisition contract]
(evidence/runtime-backend-validation/vjblog-rust-cpp-cranelift-current-profile-arm64-20261129-r223/acquisition-plan.md),
[R223 result]
(evidence/runtime-backend-validation/vjblog-rust-cpp-cranelift-current-profile-arm64-20261129-r223/result.md),
and [raw ARM64 sample]
(evidence/runtime-backend-validation/vjblog-rust-cpp-cranelift-current-profile-arm64-20261129-r223/acquisition/profile-01/samples/rust-cranelift-source-c16-r1.sample.txt).

### V3-05 callable-target preflight boundary extraction (R224)

The existing reachable-function analysis now returns `NativeCallablePreflight`
before Cranelift lowering. It validates empty CFGs, dense block identities,
entry-block identity, result-value bounds, and local-slot bounds across local
tables, parameter and capture bindings, slot-bearing instructions, closure
captures, and `ForEachArray` terminators. It also validates function-valued
nominal-struct targets and callable-narrowing signatures. The corresponding
redundant block/local/value rejection branches were removed from
`lower_function`; the duplicated nominal-struct target rejection was already
removed there. Isolated malformed-CFG modules prove invalid local and missing
reachable-parameter slots are rejected by preflight, and the compileRoute-shaped
handler-target regression still passes. The isolated mixed-known/unknown
callable-parameter rejection, mismatched callable-narrowing rejection, and real
VJBlog HTTP callback modules also remain passing. The native-baseline library
passes `cargo check` with existing warnings.

This is a partial extraction of CFG identity and callable checks. The remaining
native capability checks are still coupled to `lower_function`; no claim is
made that full preflight/lowering separation or function-lazy lowering is
implemented. R224 adds no ledger row or point. V3-05 remains **0/1**, and the
sole ledger remains **28/29 (96.55%)**.

The ARM64 startup gap has a concrete strategy mismatch: C++ baseline
`ComponentBaselineCode::ensure_compiled` emits a function when execution first
reaches it, while Rust `NativeCompiledFunction::compile_with_aggregate_inputs`
currently runs `lower_function` for every reachable function before storing
pending Cranelift contexts. Rust defers machine-code definition, not body
lowering. This R224 structural extraction does not change that strategy and
has no performance claim. The next strategy change must first move every
reachable-function capability rejection needed for pre-effect safety into an
independent preflight; only then can Rust defer body lowering to first use
without allowing an unsupported reachable body to fail after application
effects. Re-run the frozen ARM64 paired metric gate only after that change.

### V3-05 typed continuation slot ARM64 screen (R203)

R203 completed its three-set ARM64 screen. The ABI/layout, unpublished-root,
activation/pool, suspend/resume, forced-GC result, and public HTTP callback
modules passed independently. All producers passed response replay, database
immutability, and graceful shutdown. R203/R200 paired medians (95% intervals)
were throughput **0.99654 [0.99383, 1.01205]**, startup **1.00554 [1.00108,
1.01232]**, p95 **0.99530 [0.95271, 1.00186]**, CPU/response **1.00384
[1.00259, 1.01192]**, and peak RSS **1.01383 [0.99734, 1.01587]**. The
candidate slightly regressed CPU/response and failed the frozen causal screen
line of median <= 0.95 with interval upper < 1.00. Against C++, CPU/response
remains **1.50535** and startup **19.31662**; V3-05 is not passed.

The retained profile again places the work in generated task-step execution and
runtime helpers; `native_array_append` was 44/1,406 root samples, compared with
48/1,393 for R200. R62/R63 already rejected chunked native-array storage for
this workload, so that candidate is not repeated. R203 adds no module or point:
the sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**. See the [R203
result](evidence/runtime-backend-validation/vjblog-rust-native-typed-continuation-slots-arm64-20261129-r203/result.md)
and [acquisition contract](evidence/runtime-backend-validation/vjblog-rust-native-typed-continuation-slots-arm64-20261129-r203/acquisition-plan.md).

### V3-05 optional heap null-tag correctness and ARM64 screens (R204–R207)

An ARM64 real-service run exposed a checked ABI defect: native field extraction
rejected `VJ_VALUE_NULL` for an optional heap field. The required-string case
must still reject null. The validator now centralizes this rule so both native
runtime entry points use the same checked type/tag contract. The isolated
tag-contract test and interpreter/native optional-record GC-pressure test
passed.

R204's optional-string frame-layout candidate failed VJBlog readiness with
`native struct field value does not match its checked type`; its acquisition
contains no valid performance sample. R205 combined the layout and tag change
and completed all three ARM64 sets, but CPU/response regressed against R203:
**1.0165 [1.0093, 1.0300]**. Startup was **1.0563 [1.0491, 1.0605]** and
throughput **0.9765 [0.9726, 0.9805]**. The optional one-word layout expansion
was removed.

R206 measured the null-tag fix alone against R203. CPU/response was **1.0134
[1.0031, 1.0148]**, so the frozen CPU screen did not pass. R207 measured the
final centralized validator: CPU/response **1.0007 [0.9876, 1.0046]** versus
R203, essentially parity, but it also did not meet the required CPU reduction
line. Against C++, R207 remains throughput **0.9483**, startup **19.380×**,
p95 **1.2034**, CPU/response **1.4927**, and peak RSS **0.9294**. The mandatory
performance acceptance and V3-05 remain open.

These correctness and causal checks are V3-05 implementation subchecks only;
none changes the sole ledger. It remains **28/29 (96.55%)**, with V3-05
**0/1**. See the [R204 result](evidence/runtime-backend-validation/vjblog-rust-native-optional-string-frame-arm64-20261129-r204/result.md),
[R205 result](evidence/runtime-backend-validation/vjblog-rust-native-optional-string-nullable-tag-arm64-20261129-r205/result.md),
[R206 result](evidence/runtime-backend-validation/vjblog-rust-native-optional-null-correctness-arm64-20261129-r206/result.md),
[R207 result](evidence/runtime-backend-validation/vjblog-rust-native-optional-tag-centralized-arm64-20261129-r207/result.md),
and their acquisition contracts and ARM64 profiles.

### V3-05 Rust runtime graph marking and heap sweep screens (R201–R202)

R201 replaced `HashSet<TaskId>`/`HashSet<HeapId>` reachability deduplication
with validated arena-slot marks. Its three isolated correctness modules passed
for safepoint reclamation, native task-result rooting, and the public HTTP
callback path. All producer runs passed replay and cleanup. The R201/R200 CPU
per-response median improved **3.21%** (ratio **0.96792**, 95% interval
**0.93125–0.98316**) and throughput improved **2.71%**; CPU did not meet its
frozen 5% retention line. R201 remains diagnostic, not a V3-05 pass. Against
C++, R201 CPU/response remained **1.46578**, startup **19.58014**, and p95
**1.16689**. See [R201 result](evidence/runtime-backend-validation/vjblog-rust-native-runtime-graph-slot-marks-arm64-20261129-r201/result.md)
and its acquisition plan and preserved samples.

R202 then removed the second heap reachability pass by passing R201's validated
slot marks directly into a heap sweep. Its three correctness modules passed,
but the three-pair ARM64 screen regressed CPU/response by **1.44%** versus R201
(ratio **1.01440**, 95% interval **1.00327–1.06180**). The direct-sweep change
was rejected and removed. R201 also missed its frozen 5% retention rule, so
slot marking was removed as well; the active runtime source is restored to the
pinned R200 state. Against C++, R202 CPU/response remained **1.46202**,
startup **19.51105**, and p95 **1.17256**. ARM64 samples continue to place most
request-path work in `advance_task` / generated task-step execution; collector
marking is not the main parity gap. Continue the typed native frame and
scheduler boundary comparison rather than expanding collector changes. R201
and R202 add no module or point: the sole ledger remains **28/29 (96.55%)**,
V3-05 **0/1**. See [R202 result](evidence/runtime-backend-validation/vjblog-rust-native-heap-sweep-reuse-arm64-20261129-r202/result.md)
and its frozen acquisition plan and raw samples.

### V3-05 native task-result lazy decode ARM64 screen (R200)

The Rust native task record retains the checked ABI result handle, reuses it for
native waiters, and decodes to `RuntimeValue` only when an interpreter or host
consumer asks for the result. The isolated forced-collection module verified
the identical handle survives collection and lazy String decoding; the
independent public HTTP router callback module also passed. All 12 producer
runs in the three-set ARM64 screen passed response replay, database
immutability, and graceful shutdown.

R200/R199 paired ratios were throughput **1.01017 [1.00588, 1.01825]**, startup
**0.99662 [0.99458, 0.99797]**, p95 **0.98522 [0.97517, 0.99834]**,
CPU/response **0.98935 [0.97678, 1.00288]**, and peak RSS **1.00856 [0.99431,
1.01311]**. CPU improved 1.07% at the median, below the required 5%; its
interval also crosses parity. Against C++, R200 medians were throughput
**0.94940**, startup **19.00435**, p95 **1.20727**, CPU/response **1.50167**,
and peak RSS **0.91532**. This correct task-result ownership change does not
close the request-CPU gap or satisfy V3-05.

R200 confirms that avoiding task-result materialization at settlement is not a
material CPU root for this workload. Continue the C++-aligned typed-frame
refactor at checked-CFG execution and value ownership; do not claim parity from
this local boundary. R200 adds no module or point: the sole ledger remains
**28/29 (96.55%)**, V3-05 **0/1**. See the [R200 result]
(evidence/runtime-backend-validation/vjblog-rust-native-task-result-lazy-decode-arm64-20261129-r200/result.md),
[frozen acquisition contract](evidence/runtime-backend-validation/vjblog-rust-native-task-result-lazy-decode-arm64-20261129-r200/acquisition-plan.md),
and [three-set ARM64 acquisition](evidence/runtime-backend-validation/vjblog-rust-native-task-result-lazy-decode-arm64-20261129-r200/acquisition/profile-01/summary.json).

### V3-05 activation entry catalog ARM64 causal screen (R199)

Rust Cranelift now emits activation wrappers for async dependencies already
present in the same checked reachable specialization graph and JIT module;
missing dependencies remain separately compiled. The isolated ARM64 HTTP route
callback and task-result handle/collection correctness modules passed. All 12
producer processes in the three-pair public-read screen replayed 65,536
responses, preserved database state, and shut down gracefully.

R199/R198 paired ratios were throughput **0.99795 [0.99520, 1.00036]**,
startup **0.89543 [0.89152, 0.90024]**, p95 **0.99962 [0.99897, 1.00106]**,
CPU/response **1.00333 [0.99742, 1.00553]**, and peak RSS **0.76252
[0.75664, 0.77758]**. Startup fell 10.46% and peak RSS fell 23.75%; throughput
and p95 were unchanged. CPU/response did not meet the frozen retention rule
(median <= 0.95 and interval upper < 1.00), so R199 does not establish the
requested CPU improvement. Against C++, medians remain throughput **0.94992**,
startup **19.48594**, p95 **1.20649**, CPU/response **1.49769**, and peak RSS
**0.90952**. V3-05 remains unpassed.

This screen localizes the catalog change to startup and code-owner memory; it
does not close the execution CPU gap. The stronger current structural evidence
remains the distributed Rust checked-CFG/helper boundary (R124/R131), after
single-table string hashing (R126), scalar field batching (R127), and
per-struct scratch-allocation changes (R128) failed their CPU lines. R199 adds
no module or point: the sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.
See the [R199 result]
(evidence/runtime-backend-validation/vjblog-rust-native-activation-entry-catalog-arm64-20261129-r199/result.md),
[frozen acquisition contract](evidence/runtime-backend-validation/vjblog-rust-native-activation-entry-catalog-arm64-20261129-r199/acquisition-plan.md),
and [three-pair ARM64 acquisition](evidence/runtime-backend-validation/vjblog-rust-native-activation-entry-catalog-arm64-20261129-r199/acquisition/profile-01/summary.json).

### V3-05 native task-result handle reuse check and ARM64 causal screen (R198)

Rust native task settlement now reuses the checked ABI value returned by a
Cranelift task when waking a native continuation, avoiding a RuntimeValue
decode/re-encode allocation boundary. If settlement triggers native collection,
the original result handle is included in the collector root set. Two isolated
ARM64 correctness modules pass: forced collection preserves and forwards the
identical String handle, and the public HTTP router callback regression passes.
The R198 three-set ARM64 causal screen completed all 12 producer runs with
response replay, database immutability, and graceful shutdown checks.
R198/R197 paired median ratios (95% intervals) were throughput **1.0730
[1.0645, 1.0745]**, startup **1.0124 [0.9769, 1.0180]**, p95 **0.9187
[0.7084, 0.9239]**, CPU/response **0.9210 [0.9205, 1.0230]**, and peak RSS
**0.9920 [0.9880, 0.9934]**. The CPU interval upper bound crossed the frozen
retention limit, so this screen does not establish a performance optimization.
Against C++, R198 medians remain throughput **0.9533**, startup **18.1998**,
p95 **1.6673**, CPU/response **1.5567**, and peak RSS **1.1715**. Formal V3-05
still requires the frozen ten paired ARM64 triplets for both Rust producers.
The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**. See the [R198 result]
(evidence/runtime-backend-validation/vjblog-rust-native-task-settlement-handle-reuse-arm64-20261129-r198/result.md),
[acquisition plan](evidence/runtime-backend-validation/vjblog-rust-native-task-settlement-handle-reuse-arm64-20261129-r198/acquisition-plan.md),
and the immutable candidate binary and exact acquisition script.

### V3-05 typed native closure-capture ownership ARM64 screen (R197)

Rust Cranelift closures now retain checked native ABI captures in their owner,
and the runtime root graph traces those values directly. This removes the
per-invocation decode/re-encode through `RuntimeValue`. Five isolated ARM64
correctness modules passed, including closure collection/release, function
array dispatch, route database captures, shared-cell mutation, and an async Task
capture across collection and resume.

The frozen three-set ARM64 screen completed response replay and shutdown for
all four producers. R197/R196 paired median ratios (95% percentile intervals)
were throughput **2.6837 [2.6757, 2.6838]**, startup **1.0055 [0.9880,
1.0126]**, p95 **0.6316 [0.6280, 0.6422]**, CPU/response **0.3731 [0.3728,
0.3734]**, and peak RSS **0.9926 [0.9918, 1.0026]**. This confirms a material
causal reduction in request cost, but does not pass V3-05: R197/C++ medians
remain throughput **0.8744**, startup **21.5819**, p95 **1.7537**,
CPU/response **1.6376**, and peak RSS **1.1823**. The diagnostic screen is
not the required ten-pair formal confidence-bound result.

The retained request profile returns the next source investigation to the
generated checked-CFG entry and task/root completion path; the profile alone
does not isolate a causal leaf. Startup remains dominated by eager Cranelift
code generation as established by R48/R51. These are separate Rust/C++ parity
boundaries and both remain open. R197 adds no module or point: the sole ledger
remains **28/29 (96.55%)**, V3-05 **0/1**. See the [R197 result]
(evidence/runtime-backend-validation/vjblog-rust-native-typed-closure-captures-arm64-20261129-r197/result.md)
and its frozen acquisition contract and raw profiles.

### V3-05 deferred lowering ownership boundary (R225)

The current runtime call path already supplies the checked program at the lazy
dispatch boundary: `ExecutionState::ensure_native_declaration_compiled` is
reached through the active `NativeHostAdapter`, while each
`NativeCompiledFunction` owns the JIT module and its declaration catalog. A
deferred lowering record can therefore retain an owned declaration and its
immutable lowering metadata, then resolve that declaration's checked CFG from
the active program when `native_resolve_function` is called. The compiler owner
does not need to acquire a new program lifetime.

The required split remains: preflight native support for the complete reachable
checked-CFG graph before application effects; lower and define the entry body
before entry execution; retain only per-function lowering inputs for other
declarations; and lower, define, and publish each deferred function at first
use. The existing Cranelift Task, closure-capture, and continuation ABIs remain
the execution contract. Async task wrappers must be published with their body
before the task is scheduled.

R225 is an implementation-boundary finding, not a correctness or performance
acceptance. It adds no ledger row or point: the sole ledger remains **28/29
(96.55%)**, and V3-05 remains **0/1**. The frozen ARM64 gate remains pending
until independent reachable-code preflight is complete.

### V3-05 deferred lowering implementation slice (R226)

Rust now retains a declaration-keyed lowering plan for every non-reused
reachable function. The plan shares the JIT imports, function catalog, frame
layouts, and immutable native analysis; it resolves the checked function body
from the active `TypedCfgProgram` when `native_resolve_function` first requests
that declaration. The entry body is still lowered before entry execution, and
an async function's wrapper is defined and published together with its body.
The Cranelift Task, closure, and continuation ABIs are unchanged.

The isolated direct-call, async shared-cell continuation, and malformed
reachable-closure preflight regressions passed with these isolated commands:

- `cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline --lib native_static_direct_call_uses_runtime_entry_resolution`
- `cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline --lib native_async_continuation_preserves_shared_cell_closure_state`
- `cargo test --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline --lib native_preflight_rejects_invalid_reachable_closure_identity_before_execution`

`cargo check --manifest-path engine/Cargo.toml --no-default-features --features solution-native-baseline,execution-diagnostics --lib` and
`cargo fmt --manifest-path engine/Cargo.toml --all -- --check` also passed. A
no-feature library check remains unavailable because the existing `driver.rs`
entrypoint requires one of the execution backend features; this is unrelated to
deferred lowering.

R226 proves these specific call and async paths, not complete pre-effect native
support preflight. Other lowering-time rejection branches still need to be
classified and covered by the independent reachable-code preflight before the
frozen ARM64 performance gate is rerun. R226 adds no ledger row or point: the
sole ledger remains **28/29 (96.55%)**, and V3-05 remains **0/1**.

### V3-05 reachable instruction capability preflight slice (R227)

The reachable-CFG preflight now rejects dynamic object construction and
template interpolation before machine-code emission because neither instruction
has a native lowering. Unary and binary operation support is checked through
shared predicates used by both preflight and lowering, so an unsupported
operator/type combination is rejected consistently at the reachable-code
boundary. The preflight also checks whether each instruction's result presence
matches its CFG instruction kind.

The isolated `native_preflight_rejects_reachable_template_before_execution`
regression passed. The native-baseline library check, async shared-cell
continuation regression, formatting, and `git diff --check` passed. These checks
do not prove the remaining type, call-target, frame-layout, helper-ABI, and
terminator constraints are all rejected before effects; those lowering-time
branches remain the next preflight work. No ARM64 performance comparison was
run for R227, which adds no ledger row or point. The sole ledger remains
**28/29 (96.55%)**, and V3-05 remains **0/1**.

### V3-05 optional-null semantics and observable preflight ordering (R228)

The reverse-order optional comparison exposed two owned-boundary defects.
Semantic analysis accepted `null == optional` without assigning the null
expression its contextual Optional type, so checked-HIR-to-CFG lowering failed
with `InvalidCheckedControlFlow`. After that was fixed, native lowering also
selected the left operand merely because its checked type was Optional; a
left-hand null therefore compared the null payload instead of the optional
value. Body analysis now records the contextual type, and native lowering
selects the operand using its checked native null tag.

The isolated
`native_optional_null_comparison_respects_operand_order` differential passes
for `==` and `!=`, both source operand orders, and null and present optional
values. The template-preflight test now performs a counted host effect before
calling a reachable helper whose CFG contains an unsupported Template; native
preflight rejects it and the host effect count remains zero. The direct-call,
async shared-cell continuation, and optional-global regressions also pass.
These results establish the named source and preflight cases only; the other
lowering-time type, call-target, frame-layout, helper-ABI, and terminator
rejections remain to be moved or proven at the pre-effect boundary. No ARM64
performance comparison was run. R228 adds no ledger row or point; the sole
ledger remains **28/29 (96.55%)**, and V3-05 remains **0/1**.

### V3-05 flattened owner-record materialization ARM64 screen (R196)

The isolated public-read triplet completed response replay, database-state, and
clean-shutdown checks for 65,536 requests per producer. Cranelift/C++ ratios
were throughput 0.3199, startup 22.5384, p95 2.8683, CPU/response 4.5909, and
peak RSS 1.2255. Interpreter/C++ ratios were 1.1441, 0.9355, 1.0454, 1.2987,
and 0.4181. This single pair is diagnostic, not statistical acceptance or
causal attribution. Its native ARM64 sample places the next actionable cost at
closure-capture extraction and `encode_host_result` conversion (715 and 709
nested samples; counts overlap); the record-tree helper is not a dominant
sampled frame. Continue from the C++ typed capture-to-frame ownership path.
R196 adds no module or point: the sole ledger remains **28/29 (96.55%)** and
V3-05 remains **0/1**. See the [R196 result](evidence/runtime-backend-validation/vjblog-rust-native-batched-record-fields-arm64-20261129-r196/result.md)
and its frozen acquisition plan and raw profiles.

### V3-05 compiled record-projection plan slice (R302–R303)

R302 froze a narrow Rust Cranelift change: keep checked flat-record projection
metadata immutable in its owning JIT module instead of rebuilding checked
schema maps and descriptor/result vectors per request. The request helper still
validates dynamic handles, generation, nominal owner and field types, result
tags, and safepoint roots. Interpreter and C++ behavior remain unchanged; the
inspected C++ path did not establish a defect. The architecture decision and
its Wasmtime/V8 references are in the [R302 plan](evidence/runtime-backend-validation/vjblog-rust-compiled-projection-plan-arm64-20261130-r302/architecture-plan.md).

R303's two isolated ARM64 modules passed: nested tagged owner/field ordering,
and reference fields through GC pressure. See the
[R303 result](evidence/runtime-backend-validation/vjblog-rust-compiled-projection-plan-arm64-20261130-r303/result.md).

These correctness results add no ledger point. The sole ledger remains
**28/29 (96.55%)** and V3-05 remains **0/1**. The candidate proceeded to the
single frozen ARM64 causal screen documented below.

R304 completed the single frozen ARM64 causal screen for the R302 compiled
projection-plan candidate. Ten pairs produced a 5.58% median CPU/response
reduction (ratio 0.9442, 95% interval [0.9198, 0.9610]); throughput and p95
also improved. The candidate failed the startup upper bound (1.0209) and peak
RSS upper bound (1.0185), so it was rejected and its source change removed.
No threshold was tuned and no second screen was run. The result does not
establish C++ parity. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.
See the [R302 architecture plan](evidence/runtime-backend-validation/vjblog-rust-compiled-projection-plan-arm64-20261130-r302/architecture-plan.md),
[R303 correctness result](evidence/runtime-backend-validation/vjblog-rust-compiled-projection-plan-arm64-20261130-r303/result.md),
and [R304 causal result](evidence/runtime-backend-validation/vjblog-rust-compiled-projection-plan-arm64-20261130-r304/result.md).

### V3-05 Rust Cranelift startup attribution (R305)

R305's isolated ARM64 VJBlog source `public-read` correctness acquisition
validated 16 response bodies and headers, unchanged database state, and
graceful shutdown. It retained 8,471,213 bytes within its 64 MiB budget. The
diagnostic-only startup trace measured `prepare_native_program` at 62.411 ms,
whole-program CFG liveness at 13.958 ms, type facts at 3.475 ms, and all other
measured setup phases below 0.3 ms. The workload CFG had 886 functions and
41,911 instructions. This locates the largest measured boundary but does not
identify its internal cause. Source inspection finds whole-program function
index construction, reachable callable/aggregate fixed-point analysis,
fail-closed instruction preflight, and reachable-list materialization inside
that boundary; none may be removed without preserving complete pre-effect
validation.

The inspected C++ component path uses checked component metadata and per-
function deferred body/liveness publication; it has no equivalent whole-program
callable-target solver. This difference does not itself establish a defect.
Wasmtime's immutable validated-module/store-state split and Julia's
on-demand/concurrent compilation inform ownership and scheduling only; their
policies cannot replace VJ's pre-effect checks or async/root ABI. R305 changed
no execution behavior and acquired no performance metrics, so it adds no
ledger point. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**. See
the [R305 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-startup-architecture-arm64-20261130-r305/result.md)
and the source/architecture analysis linked there.

R306's first callable-preflight attribution attempt validated the service
responses and cleanup but failed its trace parser because the diagnostic writer
emitted unquoted JSON detail keys. The raw report and trace remain preserved;
the one-run module was not retried. The recorder format was fixed and acquired
in a fresh R307 isolation.

R307 passed its isolated ARM64 correctness and trace contract. Callable/aggregate
target analysis took 65.760 ms of the 70.467 ms `prepare_native_program`
interval (93.3%); capability preflight took 3.618 ms over 39,783 reachable
instructions, and reachability took 0.820 ms over 814 reachable functions.
Source review shows repeated full-function solving at both the per-function and
program fixed-point levels. The leading root cause is recomputation of stable
facts rather than a single slow C++-equivalent helper. C++ checked components
authenticate direct-site targets during construction and resolve indirect
sites dynamically; they do not run the same whole-program analysis. LLVM's
finite monotone dataflow worklist is the relevant mature-engine pattern.
R306/R307 change no execution behavior, collect no performance metrics, and add
no ledger point. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**. See
the [R307 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-preflight-attribution-arm64-20261130-r307/result.md).

### V3-05 Rust Cranelift callable-target worklist ARM64 screen (R308)

R308 replaced the program-level full scan in callable-target analysis with a
dirty-function worklist. Its 11 isolated correctness modules passed after a
mutually recursive callable-target case exposed and fixed a non-converging
rescheduling condition. The ARM64 screen completed all ten alternating pairs:
every control and candidate run validated 4,096 response bodies and headers,
matched the database seed identity and before/after row counts, and shut down
cleanly. The 187,232,707 retained evidence bytes were within the 512 MiB total
budget.

The candidate improved startup (median ratio 0.7048, 95% interval
[0.5619, 0.7178]) but failed the frozen retention rule: throughput lower bound
0.9713 < 1.00; CPU/response median 0.9894 > 0.95; p95 upper bound 1.0113 >
1.00; and peak-RSS upper bound 1.0008 > 1.00. CPU/response upper bound 0.9949
met its separate <1.00 condition. The candidate was rejected after this one
screen; thresholds were not adjusted and no second screen was run. The result
does not establish C++ parity and showed no corresponding C++ defect. The
worklist implementation remains an experimental source change, not an
accepted performance candidate. See the [R308 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-callable-worklist-arm64-20261130-r308/result.md)
and its complete raw ARM64 acquisition.

R308 adds no ledger point: the sole ledger remains **28/29 (96.55%)**, V3-05
**0/1**.

### V3-05 Rust Cranelift resume-state dispatch ARM64 screen (R309)

R309 replaced the generated linear resume/cancellation/call-continuation state
scan with Cranelift's switch lowering, preserving the checked continuation
frame and restore blocks. The isolated ARM64 continuation correctness modules
passed. The ten-pair ARM64 VJBlog `public-read` screen validated all responses
and lifecycle checks, but rejected the candidate: CPU/response median improved
only 0.58% (ratio 0.9942, below the frozen 5% requirement); throughput's lower
95% bound was 0.9990, startup's upper bound 1.0352, and peak RSS's upper bound
1.0666. Only p95 met its parity bound. The dispatch change was removed from the
working implementation; no same-sample retuning or repeat screen was performed.

The raw summary contains a copied `R307-control` statistics label. Pair records
identify the actual R308 control by name and its frozen SHA-256; the raw summary
was preserved and the runner's label was corrected after acquisition. This
does not change the measured ratios. R309 adds no point: the sole ledger remains
**28/29 (96.55%)**, V3-05 **0/1**. See the [R309 result](evidence/runtime-backend-validation/vjblog-rust-cranelift-resume-switch-arm64-20261130-r309/result.md).

### V3-05 Rust owner-local GC mark stamps ARM64 screen (R310)

R310 compared Rust `HashSet` visitation with per-owner `(epoch, generation)`
stamp vectors. Nine isolated ARM64 root, ownership, generation-reuse, cycle,
and epoch-wrap correctness modules passed. The single frozen ten-pair ARM64
VJBlog `public-read` screen completed all 20 runs and retained 187,289,950
bytes within its 512 MiB acquisition limit. CPU/response median was 0.98696
(95% interval [0.96132, 1.00224]), throughput median 1.00813 with lower bound
0.99159, startup upper bound 1.00437, p95 upper bound 0.99868, and peak-RSS
median 1.03355 with upper bound 1.05472. The candidate failed four frozen
retention conditions and was removed from the working source. Its 8-byte
per-slot stamp vectors are too costly for this workload; this evidence
motivates a new C++-aligned `uint8_t` mark representation, not a retuned R310
rerun. The complete result and raw evidence are in the
[R310 receipt](evidence/runtime-backend-validation/vjblog-rust-execution-mark-stamps-arm64-20261130-r310/result.md).

R310 adds no point: the sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.

### V3-05 Rust owner-local byte mark bitmap ARM64 screen (R311)

R311 replaced the R310 eight-byte per-slot stamps with one-byte owner-local
marks matching the compact layout already used by C++ `ComponentCollector`,
while retaining Rust handle validation before traversal and sweep. Eight
isolated ARM64 correctness modules passed before the candidate build. The
frozen ten-pair ARM64 R293 `public-read` screen completed all 20 producer runs;
each replayed 4,096 measured responses and passed service/lifecycle checks. It
retained 187,303,173 bytes under its 536,870,912-byte evidence cap.

| Metric | Median ratio | Paired 95% interval | R311 condition | Result |
|---|---:|---:|---|---|
| Throughput | 1.01213 | [0.99902, 1.01999] | lower >= 1.00 | Fail |
| Startup | 0.99420 | [0.97844, 1.03236] | upper <= 1.00 | Fail |
| Client p95 | 0.98327 | [0.96808, 0.99201] | upper <= 1.00 | Pass |
| CPU per validated response | 0.99229 | [0.95460, 0.99771] | median <= 0.95 and upper < 1.00 | Fail: median |
| Peak RSS | 1.02181 | [1.00441, 1.03179] | upper <= 1.00 | Fail |

The candidate is rejected and its byte arrays are removed from the working
implementation. The only passing performance condition is p95; this screen
does not establish parity. The RSS interval remains above parity, and the
screen alone does not attribute that excess to mark storage rather than
allocation, allocator high-water, or run-to-run effects.

The owner-boundary review also found a correctness mismatch independent of the
performance candidate: Rust previously inserted a TaskId into its visited set
before validating it through `TaskArena::get`, silently skipping a stale root.
C++ resolves the Task handle before checking the mark byte and fails the
collection on an invalid handle. Rust now validates arena, slot, generation,
and liveness before deduplicating a TaskId. The existing HashSet mark layout is
retained; this correction passed isolated generation-reuse and invalid-root
recovery tests after the byte candidate was removed. C++ needed no change.

R311 adds no ledger point: the sole ledger remains **28/29 (96.55%)**, V3-05
**0/1**. See the [R311 result](evidence/runtime-backend-validation/vjblog-rust-execution-byte-mark-bitmap-arm64-20261130-r311/result.md)
and its [frozen acquisition plan](evidence/runtime-backend-validation/vjblog-rust-execution-byte-mark-bitmap-arm64-20261130-r311/acquisition-plan.md).

### V3-05 R293 cross-backend runtime attribution (R312)

R312 completed three independent native ARM64 correctness-profile acquisitions
using the frozen R293 `public-read` source-lane producers. Each validated
65,536 warmup and 65,536 measured responses, including every measured body and
header; database seed identity and graceful shutdown passed. Total retained
evidence is 88,156,785 bytes, within the predeclared 192 MiB total and 64 MiB
per-module budgets. The C++ acquisition's archived `fatal.json` records an
obsolete startup-trace truncation assertion; all frozen workload, database,
shutdown and sample conditions passed, so the final summary is accepted for
this diagnostic contract. Earlier failed setup attempts remain preserved.

The five-second `sample` records show candidate boundaries, not normalized CPU
percentages or causal costs. Rust interpreter top-of-stack counts include
`execute_instruction` 244, frame stepping 209 and `RuntimeValue::clone` 99;
Cranelift includes SipHash writes 148, native heap-value decode 35, native task
advancement 23 and runtime graph marking 21. The C++ sample has 12 synchronous
machine-context entries, 9 component job validation entries and 7 baseline
entries. Exact-binary disassembly maps the C++ sample's repeated 32-sample
image address to `ComponentJson::parse_bounded`, which counts entries before
decoding; this is a candidate to count, not evidence of per-request cost or a
root cause. The sample distributions and thread waits differ; counts cannot be
divided or summed into cross-producer CPU shares. They do not prove a GC,
interpreter, Cranelift, or C++ root cause. No new C++ defect was found in this
acquisition.

The architecture direction and proof method are frozen in the
[R312 architecture plan](evidence/runtime-backend-validation/vjblog-rust-cpp-r293-attribution-arm64-20261130-r312/architecture-plan.md):
immutable prepared program state is separated from request-local mutable
execution stores; a common lifecycle owner defines task settlement, roots and
release; backend steps return explicit outcomes; and actual host operations
cross typed host ABI boundaries. This follows documented mature runtime
patterns without transplanting their APIs or collector. No engine implementation
change is justified from raw profile counts alone.

Next: acquire one diagnostic-only atomic module for the unchanged R293 workload
and seed. Reuse the R289 C++ producer only after checking its current C++ source
manifest, and build current Rust interpreter/Cranelift diagnostics with the
existing `execution-diagnostics` feature (the frozen R293 Rust producers omit
that feature). Record current Rust source identities. Reuse existing Rust and
C++ counters to report operation counts per validated response, including
bounded JSON parse calls; add only a counter not already provided, and map
generated code to source functions where possible. These instrumented Rust
builds are not the R293 performance producers, so do not compare their timings
or present diagnostic counts as performance ratios. Preserve independent
process state and the response/lifecycle contract; keep diagnostic counters
out of the performance producer path. This module earns no ledger point. After
a boundary is measured and causally testable, implement a contract-backed fix at its owner
(including C++ if it is defective), run isolated correctness and direct
regressions, then run the unchanged frozen ARM64 ten-pair gate. The full R312
acquisition and analysis are recorded in
[its result](evidence/runtime-backend-validation/vjblog-rust-cpp-r293-attribution-arm64-20261130-r312/result.md).

R312 added no ledger point: the sole ledger remained **28/29 (96.55%)**, V3-05
**0/1**. R313 then ran the same isolated ARM64 public-read fixture through the
exact R289 C++ producer and current-source diagnostic builds of the Rust
interpreter and Cranelift. All three replayed 8,192 response bodies and headers,
preserved database state, and shut down cleanly; module identities and results
are recorded in the [R313 result](evidence/runtime-backend-validation/vjblog-rust-cpp-runtime-ops-arm64-20261130-r313/result.md).
R313 is diagnostic only and adds no point. Its strongest actionable candidate
is the repeated Rust Cranelift string-literal helper path (601,652 whole-process
entries, 73.44 per validated response). The handle is already cached and rooted
by its execution owner, but the cache-hit path enters generic safepoint handling.
R314's isolated cache/root/safepoint test and 8,192-response public-read
correctness module passed. Its ten alternating ARM64 producer pairs missed the
frozen CPU median line (0.96196 against a <= 0.95 bound); other measured bounds
passed. A review found that the selected exact R292 control predates intervening
Rust runtime changes present in the R314 candidate, including R298 and R311,
so the acquisition cannot attribute those ratios to the cached-literal patch.
The candidate did not meet the retention rule and its fast-path code was
removed. Its full producer and acquisition evidence remain archived in the
[R314 result](evidence/runtime-backend-validation/vjblog-rust-cached-literal-fast-path-arm64-20261130-r314/result.md).
R314 adds no point and does not pass V3-05. C++ remains unchanged because no
C++ contract defect was demonstrated. The single ledger remains **28/29
(96.55%)**, V3-05 **0/1**. R315 freezes a same-source control before changing
the shared Cranelift helper's not-due safepoint path.

### V3-05 matched-source Rust Cranelift native-helper safepoint screen (R315)

R315 completed two isolated ARM64 correctness modules for the shared native
helper wrapper. The no-debt case invoked its operation exactly once; the due
case preserved the argument root, reclaimed an unrooted native string and reset
the native-value allocation debt. The matched-source ten-pair `public-read`
screen completed all 20 invocations with response replay, database-state,
readiness, observer and graceful-shutdown checks passing. The candidate/control
source manifests differed only in `engine/src/native_baseline.rs`.

The candidate was rejected by the frozen retention rule: CPU/validated-response
median 1.00062 (required <= 0.95; 95% interval [0.98485, 1.01093]), throughput
interval [0.98435, 1.01487] (required lower bound >= 1.00), and startup interval
[0.98916, 1.03158] (required upper bound <= 1.00). Client p95 and peak RSS passed.
The no-due safepoint recheck removal did not produce a measurable CPU reduction
and is not sufficient to explain the Cranelift performance gap. The candidate
source change was removed; its binaries and complete 180,053,274-byte evidence
remain archived in the [R315 result](evidence/runtime-backend-validation/vjblog-rust-native-helper-safepoint-fast-path-arm64-20261130-r315/result.md).
R315 adds no ledger point: the sole ledger remains **28/29 (96.55%)**, V3-05
**0/1**. No C++ change was supported by this result.

### V3-05 matched-source cached literal fast path (R316)

R316 reran the R314 cached literal fast path using a true matched-source control:
the two binary source manifests differed only in `engine/src/execution.rs` and
`engine/src/native_baseline.rs`. Two isolated owner-cache/safepoint correctness
modules passed. All ten alternating ARM64 pairs completed with all 20 public-read
service invocations replaying 4,096 responses, preserving the database and
shutting down cleanly. Retained evidence is 180,065,680 bytes within budget.

The candidate failed every frozen performance line: throughput lower 95% bound
0.99580 (< 1.00), startup upper bound 1.04088 (> 1.00), p95 upper bound 1.00174
(> 1.00), CPU/response median 0.99330 (> 0.95) and upper bound 1.00059 (not <
1.00), and RSS upper bound 1.01279 (> 1.00). The CPU point estimate is only a
0.67% reduction and its interval includes parity. The candidate was removed;
this result rejects the cached-literal wrapper bypass as a qualifying
performance fix. R314's comparison against R292 remains non-causal and is not
used here. See the [R316 result](evidence/runtime-backend-validation/vjblog-rust-cached-literal-fast-path-matched-arm64-20261130-r316/result.md).

R316 adds no point. The sole ledger remains **28/29 (96.55%)**, V3-05 **0/1**.

### V3-05 matched-source enum-layout type-index ARM64 screen (R317)

The isolated native ABI enum-layout correctness module passed after correcting
its foreign-arena fixture. The matched-source ARM64 service screen completed
all ten pairs and all twenty producer runs with response replay, database
immutability, readiness, observer, and graceful-shutdown checks passing. The
candidate failed the frozen throughput, startup, and CPU/response bounds;
client p95 and peak RSS passed. The CPU/response median was 1.00508 with a
95% interval of [0.95635, 1.02716], so the enum layout type-index lookup did
not produce a measurable CPU reduction. The production candidate was removed;
no C++ defect was established. See the [R317 result](evidence/runtime-backend-validation/vjblog-rust-enum-layout-type-index-arm64-20261130-r317/result.md).

R317 adds no module or point. The sole ledger remains **28/29 (96.55%)**,
V3-05 **0/1**.

### V3-05 current-source local callable and CFG liveness attribution (R318)

R318 used the current native ARM64 Rust Cranelift producer on an isolated
VJBlog `public-read` source workload. All 16 response bodies and headers
validated, the database state was unchanged, shutdown was graceful, and the
complete startup trace was retained within its 64 MiB module budget. Callable
analysis took 9.282 ms; local fixed-point scans consumed 3.129 ms (33.71%).
The separate all-function `native.cfg_liveness` phase took 15.871 ms. Local
fixed-point scans are measurable but only affect cold startup, so they cannot
meet the frozen request CPU reduction criterion alone and are not selected as
the next candidate. Rust currently represents dense CFG value/local sets with
`HashSet`; the C++ root-liveness owner and Cranelift's own stack-map code use
packed bitsets. This is an architectural difference, not yet a demonstrated
C++ defect or a qualifying Rust fix. See the [R318 result](evidence/runtime-backend-validation/vjblog-rust-local-callable-fixed-point-arm64-20261130-r318/result.md)
and [architecture plan](evidence/runtime-backend-validation/vjblog-rust-local-callable-fixed-point-arm64-20261130-r318/architecture-plan.md).

R318 adds no point: the sole ledger remains **28/29 (96.55%)**, and V3-05
remains **0/1**. The next diagnostic is a current-source, uninstrumented ARM64
Cranelift request profile; prior R291/R312 samples are not assumed to describe
the current producer. Its contract and stopping rule are frozen in the
[R319 acquisition plan](evidence/runtime-backend-validation/vjblog-rust-current-cranelift-request-profile-arm64-20261130-r319/acquisition-plan.md).

### V3-05 current-source Rust Cranelift request-owner profile (R319)

R319 completed three isolated current-source native ARM64 Cranelift profiles.
Each ran the frozen VJBlog `public-read` source workload with 65,536 warmup
and 65,536 validated measured responses, unchanged R16 database counts, and
graceful shutdown. `ExecutionState::decode_native_heap_value` was the same
Rust source owner in all three top-of-stack reports (39, 51, and 48 samples).
Those diagnostic sample counts are not exclusive CPU percentages. Source
inspection found that `native_array_append` can materialize a native aggregate
only to type-check it before retaining the original handle. R319 does not
establish the share of samples owned by this append subpath, so R320 freezes a
localized metadata-check/handle-retention candidate rather than claiming a
performance fix. C++ has no demonstrated contract defect. See the [R319
result](evidence/runtime-backend-validation/vjblog-rust-current-cranelift-request-profile-arm64-20261130-r319/result.md).

R319 adds no point. The sole ledger remains **28/29 (96.55%)**; V3-05
remains **0/1**. The candidate boundary and unchanged acceptance gates are
frozen in the [R320 architecture decision](evidence/runtime-backend-validation/vjblog-rust-native-aggregate-append-arm64-20261130-r320/architecture-plan.md).

### V3-05 native aggregate append causal screen (R320)

The R320 isolated correctness subcheck passed, including a real native-value
sweep with the newly appended struct, nested array, and runtime-backed string
arrays held as active roots. The frozen ten-pair ARM64 causal acquisition
completed all 20 isolated producer runs; every run replayed its 4,096 measured
responses, preserved its database, passed readiness and observer admission,
and shut down gracefully. The candidate/control paired median ratios (95%
bootstrap intervals) were throughput 1.0357 [0.6232, 1.1372], startup 0.9824
[0.7070, 1.0232], client p95 0.9654 [0.5548, 0.9786], CPU/response 0.9667
[0.7350, 0.9949], and peak RSS 0.9976 [0.9917, 1.0148]. It missed the frozen
CPU median limit of 0.95 and the throughput, startup, and RSS interval bounds;
the candidate was rejected and its production changes were removed. The
post-revert native ARM64 release build passed. R320 adds no point; V3-05 stays
0/1 and the sole ledger stays 28/29 (96.55%). All per-process evidence is in
the [R320 result](evidence/runtime-backend-validation/vjblog-rust-native-aggregate-append-arm64-20261130-r320/result.md).

### V3-05 checked native type-tag reuse ARM64 causal screen (R321)

The isolated R321 correctness module compared the state-owned cached tag path
with the checked ABI classifier for twelve supported/unsupported types and
ABI tags 0–8, with and without checked facts, including a foreign-arena type;
all comparisons passed. The frozen ten-pair ARM64 acquisition completed all
20 isolated producer runs, response replay, database preservation, readiness,
observer admission, graceful shutdown, and stayed below its evidence ceiling.
The candidate/control paired median ratios (95% bootstrap intervals) were
throughput 1.0208 [1.0174, 1.0333], startup 0.9946 [0.9640, 1.0386], client
p95 0.9791 [0.9504, 0.9877], CPU/response 0.9831 [0.9654, 0.9995], and peak
RSS 1.0026 [0.9639, 1.0093]. CPU/response improved 1.69%, below the frozen
5% minimum; startup and peak-RSS upper bounds also exceeded their limits.
The candidate was rejected and its two Rust production hunks were removed.
Current engine/VJBlog producer inputs again match the R319 frozen manifest.
The C++ value/type owner has a separate representation and no C++ defect or
shared contract mismatch was demonstrated; C++ remains unchanged. R321 adds
no point: the sole ledger remains **28/29 (96.55%)**, V3-05 remains **0/1**.
See the [R321 result](evidence/runtime-backend-validation/vjblog-rust-native-type-tag-reuse-arm64-20261130-r321/result.md).

### V3-05 current-source Rust interpreter request-owner profile (R332)

R332 completed three isolated current-source ARM64 Rust specialized-interpreter
profiles on the frozen VJBlog `public-read` source workload. All three replayed
65,536 measured bodies and headers after 65,536 warmup requests, preserved the
R16 database, and shut down gracefully. `Interpreter::execute_instruction`
was the leading Rust source owner in each top-of-stack report (269, 265, and
206 samples). `run_frame_until_suspend`, `RuntimeValue::clone`, and filesystem
`stat` also recurred. These counts are diagnostic samples, not exclusive CPU
shares. Since `execute_instruction` spans many CFG variants, R332 does not
support changing it as a whole or prove a causal bottleneck. The next step is
line-level attribution of the sampled PCs before selecting a bounded candidate.
No C++ defect was demonstrated. See the [R332 result](evidence/runtime-backend-validation/vjblog-rust-interpreter-owner-profile-arm64-20261130-r332/result.md).

R332 adds no point. The sole ledger remains **28/29 (96.55%)**; V3-05 remains
**0/1**.

### V3-05 interpreter source-line diagnostic (R333–R336)

R333 confirmed that the optimized ARM64 specialized-interpreter workload and
sample collection succeed, but its final Mach-O has no DWARF line table. R334
repeated the producer build with explicit Rust debug/strip flags; the linked
binary still omitted line sections, although its Rust archive objects retained
them. Neither preflight launched a workload. R335 linked those object records
into a dSYM successfully, then stopped before workload launch because the
actual 142 MiB symbol bundle exceeded its frozen 128 MiB sub-budget.

R336 reserved sufficient storage and completed one isolated current-source
ARM64 interpreter profile: 65,536 warmup and measured public-read responses
validated, database counts unchanged, and graceful shutdown. The matching dSYM
resolved 43 unique sampled executor PCs to 59 displayed stack rows. The
largest frame groups span local load/result publication (148 samples across
two PCs), call dispatch (136), and struct materialization (80). These inclusive
counts are not exclusive CPU shares; no single instruction is proven causal.
The frozen runner's final assertion expected a full source path, while `atos`
returns `execution.rs:<line>`; independent symbolication of the exact sample
and dSYM is retained. No runtime code changed and no ledger point was earned.

R333–R336 do not explain the Cranelift performance gap. The next source-level
diagnostic targets the current `solution-native-baseline` Cranelift producer,
using its own ARM64 target/cache and isolated VJBlog process rather than
extrapolating the specialized-interpreter profile. The sole ledger remains
**28/29 (96.55%)**; V3-05 remains **0/1**.
