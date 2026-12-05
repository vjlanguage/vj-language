# Fast Complete-Catalog C++ AOT: Five-Policy Results (2026-10-03)

## Scope and verified outcome

Fresh ordinary-source comparisons use the same fixed nineteen-route populated public-read application and authenticated, persisted category-edit workload as the predecessor. Each policy has ten alternating VJ/Node pairs per workload at concurrency sixteen. Each read child validates 120,000 bodies and headers; each mutation child validates 10,000 and checks persistence. This generation changes only complete-catalog target-machine optimization from LLVM Default to None. Rust/Cargo and the other 7,389 source identities are unchanged.

The completed final audit verifies 13 million responses, 200 normal child exits, 7,390 source identities, 109 resources, 15 binaries and 10,895 comparator dependency files. All sixty bootstrap intervals reproduce. Individual gates pass 560/600; central-and-interval gates pass 56/60. Every failure is complete-AOT first-valid or all-path startup. The other four policies pass all 480 individual and 48 central/interval gates for these fixed workloads. The overall goal remains incomplete.

Five Debug suites pass 60/58/60/60/60. Five ReleaseFast builds, frontend qualification, fifteen route checks and 155 ordinary-source gates pass. Node v24.14.1 and Express 5.2.1 are recorded; drivers invoke the recorded absolute Node executable directly, and the Node-equivalent child uses process.execPath. Hash guards surround acquisition.

## Absolute observations and paired ratios

All units are milliseconds except throughput (validated responses/second) and RSS (bytes). CPU is process CPU divided by validated responses across snapshots bracketing timed load; startup, readiness and shutdown CPU are excluded. It is not exclusive handler CPU. RSS is the endpoint observation, not peak memory. Ranges below are ten observed run minima and maxima, not confidence intervals. Ratios are medians of ten paired ratios; 95% intervals use 10,000 paired bootstrap draws, seed 20261002. Throughput must remain at least 0.5x Node; other metrics at most 2x, including the relevant interval bound.

### public-read

| Policy | Metric | VJ median [min, max] | Node median [min, max] | Paired VJ/Node [95% interval] | Gate |
|---|---|---|---|---|---|
| cpp-native-baseline | First valid response (ms) | 46.139 [40.381, 73.400] | 64.008 [59.687, 96.229] | 0.7169 [0.6116, 0.8722] | Pass |
| cpp-native-baseline | All paths ready (ms) | 51.595 [46.385, 79.439] | 71.817 [67.560, 104.011] | 0.7174 [0.6242, 0.8491] | Pass |
| cpp-native-baseline | Throughput (responses/s) | 19958.829 [17729.453, 20557.204] | 15853.817 [14827.250, 16371.714] | 1.2576 [1.2403, 1.2788] | Pass |
| cpp-native-baseline | p95 (ms) | 1.553 [1.544, 1.800] | 1.743 [1.713, 1.852] | 0.8977 [0.8872, 0.9030] | Pass |
| cpp-native-baseline | Load CPU/response (ms) | 0.066375 [0.065417, 0.070333] | 0.064125 [0.062833, 0.066583] | 1.0390 [1.0292, 1.0449] | Pass |
| cpp-native-baseline | End RSS (bytes) | 84746240.000 [54165504.000, 85557248.000] | 114409472.000 [99254272.000, 125976576.000] | 0.7403 [0.7054, 0.7443] | Pass |
| cpp-typed-slot-interpreter | First valid response (ms) | 44.347 [40.648, 64.732] | 67.077 [59.383, 95.780] | 0.6737 [0.6153, 0.8155] | Pass |
| cpp-typed-slot-interpreter | All paths ready (ms) | 49.243 [45.623, 69.806] | 75.419 [66.920, 104.190] | 0.6670 [0.6112, 0.7971] | Pass |
| cpp-typed-slot-interpreter | Throughput (responses/s) | 19027.070 [18496.123, 19199.805] | 16175.948 [15451.047, 16487.927] | 1.1732 [1.1671, 1.1893] | Pass |
| cpp-typed-slot-interpreter | p95 (ms) | 1.681 [1.669, 1.717] | 1.723 [1.703, 1.779] | 0.9754 [0.9685, 0.9778] | Pass |
| cpp-typed-slot-interpreter | Load CPU/response (ms) | 0.068125 [0.067583, 0.069750] | 0.063375 [0.062250, 0.065667] | 1.0749 [1.0677, 1.0807] | Pass |
| cpp-typed-slot-interpreter | End RSS (bytes) | 45621248.000 [45383680.000, 45858816.000] | 114671616.000 [114196480.000, 125861888.000] | 0.3982 [0.3803, 0.3992] | Pass |
| cpp-tiered-jit | First valid response (ms) | 45.126 [41.085, 65.725] | 82.301 [61.034, 103.238] | 0.5667 [0.4322, 0.9605] | Pass |
| cpp-tiered-jit | All paths ready (ms) | 50.680 [46.260, 71.240] | 90.488 [69.322, 111.910] | 0.5746 [0.4472, 0.9291] | Pass |
| cpp-tiered-jit | Throughput (responses/s) | 20260.650 [20063.078, 20678.566] | 16346.850 [16142.121, 16532.533] | 1.2406 [1.2283, 1.2529] | Pass |
| cpp-tiered-jit | p95 (ms) | 1.541 [1.534, 1.548] | 1.712 [1.698, 1.728] | 0.9001 [0.8967, 0.9044] | Pass |
| cpp-tiered-jit | Load CPU/response (ms) | 0.067958 [0.067083, 0.068250] | 0.062833 [0.062250, 0.063583] | 1.0762 [1.0732, 1.0871] | Pass |
| cpp-tiered-jit | End RSS (bytes) | 97517568.000 [96288768.000, 98091008.000] | 114450432.000 [109969408.000, 125976576.000] | 0.8524 [0.8426, 0.8555] | Pass |
| cpp-trace-jit | First valid response (ms) | 41.624 [40.684, 65.118] | 64.171 [60.721, 118.963] | 0.6656 [0.5563, 0.6779] | Pass |
| cpp-trace-jit | All paths ready (ms) | 46.859 [45.522, 69.937] | 71.906 [69.205, 126.138] | 0.6569 [0.5747, 0.6713] | Pass |
| cpp-trace-jit | Throughput (responses/s) | 18548.025 [17436.177, 18740.689] | 16264.296 [16045.149, 16434.426] | 1.1388 [1.1244, 1.1479] | Pass |
| cpp-trace-jit | p95 (ms) | 1.716 [1.704, 1.738] | 1.716 [1.701, 1.730] | 1.0019 [0.9944, 1.0100] | Pass |
| cpp-trace-jit | Load CPU/response (ms) | 0.069417 [0.068667, 0.070917] | 0.063167 [0.062417, 0.063417] | 1.1028 [1.0907, 1.1167] | Pass |
| cpp-trace-jit | End RSS (bytes) | 45924352.000 [45875200.000, 46104576.000] | 114794496.000 [114327552.000, 126255104.000] | 0.3999 [0.3650, 0.4013] | Pass |
| cpp-whole-program-aot | First valid response (ms) | 311.749 [306.110, 457.269] | 62.012 [59.975, 96.632] | 4.9751 [4.7107, 5.0755] | Fail |
| cpp-whole-program-aot | All paths ready (ms) | 316.795 [311.100, 464.439] | 70.361 [67.940, 104.749] | 4.4795 [4.2650, 4.5411] | Fail |
| cpp-whole-program-aot | Throughput (responses/s) | 18974.254 [18856.510, 19078.230] | 16428.060 [16244.818, 16486.522] | 1.1555 [1.1508, 1.1598] | Pass |
| cpp-whole-program-aot | p95 (ms) | 1.689 [1.679, 1.701] | 1.707 [1.699, 1.727] | 0.9891 [0.9853, 0.9922] | Pass |
| cpp-whole-program-aot | Load CPU/response (ms) | 0.068250 [0.067750, 0.068583] | 0.062542 [0.062167, 0.063250] | 1.0905 [1.0864, 1.0941] | Pass |
| cpp-whole-program-aot | End RSS (bytes) | 151076864.000 [150716416.000, 151437312.000] | 120086528.000 [114245632.000, 126173184.000] | 1.2598 [1.1977, 1.3208] | Pass |

### category-edit

| Policy | Metric | VJ median [min, max] | Node median [min, max] | Paired VJ/Node [95% interval] | Gate |
|---|---|---|---|---|---|
| cpp-native-baseline | First valid response (ms) | 41.527 [40.350, 46.565] | 61.364 [60.103, 68.324] | 0.6804 [0.6632, 0.6885] | Pass |
| cpp-native-baseline | All paths ready (ms) | 98.592 [96.802, 106.871] | 136.464 [134.970, 143.381] | 0.7225 [0.7167, 0.7313] | Pass |
| cpp-native-baseline | Throughput (responses/s) | 3753.625 [3471.953, 3896.189] | 3086.186 [3020.604, 3121.169] | 1.2256 [1.1990, 1.2548] | Pass |
| cpp-native-baseline | p95 (ms) | 4.907 [4.618, 5.207] | 9.021 [8.829, 9.169] | 0.5467 [0.5264, 0.5601] | Pass |
| cpp-native-baseline | Load CPU/response (ms) | 0.335000 [0.329000, 0.349000] | 0.301500 [0.299000, 0.311000] | 1.1061 [1.0874, 1.1229] | Pass |
| cpp-native-baseline | End RSS (bytes) | 87818240.000 [86704128.000, 88784896.000] | 99418112.000 [98992128.000, 99991552.000] | 0.8832 [0.8781, 0.8887] | Pass |
| cpp-typed-slot-interpreter | First valid response (ms) | 41.393 [40.593, 45.590] | 66.335 [61.634, 67.069] | 0.6362 [0.6202, 0.6599] | Pass |
| cpp-typed-slot-interpreter | All paths ready (ms) | 97.309 [95.817, 103.738] | 141.087 [135.578, 141.695] | 0.6956 [0.6887, 0.7081] | Pass |
| cpp-typed-slot-interpreter | Throughput (responses/s) | 3709.973 [3662.085, 3753.366] | 3115.015 [3058.728, 3185.187] | 1.1882 [1.1802, 1.2093] | Pass |
| cpp-typed-slot-interpreter | p95 (ms) | 4.889 [4.816, 5.088] | 8.924 [8.760, 9.065] | 0.5429 [0.5404, 0.5596] | Pass |
| cpp-typed-slot-interpreter | Load CPU/response (ms) | 0.339000 [0.336000, 0.344000] | 0.298500 [0.293000, 0.302000] | 1.1388 [1.1302, 1.1421] | Pass |
| cpp-typed-slot-interpreter | End RSS (bytes) | 45105152.000 [45056000.000, 45400064.000] | 99295232.000 [98877440.000, 99844096.000] | 0.4547 [0.4534, 0.4555] | Pass |
| cpp-tiered-jit | First valid response (ms) | 45.325 [43.534, 63.753] | 66.614 [61.593, 81.129] | 0.6704 [0.6387, 0.7106] | Pass |
| cpp-tiered-jit | All paths ready (ms) | 102.469 [101.332, 123.820] | 141.667 [136.125, 160.572] | 0.7203 [0.6954, 0.7371] | Pass |
| cpp-tiered-jit | Throughput (responses/s) | 3807.281 [3603.274, 3950.653] | 3077.610 [2918.734, 3202.175] | 1.2416 [1.2010, 1.2623] | Pass |
| cpp-tiered-jit | p95 (ms) | 4.785 [4.641, 5.325] | 9.056 [8.653, 9.647] | 0.5322 [0.5207, 0.5604] | Pass |
| cpp-tiered-jit | Load CPU/response (ms) | 0.353000 [0.342000, 0.368000] | 0.298000 [0.291000, 0.315000] | 1.1855 [1.1600, 1.2066] | Pass |
| cpp-tiered-jit | End RSS (bytes) | 109404160.000 [108855296.000, 110297088.000] | 99106816.000 [98664448.000, 99745792.000] | 1.1044 [1.0996, 1.1088] | Pass |
| cpp-trace-jit | First valid response (ms) | 42.299 [40.931, 50.439] | 64.015 [60.034, 67.451] | 0.6806 [0.6229, 0.7374] | Pass |
| cpp-trace-jit | All paths ready (ms) | 98.570 [97.119, 108.668] | 138.894 [134.846, 142.884] | 0.7185 [0.6932, 0.7471] | Pass |
| cpp-trace-jit | Throughput (responses/s) | 3782.186 [3610.341, 3911.334] | 3184.705 [3039.959, 3252.673] | 1.1885 [1.1730, 1.2186] | Pass |
| cpp-trace-jit | p95 (ms) | 4.843 [4.579, 5.382] | 8.700 [8.585, 9.170] | 0.5493 [0.5395, 0.5693] | Pass |
| cpp-trace-jit | Load CPU/response (ms) | 0.336500 [0.328000, 0.347000] | 0.289000 [0.286000, 0.296000] | 1.1522 [1.1433, 1.1818] | Pass |
| cpp-trace-jit | End RSS (bytes) | 45465600.000 [45400064.000, 45645824.000] | 99319808.000 [98877440.000, 99713024.000] | 0.4579 [0.4568, 0.4592] | Pass |
| cpp-whole-program-aot | First valid response (ms) | 315.939 [307.847, 452.080] | 68.823 [61.694, 81.977] | 4.6492 [4.3268, 4.9499] | Fail |
| cpp-whole-program-aot | All paths ready (ms) | 374.430 [363.200, 510.112] | 145.903 [136.300, 158.669] | 2.5975 [2.5359, 2.6924] | Fail |
| cpp-whole-program-aot | Throughput (responses/s) | 3781.289 [3412.409, 3836.883] | 3191.928 [3066.558, 3255.795] | 1.1870 [1.1255, 1.1988] | Pass |
| cpp-whole-program-aot | p95 (ms) | 4.894 [4.747, 8.530] | 8.721 [8.601, 9.034] | 0.5574 [0.5454, 0.5839] | Pass |
| cpp-whole-program-aot | Load CPU/response (ms) | 0.332000 [0.329000, 0.345000] | 0.291000 [0.285000, 0.304000] | 1.1360 [1.1137, 1.1459] | Pass |
| cpp-whole-program-aot | End RSS (bytes) | 151289856.000 [150781952.000, 151453696.000] | 99516416.000 [98811904.000, 99926016.000] | 1.5198 [1.5153, 1.5269] | Pass |

## Root cause and next decision

Three separate instrumented diagnostics identify complete-catalog machine-object generation as the largest measured AOT admission cost: median 257.117 ms, range 204.700–431.637 ms, with all 455 functions, 47,685 LLVM blocks and 266,704 LLVM instructions retained. Object size is 1,637,040 bytes. The earlier Default diagnostic machine-generation median was 1,820.065 ms. These different instrumented cohorts establish phase observations, not a randomized old/new causal estimate. Their throughput and CPU samples are not acceptance scores.

The fresh uninstrumented AOT first-valid paired ratios are 4.9751 for read and 4.6492 for mutation. All-path ratios are 4.4795 and 2.5975. Every one of the twenty AOT pairs fails both startup gates; all its sustained and endpoint RSS gates pass. Thus the None experiment does not solve cold startup.

The selected next experiment replaces baseline LLVM-IR catalog generation with direct baseline native emission from checked continuation CFG. Ownership, roots, shared locals, parallel phi transfer, asynchronous continuation, atomic publication, rollback, target ABI and retirement gates are specified in the [catalog design](vj-cpp-continuation-object-catalog-2026-10-03.md). This emitter is not implemented or measured. V8 [Sparkplug](https://v8.dev/blog/sparkplug) provides a mature mechanism for fast direct emission and shared builtins; the VJ implementation must preserve its own semantics. LLVM MC/object support and ORC linking remain implementation candidates, not a qualified solution. No Rust fallback is justified by these results.

## Limits and reproduction

Use the archived build, qualification, comparison, summary and final-verification scripts in their documented sequence with retained binaries and manifests. Build flags are `-Dcpp-solution=<policy> -Doptimize=ReleaseFast` for the five policy names in the tables. Comparison commands and exact environment fields are retained in both command manifests. The acquisition is source-cold with VJ source cache disabled; the operating-system file cache was not purged. Runs are serialized on the current macOS ARM64 host, which is not an isolated performance machine. Read-only documentation/evidence inspection occurred during acquisition. No additional build, profile or workload ran concurrently.

These two workloads and response oracles do not prove complete language or application differential parity, all failure and lifecycle behavior, valid native-artifact hot startup, peak memory, long-duration stability or platform parity. Previously recorded scores belong to their own source generations. A proposal, successful build or scoped gate does not complete the language goal.

[Archived raw reports, command records, source identities, logs, diagnostics and final audit](../plan/evidence/cpp-aot-fast-object-2026-10-03/README.md) (unavailable).
