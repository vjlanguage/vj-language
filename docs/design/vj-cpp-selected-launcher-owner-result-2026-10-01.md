# C++ launcher execution ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Root cause and boundary

Disabling adjacent artifact lookup produced approximately 113 ms startup on the expanded public-read workload, but the ordinary default command took approximately 134 ms and failed the 2x gate. The default-lane result must take precedence for claims about normal `vj run`.

A preserved launcher diagnostic attributed 23.168 ms to compiler/runtime identity hashing and 0.033 ms to image admission. This is operation attribution from one instrumented run, not a performance benchmark. The compiler already disabled legacy execution caches and rejected legacy bytecode/startup images for C++ builds, while the launcher did not receive the same build selection and still hashed/probed those unsupported artifacts. That mismatch added work before entering the compiler and retained a dispatch path to an incompatible runtime.

The build now propagates the existing `VJ_CPP_PRODUCT_EXECUTION` selection to the launcher for all five C++ strategies. Their launcher forwards commands to the selected compiler, which owns checked-program execution and rejects unsupported legacy artifacts. Legacy-build artifact dispatch is excluded from the C++ dispatch branch. Explicit `compiler-identity` remains a supported information command. No new benchmark-specific selector, cache, prepared path, or Rust code was added.

The existing parsing progress banner is also flushed before compilation so redirected long-running CLI output publishes actual source-path evidence. Timing includes the flush; the benchmark classifier was not relaxed. The initial default-lane sweep with buffered output remains unqualified, rather than retroactively receiving an assumed execution path.

## Correctness and review

All five ReleaseFast builds passed. C++ review approved both changes and confirmed flag propagation, argument forwarding, artifact rejection, executable lifetime, and unchanged Windows limitation. Its build-comment clarification was applied. Manual checks passed four explicit legacy artifact rejection cases (`run` and direct `.vjbc`/`.vjimg` paths), the explicit compiler identity command, and five scalar bound-owner fixtures with verified result payloads. These focused checks do not prove complete language coverage.

## Evidence

- [Before: ordinary default workload](../plan/evidence/cpp-ordinary-default-typed-public-read-c16-10000-2026-10-01.json)
- [Before: launcher operation attribution](../plan/evidence/cpp-default-launcher-before-attribution-2026-10-01.json)
- [Launcher/build ownership delta](../plan/evidence/cpp-launcher-execution-owner-change-2026-10-01.patch)
- [CLI output publication delta](../plan/evidence/cpp-source-progress-publication-change-2026-10-01.patch)
- [Routing and scalar correctness](../plan/evidence/cpp-launcher-selected-owner-correctness-2026-10-01.json)
- [Five-strategy build identities](../plan/evidence/cpp-selected-launcher-owner-five-build-identities-2026-10-01.json)

The build identities include binary hashes, source-input hashes, flags, dirty Git revision, and environment. C++ still has no owned source-free checked-program artifact format. This repair removes incompatible admission; it does not implement warm-artifact execution. Full application differential parity, including authentication, mutations, media, HTML, and complete lifecycle behavior, remains unverified.

## Five-strategy ordinary default-command measurements

All builds and correctness processes completed before performance sampling. Each strategy ran ten alternating VJ/Node pairs, concurrency 16, 10,000 requests per runtime per pair, across the 19 populated public-read cases. All 100 observations qualified as actually observed execution paths, and all one million measured responses validated statuses, bodies, and relevant headers. No startup tracing, special prepared path, source-lane cache override, or benchmark-specific product branch was used. The actual command was ordinary `vj run vjblog/api.vj`.

| Strategy | Ready ms | Ready / Node | Responses/s | Throughput / Node | CPU/response / Node | p95 / Node | RSS / Node |
|---|---:|---:|---:|---:|---:|---:|---:|
| native | 125.40 | 2.075 | 9701 | 0.637 | 3.168 | 1.780 | 1.511 |
| typed | 113.96 | 1.883 | 10234 | 0.668 | 1.687 | 1.738 | 0.921 |
| tiered | 127.33 | 2.084 | 9694 | 0.632 | 3.182 | 1.818 | 1.573 |
| trace | 128.49 | 2.172 | 5812 | 0.379 | 2.747 | 3.019 | 1.107 |
| aot | 126.90 | 2.102 | 8981 | 0.585 | 3.376 | 1.926 | 1.541 |

Typed-slot passes all six sampled harness gates. Other strategies remain individually assessed in the detailed gates below; no advantage offsets a failing metric. Warm artifact execution and complete application parity remain unproven. These separate strategy sweeps are performance comparisons, not a controlled causal experiment between their implementations.

### Reproduction

Build `zig build -Dcpp-solution=<flag> -Doptimize=ReleaseFast` using one of the five flags recorded in the identity evidence. Set `VJ_ARTIFACT_ROOT` to the matching measured artifact root or verified retained snapshot. Run `node scripts/benchmarks/run_vjblog_api_baseline.mjs` with `BENCHMARK_VJBLOG_LANE=default`, `BENCHMARK_COMPARE_NODE=1`, `BENCHMARK_ROUNDS=10`, `BENCHMARK_CONCURRENCIES=16`, `BENCHMARK_REQUESTS=10000`, `BENCHMARK_STARTUP_TRACE=0`, and the comma-separated 19 paths listed in the raw evidence as `BENCHMARK_WORKLOAD_PATHS`. Choose a new `BENCHMARK_OUTPUT`.

### Raw evidence
- [native](../plan/evidence/cpp-selected-launcher-owner-five-native-public-read-c16-10000-2026-10-01.json)
- [typed](../plan/evidence/cpp-selected-launcher-owner-five-typed-public-read-c16-10000-2026-10-01.json)
- [tiered](../plan/evidence/cpp-selected-launcher-owner-five-tiered-public-read-c16-10000-2026-10-01.json)
- [trace](../plan/evidence/cpp-selected-launcher-owner-five-trace-public-read-c16-10000-2026-10-01.json)
- [aot](../plan/evidence/cpp-selected-launcher-owner-five-aot-public-read-c16-10000-2026-10-01.json)

### Absolute values and variability

Units: readiness and p95 in milliseconds, CPU in milliseconds per validated response, RSS in bytes, throughput in responses per second. Raw evidence includes every observation, quartiles, and absolute confidence intervals.

### native

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 125.397500 | 60.392480 | 120.955166–126.746541 | 1.979–2.116 | Unstable |
| timeToAllPathsReadyMs | 131.621521 | 67.407438 | 126.560125–134.063875 | 1.868–1.984 | Pass |
| throughputRequestsPerSecond | 9700.539364 | 15227.007038 | 9014.097711–9950.840361 | 0.626–0.645 | Pass |
| latencyP95Ms | 3.208083 | 1.798792 | 3.121750–3.483500 | 1.758–1.823 | Pass |
| cpuMsPerValidatedResponse | 0.236000 | 0.074500 | 0.231000–0.253000 | 3.127–3.230 | Fail |
| rssBytesAtEnd | 143851520.000000 | 93241344.000000 | 138313728.000000–144801792.000000 | 1.479–1.549 | Pass |

### typed

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 113.956458 | 61.318084 | 111.462875–118.885458 | 1.776–1.911 | Pass |
| timeToAllPathsReadyMs | 118.682604 | 68.450563 | 116.306333–126.799375 | 1.663–1.785 | Pass |
| throughputRequestsPerSecond | 10233.672172 | 15269.855651 | 10115.748184–10275.830702 | 0.665–0.678 | Pass |
| latencyP95Ms | 3.114708 | 1.793916 | 3.102292–3.143875 | 1.731–1.749 | Pass |
| cpuMsPerValidatedResponse | 0.126000 | 0.075000 | 0.126000–0.128000 | 1.676–1.705 | Pass |
| rssBytesAtEnd | 89653248.000000 | 97304576.000000 | 89407488.000000–89882624.000000 | 0.919–0.961 | Pass |

### tiered

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 127.333605 | 60.789750 | 123.910125–130.197209 | 2.023–2.126 | Fail |
| timeToAllPathsReadyMs | 133.158229 | 67.658875 | 129.567500–139.347500 | 1.901–1.991 | Pass |
| throughputRequestsPerSecond | 9694.027974 | 15334.261483 | 9278.144510–9865.034811 | 0.612–0.637 | Pass |
| latencyP95Ms | 3.251459 | 1.783354 | 3.143000–3.443917 | 1.802–1.905 | Pass |
| cpuMsPerValidatedResponse | 0.236000 | 0.074000 | 0.232000–0.246000 | 3.142–3.280 | Fail |
| rssBytesAtEnd | 153796608.000000 | 97640448.000000 | 149274624.000000–156975104.000000 | 1.557–1.617 | Pass |

### trace

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 128.488979 | 59.401542 | 127.667541–132.732917 | 2.144–2.198 | Fail |
| timeToAllPathsReadyMs | 138.148480 | 66.729083 | 137.089709–145.591750 | 2.062–2.106 | Fail |
| throughputRequestsPerSecond | 5812.317861 | 15347.310782 | 5666.231888–5863.060025 | 0.375–0.383 | Fail |
| latencyP95Ms | 5.395437 | 1.788166 | 5.349834–5.525333 | 3.000–3.054 | Fail |
| cpuMsPerValidatedResponse | 0.204000 | 0.074500 | 0.203000–0.209000 | 2.720–2.764 | Fail |
| rssBytesAtEnd | 107438080.000000 | 97189888.000000 | 107200512.000000–107823104.000000 | 1.099–1.129 | Pass |

### aot

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 126.903021 | 60.183480 | 123.903625–131.797125 | 2.079–2.120 | Fail |
| timeToAllPathsReadyMs | 133.068187 | 67.212792 | 130.364917–141.399792 | 1.953–1.993 | Pass |
| throughputRequestsPerSecond | 8981.145408 | 15353.366908 | 8849.724273–9091.808973 | 0.584–0.590 | Pass |
| latencyP95Ms | 3.436271 | 1.783354 | 3.404458–3.496333 | 1.909–1.931 | Pass |
| cpuMsPerValidatedResponse | 0.252000 | 0.075000 | 0.248000–0.256000 | 3.353–3.430 | Fail |
| rssBytesAtEnd | 149733376.000000 | 97288192.000000 | 149127168.000000–150634496.000000 | 1.530–1.577 | Pass |

## Controlled ordinary-command before/after confirmation

Ten alternating baseline/candidate pairs used identical ordinary-default command paths, 19 request cases, concurrency 16, 190 validated responses per runtime per observation, and paired Node controls. All pairs qualified. Baseline readiness median was 137.798 ms; candidate median was 112.548 ms. The paired candidate/baseline median was 0.810, with bootstrap 95% interval 0.801–0.820. This confirms an approximately 19.0% startup improvement from the launcher ownership repair. The 190-response observations are startup evidence; sustained runtime conclusions use the separate 10,000-response sweeps above.

- [Ordinary-command controlled comparison](../plan/evidence/cpp-launcher-owner-ordinary-typed-ab-2026-10-01.json)
