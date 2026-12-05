# Capture-Owned Source Type Interning

Status: implemented; typed-slot correctness and retained comparison completed. Five-backend acquisition completed on two fixed short workflows; one individual tail-latency gate remains outside the threshold. An overall startup or sustained performance improvement is not established. C++ only.

## Measured owner and source defect

Fresh ordinary-source diagnostics attribute 1.331–1.467 ms to owned type capture and canonicalization, inside a 6.034–6.159 ms checked-program lowering stage. This scope is not all startup cost. `capture_source` already owns a source-pointer-to-node table but consults it only after resolving aliases and looking up the terminal node again. Every repeated root or edge query therefore repeats normalization. Fully checked source objects are immutable during this synchronous capture.

## Mature mechanism

[rustc's type context](https://rustc-dev-guide.rust-lang.org/ty.html) interns types within a compilation lifetime. Its [arena/interner ownership](https://rustc-dev-guide.rust-lang.org/memory.html) permits repeated consumers to share canonical objects. VJ adopts the ownership principle in C++: one capture owns one source-to-executable identity table. This is not a persistent application artifact, cross-run reuse, or a benchmark-only path. Structural equivalence still belongs to the existing graph partition refinement, not source pointer equality.

## Invariants and implementation boundary

- A successful normalization of an original source pointer publishes one capture-local node identity. Repeated queries use that identity before resolving the same alias chain again.
- Distinct original source pointers still undergo their own normalization. Nullable flags on alias chains and terminal types remain part of the node key.
- Guarded recursive structural types still publish graph identities before their child edges are captured. Unguarded alias cycles, unresolved variables and incomplete generic aliases retain rejection.
- The table owns no semantic object and is destroyed at capture completion unless moved to the caller's existing owned identity map. Source objects remain borrowed only for synchronous capture.
- Enum unit payloads are synthetic stack objects. Their source pointer must be removed before the captured map leaves the function.
- Root order, duplicate root entries, node discovery order, nominal identity and structural equivalence remain unchanged. Failure publishes no graph or captured map.
- No process-global table, analyzer-lifetime sharing, new execution selector, skipped check or lazy error is introduced.

This replaces repeated normalization inside the existing owner. It does not establish the full compilation-session catalog or solve repeated host publication across modules.

## Completed candidate qualification

Read-only C++ review found no correctness or lifetime blocker. The assertion-active typed-slot Debug suite passed 56/56 with 57 assertion-enabled test translation units. New source-capture fixtures cover repeated roots/edges, nullable aliases, guarded recursion, rejected unguarded cycles, unresolved aliases and variables, resolved-variable chains, independent captures and nonpublication of the caller's map on failure. A dedicated source-enum synthetic-unit-pointer fixture remains absent; ordinary JSON ingress passed, but does not replace that targeted lifetime check.

Twenty ordinary typed-slot source gates passed, including uncalled-body and pattern errors before effects, conversions, projected places, closures/continuations, JSON, database and crypto. Three fresh diagnostic public-read acquisitions passed 30,000 valid responses with graceful exit and authenticated modified-source/product identities.

| Instrumented scope | Predecessor range, ms | Candidate range, ms |
|---|---:|---:|
| Owned type capture and canonicalization | 1.331–1.467 | 0.747–0.771 |
| Parent checked-program lowering | 6.034–6.159 | 5.356–5.435 |

These separate three-run diagnostic acquisitions support a reduction in measured phase work. They are not a paired application readiness score; synchronous trace publication perturbs their timing. Type graph construction and partition refinement are still combined within the capture scope.

Twenty alternating retained predecessor/candidate public-read pairs completed 400,000 valid responses with tracing, census and source artifact reuse disabled. Both products used the same application and load contract. All responses and graceful shutdown were validated.

| Product metric | Predecessor median | Candidate median | Paired candidate/predecessor median | Bootstrap 95% interval |
|---|---:|---:|---:|---:|
| First valid readiness, ms | 43.0582 | 43.0136 | 0.9960 | [0.9739, 1.0247] |
| All sampled paths ready, ms | 44.9321 | 44.8794 | 1.0001 | [0.9765, 1.0230] |
| CPU, ms per valid response | 0.086 | 0.086 | 1.0000 | [1.0000, 1.0116] |
| Throughput, requests/s | 17,483.91 | 17,399.01 | 0.9959 | [0.9921, 1.0059] |
| p95, ms | 1.43390 | 1.44423 | 1.0052 | [0.9959, 1.0089] |
| End RSS, bytes | 45,629,440 | 45,400,064 | 0.9950 | [0.9925, 0.9961] |

Readiness, throughput and p95 intervals cross 1. CPU has the same measured median, with counter granularity limiting precision. No overall startup or sustained speedup is claimed. End RSS is slightly lower in this acquisition; it is not peak memory. Do not present the approximately 0.6 ms diagnostic phase reduction as a measured application-ready reduction.

The candidate removes duplicate normalization within the existing identity owner and has bounded measured product differences. It has not demonstrated a startup breakthrough, and the five-backend acquisition below does not establish broader language parity. The next larger measured children remain function CFG construction and binding discovery; complete dependency checking remains a separate larger frontend scope.

## Acceptance

Check repeated roots and edges, nullable alias chains, guarded recursion, unguarded alias cycles, unresolved aliases, independent captures and synthetic enum payload lifetime. Run assertion-active C++ checks and ordinary-source pre-effect semantic gates. Compare retained predecessor and candidate products on the same real workload with diagnostics and source artifact reuse disabled; include readiness, first valid responses, CPU per valid response, throughput, p95 and RSS. Only retain the candidate as an improvement if equivalent acquisition supports the claimed benefit without a sustained regression. Five-backend qualification remains required before a new common C++ checkpoint is announced.

## Five-backend ordinary-product acquisition

All five build flags built successfully; 100 five-product source gates passed. The retained LLVM-registry generation and current generation passed 130 HTTP contract responses. That HTTP reference is older than the immediate predecessor used by the 400,000-response type-interning performance comparison.

Two fresh profiles completed 2,000,000 valid measured responses: 1,000,000 public-read and 1,000,000 authenticated category-edit. Each profile/flag uses ten alternating VJ/Node pairs at concurrency 16 and 10,000 requests per child. Response body/header equivalence, graceful exits and category persistence were validated. All 60 median/bootstrap-interval gates pass the initial 2x threshold. Individual checks pass 599/600, not 600/600.

### Preserved tail-latency failure

Trace-JIT category-edit round 10 has p95 17.705459 ms against Node 8.489958 ms, ratio 2.085459. Its VJ throughput is approximately 2,505 requests/s versus approximately 3,567–3,678 in the preceding nine VJ rounds. CPU/response is 0.357 ms, compared with 0.344–0.350 ms in those rounds. This establishes a wall-time/tail discrepancy, not its cause. Do not dismiss it as noise or silently replace the acquisition. The runtime waiting/scheduling/I/O path needs attribution before declaring single-run stability. The paired p95 median is 0.5889x and its interval passes; it does not erase the failed round.

Cold source means no application artifact reuse, not OS page-cache eviction. Fresh Node results are not predecessor/current speedup evidence. Fifteen executables, installed resources and 7,361 source/build/workload inputs were authenticated after acquisition. The only changed source inputs since the activation-owner checkpoint are the two subphase instrumentation files, source type interning and its fixtures. Rust and Cargo are unchanged; no commit or push occurred.

| Profile | Flag | Ready VJ/Node | Throughput VJ/Node | CPU/response VJ/Node | p95 VJ/Node | End RSS VJ/Node |
|---|---|---:|---:|---:|---:|---:|
| public-read | cpp-typed-slot-interpreter | 0.7247x | 0.9343x | 1.2923x | 0.9459x | 0.4599x |
| public-read | cpp-native-baseline | 0.7427x | 0.9642x | 1.4077x | 0.8957x | 0.8383x |
| public-read | cpp-tiered-jit | 0.7309x | 0.9553x | 1.4923x | 0.9094x | 0.9406x |
| public-read | cpp-trace-jit | 0.7342x | 0.9199x | 1.3231x | 0.9636x | 0.4658x |
| public-read | cpp-whole-program-aot | 0.7286x | 0.9730x | 1.4000x | 0.8828x | 0.8449x |
| category-edit | cpp-typed-slot-interpreter | 0.7461x | 1.1127x | 1.2284x | 0.5927x | 0.4579x |
| category-edit | cpp-native-baseline | 0.7402x | 1.1405x | 1.1961x | 0.5801x | 0.8861x |
| category-edit | cpp-tiered-jit | 0.7418x | 1.1597x | 1.2711x | 0.5701x | 1.1050x |
| category-edit | cpp-trace-jit | 0.7230x | 1.1248x | 1.2297x | 0.5889x | 0.4631x |
| category-edit | cpp-whole-program-aot | 0.7511x | 1.1656x | 1.1643x | 0.5722x | 0.8928x |

### Absolute values and variation

Absolute values are median [minimum, maximum]. Ratio intervals use 10,000 bootstrap resamples of paired ratios. Units are ms, requests/s, ms per valid response and bytes as labeled. End RSS is not peak memory.

| Profile | Flag | Metric | VJ median and range | Node median and range | Paired ratio and 95% interval |
|---|---|---|---:|---:|---:|
| public-read | cpp-typed-slot-interpreter | readyMs | 44.0205 [41.4905, 45.3874] | 59.9836 [59.0224, 117.152] | 0.7247 [0.7030, 0.7622] |
| public-read | cpp-typed-slot-interpreter | allPathsReadyMs | 44.882 [42.3138, 46.422] | 62.013 [60.9536, 119.341] | 0.7143 [0.6947, 0.7500] |
| public-read | cpp-typed-slot-interpreter | throughput | 16596 [16186.1, 17573] | 17735.2 [17624.4, 17828.5] | 0.9343 [0.9259, 0.9386] |
| public-read | cpp-typed-slot-interpreter | p95Ms | 1.48192 [1.44058, 1.49208] | 1.56371 [1.55433, 1.58167] | 0.9459 [0.9434, 0.9516] |
| public-read | cpp-typed-slot-interpreter | cpuMsPerResponse | 0.084 [0.084, 0.086] | 0.065 [0.064, 0.066] | 1.2923 [1.2923, 1.3131] |
| public-read | cpp-typed-slot-interpreter | endRssBytes | 4.53181e+07 [4.47939e+07, 4.54984e+07] | 9.84515e+07 [9.80582e+07, 9.85661e+07] | 0.4599 [0.4571, 0.4621] |
| public-read | cpp-native-baseline | readyMs | 44.6138 [42.5431, 45.4103] | 59.5761 [57.2024, 61.3956] | 0.7427 [0.7327, 0.7636] |
| public-read | cpp-native-baseline | allPathsReadyMs | 45.4739 [44.4665, 46.3173] | 61.4499 [59.0976, 63.4938] | 0.7342 [0.7245, 0.7513] |
| public-read | cpp-native-baseline | throughput | 17116.2 [16854.7, 17310.7] | 17726.5 [17634.5, 17880.4] | 0.9642 [0.9585, 0.9707] |
| public-read | cpp-native-baseline | p95Ms | 1.40075 [1.39104, 1.44312] | 1.56535 [1.55458, 1.58033] | 0.8957 [0.8918, 0.9005] |
| public-read | cpp-native-baseline | cpuMsPerResponse | 0.091 [0.091, 0.094] | 0.065 [0.064, 0.065] | 1.4077 [1.4000, 1.4186] |
| public-read | cpp-native-baseline | endRssBytes | 8.21166e+07 [8.17725e+07, 8.26245e+07] | 9.8304e+07 [9.67967e+07, 9.86481e+07] | 0.8383 [0.8334, 0.8432] |
| public-read | cpp-tiered-jit | readyMs | 44.2217 [42.8416, 45.5322] | 60.0836 [57.5378, 65.3891] | 0.7309 [0.7037, 0.7630] |
| public-read | cpp-tiered-jit | allPathsReadyMs | 45.0687 [44.0262, 46.471] | 61.9845 [59.4147, 67.5237] | 0.7210 [0.7026, 0.7546] |
| public-read | cpp-tiered-jit | throughput | 16953.7 [16819, 17281.5] | 17756.3 [17667.3, 17811.8] | 0.9553 [0.9501, 0.9585] |
| public-read | cpp-tiered-jit | p95Ms | 1.42317 [1.39496, 1.43596] | 1.5656 [1.56042, 1.57088] | 0.9094 [0.9055, 0.9149] |
| public-read | cpp-tiered-jit | cpuMsPerResponse | 0.097 [0.097, 0.099] | 0.065 [0.065, 0.066] | 1.4923 [1.4923, 1.4923] |
| public-read | cpp-tiered-jit | endRssBytes | 9.27744e+07 [9.139e+07, 9.42899e+07] | 9.84351e+07 [9.81729e+07, 9.88447e+07] | 0.9406 [0.9311, 0.9449] |
| public-read | cpp-trace-jit | readyMs | 44.2964 [41.5653, 45.4717] | 60.6227 [59.0447, 64.9307] | 0.7342 [0.7003, 0.7476] |
| public-read | cpp-trace-jit | allPathsReadyMs | 45.1331 [43.4416, 46.4367] | 62.5697 [61.0066, 66.8571] | 0.7254 [0.6946, 0.7370] |
| public-read | cpp-trace-jit | throughput | 16269.9 [15998.9, 16659.7] | 17705.8 [17403.3, 17792.4] | 0.9199 [0.9138, 0.9308] |
| public-read | cpp-trace-jit | p95Ms | 1.508 [1.49992, 1.51588] | 1.56162 [1.55746, 1.58229] | 0.9636 [0.9577, 0.9687] |
| public-read | cpp-trace-jit | cpuMsPerResponse | 0.086 [0.085, 0.087] | 0.065 [0.064, 0.066] | 1.3231 [1.3077, 1.3385] |
| public-read | cpp-trace-jit | endRssBytes | 4.57359e+07 [4.5482e+07, 4.59899e+07] | 9.82303e+07 [9.68786e+07, 9.86317e+07] | 0.4658 [0.4640, 0.4679] |
| public-read | cpp-whole-program-aot | readyMs | 44.3807 [42.6258, 47.221] | 60.6662 [59.5105, 64.2853] | 0.7286 [0.7061, 0.7481] |
| public-read | cpp-whole-program-aot | allPathsReadyMs | 45.3667 [43.505, 49.2025] | 62.5506 [61.5528, 66.261] | 0.7217 [0.7001, 0.7407] |
| public-read | cpp-whole-program-aot | throughput | 17270.4 [16684.9, 17530.7] | 17740.1 [17674.7, 17833.6] | 0.9730 [0.9676, 0.9792] |
| public-read | cpp-whole-program-aot | p95Ms | 1.3864 [1.35271, 1.47425] | 1.56552 [1.5545, 1.57438] | 0.8828 [0.8802, 0.8901] |
| public-read | cpp-whole-program-aot | cpuMsPerResponse | 0.091 [0.09, 0.093] | 0.065 [0.065, 0.065] | 1.4000 [1.3923, 1.4077] |
| public-read | cpp-whole-program-aot | endRssBytes | 8.27884e+07 [8.20675e+07, 8.35256e+07] | 9.83204e+07 [9.62232e+07, 9.90249e+07] | 0.8449 [0.8395, 0.8478] |
| category-edit | cpp-typed-slot-interpreter | readyMs | 45.6375 [42.9901, 45.9886] | 60.7608 [58.3833, 64.1606] | 0.7461 [0.7275, 0.7696] |
| category-edit | cpp-typed-slot-interpreter | allPathsReadyMs | 99.0124 [97.9962, 100.249] | 133.809 [131.81, 136.799] | 0.7396 [0.7335, 0.7494] |
| category-edit | cpp-typed-slot-interpreter | throughput | 3675.27 [3629.29, 3742.11] | 3323.62 [3243.58, 3351.51] | 1.1127 [1.1029, 1.1188] |
| category-edit | cpp-typed-slot-interpreter | p95Ms | 4.96854 [4.85608, 5.09258] | 8.40717 [8.18658, 8.52787] | 0.5927 [0.5825, 0.6046] |
| category-edit | cpp-typed-slot-interpreter | cpuMsPerResponse | 0.342 [0.339, 0.346] | 0.278 [0.276, 0.282] | 1.2284 [1.2185, 1.2356] |
| category-edit | cpp-typed-slot-interpreter | endRssBytes | 4.55803e+07 [4.54328e+07, 4.57277e+07] | 9.9541e+07 [9.93526e+07, 9.9926e+07] | 0.4579 [0.4558, 0.4589] |
| category-edit | cpp-native-baseline | readyMs | 44.6272 [43.3807, 45.7976] | 60.5246 [58.3627, 62.0214] | 0.7402 [0.7351, 0.7476] |
| category-edit | cpp-native-baseline | allPathsReadyMs | 100.019 [98.9575, 101.101] | 134.048 [130.999, 137.127] | 0.7434 [0.7366, 0.7549] |
| category-edit | cpp-native-baseline | throughput | 3758.16 [3672.29, 3882.04] | 3302.54 [3236.97, 3337.4] | 1.1405 [1.1269, 1.1637] |
| category-edit | cpp-native-baseline | p95Ms | 4.93131 [4.74575, 5.07763] | 8.44371 [8.28108, 8.52021] | 0.5801 [0.5701, 0.5934] |
| category-edit | cpp-native-baseline | cpuMsPerResponse | 0.3355 [0.327, 0.342] | 0.2805 [0.277, 0.282] | 1.1961 [1.1828, 1.2058] |
| category-edit | cpp-native-baseline | endRssBytes | 8.8449e+07 [8.75725e+07, 8.87194e+07] | 9.94345e+07 [9.92543e+07, 9.99588e+07] | 0.8861 [0.8814, 0.8913] |
| category-edit | cpp-tiered-jit | readyMs | 44.4058 [42.1528, 45.8025] | 60.6822 [58.8614, 61.9868] | 0.7418 [0.7212, 0.7514] |
| category-edit | cpp-tiered-jit | allPathsReadyMs | 100.035 [98.0072, 102.606] | 133.595 [132.086, 135.328] | 0.7477 [0.7397, 0.7539] |
| category-edit | cpp-tiered-jit | throughput | 3774.06 [3562.4, 3817.77] | 3251.43 [3165.29, 3283.16] | 1.1597 [1.1300, 1.1762] |
| category-edit | cpp-tiered-jit | p95Ms | 4.91779 [4.74662, 5.12567] | 8.61787 [8.57117, 8.69646] | 0.5701 [0.5609, 0.5775] |
| category-edit | cpp-tiered-jit | cpuMsPerResponse | 0.36 [0.356, 0.366] | 0.2845 [0.282, 0.289] | 1.2711 [1.2474, 1.2782] |
| category-edit | cpp-tiered-jit | endRssBytes | 1.10051e+08 [1.08003e+08, 1.10674e+08] | 9.9541e+07 [9.87136e+07, 9.9926e+07] | 1.1050 [1.1007, 1.1121] |
| category-edit | cpp-trace-jit | readyMs | 44.657 [42.4023, 45.989] | 61.5025 [59.3416, 66.7785] | 0.7230 [0.6975, 0.7489] |
| category-edit | cpp-trace-jit | allPathsReadyMs | 99.5157 [96.8614, 100.396] | 135.292 [132.597, 139.104] | 0.7311 [0.7225, 0.7423] |
| category-edit | cpp-trace-jit | throughput | 3634.78 [2504.93, 3678.17] | 3231.31 [3170.69, 3300.15] | 1.1248 [1.1032, 1.1313] |
| category-edit | cpp-trace-jit | p95Ms | 5.031 [4.9605, 17.7055] | 8.53921 [8.40708, 8.66725] | 0.5889 [0.5797, 0.5970] |
| category-edit | cpp-trace-jit | cpuMsPerResponse | 0.348 [0.344, 0.357] | 0.284 [0.28, 0.293] | 1.2297 [1.2056, 1.2411] |
| category-edit | cpp-trace-jit | endRssBytes | 4.60718e+07 [4.58588e+07, 4.62684e+07] | 9.94918e+07 [9.8943e+07, 1.00123e+08] | 0.4631 [0.4614, 0.4640] |
| category-edit | cpp-whole-program-aot | readyMs | 44.5371 [42.2235, 45.7513] | 60.3467 [58.586, 61.5111] | 0.7511 [0.7289, 0.7556] |
| category-edit | cpp-whole-program-aot | allPathsReadyMs | 102.696 [101.408, 103.831] | 134.698 [132.181, 138.02] | 0.7637 [0.7565, 0.7700] |
| category-edit | cpp-whole-program-aot | throughput | 3762.51 [3615.3, 3806.64] | 3241.87 [3196.97, 3321.34] | 1.1656 [1.1257, 1.1753] |
| category-edit | cpp-whole-program-aot | p95Ms | 4.87279 [4.82038, 5.01025] | 8.51544 [8.38896, 8.80825] | 0.5722 [0.5616, 0.5825] |
| category-edit | cpp-whole-program-aot | cpuMsPerResponse | 0.3295 [0.326, 0.335] | 0.283 [0.277, 0.288] | 1.1643 [1.1424, 1.1830] |
| category-edit | cpp-whole-program-aot | endRssBytes | 8.8662e+07 [8.81623e+07, 8.95222e+07] | 9.94918e+07 [9.87955e+07, 9.97622e+07] | 0.8928 [0.8889, 0.8971] |

## Evidence and remaining work

[Qualification and failed gate](../plan/evidence/cpp-source-type-interning-2026-10-03/final-qualification.json) (unavailable), [public reads](../plan/evidence/cpp-source-type-interning-2026-10-03/public-read-summary.json) (unavailable), [category edits](../plan/evidence/cpp-source-type-interning-2026-10-03/summary.json) (unavailable), [retained comparison](../plan/evidence/cpp-source-type-interning-2026-10-03/retained-comparison/summary.json) (unavailable) and [subphase diagnostics](../plan/evidence/cpp-source-type-interning-2026-10-03/diagnostic/subphase-summary.json) (unavailable) are archived with raw captures, commands, source snapshots and SHA-256 checksums.

No overall startup or sustained improvement is established by the retained interning comparison. Preserve the trace-JIT tail-latency failure for attribution. Continue investigating measured binding/CFG ownership, complete-checking frontend costs and runtime CPU efficiency. Full application parity, hot artifact startup, peak RSS, other applications/platforms and long duration remain unverified. Goal completion is not claimed.
