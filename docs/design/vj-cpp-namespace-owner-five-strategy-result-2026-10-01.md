# C++ five-strategy comparison after namespace ownership repair

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Stage and reproduction

This stage adds canonical namespace identity consumption to the previous IR/function-symbol ownership repairs. All five ReleaseFast builds completed before measurements began. No Rust source or FFI was changed. Build flags are `-Dcpp-solution=cpp-native-baseline`, `cpp-typed-slot-interpreter`, `cpp-tiered-jit`, `cpp-trace-jit`, and `cpp-whole-program-aot`, passed to `zig build` with `-Doptimize=ReleaseFast`.

Each strategy ran ten alternating VJ/Node pairs at concurrency 16 with 10,000 responses per runtime per pair. VJ executed ordinary `vj run vjblog/api.vj` on the populated-response-contract-v2 database with source compilation, adjacent artifacts disabled, execution cache disabled, and no startup tracing. All 100 observations qualified and all 1,000,000 measured response statuses, bodies, and relevant headers validated. The workload remains `/health`, `/api/posts`, and `/api/metadata`. This is sampled-route evidence, not full application differential acceptance or warm-artifact acceptance.

Use the matching artifact root from [build identities](../plan/evidence/cpp-bound-namespace-owner-five-build-identities-2026-10-01.json), set `BENCHMARK_VJBLOG_LANE=source BENCHMARK_COMPARE_NODE=1 BENCHMARK_ROUNDS=10 BENCHMARK_CONCURRENCIES=16 BENCHMARK_REQUESTS=10000 BENCHMARK_STARTUP_TRACE=0`, and run `node scripts/benchmarks/run_vjblog_api_baseline.mjs` with a new `BENCHMARK_OUTPUT`. Exact source-input and binary digests, build-info flags, dirty Git revision, and environment are recorded in that evidence.

## Paired median ratios

| Strategy | Ready ms | Ready / Node | Responses/s | Throughput / Node | CPU/response / Node | p95 / Node | RSS / Node |
|---|---:|---:|---:|---:|---:|---:|---:|
| native | 126.98 | 2.089 | 9571 | 0.549 | 3.485 | 1.736 | 1.458 |
| typed | 114.92 | 1.934 | 10669 | 0.612 | 1.879 | 1.449 | 0.906 |
| tiered | 128.11 | 2.034 | 9730 | 0.562 | 3.538 | 1.672 | 1.552 |
| trace | 128.63 | 2.076 | 5747 | 0.330 | 3.129 | 2.688 | 1.085 |
| aot | 129.21 | 2.061 | 9270 | 0.532 | 3.720 | 1.805 | 1.497 |

Typed-slot passes all six harness metrics, including all sampled paths ready. Native, tiered, trace, and AOT have startup intervals straddling 2x and are marked `Unstable`, not accepted. Their CPU/response metrics fail. Trace also fails throughput and p95. Independent strategy sweeps do not prove causal superiority between backends, but identify typed-slot as the strongest candidate for further application-contract coverage. The controlled before/after ownership comparison is recorded separately in the [namespace result](vj-cpp-bound-namespace-owner-result-2026-10-01.md).

The C++ path has produced repeatable improvements. There is no basis for enabling the conditional Rust fallback. Overall goal completion remains unproven: full application parity, complete lifecycle coverage, and valid-artifact warm startup remain open. Further performance conclusions must use new measurements after correctness coverage expands.

## Raw evidence

- [native](../plan/evidence/cpp-bound-namespace-owner-five-native-c16-10000-2026-10-01.json)
- [typed](../plan/evidence/cpp-bound-namespace-owner-five-typed-c16-10000-2026-10-01.json)
- [tiered](../plan/evidence/cpp-bound-namespace-owner-five-tiered-c16-10000-2026-10-01.json)
- [trace](../plan/evidence/cpp-bound-namespace-owner-five-trace-c16-10000-2026-10-01.json)
- [aot](../plan/evidence/cpp-bound-namespace-owner-five-aot-c16-10000-2026-10-01.json)

## Absolute values and variability

Readiness and p95 units are milliseconds; CPU is milliseconds per validated response; RSS is bytes; throughput is responses per second. Raw files include every observation, quartiles, and absolute confidence intervals.

### native

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Harness gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 126.978791 | 60.784437 | 125.536084–129.422000 | 1.959–2.114 | Unstable |
| timeToAllPathsReadyMs | 127.995312 | 62.920812 | 126.633834–131.339625 | 1.915–2.064 | Unstable |
| throughputRequestsPerSecond | 9570.938030 | 17391.581705 | 8945.390624–10322.510053 | 0.534–0.578 | Pass |
| latencyP95Ms | 2.743749 | 1.583667 | 2.528125–3.053125 | 1.685–1.881 | Pass |
| cpuMsPerValidatedResponse | 0.230000 | 0.066000 | 0.223000–0.237000 | 3.424–3.527 | Fail |
| rssBytesAtEnd | 143679488.000000 | 98443264.000000 | 142508032.000000–144162816.000000 | 1.454–1.469 | Pass |

### typed

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Harness gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 114.917667 | 60.116916 | 113.066208–119.660959 | 1.891–1.951 | Pass |
| timeToAllPathsReadyMs | 115.837854 | 62.175833 | 113.968500–121.319917 | 1.842–1.902 | Pass |
| throughputRequestsPerSecond | 10669.212707 | 17421.322856 | 10569.305516–10732.455186 | 0.610–0.617 | Pass |
| latencyP95Ms | 2.295458 | 1.584750 | 2.276958–2.317500 | 1.445–1.452 | Pass |
| cpuMsPerValidatedResponse | 0.124000 | 0.066000 | 0.123000–0.125000 | 1.864–1.879 | Pass |
| rssBytesAtEnd | 89317376.000000 | 98549760.000000 | 89014272.000000–89604096.000000 | 0.904–0.909 | Pass |

### tiered

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Harness gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 128.110396 | 62.943583 | 125.722166–133.118416 | 1.925–2.154 | Unstable |
| timeToAllPathsReadyMs | 129.127687 | 64.897104 | 126.720375–134.280416 | 1.876–2.100 | Unstable |
| throughputRequestsPerSecond | 9729.998122 | 17431.111825 | 9089.818998–10012.901213 | 0.547–0.571 | Pass |
| latencyP95Ms | 2.653980 | 1.585125 | 2.610708–2.862125 | 1.648–1.728 | Pass |
| cpuMsPerValidatedResponse | 0.236000 | 0.066000 | 0.228000–0.244000 | 3.463–3.621 | Fail |
| rssBytesAtEnd | 151699456.000000 | 98320384.000000 | 149225472.000000–154304512.000000 | 1.529–1.570 | Pass |

### trace

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Harness gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 128.630562 | 62.639208 | 127.377042–132.555959 | 1.987–2.136 | Unstable |
| timeToAllPathsReadyMs | 130.810688 | 64.504688 | 129.602708–135.139542 | 1.966–2.104 | Unstable |
| throughputRequestsPerSecond | 5746.682150 | 17419.196719 | 5588.283365–5792.095346 | 0.328–0.333 | Fail |
| latencyP95Ms | 4.267479 | 1.585458 | 4.240584–4.383458 | 2.683–2.704 | Fail |
| cpuMsPerValidatedResponse | 0.207000 | 0.066000 | 0.205000–0.212000 | 3.114–3.160 | Fail |
| rssBytesAtEnd | 106799104.000000 | 98377728.000000 | 106627072.000000–107020288.000000 | 1.083–1.090 | Pass |

### aot

| Metric | VJ median | Node median | VJ range | Ratio 95% interval | Harness gate |
|---|---:|---:|---|---|---|
| timeToReadyMs | 129.205874 | 60.560521 | 124.438209–131.661000 | 1.992–2.156 | Unstable |
| timeToAllPathsReadyMs | 130.503167 | 62.506833 | 125.637584–132.862500 | 1.950–2.106 | Unstable |
| throughputRequestsPerSecond | 9269.986987 | 17423.353842 | 9197.622059–9347.772783 | 0.530–0.534 | Pass |
| latencyP95Ms | 2.850583 | 1.583625 | 2.813416–2.921375 | 1.785–1.831 | Pass |
| cpuMsPerValidatedResponse | 0.246000 | 0.066000 | 0.243000–0.247000 | 3.687–3.727 | Fail |
| rssBytesAtEnd | 147267584.000000 | 98385920.000000 | 146604032.000000–148340736.000000 | 1.492–1.504 | Pass |
