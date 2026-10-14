# C++ tiered program compilation ownership result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented and verified for the checked subset and fixed public-read
workload. The overall language performance goal remains incomplete.

## Change and evidence

Tiered product compilation now uses one optimizing LLJIT session per immutable
checked program, with canonical function identity and single-worker publication.
Native uses the same session owner with an explicit fast policy. Standalone
compilation and AOT retain their existing policies. Local subset positions never
become shared callable identities. A publication guard poisons future compilation
on every uncommitted admission, lookup, or allocation failure; existing handles
retain shared code lifetime. No Rust code changed.

The before diagnostic included 203 function instances for 84 different functions
across 43 completed jobs. The after diagnostic included 201 instances across 43
jobs, but published exactly 84 functions. Completed compilation wall time was
2,252.371 versus 1,753.486 ms. These instrumented single runs establish ownership
behavior, not a performance speedup or CPU attribution.

Both final Debug suites passed 34/34 tests with assertions enabled. Native tests
cover both policies, reordered overlapping subsets, canonical callable results,
indirect dispatch and execution after session destruction. Tiered tests cover
shared optimizing compilation, lifetime and native-only statistics. All five
ReleaseFast flags built; six ordinary source fixtures per flag passed (30 total).

## Controlled ordinary-command comparison

Ten alternating before/after pairs per length use ordinary source startup,
19 populated public-read cases, concurrency 16, keep-alive, and every-response
status, body and relevant-header validation. Sampling and diagnostics are off.
Short runs validate 200,000 measured responses; long runs validate 2,000,000.
Rows show medians of absolute samples and medians of paired after/before ratios;
these ratios need not equal the ratio of absolute medians. Intervals are paired
bootstrap median 95% intervals. RSS is end memory, not peak memory.

### 10,000 responses per process

| Metric | Before median | After median | Paired ratio | 95% interval |
|---|---:|---:|---:|---:|
| timeToReadyMs | 91.920667 | 91.963667 | 1.002820 | 0.942742–1.029306 |
| timeToAllPathsReadyMs | 101.207541 | 101.667292 | 1.007465 | 0.947393–1.030359 |
| throughputRequestsPerSecond | 9460.358489 | 9453.309890 | 1.025088 | 0.969241–1.048382 |
| latencyP95Ms | 3.308146 | 3.360729 | 0.971259 | 0.961774–1.044044 |
| cpuMsPerValidatedResponse | 0.242000 | 0.241500 | 0.977450 | 0.956303–1.029324 |
| rssBytes | 149913600.000000 | 142606336.000000 | 0.946447 | 0.932753–0.956375 |

No stable startup, CPU, throughput or p95 benefit is demonstrated at this length.
End RSS decreases by about 5.4%.

### 100,000 responses per process

| Metric | Before median | After median | Paired ratio | 95% interval |
|---|---:|---:|---:|---:|
| timeToReadyMs | 94.028188 | 93.977313 | 0.994189 | 0.976716–1.020266 |
| timeToAllPathsReadyMs | 103.363187 | 103.288625 | 0.992790 | 0.979457–1.020693 |
| throughputRequestsPerSecond | 10563.216811 | 10626.058916 | 1.007600 | 1.002643–1.011768 |
| latencyP95Ms | 2.961958 | 2.948250 | 0.996412 | 0.991647–0.998650 |
| cpuMsPerValidatedResponse | 0.144850 | 0.140000 | 0.964040 | 0.961073–0.970914 |
| rssBytes | 164069376.000000 | 143933440.000000 | 0.877380 | 0.867803–0.888149 |

CPU per validated response decreases by 3.6%, end RSS by 12.3%, throughput
increases by 0.8%, and p95 decreases by 0.4%. Startup has no stable improvement.
Removing duplicate function publication is useful but explains only a small part
of total CPU cost. It does not resolve the broader runtime gap or startup pipeline.

## Five separately built strategies versus Node

Ten paired rounds per strategy, 10,000 responses per runtime per round, validate
1,000,000 measured responses. Ratios are VJ/Node paired medians. Every metric
retains absolute values, range, interval and observations in the evidence files.

| Build flag | Ready | All paths | Throughput | p95 | CPU/response | End RSS | Remaining sampled failures |
|---|---:|---:|---:|---:|---:|---:|---|
| cpp-native-baseline | 1.464 | 1.397 | 0.671 | 1.710 | 2.027 | 1.345 | cpuMsPerValidatedResponse |
| cpp-typed-slot-interpreter | 1.329 | 1.260 | 0.673 | 1.745 | 1.693 | 0.908 | None in sampled gates |
| cpp-tiered-jit | 1.480 | 1.428 | 0.646 | 1.796 | 3.141 | 1.522 | cpuMsPerValidatedResponse |
| cpp-trace-jit | 1.583 | 1.564 | 0.379 | 3.038 | 2.755 | 1.092 | throughputRequestsPerSecond, latencyP95Ms, cpuMsPerValidatedResponse |
| cpp-whole-program-aot | 1.495 | 1.440 | 0.590 | 1.921 | 3.371 | 1.586 | cpuMsPerValidatedResponse |

## Interpretation and remaining work

Retain canonical program-owned compilation rather than republishing overlapping
bodies. Do not claim this as a startup improvement or as the dominant runtime
root cause. Short tiered CPU still exceeds the Node gate. The next runtime
investigation must quantify remaining expensive function compilation and whether
tier selection amortizes its actual cost. The source startup replacement still
needs direct construction from checked semantic facts into typed CFG, followed
by equivalent end-to-end measurement; this turn does not implement that boundary.

Authentication, mutation, media, HTML, graceful lifecycle and source-free warm
artifacts remain unaccepted. Long paired Node gates are unknown. Sampled
public-read gates cannot establish complete-application or mainstream-language
acceptance. C++ remains the active implementation track.

## Reproduction and retained evidence

Run `python3 zig-out/performance/cpp-tiered-compilation-ownership-2026-10-01/run_acceptance.py`
only after the five artifact roots have been built and retained. The script
contains exact environment, workload selection, alternating order and test
commands. It rebuilds final Debug suites before sequential performance runs.
Before rerunning, archive `shared-session-diagnostic.jsonl` in the retained root;
the diagnostic logger appends, and repeated rows must not be counted as one run.

- [Decision](vj-cpp-tiered-compilation-session-decision-2026-10-01.md)
- [Stage identities and full metric statistics](../plan/evidence/cpp-tiered-shared-session-five-stage-2026-10-01.json)
- [Short comparison](../plan/evidence/cpp-tiered-shared-session-short-ab-2026-10-01.json)
- [Long comparison](../plan/evidence/cpp-tiered-shared-session-long-ab-2026-10-01.json)
- [Completed compilation diagnostic](../plan/evidence/cpp-tiered-shared-session-diagnostic-2026-10-01.json)
- [Assertion and ordinary-source acceptance](../plan/evidence/cpp-tiered-shared-session-correctness-2026-10-01.json)
