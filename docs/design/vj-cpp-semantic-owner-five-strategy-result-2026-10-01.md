# C++ five-strategy comparison after semantic ownership repair

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Stage and contract

This stage includes both IR and semantic consumers of bound definition ownership. All five strategies were built with `zig build -Dcpp-solution=<flag> -Doptimize=ReleaseFast`. The flags are `cpp-native-baseline`, `cpp-typed-slot-interpreter`, `cpp-tiered-jit`, `cpp-trace-jit`, and `cpp-whole-program-aot`. All builds completed before measurement. No Rust implementation or FFI was modified.

Each strategy ran ten alternating VJ/Node pairs, concurrency 16, 10,000 responses per runtime per pair, on the populated-response-contract-v2 dataset. VJ used ordinary `vj run vjblog/api.vj` with source compilation and execution/artifact caches disabled. The harness provisioned an isolated database before sampling. All 100 observations qualified, and all 1,000,000 measured responses passed status, body, and relevant-header validation. Startup tracing was disabled for these comparisons.

Full application differential parity is not established. These sampled-route results remain diagnostic evidence and cannot establish overall goal completion. Warm valid-artifact startup is unmeasured. Ratios are paired medians against each strategy's Node control; separate strategy sweeps do not establish a controlled causal comparison between strategies.

## Summary

| Strategy | Ready ms | Ready / Node | Responses/s | Throughput / Node | CPU/response / Node | p95 / Node | RSS / Node |
|---|---:|---:|---:|---:|---:|---:|---:|
| native | 161.53 | 2.458 | 9457 | 0.539 | 3.511 | 1.771 | 1.460 |
| typed | 149.30 | 2.336 | 10704 | 0.614 | 1.871 | 1.441 | 0.908 |
| tiered | 161.71 | 2.679 | 9708 | 0.556 | 3.568 | 1.681 | 1.536 |
| trace | 162.39 | 2.647 | 5800 | 0.331 | 3.114 | 2.677 | 1.084 |
| aot | 164.28 | 2.693 | 9362 | 0.533 | 3.718 | 1.799 | 1.514 |

All five fail the cold-source startup 2x threshold. Typed-slot is numerically strongest in this sweep and has CPU/response below 2x. Native, tiered, trace, and AOT retain CPU/response ratios above 3x. Trace also fails the throughput and p95 thresholds. Startup improvement does not demonstrate a runtime optimization. The controlled previous-version A/B is documented separately in the [semantic ownership result](vj-cpp-semantic-bound-definition-owner-result-2026-10-01.md).

## Current attribution and next work

A separate single-run trace after repair records 44.030 ms for semantic analysis (including 41.839 ms of source-interface preparation), 41.115 ms for generic IR generation, 6.902 ms for checked-CFG lowering, and 10.443 ms for typed-program setup. These traced timings are diagnostic, have overlapping scopes, and are not the uninstrumented medians above. The trace ends at scheduler drive; it does not fully attribute application initialization and time to the valid health response. Further investigation must account for that remaining interval as well as semantic and IR operations.

The next C++ work should quantify semantic fact recomputation and generic-IR construction after the confirmed path-resolution waste has been removed. A direct checked-program handoff remains a proposed architectural change, not a proven speedup. Complete static checking must remain before side effects; first-request cost must be measured if executable lowering is deferred. No evidence supports enabling a Rust fallback: the C++ changes have already produced controlled improvements.

## Evidence and reproduction

Build identities, binary digests, dirty-worktree source-input digests, and environment are recorded in [build identities](../plan/evidence/cpp-semantic-bound-owner-five-build-identities-2026-10-01.json). Run the ordinary benchmark with `VJ_ARTIFACT_ROOT` from the matching identity and `BENCHMARK_VJBLOG_LANE=source BENCHMARK_COMPARE_NODE=1 BENCHMARK_ROUNDS=10 BENCHMARK_CONCURRENCIES=16 BENCHMARK_REQUESTS=10000 BENCHMARK_STARTUP_TRACE=0`, using `node scripts/benchmarks/run_vjblog_api_baseline.mjs`. Set `BENCHMARK_OUTPUT` to a new evidence file.

- [native raw measurements](../plan/evidence/cpp-semantic-bound-owner-five-native-c16-10000-2026-10-01.json)
- [typed raw measurements](../plan/evidence/cpp-semantic-bound-owner-five-typed-c16-10000-2026-10-01.json)
- [tiered raw measurements](../plan/evidence/cpp-semantic-bound-owner-five-tiered-c16-10000-2026-10-01.json)
- [trace raw measurements](../plan/evidence/cpp-semantic-bound-owner-five-trace-c16-10000-2026-10-01.json)
- [aot raw measurements](../plan/evidence/cpp-semantic-bound-owner-five-aot-c16-10000-2026-10-01.json)
- [Post-repair diagnostic trace](../plan/evidence/cpp-semantic-bound-owner-current-startup-phase-2026-10-01.json)

## Absolute values and variability

CPU units are milliseconds per validated response; RSS units are bytes. Raw evidence includes quartiles, absolute confidence intervals, and every observation.

### native

| Metric | VJ median | Node median | VJ range | Paired ratio 95% interval |
|---|---:|---:|---|---|
| timeToReadyMs | 161.533604 | 65.841292 | 159.831667–165.224125 | 2.398–2.699 |
| timeToAllPathsReadyMs | 162.766563 | 67.809979 | 160.947250–167.386750 | 2.343–2.629 |
| throughputRequestsPerSecond | 9457.231630 | 17537.892561 | 9015.467723–10120.020058 | 0.527–0.562 |
| latencyP95Ms | 2.797479 | 1.579375 | 2.583125–3.083583 | 1.647–1.898 |
| cpuMsPerValidatedResponse | 0.230500 | 0.066000 | 0.224000–0.235000 | 3.462–3.561 |
| rssBytesAtEnd | 144048128.000000 | 98516992.000000 | 142557184.000000–144949248.000000 | 1.455–1.463 |

### typed

| Metric | VJ median | Node median | VJ range | Paired ratio 95% interval |
|---|---:|---:|---|---|
| timeToReadyMs | 149.304229 | 65.584646 | 144.189416–158.902416 | 2.228–2.454 |
| timeToAllPathsReadyMs | 150.157229 | 67.584604 | 145.062625–160.655541 | 2.176–2.389 |
| throughputRequestsPerSecond | 10703.500340 | 17440.354234 | 10642.811160–10782.469434 | 0.609–0.618 |
| latencyP95Ms | 2.286188 | 1.583791 | 2.269917–2.297208 | 1.437–1.454 |
| cpuMsPerValidatedResponse | 0.124000 | 0.066000 | 0.123000–0.124000 | 1.857–1.886 |
| rssBytesAtEnd | 89423872.000000 | 98451456.000000 | 89178112.000000–89636864.000000 | 0.906–0.911 |

### tiered

| Metric | VJ median | Node median | VJ range | Paired ratio 95% interval |
|---|---:|---:|---|---|
| timeToReadyMs | 161.710167 | 60.144229 | 156.912583–166.809625 | 2.451–2.732 |
| timeToAllPathsReadyMs | 162.843021 | 62.088812 | 158.030625–167.900958 | 2.400–2.662 |
| throughputRequestsPerSecond | 9707.845858 | 17526.657068 | 9299.110546–10100.238983 | 0.545–0.562 |
| latencyP95Ms | 2.652979 | 1.578458 | 2.582458–2.809042 | 1.660–1.706 |
| cpuMsPerValidatedResponse | 0.234500 | 0.066000 | 0.228000–0.240000 | 3.530–3.608 |
| rssBytesAtEnd | 151330816.000000 | 98435072.000000 | 147701760.000000–153780224.000000 | 1.526–1.543 |

### trace

| Metric | VJ median | Node median | VJ range | Paired ratio 95% interval |
|---|---:|---:|---|---|
| timeToReadyMs | 162.390646 | 61.302562 | 161.127167–168.193000 | 2.461–2.756 |
| timeToAllPathsReadyMs | 164.625708 | 63.290312 | 163.351292–171.223458 | 2.416–2.712 |
| throughputRequestsPerSecond | 5799.729470 | 17525.261739 | 5713.455768–5822.693738 | 0.330–0.333 |
| latencyP95Ms | 4.236541 | 1.581167 | 4.211041–4.300084 | 2.664–2.698 |
| cpuMsPerValidatedResponse | 0.205000 | 0.066000 | 0.204000–0.207000 | 3.091–3.137 |
| rssBytesAtEnd | 106700800.000000 | 98459648.000000 | 106463232.000000–107020288.000000 | 1.081–1.089 |

### aot

| Metric | VJ median | Node median | VJ range | Paired ratio 95% interval |
|---|---:|---:|---|---|
| timeToReadyMs | 164.276813 | 61.166458 | 159.093833–169.081084 | 2.472–2.758 |
| timeToAllPathsReadyMs | 165.630958 | 63.088563 | 160.399333–171.080959 | 2.423–2.688 |
| throughputRequestsPerSecond | 9361.557026 | 17506.921653 | 8963.659755–9445.634154 | 0.528–0.537 |
| latencyP95Ms | 2.836480 | 1.581042 | 2.757542–3.018708 | 1.769–1.819 |
| cpuMsPerValidatedResponse | 0.243000 | 0.066000 | 0.241000–0.251000 | 3.689–3.748 |
| rssBytesAtEnd | 148561920.000000 | 98295808.000000 | 146997248.000000–149667840.000000 | 1.503–1.520 |
