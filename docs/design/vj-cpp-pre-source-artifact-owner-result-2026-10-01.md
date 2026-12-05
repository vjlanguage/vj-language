# C++ pre-source artifact ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

## Confirmed defect

The C++ compiler already rejected legacy bytecode and startup images and disabled
the legacy run cache. Nevertheless, its ordinary source dispatch still entered
the legacy artifact-selection block. That block computed compiler/runtime
identity unconditionally, before checking whether any artifact could be admitted.
Disabling cache acceptance therefore did not eliminate the identity computation.
This was a second executable owner of the same retired admission policy, after
the launcher ownership repair.

Current diagnostics first reduced the earlier IR attribution from approximately
75 ms to 18–19 ms. Adding the actual successful listener-bind event showed that
application execution reached the listener within 0.7–1.2 ms after scheduler
admission. A compiler-main entry timestamp then attributed 23.403, 24.125, and
23.923 ms to CLI work before the source trace. The trace origin does not include
this preceding work; its elapsed values cannot be subtracted directly from an
external process-start measurement and interpreted as application execution.

## Ownership change

Both legacy adjacent-artifact selection and legacy watch-loop artifact admission
are now excluded from C++ product builds. Explicit legacy artifact rejection
remains. The ordinary C++ source path proceeds through full parsing and semantic
checking into the selected checked-program backend. No new selector, cache,
prepared path, benchmark-specific behavior, or Rust implementation was added.

The optional startup trace now publishes:

- `cli.pre-source`: compiler main entry to the ordinary source trace boundary;
  its duration excludes launcher and pre-main work.
- `listener.ready`: successful HTTP listener binding, after `HttpService::start`
  returns success; it does not claim a valid application response.

Tracing is absent in the controlled performance comparison. Failed service start
does not publish listener readiness. Reviewer inspection approved callback
lifetime, aggregate initialization, successful-bind publication, and both
preprocessor boundaries. After removal, the three diagnostic pre-source durations
were 0.294, 0.198, and 0.183 ms. These diagnostic observations identify removed
work; they are not the performance score.

## Controlled ordinary-command comparison

Ten baseline/candidate pairs alternated build order. Each observation used the
ordinary default `vj run vjblog/api.vj`, concurrency 16, 190 responses across the
same 19 populated public-read cases, and an independent Node control. All
responses passed status, body, and relevant-header validation. All VJ observations
were observed source execution. Startup tracing was disabled.

| Metric | Baseline | Candidate |
|---|---:|---:|
| Readiness median, ms | 110.112 | 85.748 |
| Readiness range, ms | 106.158–114.707 | 80.584–88.173 |

The median paired candidate/baseline ratio was 0.768, with deterministic bootstrap
95% interval 0.747–0.812. The paired estimate confirms a 23.2% startup reduction.
The short response count is startup evidence; sustained runtime conclusions
require the separate long sweeps.

## Evidence and reproduction

- [Current source-phase diagnostic](../plan/evidence/cpp-current-owner-startup-diagnostic-2026-10-01.json) (unavailable)
- [Current semantic graph diagnostic](../plan/evidence/cpp-current-owner-semantic-diagnostic-2026-10-01.json) (unavailable)
- [Compiler-entry and listener attribution before removal](../plan/evidence/cpp-current-cli-listener-boundary-diagnostic-2026-10-01.json) (unavailable)
- [Compiler-entry attribution after removal](../plan/evidence/cpp-removed-pre-source-owner-diagnostic-2026-10-01.json) (unavailable)
- [Controlled ordinary-command comparison and binary hashes](../plan/evidence/cpp-pre-source-owner-ordinary-typed-ab-2026-10-01.json) (unavailable)

Retained before/after artifact trees are under
`zig-out/performance/pre-source-artifact-owner-2026-10-01/{baseline,typed}`.
Build with `scripts/maintenance/vj_build.sh
-Dcpp-solution=cpp-typed-slot-interpreter -Doptimize=ReleaseFast`. Use the
corresponding artifact tree as `VJ_ARTIFACT_ROOT` and run
`node scripts/benchmarks/run_vjblog_api_baseline.mjs` with
`BENCHMARK_VJBLOG_LANE=default`, `BENCHMARK_COMPARE_NODE=1`,
`BENCHMARK_CONCURRENCIES=16`, `BENCHMARK_REQUESTS=190`,
`BENCHMARK_STARTUP_TRACE=0`, and the 19 workload paths in the evidence.
Alternate before/after order for at least ten pairs and preserve every raw run.

## Remaining architecture work

The current source-graph diagnostic records 51 modules and 168 dependency edges.
Across three instrumented runs, parsing/loading took 5.567–5.815 ms, edge scanning
6.233–6.487 ms, and full semantic promotion 16.784–17.648 ms. These intervals are
nested inside graph preparation and must not be added to it again. Detailed
logging adds overhead; none of these costs is an uninstrumented benchmark gain.
The earlier 44/75 ms semantic/IR figures are historical attribution.

Further compiler replacement must target the remaining operations with current
attribution. Mature compilers do not establish that fewer representations alone
are faster. Go explicitly uses checked syntax, Unified IR, and SSA, with each
boundary serving a purpose; V8's Ignition provides a baseline execution tier.
The transferable decision is to preserve checked facts and make each executable
representation justify its cost. See the official
[Go compiler architecture](https://go.dev/src/cmd/compile/README) and
[V8 Ignition design](https://v8.dev/blog/ignition-interpreter).

Full application equivalence, graceful shutdown, and an owned source-free C++
artifact format remain incomplete. This result does not declare the overall goal
achieved. Five-strategy long-sweep results are recorded below.

## Five-strategy ordinary-command long sweeps

All five ReleaseFast builds passed. After builds and correctness processes ended,
each retained strategy ran ten alternating VJ/Node pairs at concurrency 16,
10,000 responses per runtime per pair, across the same 19 public-read cases.
All 100 observations qualified; all one million measured responses passed status,
body, and relevant-header validation. Startup tracing was disabled. The command
was ordinary `vj run vjblog/api.vj`, without an adjacent-artifact or cache override.

| Strategy | Ready ms | Ready / Node | Responses/s | Throughput / Node | CPU/response / Node | p95 / Node | RSS / Node |
|---|---:|---:|---:|---:|---:|---:|---:|
| native | 100.133 | 1.688 | 9753 | 0.640 | 3.141 | 1.791 | 1.484 |
| typed | 89.685 | 1.488 | 10164 | 0.664 | 1.716 | 1.751 | 0.914 |
| tiered | 100.022 | 1.659 | 9575 | 0.625 | 3.222 | 1.846 | 1.579 |
| trace | 102.489 | 1.694 | 5845 | 0.381 | 2.743 | 3.006 | 1.088 |
| aot | 101.017 | 1.684 | 9085 | 0.592 | 3.365 | 1.910 | 1.534 |

All five sampled readiness gates now pass. Typed-slot passes all six sampled
metric gates. Native, tiered, and AOT still fail CPU per validated response; trace
still fails throughput, p95, and CPU. Separate sweeps are comparisons, not a
controlled causal experiment between execution strategies. This startup repair
does not establish a sustained-runtime improvement.

### Correctness limits

The focused matrix passed 59 of 60 checks across the five strategies: scalar
owner fixtures, unused-body and transitive-dependency error rejection before
execution, explicit legacy artifact rejection, and compiler identity queries.
Trace failed the callback-return fixture. The retained prior trace build failed
with exactly the same diagnostic; this is an existing unresolved correctness
defect, not a passing check. Complete application equivalence and graceful
shutdown remain incomplete.

A fresh ordinary-command lifecycle check of the retained typed build still
failed: C++ exited by SIGTERM, whereas Node returned exit code zero. Neither
required a forced kill. This idle-stop check is insufficient for in-flight
shutdown acceptance even if it later passes; the current failure already blocks
full lifecycle equivalence. [Current lifecycle evidence](../plan/evidence/cpp-pre-source-owner-graceful-lifecycle-2026-10-01.json) (unavailable).

- [Focused correctness matrix, including the failure](../plan/evidence/cpp-pre-source-owner-five-correctness-2026-10-01.json) (unavailable)
- [Five build identities and retained artifacts](../plan/evidence/cpp-pre-source-owner-five-build-identities-2026-10-01.json) (unavailable)
- [Admission ownership delta](../plan/evidence/cpp-pre-source-artifact-owner-change-2026-10-01.patch) (unavailable)

### Absolute values, variation, and individual gates

Readiness, all-path readiness, p95, and CPU per response are milliseconds;
RSS is bytes; throughput is responses per second. Ratio intervals are paired
95% bootstrap intervals. Raw evidence retains every observation and Node range.

### native

[Raw evidence](../plan/evidence/cpp-pre-source-owner-five-native-public-read-c16-10000-2026-10-01.json) (unavailable)

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 100.133062 | 59.453938 | 95.170750–105.052208 | 1.487–1.725 | Pass |
| timeToAllPathsReadyMs | 105.810791 | 66.635834 | 101.047500–110.512917 | 1.413–1.623 | Pass |
| throughputRequestsPerSecond | 9753.407634 | 15201.336045 | 9024.233338–9958.978559 | 0.618–0.652 | Pass |
| latencyP95Ms | 3.218729 | 1.800022 | 3.098375–3.591208 | 1.728–1.871 | Pass |
| cpuMsPerValidatedResponse | 0.234500 | 0.075000 | 0.230000–0.252000 | 3.079–3.261 | Fail |
| rssBytesAtEnd | 143196160.000000 | 97116160.000000 | 136511488.000000–144343040.000000 | 1.440–1.539 | Pass |

### typed

[Raw evidence](../plan/evidence/cpp-pre-source-owner-five-typed-public-read-c16-10000-2026-10-01.json) (unavailable)

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 89.684541 | 59.826979 | 86.840791–93.819834 | 1.466–1.535 | Pass |
| timeToAllPathsReadyMs | 94.234104 | 66.772188 | 91.543250–101.385167 | 1.381–1.435 | Pass |
| throughputRequestsPerSecond | 10163.805297 | 15312.982290 | 10001.551491–10199.020275 | 0.661–0.666 | Pass |
| latencyP95Ms | 3.134666 | 1.789959 | 3.125833–3.177667 | 1.748–1.765 | Pass |
| cpuMsPerValidatedResponse | 0.127000 | 0.074000 | 0.126000–0.129000 | 1.693–1.716 | Pass |
| rssBytesAtEnd | 88817664.000000 | 97280000.000000 | 88571904.000000–88997888.000000 | 0.911–0.914 | Pass |

### tiered

[Raw evidence](../plan/evidence/cpp-pre-source-owner-five-tiered-public-read-c16-10000-2026-10-01.json) (unavailable)

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 100.022125 | 60.478854 | 97.849583–102.206000 | 1.574–1.681 | Pass |
| timeToAllPathsReadyMs | 106.089667 | 67.428375 | 105.012000–107.975417 | 1.520–1.588 | Pass |
| throughputRequestsPerSecond | 9574.936816 | 15319.302671 | 9424.962243–9947.509479 | 0.619–0.637 | Pass |
| latencyP95Ms | 3.278980 | 1.782646 | 3.160000–3.432750 | 1.800–1.885 | Pass |
| cpuMsPerValidatedResponse | 0.238500 | 0.074000 | 0.231000–0.243000 | 3.135–3.258 | Fail |
| rssBytesAtEnd | 153477120.000000 | 97378304.000000 | 149618688.000000–157220864.000000 | 1.565–1.619 | Pass |

### trace

[Raw evidence](../plan/evidence/cpp-pre-source-owner-five-trace-public-read-c16-10000-2026-10-01.json) (unavailable)

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 102.488833 | 60.367917 | 101.208625–103.327542 | 1.630–1.709 | Pass |
| timeToAllPathsReadyMs | 112.253688 | 67.399084 | 110.758917–114.437792 | 1.605–1.674 | Pass |
| throughputRequestsPerSecond | 5844.692701 | 15324.259344 | 5761.504121–5864.192056 | 0.380–0.383 | Fail |
| latencyP95Ms | 5.367854 | 1.787437 | 5.348375–5.427167 | 2.990–3.030 | Fail |
| cpuMsPerValidatedResponse | 0.203000 | 0.074500 | 0.203000–0.206000 | 2.707–2.750 | Fail |
| rssBytesAtEnd | 106250240.000000 | 97640448.000000 | 106004480.000000–106348544.000000 | 1.087–1.115 | Pass |

### aot

[Raw evidence](../plan/evidence/cpp-pre-source-owner-five-aot-public-read-c16-10000-2026-10-01.json) (unavailable)

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 101.017145 | 59.861958 | 99.759708–102.903875 | 1.661–1.703 | Pass |
| timeToAllPathsReadyMs | 107.739417 | 67.074625 | 106.771083–109.412250 | 1.580–1.611 | Pass |
| throughputRequestsPerSecond | 9084.943838 | 15368.550390 | 8981.079672–9126.564571 | 0.590–0.594 | Pass |
| latencyP95Ms | 3.410208 | 1.780083 | 3.366333–3.464542 | 1.898–1.928 | Pass |
| cpuMsPerValidatedResponse | 0.249000 | 0.074000 | 0.248000–0.252000 | 3.365–3.397 | Fail |
| rssBytesAtEnd | 148774912.000000 | 97116160.000000 | 148029440.000000–149323776.000000 | 1.524–1.567 | Pass |

For long-sweep reproduction, use a retained artifact root and the same harness
settings above, with `BENCHMARK_ROUNDS=10` and `BENCHMARK_REQUESTS=10000`.
