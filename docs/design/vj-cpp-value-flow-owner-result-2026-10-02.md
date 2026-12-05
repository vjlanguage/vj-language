# Canonical C++ value-flow attribution

## Status and scope

Implemented diagnostic infrastructure; aggregate ownership replacement is proposed separately. No new execution optimization or startup breakthrough is claimed. All production changes are C++; the frozen input delta contains no Rust or Cargo changes. The prior generic-host census omitted allocations after async host return; this owner observes the canonical ValueStore across synchronous and resumed execution.

The fixed populated VJBlog public-read contract uses 19 paths, concurrency 16, keep-alive, exact expected status, body and required response-header checks. Expected 404 responses remain valid work. Each diagnostic flag qualifies 10,000 measured responses, plus startup and qualification; all five flags produce identical counters. Diagnostic timing is excluded from performance scores. This read-heavy workload does not establish full application parity or language acceptance.

## Measured mechanism

| Counter | Count per diagnostic process | Meaning |
|---|---:|---|
| Logical allocations | 3,714,078 | Successful ValueStore heap entries; not malloc calls |
| Array entries | 1,597,155 | Logical entries including copies |
| Record entries | 1,468,728 | Logical entries including copies |
| Validated array copy attempts | 1,444,130 | Includes attempts that could fail allocation |
| Validated record copy attempts | 1,176,953 | Includes attempts that could fail allocation |
| Successful backing detachments | 1 | Array: 1; record and object: 0 |
| Rejected copy handles / primitive failures | 0 / 0 | One owner record; no saturation |

Read and explicit-copy primitive allocation deltas total **2,255,365 successful logical entries, 60.7248% of all allocations**. Record reads account for 909,701, array reads 489,487, record copies 461,551 and array copies 394,626. Nested allocation deltas must not be added to the store total. Validated array/record copy attempts total 2,621,083; their ratio to the allocation total is 70.5716%, but this is not a measured successful-copy allocation share because attempts are recorded before allocation can fail.

Source confirms that each successful mutable aggregate copy publishes a distinct heap entry while sharing backing storage. Mutators update that entry in place and detach backing when needed. Sharing the existing mutable handle directly would change independent mutation semantics. The design cost is the independent mutable wrapper identity on reads/copies; actual backing separation is rare in this workload. Counts do not establish CPU shares, removable work, predicted speedup, or a universal bottleneck. The previous 68.18% primitive share had a narrower denominator; the revised 60.72% corrects coverage rather than showing increased application work.

## Ordinary product measurements

Five serial ReleaseFast builds and ten alternating VJ/Node pairs per flag qualify **1,000,000 measured responses** with profiling disabled. Node is v24.14.1 on the same macOS ARM64 host. VJ uses ordinary source execution with source cache disabled; OS page cache is not purged. Migration/provisioning is excluded from readiness. Health readiness and all-path qualification are separate measures. RSS is sampled at load end, not peak. Paired median ratios and percentile bootstrap intervals use 10,000 resamples, seed 20261002.

| Flag | Ready ms VJ / Node | Throughput rps VJ / Node | p95 ms VJ / Node | CPU ms/response VJ / Node | End RSS bytes VJ / Node |
|---|---:|---:|---:|---:|---:|
| cpp-native-baseline | 57.4435 / 60.8883 | 12826.9849 / 15190.3535 | 2.3638 / 1.8052 | 0.1210 / 0.0750 | 84205568.0000 / 96968704.0000 |
| cpp-typed-slot-interpreter | 45.4599 / 59.8079 | 11915.5022 / 15226.2713 | 2.6812 / 1.8049 | 0.1120 / 0.0750 | 46456832.0000 / 97312768.0000 |
| cpp-tiered-jit | 57.6541 / 60.1374 | 12809.4506 / 15202.7134 | 2.3685 / 1.8035 | 0.1290 / 0.0750 | 93593600.0000 / 97411072.0000 |
| cpp-trace-jit | 57.4278 / 60.1259 | 11680.8605 / 15260.6318 | 2.7355 / 1.7932 | 0.1130 / 0.0750 | 63586304.0000 / 97492992.0000 |
| cpp-whole-program-aot | 57.1324 / 60.1129 | 13031.6058 / 15247.7910 | 2.3229 / 1.7949 | 0.1180 / 0.0750 | 86253568.0000 / 97558528.0000 |

| Flag / metric | Paired VJ/Node median | 95% interval | Observed ratio range |
|---|---:|---:|---:|
| cpp-native-baseline / readyMs | 0.94654 | 0.89928–0.97794 | 0.47954–1.00857 |
| cpp-native-baseline / allPathsReadyMs | 0.92049 | 0.87746–0.95000 | 0.51298–0.97499 |
| cpp-native-baseline / throughput | 0.84567 | 0.83984–0.85279 | 0.82142–0.86463 |
| cpp-native-baseline / p95Ms | 1.30749 | 1.30261–1.31567 | 1.27340–1.33726 |
| cpp-native-baseline / cpuMsPerResponse | 1.62000 | 1.59211–1.63757 | 1.55844–1.65333 |
| cpp-native-baseline / endRssBytes | 0.87307 | 0.86422–0.89800 | 0.86020–0.90806 |
| cpp-typed-slot-interpreter / readyMs | 0.76585 | 0.74722–0.79441 | 0.71723–0.82422 |
| cpp-typed-slot-interpreter / allPathsReadyMs | 0.76028 | 0.73603–0.79299 | 0.71174–0.80087 |
| cpp-typed-slot-interpreter / throughput | 0.78270 | 0.77929–0.78816 | 0.77081–0.78967 |
| cpp-typed-slot-interpreter / p95Ms | 1.48864 | 1.48254–1.49942 | 1.47718–1.51057 |
| cpp-typed-slot-interpreter / cpuMsPerResponse | 1.49333 | 1.48000–1.50667 | 1.48000–1.52000 |
| cpp-typed-slot-interpreter / endRssBytes | 0.47815 | 0.47388–0.48797 | 0.47248–0.49807 |
| cpp-tiered-jit / readyMs | 0.97357 | 0.94000–0.99997 | 0.92322–1.05651 |
| cpp-tiered-jit / allPathsReadyMs | 0.94776 | 0.91594–0.97899 | 0.90184–1.02830 |
| cpp-tiered-jit / throughput | 0.84188 | 0.83417–0.84719 | 0.82632–0.84908 |
| cpp-tiered-jit / p95Ms | 1.31258 | 1.30930–1.32139 | 1.30534–1.32775 |
| cpp-tiered-jit / cpuMsPerResponse | 1.71526 | 1.70000–1.72184 | 1.68421–1.74324 |
| cpp-tiered-jit / endRssBytes | 0.96451 | 0.95692–0.99720 | 0.95223–1.00650 |
| cpp-trace-jit / readyMs | 0.95332 | 0.93784–0.96442 | 0.88738–0.99615 |
| cpp-trace-jit / allPathsReadyMs | 0.92173 | 0.91665–0.93692 | 0.86382–0.96075 |
| cpp-trace-jit / throughput | 0.76669 | 0.76172–0.76690 | 0.75384–0.77058 |
| cpp-trace-jit / p95Ms | 1.52314 | 1.51981–1.53621 | 1.51594–1.54110 |
| cpp-trace-jit / cpuMsPerResponse | 1.50667 | 1.50667–1.52000 | 1.50667–1.53333 |
| cpp-trace-jit / endRssBytes | 0.65189 | 0.65132–0.66836 | 0.65059–0.68571 |
| cpp-whole-program-aot / readyMs | 0.94095 | 0.92037–0.96917 | 0.89525–0.98462 |
| cpp-whole-program-aot / allPathsReadyMs | 0.92641 | 0.90922–0.94101 | 0.88020–0.95631 |
| cpp-whole-program-aot / throughput | 0.85260 | 0.84649–0.85694 | 0.84021–0.86988 |
| cpp-whole-program-aot / p95Ms | 1.29705 | 1.28823–1.30328 | 1.28429–1.31718 |
| cpp-whole-program-aot / cpuMsPerResponse | 1.56956 | 1.56000–1.57333 | 1.53247–1.58667 |
| cpp-whole-program-aot / endRssBytes | 0.88403 | 0.87924–0.90578 | 0.87013–0.92695 |

All 30 sampled median/interval gates meet the initial twofold threshold for this contract. Short sweeps cannot establish sustained execution. Warm artifact startup, peak memory, first-valid-request distributions, writes/mutation-heavy workloads, broader errors, lifecycle behavior, full semantics and other platforms remain open. Whole-program-AOT is an existing strategy name and does not establish pure AOT execution.

## Disabled diagnostic overhead

Ten alternating previous/current native pairs, each with a fresh Node control, qualify another **400,000 responses**. Both retained binary/resource bundles are verified. This comparison measures the diagnostic implementation with its environment variable absent; instrumented runs are separate.

| Metric | Previous median | Current median | Paired current/previous | 95% interval |
|---|---:|---:|---:|---:|
| timeToReadyMs | 57.937416 | 55.620666 | 0.972299 | 0.925203–0.988289 |
| timeToAllPathsReadyMs | 65.656313 | 63.469979 | 0.980799 | 0.933549–0.993879 |
| throughputRequestsPerSecond | 12660.761925 | 12540.532758 | 0.991205 | 0.985384–0.996658 |
| cpuMsPerValidatedResponse | 0.122500 | 0.123000 | 1.008163 | 1.004065–1.008197 |
| rssBytes | 83910656.000000 | 84074496.000000 | 0.998059 | 0.993938–1.012826 |
| latencyMs.p95 | 2.379604 | 2.401000 | 1.011228 | 1.001319–1.017988 |

Disabled instrumentation carries a measured small runtime regression: throughput -0.88%, CPU/response +0.82%, p95 +1.12%. End RSS change is inconclusive. Readiness is lower in this scoped comparison, but no checking/compilation work was removed; do not attribute it to a startup architecture improvement. This overhead is explicitly recorded as a cost of attribution and must not be sold as performance progress. Remove or compile out the instrumentation after its ownership investigation if that cost remains.

## Verification and source identity

- Native value-flow, ValueStore and aggregate-primitive components: 3/3 pass.
- ASan/UBSan versions of the same three components: 3/3 pass; generated machine code is not sanitizer-instrumented.
- Exact fixture: eight successful entries, five array copy attempts, one record copy attempt, two backing detachments, rejected foreign handle, failing negative index, nested primitive deltas, disabled stores and single emission through moves.
- All five rebuilt products: 60/60 ordinary-source checks pass.
- Read-only C++ owner review approves the final diagnostic delta. Review is separate from execution evidence.
- No forced allocation failure, counter overflow, disk failure or multi-process shared-file test was run; exception-safe recording and saturation are source-reviewed.
- Post-measurement checks verify 7,313 current source/build/workload inputs, 15 binaries and 100 resources for each retained revision.

Owned delta: `engine/cpp/include/vj/value_store.hpp`, `engine/cpp/src/value_store.cpp`, `engine/cpp/include/vj/language_primitives.hpp`, `engine/cpp/CMakeLists.txt`, new `engine/cpp/tests/value_flow_profile_test.cpp`. Before/after snapshots preserve the preexisting dirty versions; this is not a diff against a clean HEAD. An unused new CMake cache setup was rejected before building; accepted checks use the established native and sanitizer caches, whose exact commands are retained.

## Decision and next work

Use explicit Copy/Move/Borrow and storage Places to replace wrapper-allocation semantics only after ownership verification covers all execution tiers and host boundaries. Compare a general mutation-heavy application as well as this read application. Keep complete pre-effect checking. Startup investigation remains separate: current instrumented complete semantics is about 20–24 ms; historical 44 ms semantics and 75 ms generic IR are stale and cannot justify another IR-count patch. Quantify exclusive frontend subcosts before replacing canonical identities, storage or checking algorithms.

See [the proposed aggregate ownership reset](vj-cpp-aggregate-ownership-reset-2026-10-02.md) and [the diagnostic owner contract](vj-cpp-value-flow-diagnostic-owner-2026-10-02.md).

## Evidence and reproduction

Retained evidence: [manifest](../plan/evidence/cpp-value-flow-owner-2026-10-02/SHA256SUMS.json) (unavailable). Raw reports preserve per-round absolute values, ranges, environment, actual command path, dataset, response checks and build identity. Scripts retain source/binary verification. Reproduction requires the retained baseline/current bundles, not an arbitrary newly built binary.

Serial stage scripts: `build_five.py`, `qualify_sources.py`, `profile_value_flow.py`, `compare_five.py`, `summarize_five.py`, `controlled_native.py`. Build script invokes `scripts/maintenance/vj_build.sh -Dcpp-solution=<flag> -Doptimize=ReleaseFast`; measurement script invokes `node scripts/benchmarks/run_vjblog_api_baseline.mjs` with source lane, source cache off, 19 fixed paths, c16 and 10,000 requests. Distinct diagnostic processes require distinct output paths. Do not run builds, tests or measurements concurrently or change production inputs during them.
