# Direct code-owner replacement: five-policy application qualification

Status: current post-retirement generation, ARM64/macOS, C++ only. The broader goal remains active.

## Accepted generation and experiment

Five ReleaseFast products use ordinary `vj run` cold-source startup with source caching disabled and complete static checking before effects. The current source manifest has 7,706 inputs; 69 native tests, five product builds and 175 ordinary-source gates pass. Comparator identities pin Node v24.14.1 and Express 5.2.1. Rust and Cargo remain unchanged.

Each cohort alternates VJ/Node process order over ten pairs, concurrency 16 with keep-alive. Public-read covers 19 fixed populated-fixture routes (including expected errors), 120,000 requests per process. Category-edit uses 10,000 authenticated writes per process and verifies exact database state before and after graceful shutdown plus a public read. Every response must pass status, body and required-header checks. Five short startup cohorts use 1,000 requests per process and do not score sustained performance.

All 15 cohorts qualify 13,100,000 responses and 300 normally exited application processes. No pair is omitted. Response accounting, lifecycle, resource conversions, execution identity, paired medians and ranges independently replay. Driver bootstrap intervals remain in raw reports but are not independently replayed; tables use observed ranges.

## Core long-load ratios

Values are paired VJ/Node medians; smaller is better except throughput. First response is validated health readiness, all paths is separately validated readiness, and RSS is sampled peak during load.

| Profile | Policy | First response | All paths | Throughput | p95 | CPU/response | Peak RSS |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| public-read | cpp-native-baseline | 0.717212 | 0.718181 | 1.145700 | 0.996437 | 1.101794 | 0.404679 |
| public-read | cpp-typed-slot-interpreter | 0.728950 | 0.720443 | 1.145740 | 0.993295 | 1.100723 | 0.398684 |
| public-read | cpp-tiered-jit | 0.734869 | 0.740036 | 1.262792 | 0.898414 | 1.071626 | 0.718291 |
| public-read | cpp-trace-jit | 0.705325 | 0.706382 | 1.119831 | 1.012714 | 1.120262 | 0.398644 |
| public-read | cpp-whole-program-aot | 0.831610 | 0.811238 | 1.171258 | 0.970957 | 1.075375 | 0.459967 |
| category-edit | cpp-native-baseline | 0.736161 | 0.749042 | 1.183873 | 0.571460 | 1.130788 | 0.459919 |
| category-edit | cpp-typed-slot-interpreter | 0.717880 | 0.737159 | 1.181619 | 0.569276 | 1.146891 | 0.453427 |
| category-edit | cpp-tiered-jit | 0.730945 | 0.752603 | 1.218170 | 0.545689 | 1.199437 | 0.946078 |
| category-edit | cpp-trace-jit | 0.744386 | 0.753514 | 1.151892 | 0.576624 | 1.176025 | 0.453947 |
| category-edit | cpp-whole-program-aot | 0.833112 | 0.798753 | 1.184984 | 0.561315 | 1.130314 | 0.529121 |

One observed core pair fails: AOT category-edit round 10 has p95 22.904917 ms versus Node 8.877875 ms, ratio 2.580000. The AOT write paired median is 0.561315, but the outlier remains a failure and cannot be canceled by that median. The other nine long-load cohorts pass every observed six-metric pair. See [threshold accounting](../plan/evidence/cpp-direct-continuation-owner-2026-10-03/post-retirement-performance/core-observed-thresholds.json).

For that failing VJ process (PID 10949), load duration is 4,626.070750 ms and CPU/response 0.333164 ms. Rounds 1–9 have VJ load durations 2,607.133584–2,831.315500 ms, while CPU/response remains 0.324201–0.347895 ms. User/system load CPU in round 10 is 1,293.383500/2,038.256250 ms, inside the ranges of rounds 1–9. This localizes the anomaly to excess elapsed latency without a comparable increase in measured process CPU. It does not distinguish server waiting, filesystem/database latency, OS scheduling, or load-client stalls. Client diagnostics and request-level timeline capture were disabled in this scored matrix; the exact cause remains unknown. A fresh equivalent diagnostic reproduction with those observation boundaries is required before any runtime fix.

## Causal control and diagnostic boundaries

The separately archived 7,710-input pre-retirement generation has ten alternating predecessor/candidate AOT application pairs: first-response medians 82.005500 and 59.990604 ms, median paired ratio 0.722659 [0.609264, 0.799268], a 27.7% reduction by paired medians. CPU through the first response decreases 31.9% by paired medians. Those controls identify the whole owner replacement benefit; they neither score throughput nor supply current rebuilt-product timings.

Five accepted instrumented processes of that archived generation locate direct catalog preparation at 5.698416 ms, complete semantic checking at 18.195 ms and checked lowering at 5.110 ms. The catalog contains 455 functions, 3,614 checked blocks and 19,469 checked instructions, producing 1,350,788 bytes. First-tier object and LLVM IR phases are absent; optimizing LLVM provider/build dependencies remain. Code/source bindings and lifetime records pass independent checks. Diagnostic processes are excluded from performance scores.

## Remaining work and reproduction

Warm valid-artifact startup, CPU-heavy applications, broader application/lifecycle coverage, other platforms, hardened-runtime configurations and full-product sanitizers remain unqualified. Cold-source read/write results cannot establish those gates. The next investigation measures exclusive graph/checking costs and actual type/binding replay before selecting a frontend replacement.

[Next owner investigation](vj-cpp-startup-next-owner-investigation-2026-10-04.md).
[Current raw replay](../plan/evidence/cpp-direct-continuation-owner-2026-10-03/post-retirement-performance/final-replayed-metrics.json).
[Current source/product identities and exact acquisition commands](../plan/evidence/cpp-direct-continuation-owner-2026-10-03/post-retirement-performance/).

Use the recorded guarded driver commands against the exact retained products and source identities. Captures require a fresh output directory; the executed reports are immutable. Source/product archives preserve those contents, not a standalone toolchain/dependency rebuild bundle.

## Absolute values and full observed ranges

Each cell is median [minimum, maximum]. Paired ratio medians are not marginal median ratios. Times are milliseconds, throughput valid responses/second, and RSS bytes. Short startup cohorts remain visible without being promoted into runtime scores.

### cpp-native-baseline / public-read / 1000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 42.756270 [38.700541, 44.651750] | 60.901812 [58.945458, 72.837292] | 0.703200 [0.556115, 0.739024] |
| timeToAllPathsReadyMs | 49.399250 [45.183125, 51.024083] | 69.444563 [67.672625, 82.503084] | 0.706175 [0.612017, 0.738004] |
| throughputRequestsPerSecond | 17917.060550 [16746.666890, 18227.968083] | 12233.217293 [11970.833065, 12478.026974] | 1.475837 [1.349084, 1.507785] |
| latencyP95Ms | 1.770938 [1.740833, 1.874125] | 2.122292 [2.073084, 2.228750] | 0.831055 [0.802262, 0.894660] |
| cpuMsPerValidatedResponse | 0.072449 [0.071322, 0.076044] | 0.101635 [0.099500, 0.105837] | 0.712089 [0.684831, 0.762475] |
| rssBytesAtEnd | 45572096.000000 [45252608.000000, 45760512.000000] | 93151232.000000 [88899584.000000, 93650944.000000] | 0.489667 [0.483205, 0.514744] |
| cpuThroughFirstValidHealthMs | 38.049771 [37.605916, 38.551083] | 64.295854 [63.189000, 67.845041] | 0.594692 [0.554721, 0.610092] |
| cpuThroughAllPathsReadyMs | 41.541604 [41.219625, 42.042583] | 72.282437 [71.079208, 75.743583] | 0.577258 [0.546066, 0.591489] |
| peakRssBytesThroughLoad | 45572096.000000 [45252608.000000, 45760512.000000] | 93151232.000000 [88899584.000000, 93650944.000000] | 0.489667 [0.483205, 0.514744] |
| peakRssBytesBeforeShutdown | 45572096.000000 [45252608.000000, 45760512.000000] | 93151232.000000 [88899584.000000, 93650944.000000] | 0.489667 [0.483205, 0.514744] |

### cpp-typed-slot-interpreter / public-read / 1000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 43.357416 [38.288541, 44.026417] | 59.809667 [58.112208, 75.068625] | 0.713032 [0.510047, 0.755806] |
| timeToAllPathsReadyMs | 49.773500 [44.775458, 52.329250] | 68.223271 [66.860667, 84.605042] | 0.729621 [0.529229, 0.744875] |
| throughputRequestsPerSecond | 18035.311614 [16963.504530, 18369.057323] | 12228.841019 [11510.791367, 12628.102949] | 1.493651 [1.343314, 1.561738] |
| latencyP95Ms | 1.761417 [1.720500, 1.875792] | 2.144500 [2.050959, 2.439042] | 0.817755 [0.719460, 0.914593] |
| cpuMsPerValidatedResponse | 0.071712 [0.070408, 0.074983] | 0.101738 [0.098423, 0.108558] | 0.701355 [0.664810, 0.761838] |
| rssBytesAtEnd | 44990464.000000 [44810240.000000, 45170688.000000] | 93462528.000000 [93061120.000000, 94060544.000000] | 0.481123 [0.480217, 0.483468] |
| cpuThroughFirstValidHealthMs | 37.045667 [35.985541, 37.373958] | 63.958666 [62.354333, 69.817250] | 0.577852 [0.531560, 0.593871] |
| cpuThroughAllPathsReadyMs | 39.720833 [38.653041, 40.125875] | 71.899083 [70.342958, 78.663625] | 0.550635 [0.508044, 0.564625] |
| peakRssBytesThroughLoad | 44990464.000000 [44810240.000000, 45170688.000000] | 93462528.000000 [93061120.000000, 94060544.000000] | 0.481123 [0.480217, 0.483468] |
| peakRssBytesBeforeShutdown | 44990464.000000 [44810240.000000, 45170688.000000] | 93462528.000000 [93061120.000000, 94060544.000000] | 0.481123 [0.480217, 0.483468] |

### cpp-tiered-jit / public-read / 1000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 42.448104 [38.581875, 44.278208] | 60.080729 [58.463125, 63.250250] | 0.705761 [0.623996, 0.749614] |
| timeToAllPathsReadyMs | 49.628041 [44.969875, 50.487834] | 68.514458 [67.080500, 72.722541] | 0.727086 [0.637871, 0.750473] |
| throughputRequestsPerSecond | 17246.949759 [1648.520125, 17534.490079] | 12235.063122 [9725.686998, 12519.698964] | 1.407223 [0.138318, 1.455367] |
| latencyP95Ms | 1.840583 [1.808750, 3.181958] | 2.140855 [2.082167, 2.954084] | 0.859743 [0.758343, 1.499509] |
| cpuMsPerValidatedResponse | 0.133276 [0.131259, 0.202258] | 0.100980 [0.099129, 0.113535] | 1.328234 [1.286684, 1.936441] |
| rssBytesAtEnd | 66117632.000000 [65961984.000000, 66404352.000000] | 93200384.000000 [88604672.000000, 93683712.000000] | 0.711300 [0.704617, 0.747041] |
| cpuThroughFirstValidHealthMs | 42.499750 [37.958875, 42.962291] | 64.663187 [63.484375, 70.865291] | 0.660616 [0.569315, 0.670085] |
| cpuThroughAllPathsReadyMs | 50.710542 [40.711083, 51.981208] | 72.660729 [71.440708, 79.560541] | 0.706000 [0.556758, 0.714648] |
| peakRssBytesThroughLoad | 66027520.000000 [65847296.000000, 66273280.000000] | 93200384.000000 [88604672.000000, 93683712.000000] | 0.710029 [0.704267, 0.746672] |
| peakRssBytesBeforeShutdown | 66142208.000000 [65978368.000000, 66404352.000000] | 93200384.000000 [88604672.000000, 93683712.000000] | 0.711564 [0.704617, 0.747226] |

### cpp-trace-jit / public-read / 1000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 40.353042 [38.274792, 44.757458] | 60.135104 [58.892667, 75.804625] | 0.673991 [0.504914, 0.740731] |
| timeToAllPathsReadyMs | 47.731521 [44.725209, 51.282250] | 68.733479 [66.942000, 88.410125] | 0.700479 [0.505883, 0.742032] |
| throughputRequestsPerSecond | 17562.554509 [16443.187578, 17802.133628] | 12240.944073 [11093.597525, 12388.292444] | 1.441140 [1.338476, 1.575043] |
| latencyP95Ms | 1.803688 [1.777250, 1.936750] | 2.115396 [2.005334, 2.614541] | 0.850208 [0.695469, 0.916208] |
| cpuMsPerValidatedResponse | 0.073458 [0.072379, 0.077263] | 0.101301 [0.100462, 0.107488] | 0.721417 [0.686694, 0.769043] |
| rssBytesAtEnd | 44990464.000000 [44793856.000000, 45236224.000000] | 93356032.000000 [88686592.000000, 93618176.000000] | 0.482011 [0.480702, 0.507667] |
| cpuThroughFirstValidHealthMs | 37.414645 [36.403791, 38.136541] | 64.637041 [63.260250, 71.023375] | 0.581590 [0.512561, 0.601430] |
| cpuThroughAllPathsReadyMs | 40.232854 [39.294458, 40.974916] | 72.455270 [71.304958, 79.855958] | 0.558126 [0.492067, 0.571214] |
| peakRssBytesThroughLoad | 44990464.000000 [44793856.000000, 45236224.000000] | 93356032.000000 [88686592.000000, 93618176.000000] | 0.482011 [0.480702, 0.507667] |
| peakRssBytesBeforeShutdown | 44990464.000000 [44793856.000000, 45236224.000000] | 93356032.000000 [88686592.000000, 93618176.000000] | 0.482011 [0.480702, 0.507667] |

### cpp-whole-program-aot / public-read / 1000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 50.064458 [45.117292, 50.497708] | 60.277874 [58.934625, 64.755125] | 0.822583 [0.763771, 0.842968] |
| timeToAllPathsReadyMs | 55.752854 [51.166375, 57.720500] | 69.136604 [67.571583, 73.282750] | 0.806661 [0.757034, 0.822311] |
| throughputRequestsPerSecond | 18244.378474 [17127.283549, 18404.470446] | 12229.275988 [11355.839934, 12463.000467] | 1.493470 [1.402451, 1.548115] |
| latencyP95Ms | 1.744500 [1.721333, 1.841459] | 2.110291 [2.051583, 2.741917] | 0.828729 [0.648634, 0.865941] |
| cpuMsPerValidatedResponse | 0.070919 [0.070257, 0.074348] | 0.101332 [0.099849, 0.108696] | 0.700646 [0.667472, 0.734040] |
| rssBytesAtEnd | 52256768.000000 [51986432.000000, 52527104.000000] | 93249536.000000 [88883200.000000, 93519872.000000] | 0.562494 [0.556569, 0.587065] |
| cpuThroughFirstValidHealthMs | 43.661104 [43.557125, 44.048083] | 64.082770 [63.021375, 68.221500] | 0.681331 [0.639774, 0.696140] |
| cpuThroughAllPathsReadyMs | 46.149645 [45.913958, 46.489000] | 72.065062 [70.796125, 76.852916] | 0.639547 [0.598199, 0.652627] |
| peakRssBytesThroughLoad | 52256768.000000 [51986432.000000, 52527104.000000] | 93249536.000000 [88883200.000000, 93519872.000000] | 0.562494 [0.556569, 0.587065] |
| peakRssBytesBeforeShutdown | 52256768.000000 [51986432.000000, 52527104.000000] | 93249536.000000 [88883200.000000, 93519872.000000] | 0.562494 [0.556569, 0.587065] |

### cpp-native-baseline / public-read / 120000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 44.555312 [39.369542, 65.805791] | 60.962520 [58.825042, 106.199750] | 0.717212 [0.431813, 0.773851] |
| timeToAllPathsReadyMs | 51.912792 [46.028750, 72.859583] | 70.482917 [68.598875, 116.270792] | 0.718181 [0.457395, 0.762817] |
| throughputRequestsPerSecond | 19097.912163 [18768.097898, 19261.635693] | 16644.863016 [16515.119705, 16752.244851] | 1.145700 [1.136419, 1.158175] |
| latencyP95Ms | 1.686187 [1.678041, 1.700167] | 1.693480 [1.654666, 1.701334] | 0.996437 [0.989690, 1.018282] |
| cpuMsPerValidatedResponse | 0.067916 [0.067443, 0.068903] | 0.061828 [0.061340, 0.062469] | 1.101794 [1.089786, 1.106292] |
| rssBytesAtEnd | 46407680.000000 [46284800.000000, 46661632.000000] | 114720768.000000 [109576192.000000, 126238720.000000] | 0.404679 [0.367554, 0.423295] |
| cpuThroughFirstValidHealthMs | 38.733583 [37.151125, 44.261875] | 65.383375 [63.621541, 74.703666] | 0.592924 [0.548085, 0.620046] |
| cpuThroughAllPathsReadyMs | 42.046999 [40.745916, 47.680458] | 72.789999 [71.065625, 82.758250] | 0.575254 [0.541225, 0.601404] |
| peakRssBytesThroughLoad | 46407680.000000 [46284800.000000, 46661632.000000] | 114720768.000000 [109576192.000000, 126222336.000000] | 0.404679 [0.367601, 0.423295] |
| peakRssBytesBeforeShutdown | 46407680.000000 [46284800.000000, 46661632.000000] | 114720768.000000 [109576192.000000, 126238720.000000] | 0.404679 [0.367554, 0.423295] |

### cpp-typed-slot-interpreter / public-read / 120000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 44.298812 [39.068917, 50.228167] | 60.934000 [59.218625, 66.060542] | 0.728950 [0.636367, 0.760335] |
| timeToAllPathsReadyMs | 50.959333 [45.693834, 60.871500] | 70.705021 [68.789958, 76.042917] | 0.720443 [0.646338, 0.800489] |
| throughputRequestsPerSecond | 19114.071789 [18826.148954, 19259.132084] | 16678.927231 [16651.519854, 16749.970142] | 1.145740 [1.130528, 1.152423] |
| latencyP95Ms | 1.679375 [1.668084, 1.686583] | 1.691292 [1.682708, 1.694292] | 0.993295 [0.986744, 0.997994] |
| cpuMsPerValidatedResponse | 0.067883 [0.067331, 0.068444] | 0.061714 [0.061380, 0.061866] | 1.100723 [1.093038, 1.108338] |
| rssBytesAtEnd | 45670400.000000 [45449216.000000, 45776896.000000] | 114499584.000000 [114114560.000000, 125927424.000000] | 0.398684 [0.362347, 0.400689] |
| cpuThroughFirstValidHealthMs | 38.104479 [37.675541, 42.172166] | 66.237208 [64.165166, 69.295083] | 0.576891 [0.563752, 0.609999] |
| cpuThroughAllPathsReadyMs | 40.583187 [40.113833, 45.824083] | 73.768645 [71.423541, 77.206083] | 0.549775 [0.538998, 0.594241] |
| peakRssBytesThroughLoad | 45670400.000000 [45449216.000000, 45776896.000000] | 114499584.000000 [114114560.000000, 125927424.000000] | 0.398684 [0.362347, 0.400689] |
| peakRssBytesBeforeShutdown | 45670400.000000 [45449216.000000, 45776896.000000] | 114499584.000000 [114114560.000000, 125927424.000000] | 0.398684 [0.362347, 0.400689] |

### cpp-tiered-jit / public-read / 120000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 44.351771 [38.940375, 45.737834] | 60.263166 [58.931458, 65.620041] | 0.734869 [0.630266, 0.762129] |
| timeToAllPathsReadyMs | 52.357333 [46.020916, 60.444458] | 70.051020 [68.964042, 75.358041] | 0.740036 [0.642842, 0.863883] |
| throughputRequestsPerSecond | 20993.957550 [20176.209202, 21183.075972] | 16670.670936 [15926.408050, 16746.789588] | 1.262792 [1.242026, 1.273693] |
| latencyP95Ms | 1.522541 [1.512000, 1.533916] | 1.692187 [1.686042, 1.722417] | 0.898414 [0.890439, 0.907821] |
| cpuMsPerValidatedResponse | 0.066323 [0.065709, 0.067832] | 0.061747 [0.061472, 0.063417] | 1.071626 [1.062951, 1.082315] |
| rssBytesAtEnd | 82321408.000000 [81182720.000000, 82739200.000000] | 114343936.000000 [113819648.000000, 115032064.000000] | 0.718291 [0.710089, 0.725349] |
| cpuThroughFirstValidHealthMs | 43.632979 [40.260166, 45.918375] | 66.327291 [64.870166, 67.499291] | 0.657475 [0.606145, 0.681058] |
| cpuThroughAllPathsReadyMs | 53.176333 [48.690375, 59.222500] | 73.771354 [72.413416, 75.304750] | 0.715760 [0.663253, 0.786438] |
| peakRssBytesThroughLoad | 82321408.000000 [81182720.000000, 82739200.000000] | 114343936.000000 [113819648.000000, 115032064.000000] | 0.718291 [0.710089, 0.725349] |
| peakRssBytesBeforeShutdown | 82321408.000000 [81182720.000000, 82739200.000000] | 114343936.000000 [113819648.000000, 115032064.000000] | 0.718291 [0.710089, 0.725349] |

### cpp-trace-jit / public-read / 120000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 45.631833 [39.334000, 48.300542] | 63.213209 [58.875875, 77.119667] | 0.705325 [0.592239, 0.774348] |
| timeToAllPathsReadyMs | 52.399604 [46.173458, 59.379500] | 72.918688 [68.349916, 87.056708] | 0.706382 [0.603259, 0.771184] |
| throughputRequestsPerSecond | 18696.399842 [18548.506702, 18813.732746] | 16672.831444 [16619.136417, 16764.680868] | 1.119831 [1.112748, 1.128016] |
| latencyP95Ms | 1.710021 [1.701792, 1.716250] | 1.688062 [1.677625, 1.696750] | 1.012714 [1.005330, 1.018901] |
| cpuMsPerValidatedResponse | 0.069101 [0.068773, 0.069396] | 0.061703 [0.061400, 0.061984] | 1.120262 [1.111718, 1.126757] |
| rssBytesAtEnd | 45678592.000000 [45563904.000000, 45842432.000000] | 114515968.000000 [114147328.000000, 115048448.000000] | 0.398644 [0.397002, 0.400029] |
| cpuThroughFirstValidHealthMs | 38.361708 [38.185416, 44.210833] | 66.930750 [64.984041, 72.963375] | 0.576762 [0.525186, 0.644462] |
| cpuThroughAllPathsReadyMs | 40.882875 [40.691250, 47.817083] | 74.718229 [73.070125, 81.050208] | 0.549618 [0.502050, 0.628592] |
| peakRssBytesThroughLoad | 45678592.000000 [45563904.000000, 45842432.000000] | 114515968.000000 [114147328.000000, 115048448.000000] | 0.398644 [0.397002, 0.400029] |
| peakRssBytesBeforeShutdown | 45678592.000000 [45563904.000000, 45842432.000000] | 114515968.000000 [114147328.000000, 115048448.000000] | 0.398644 [0.397002, 0.400029] |

### cpp-whole-program-aot / public-read / 120000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 50.913729 [49.949125, 52.048084] | 61.330312 [59.108291, 66.373000] | 0.831610 [0.781232, 0.851899] |
| timeToAllPathsReadyMs | 57.636271 [56.228042, 60.709167] | 71.036520 [69.206083, 75.914208] | 0.811238 [0.767769, 0.837455] |
| throughputRequestsPerSecond | 19524.980307 [19131.910678, 19609.835362] | 16649.446884 [16545.234031, 16744.444224] | 1.171258 [1.149522, 1.176581] |
| latencyP95Ms | 1.645375 [1.638833, 1.651750] | 1.691813 [1.684708, 1.698708] | 0.970957 [0.969045, 0.975738] |
| cpuMsPerValidatedResponse | 0.066497 [0.066109, 0.067248] | 0.061793 [0.061474, 0.062107] | 1.075375 [1.070651, 1.082761] |
| rssBytesAtEnd | 52756480.000000 [52510720.000000, 53100544.000000] | 114540544.000000 [114016256.000000, 125861888.000000] | 0.459967 [0.421244, 0.465393] |
| cpuThroughFirstValidHealthMs | 45.060792 [44.592291, 49.574833] | 65.998229 [65.119875, 67.828083] | 0.684941 [0.658466, 0.745763] |
| cpuThroughAllPathsReadyMs | 47.236791 [46.721875, 52.356208] | 73.867937 [72.569583, 75.534250] | 0.642754 [0.618958, 0.706255] |
| peakRssBytesThroughLoad | 52756480.000000 [52510720.000000, 53100544.000000] | 114540544.000000 [114016256.000000, 125861888.000000] | 0.459967 [0.421244, 0.465393] |
| peakRssBytesBeforeShutdown | 52756480.000000 [52510720.000000, 53100544.000000] | 114540544.000000 [114016256.000000, 125861888.000000] | 0.459967 [0.421244, 0.465393] |

### cpp-native-baseline / category-edit / 10000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 44.576271 [42.161958, 58.286167] | 60.676104 [59.112042, 73.750833] | 0.736161 [0.601738, 0.973296] |
| timeToAllPathsReadyMs | 102.568938 [101.629209, 116.737208] | 137.328895 [135.149584, 149.479542] | 0.749042 [0.680797, 0.854789] |
| throughputRequestsPerSecond | 3730.223823 [3701.305339, 3855.049124] | 3164.829732 [3036.126220, 3206.956102] | 1.183873 [1.154149, 1.269726] |
| latencyP95Ms | 5.017771 [4.717416, 5.201500] | 8.783604 [8.651834, 9.043916] | 0.571460 [0.521612, 0.593147] |
| cpuMsPerValidatedResponse | 0.333859 [0.326376, 0.337050] | 0.294640 [0.290225, 0.302162] | 1.130788 [1.080135, 1.158151] |
| rssBytesAtEnd | 45776896.000000 [45694976.000000, 46039040.000000] | 99622912.000000 [98975744.000000, 100171776.000000] | 0.459919 [0.456493, 0.465155] |
| cpuThroughFirstValidHealthMs | 39.253000 [38.904458, 46.054541] | 66.410458 [65.102083, 78.249541] | 0.595543 [0.499565, 0.674742] |
| cpuThroughAllPathsReadyMs | 92.285167 [91.684916, 99.569375] | 144.593646 [142.962791, 156.201500] | 0.636881 [0.587152, 0.678848] |
| peakRssBytesThroughLoad | 45776896.000000 [45694976.000000, 46039040.000000] | 99622912.000000 [98975744.000000, 100171776.000000] | 0.459919 [0.456493, 0.465155] |
| peakRssBytesBeforeShutdown | 45899776.000000 [45809664.000000, 46120960.000000] | 99663872.000000 [99041280.000000, 100204544.000000] | 0.460678 [0.457652, 0.465674] |

### cpp-typed-slot-interpreter / category-edit / 10000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 44.363959 [38.884917, 46.577375] | 60.803896 [59.007292, 65.508834] | 0.717880 [0.593978, 0.771561] |
| timeToAllPathsReadyMs | 102.238895 [95.850750, 110.714208] | 136.669771 [135.765000, 142.619750] | 0.737159 [0.687318, 0.815479] |
| throughputRequestsPerSecond | 3728.299353 [3568.614570, 3802.071930] | 3152.432453 [3030.589788, 3212.940955] | 1.181619 [1.114622, 1.226789] |
| latencyP95Ms | 4.981063 [4.915792, 5.328417] | 8.738854 [8.488750, 9.131542] | 0.569276 [0.552846, 0.623803] |
| cpuMsPerValidatedResponse | 0.338678 [0.333703, 0.350045] | 0.296022 [0.290852, 0.307088] | 1.146891 [1.108363, 1.199481] |
| rssBytesAtEnd | 45154304.000000 [44826624.000000, 45432832.000000] | 99532800.000000 [98926592.000000, 99778560.000000] | 0.453427 [0.450813, 0.455936] |
| cpuThroughFirstValidHealthMs | 38.247979 [37.794416, 40.904250] | 66.875687 [65.830375, 69.013958] | 0.570250 [0.547634, 0.610056] |
| cpuThroughAllPathsReadyMs | 90.593041 [89.914916, 96.617916] | 144.900104 [143.783333, 146.571708] | 0.623907 [0.615502, 0.671969] |
| peakRssBytesThroughLoad | 45154304.000000 [44826624.000000, 45432832.000000] | 99532800.000000 [98926592.000000, 99778560.000000] | 0.453427 [0.450813, 0.455936] |
| peakRssBytesBeforeShutdown | 45228032.000000 [44924928.000000, 45514752.000000] | 99606528.000000 [98992128.000000, 99811328.000000] | 0.454036 [0.451650, 0.456233] |

### cpp-tiered-jit / category-edit / 10000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 44.448291 [40.620750, 45.601458] | 60.720730 [59.109542, 67.836125] | 0.730945 [0.598807, 0.771474] |
| timeToAllPathsReadyMs | 102.894791 [100.877083, 105.347667] | 136.782229 [135.069584, 143.993583] | 0.752603 [0.702243, 0.771320] |
| throughputRequestsPerSecond | 3866.270580 [3742.744105, 3963.298862] | 3201.183165 [3047.005546, 3267.105431] | 1.218170 [1.145584, 1.266762] |
| latencyP95Ms | 4.797688 [4.664042, 5.268083] | 8.702937 [8.432375, 8.958667] | 0.545689 [0.536612, 0.624745] |
| cpuMsPerValidatedResponse | 0.348397 [0.341912, 0.355369] | 0.289319 [0.284837, 0.297016] | 1.199437 [1.176420, 1.247622] |
| rssBytesAtEnd | 94142464.000000 [93306880.000000, 95830016.000000] | 99459072.000000 [99303424.000000, 99942400.000000] | 0.946078 [0.937603, 0.965022] |
| cpuThroughFirstValidHealthMs | 44.014854 [42.255458, 45.968541] | 66.757937 [65.227333, 72.241541] | 0.667198 [0.584919, 0.687666] |
| cpuThroughAllPathsReadyMs | 107.810833 [106.727875, 113.349958] | 144.649770 [143.342625, 150.402625] | 0.746586 [0.730393, 0.780661] |
| peakRssBytesThroughLoad | 94142464.000000 [93306880.000000, 95830016.000000] | 99459072.000000 [99303424.000000, 99942400.000000] | 0.946078 [0.937603, 0.965022] |
| peakRssBytesBeforeShutdown | 94158848.000000 [93323264.000000, 95830016.000000] | 99491840.000000 [99352576.000000, 100057088.000000] | 0.946009 [0.937459, 0.964386] |

### cpp-trace-jit / category-edit / 10000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 44.514937 [39.036041, 55.083750] | 60.050917 [57.948792, 60.881041] | 0.744386 [0.657058, 0.915618] |
| timeToAllPathsReadyMs | 102.496271 [96.746917, 118.634333] | 136.021917 [134.091083, 136.906041] | 0.753514 [0.712040, 0.868440] |
| throughputRequestsPerSecond | 3678.695890 [3575.522917, 3752.241730] | 3195.240124 [3049.614096, 3234.456318] | 1.151892 [1.108514, 1.230399] |
| latencyP95Ms | 4.979917 [4.899375, 5.354459] | 8.638583 [8.531500, 8.789542] | 0.576624 [0.559029, 0.614572] |
| cpuMsPerValidatedResponse | 0.339403 [0.335840, 0.344696] | 0.288821 [0.285514, 0.293387] | 1.176025 [1.144702, 1.202141] |
| rssBytesAtEnd | 45244416.000000 [45072384.000000, 45498368.000000] | 99557376.000000 [99188736.000000, 99762176.000000] | 0.453947 [0.451947, 0.458209] |
| cpuThroughFirstValidHealthMs | 38.200791 [37.811875, 41.778666] | 66.216187 [65.416625, 67.939750] | 0.576815 [0.563982, 0.628758] |
| cpuThroughAllPathsReadyMs | 90.758979 [89.830583, 97.498833] | 144.558979 [143.671916, 146.042083] | 0.628143 [0.620035, 0.671644] |
| peakRssBytesThroughLoad | 45244416.000000 [45072384.000000, 45498368.000000] | 99590144.000000 [99188736.000000, 99762176.000000] | 0.453947 [0.451947, 0.458209] |
| peakRssBytesBeforeShutdown | 45334528.000000 [45137920.000000, 45547520.000000] | 99606528.000000 [99221504.000000, 99926016.000000] | 0.454598 [0.452381, 0.458732] |

### cpp-whole-program-aot / category-edit / 10000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 50.728688 [49.276833, 51.994291] | 60.923979 [58.693916, 67.706583] | 0.833112 [0.734294, 0.877721] |
| timeToAllPathsReadyMs | 109.401167 [106.629042, 112.400667] | 136.966292 [135.025250, 146.106500] | 0.798753 [0.750497, 0.813862] |
| throughputRequestsPerSecond | 3756.852098 [2161.661708, 3835.630081] | 3127.815981 [3000.072714, 3233.619293] | 1.184984 [0.687470, 1.228279] |
| latencyP95Ms | 4.884605 [4.779834, 22.904917] | 8.819625 [8.594500, 9.318542] | 0.561315 [0.547702, 2.580000] |
| cpuMsPerValidatedResponse | 0.330998 [0.324201, 0.347895] | 0.291368 [0.287360, 0.308660] | 1.130314 [1.124325, 1.152490] |
| rssBytesAtEnd | 52600832.000000 [52461568.000000, 52789248.000000] | 99524608.000000 [98746368.000000, 99860480.000000] | 0.529121 [0.525435, 0.534594] |
| cpuThroughFirstValidHealthMs | 45.177188 [44.513458, 46.184083] | 66.585396 [64.827333, 70.189708] | 0.678588 [0.647171, 0.699942] |
| cpuThroughAllPathsReadyMs | 98.033417 [95.809625, 103.047416] | 144.847688 [142.728583, 151.493208] | 0.678462 [0.649987, 0.691365] |
| peakRssBytesThroughLoad | 52600832.000000 [52461568.000000, 52789248.000000] | 99524608.000000 [98746368.000000, 99860480.000000] | 0.529121 [0.525435, 0.534594] |
| peakRssBytesBeforeShutdown | 52649984.000000 [52494336.000000, 52854784.000000] | 99581952.000000 [98795520.000000, 99909632.000000] | 0.529441 [0.525418, 0.534992] |
