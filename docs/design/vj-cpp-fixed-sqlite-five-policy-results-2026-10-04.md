# Fixed SQLite dependency: five-policy application results

Status: qualified application matrix, ARM64/macOS, C++ only. The broader goal remains active.

## Generation and experiment

Five ReleaseFast products use `-Dcpp-solution=<policy>` and ordinary cold-source `vj run`, with complete static checking before effects and source caching disabled. Node v24.21.0, Express 5.2.1, and both embedded SQLite 3.53.4 identities are pinned. Journal configuration is unchanged; WAL is not activated. Rust/Cargo are unchanged.

The prerequisite stage passes all 70 configured native tests, five product builds and 180 ordinary-source gates. Its receipt predates performance acquisition; its performanceMeasured=false field remains historical rather than being rewritten.

Fifteen cohorts alternate VJ/Node order over ten pairs each, concurrency 16 with keep-alive. Five startup cohorts have 1,000 requests per process; five public-read cohorts have 120,000 requests across 19 populated-fixture routes including expected errors; five category-edit cohorts have 10,000 authenticated writes with exact database state checks before and after graceful shutdown and a public HTTP read. Every response passes status, body and required-header checks.

Strict independent replay qualifies 13,100,000 responses and 300 normal process exits. Exact launch environments, driver/report identities, ordered workload matrices, response/lifecycle/resource contracts and paired medians/ranges are checked. No pair is omitted. Bootstrap confidence intervals are retained in raw reports but not independently replayed; the tables use observed ranges. Short startup throughput is not a sustained-performance score.

## Core long-load paired medians

All cells are VJ/Node paired medians. Smaller is better except throughput. First response is validated health readiness; all paths is separately validated readiness; RSS is the sampled peak during load.

| Profile | Policy | First response | All paths | Throughput | p95 | CPU/response | Peak RSS |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| public-read | cpp-native-baseline | 0.617249 | 0.637216 | 1.129673 | 1.018025 | 1.179966 | 0.401020 |
| public-read | cpp-typed-slot-interpreter | 0.652798 | 0.667447 | 1.149839 | 0.991984 | 1.141093 | 0.395605 |
| public-read | cpp-tiered-jit | 0.654895 | 0.686676 | 1.231077 | 0.929801 | 1.132526 | 0.716201 |
| public-read | cpp-trace-jit | 0.665209 | 0.682376 | 1.132531 | 1.015969 | 1.166907 | 0.393072 |
| public-read | cpp-whole-program-aot | 0.855077 | 0.828503 | 1.166725 | 0.986714 | 1.140191 | 0.460429 |
| category-edit | cpp-native-baseline | 0.653573 | 0.699275 | 1.261673 | 0.531980 | 1.073909 | 0.460728 |
| category-edit | cpp-typed-slot-interpreter | 0.656945 | 0.702387 | 1.260231 | 0.521754 | 1.081060 | 0.453984 |
| category-edit | cpp-tiered-jit | 0.648253 | 0.704121 | 1.292957 | 0.521357 | 1.127430 | 0.964204 |
| category-edit | cpp-trace-jit | 0.716252 | 0.725124 | 1.223932 | 0.544699 | 1.104498 | 0.454434 |
| category-edit | cpp-whole-program-aot | 0.838363 | 0.785237 | 1.255581 | 0.532677 | 1.074160 | 0.528651 |

## Observed threshold failures

All 600 individual long-load pair/metric checks are retained. One check fails; passing medians do not cancel the failure.

- cpp-whole-program-aot / category-edit / round 9 / latencyP95Ms: VJ 35.770167, Node 9.138959, ratio 3.914031.

## Interpretation and remaining work

This is a fresh Node comparison, not a dependency-only causal control: the Node version also changed. It does not establish that upgrading SQLite caused a gain, that WAL improved anything, or that a previously captured latency failure was fixed. The old AOT p95 failure remains archived and unexplained retrospectively.

The AOT write round 9 p95 failure is an actual acceptance failure. Uninstrumented aggregate timing cannot assign it to a database syscall, scheduler, load client, or compiler. Existing instrumented storage observations establish sync/write waits and connection-queue amplification in other captures; they do not identify this exact process. The failing VJ process is PID 94415: its load takes 5,467.297625 ms, compared with 2,608.780333–2,768.152000 ms across the other nine AOT write rounds. Its CPU/response is 0.335235 ms, inside their 0.326889–0.338449 ms range. Client load diagnostics and server timelines are disabled in this scored capture. This demonstrates extra elapsed time without a comparable CPU increase; it does not identify a specific wait owner. A matching diagnostic reproduction or validated durable-storage redesign remains required.

Warm valid-artifact startup, CPU-heavy applications, broader lifecycle/workload coverage, other platforms and full-product sanitizer gates remain unqualified. These cold-source application results cannot establish the overall mainstream-language goal.

[Fixed dependency qualification](vj-cpp-fixed-sqlite-dependency-qualification-2026-10-04.md).
[Direct code-owner architecture and earlier generation](vj-cpp-direct-code-owner-five-policy-results-2026-10-04.md).
[Durable-storage candidate decision](vj-cpp-sqlite-durable-storage-owner-decision-2026-10-04.md).
[Strict replay](../plan/evidence/cpp-fixed-sqlite-delete-performance-2026-10-04/final-strict-replayed-metrics.json).
[Individual core checks](../plan/evidence/cpp-fixed-sqlite-delete-performance-2026-10-04/core-strict-observed-thresholds.json).
[Exact commands, source/product identities and raw reports](../plan/evidence/cpp-fixed-sqlite-delete-performance-2026-10-04/).

Reproduce with the recorded acquisition commands against the retained exact source, products, comparator and dependencies, using a fresh output directory. Fixture provisioning is outside measurement. The retained precompiled migration tool has a recorded digest but no qualified build-version identity; it is not the measured server path.

## Absolute medians and observed ranges

Each cell is median [minimum, maximum]. Times are milliseconds, throughput valid responses/second and RSS bytes. Paired ratio medians are not ratios of marginal medians. All ten replayed metrics are retained for every cohort.

### cpp-native-baseline / public-read / 1000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 39.026750 [37.598542, 44.429250] | 60.735895 [58.336500, 73.147125] | 0.643616 [0.598037, 0.733171] |
| timeToAllPathsReadyMs | 45.915458 [43.897667, 54.513583] | 69.510625 [66.620792, 82.273875] | 0.660427 [0.606571, 0.735775] |
| throughputRequestsPerSecond | 17622.046924 [15951.327014, 18114.055148] | 12211.936277 [12060.689389, 12505.673199] | 1.445698 [1.299741, 1.484915] |
| latencyP95Ms | 1.823313 [1.711209, 1.979333] | 2.130959 [2.089083, 2.177166] | 0.862323 [0.785980, 0.927070] |
| cpuMsPerValidatedResponse | 0.077582 [0.071141, 0.082470] | 0.103898 [0.102761, 0.106529] | 0.746801 [0.679130, 0.793596] |
| rssBytesAtEnd | 45678592.000000 [45547520.000000, 46006272.000000] | 93741056.000000 [90390528.000000, 94076928.000000] | 0.487648 [0.485420, 0.506616] |
| cpuThroughFirstValidHealthMs | 37.696187 [37.229541, 39.123083] | 64.778166 [63.434250, 69.420375] | 0.580180 [0.563568, 0.591289] |
| cpuThroughAllPathsReadyMs | 41.348520 [40.839000, 42.988166] | 72.897646 [71.735666, 77.339291] | 0.563886 [0.555839, 0.581474] |
| peakRssBytesThroughLoad | 45678592.000000 [45547520.000000, 46006272.000000] | 93741056.000000 [90390528.000000, 94076928.000000] | 0.487648 [0.485420, 0.506616] |
| peakRssBytesBeforeShutdown | 45678592.000000 [45547520.000000, 46006272.000000] | 93741056.000000 [90390528.000000, 94076928.000000] | 0.487648 [0.485420, 0.506616] |

### cpp-typed-slot-interpreter / public-read / 1000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 40.883813 [38.821166, 44.241166] | 61.042834 [59.668250, 68.747708] | 0.653517 [0.564690, 0.725042] |
| timeToAllPathsReadyMs | 47.211021 [45.262292, 53.750583] | 69.781563 [67.964916, 78.502792] | 0.680834 [0.578728, 0.722551] |
| throughputRequestsPerSecond | 17300.038519 [13330.200736, 17747.475501] | 12205.345857 [9805.736110, 12461.686700] | 1.404378 [1.283109, 1.487653] |
| latencyP95Ms | 1.840208 [1.805667, 2.592916] | 2.158021 [2.062792, 4.135542] | 0.857587 [0.626983, 0.935518] |
| cpuMsPerValidatedResponse | 0.078445 [0.077040, 0.097109] | 0.103891 [0.101778, 0.115116] | 0.749607 [0.712806, 0.843570] |
| rssBytesAtEnd | 45039616.000000 [44908544.000000, 45268992.000000] | 93765632.000000 [90226688.000000, 94208000.000000] | 0.480889 [0.477731, 0.498638] |
| cpuThroughFirstValidHealthMs | 36.630792 [36.409041, 37.322291] | 64.974521 [63.886416, 69.468416] | 0.562562 [0.528193, 0.578059] |
| cpuThroughAllPathsReadyMs | 39.422792 [39.293000, 40.092000] | 73.222624 [71.771625, 78.431875] | 0.537934 [0.503488, 0.548858] |
| peakRssBytesThroughLoad | 45039616.000000 [44908544.000000, 45268992.000000] | 93765632.000000 [90226688.000000, 94208000.000000] | 0.480889 [0.477731, 0.498638] |
| peakRssBytesBeforeShutdown | 45039616.000000 [44908544.000000, 45268992.000000] | 93765632.000000 [90226688.000000, 94208000.000000] | 0.480889 [0.477731, 0.498638] |

### cpp-tiered-jit / public-read / 1000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 38.870375 [37.726916, 44.018625] | 60.805417 [58.907083, 67.225209] | 0.637657 [0.621601, 0.728287] |
| timeToAllPathsReadyMs | 45.813854 [44.499833, 52.731167] | 69.333479 [67.744458, 77.341375] | 0.657521 [0.636297, 0.731305] |
| throughputRequestsPerSecond | 16125.676134 [890.014427, 16530.838279] | 12357.819402 [12172.101242, 12573.825329] | 1.297381 [0.071337, 1.358092] |
| latencyP95Ms | 1.995188 [1.944500, 2.762667] | 2.115292 [2.031667, 2.148292] | 0.958831 [0.916335, 1.295329] |
| cpuMsPerValidatedResponse | 0.144792 [0.142919, 0.174234] | 0.103252 [0.101517, 0.105040] | 1.410151 [1.378991, 1.705544] |
| rssBytesAtEnd | 66772992.000000 [65765376.000000, 67534848.000000] | 93700096.000000 [88997888.000000, 93929472.000000] | 0.713000 [0.701013, 0.756627] |
| cpuThroughFirstValidHealthMs | 40.094563 [38.587583, 42.806625] | 63.947999 [63.411208, 70.168666] | 0.627378 [0.549926, 0.675064] |
| cpuThroughAllPathsReadyMs | 49.752978 [41.457458, 51.878583] | 72.423166 [71.474916, 78.762875] | 0.689316 [0.526358, 0.725829] |
| peakRssBytesThroughLoad | 66633728.000000 [65732608.000000, 67534848.000000] | 93700096.000000 [88997888.000000, 93929472.000000] | 0.710990 [0.700664, 0.756627] |
| peakRssBytesBeforeShutdown | 66822144.000000 [65765376.000000, 67534848.000000] | 93700096.000000 [88997888.000000, 93929472.000000] | 0.713263 [0.701013, 0.756627] |

### cpp-trace-jit / public-read / 1000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 42.653334 [38.621125, 44.782834] | 59.864666 [58.561583, 68.259084] | 0.662975 [0.572360, 0.754161] |
| timeToAllPathsReadyMs | 49.249125 [44.804708, 54.344417] | 69.029833 [67.240667, 77.122750] | 0.684832 [0.591762, 0.745947] |
| throughputRequestsPerSecond | 17159.359430 [15582.037887, 17434.004925] | 12204.163130 [12057.066045, 12449.023893] | 1.401620 [1.281549, 1.427415] |
| latencyP95Ms | 1.864333 [1.831250, 2.046750] | 2.129917 [2.062834, 2.197375] | 0.871946 [0.848664, 0.953473] |
| cpuMsPerValidatedResponse | 0.079241 [0.076952, 0.084171] | 0.103707 [0.102674, 0.104792] | 0.765888 [0.736964, 0.810775] |
| rssBytesAtEnd | 45195264.000000 [44744704.000000, 45432832.000000] | 93667328.000000 [88850432.000000, 94109696.000000] | 0.482900 [0.476789, 0.508390] |
| cpuThroughFirstValidHealthMs | 37.127541 [36.703791, 38.446375] | 65.421875 [63.806458, 69.768375] | 0.564428 [0.539765, 0.583206] |
| cpuThroughAllPathsReadyMs | 40.050208 [39.622166, 41.463208] | 73.651708 [72.017083, 79.604375] | 0.542687 [0.514417, 0.556848] |
| peakRssBytesThroughLoad | 45195264.000000 [44744704.000000, 45432832.000000] | 93667328.000000 [88850432.000000, 94109696.000000] | 0.482900 [0.476789, 0.508390] |
| peakRssBytesBeforeShutdown | 45195264.000000 [44744704.000000, 45432832.000000] | 93667328.000000 [88850432.000000, 94109696.000000] | 0.482900 [0.476789, 0.508390] |

### cpp-whole-program-aot / public-read / 1000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 49.076980 [44.809542, 50.521042] | 60.894875 [59.555250, 71.817875] | 0.753912 [0.703461, 0.829857] |
| timeToAllPathsReadyMs | 54.861000 [51.049625, 60.191583] | 69.433416 [68.025709, 80.752000] | 0.747917 [0.720264, 0.813577] |
| throughputRequestsPerSecond | 17511.106205 [16099.257201, 18431.197988] | 12213.928204 [12008.165505, 12356.026498] | 1.436452 [1.308360, 1.495646] |
| latencyP95Ms | 1.831688 [1.781458, 1.948042] | 2.134084 [2.088792, 2.292333] | 0.870030 [0.777138, 0.932617] |
| cpuMsPerValidatedResponse | 0.077535 [0.072464, 0.081163] | 0.104309 [0.102548, 0.107161] | 0.741571 [0.706636, 0.785618] |
| rssBytesAtEnd | 52355072.000000 [52232192.000000, 52592640.000000] | 93798400.000000 [88637440.000000, 93945856.000000] | 0.559675 [0.555982, 0.590943] |
| cpuThroughFirstValidHealthMs | 43.727020 [43.101416, 45.392250] | 64.854792 [63.194333, 69.192750] | 0.668378 [0.638537, 0.692379] |
| cpuThroughAllPathsReadyMs | 46.277271 [45.725875, 47.803208] | 72.911729 [71.317000, 77.711458] | 0.629557 [0.604598, 0.650624] |
| peakRssBytesThroughLoad | 52355072.000000 [52232192.000000, 52592640.000000] | 93798400.000000 [88637440.000000, 93945856.000000] | 0.559675 [0.555982, 0.590943] |
| peakRssBytesBeforeShutdown | 52355072.000000 [52232192.000000, 52592640.000000] | 93798400.000000 [88637440.000000, 93945856.000000] | 0.559675 [0.555982, 0.590943] |

### cpp-native-baseline / public-read / 120000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 44.716750 [39.079041, 71.156250] | 68.272229 [60.754125, 94.078542] | 0.617249 [0.480179, 1.034567] |
| timeToAllPathsReadyMs | 52.825521 [46.141166, 78.834125] | 78.496125 [70.424791, 104.303167] | 0.637216 [0.506173, 0.986868] |
| throughputRequestsPerSecond | 18659.850347 [17675.525736, 21276.624038] | 17828.497712 [16433.881495, 18029.746376] | 1.129673 [0.987154, 1.184061] |
| latencyP95Ms | 1.739041 [1.519250, 1.759375] | 1.563167 [1.552708, 1.716708] | 1.018025 [0.971456, 1.128498] |
| cpuMsPerValidatedResponse | 0.073292 [0.064038, 0.075540] | 0.057927 [0.057351, 0.062739] | 1.179966 [1.113683, 1.308259] |
| rssBytesAtEnd | 46473216.000000 [46088192.000000, 46759936.000000] | 115662848.000000 [115277824.000000, 128548864.000000] | 0.401020 [0.362350, 0.404708] |
| cpuThroughFirstValidHealthMs | 40.582791 [37.609000, 46.476750] | 69.298083 [63.763458, 74.021916] | 0.582716 [0.546022, 0.661983] |
| cpuThroughAllPathsReadyMs | 44.233937 [41.034375, 50.151750] | 77.960062 [71.216375, 82.712875] | 0.570340 [0.533348, 0.638660] |
| peakRssBytesThroughLoad | 46473216.000000 [46088192.000000, 46759936.000000] | 115662848.000000 [115277824.000000, 128548864.000000] | 0.401020 [0.362350, 0.404708] |
| peakRssBytesBeforeShutdown | 46473216.000000 [46088192.000000, 46759936.000000] | 115662848.000000 [115277824.000000, 128548864.000000] | 0.401020 [0.362350, 0.404708] |

### cpp-typed-slot-interpreter / public-read / 120000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 44.838875 [39.315583, 71.383500] | 67.328854 [60.292042, 94.342625] | 0.652798 [0.490521, 1.061162] |
| timeToAllPathsReadyMs | 52.891770 [46.273042, 78.827541] | 77.697438 [70.030792, 104.000625] | 0.667447 [0.516531, 1.014689] |
| throughputRequestsPerSecond | 19735.766154 [18328.593884, 21214.121597] | 16764.295953 [16391.427004, 18138.561607] | 1.149839 [1.118182, 1.248198] |
| latencyP95Ms | 1.578645 [1.523291, 1.745666] | 1.670791 [1.542583, 1.721083] | 0.991984 [0.931700, 1.014869] |
| cpuMsPerValidatedResponse | 0.067670 [0.064204, 0.074507] | 0.061509 [0.057046, 0.062884] | 1.141093 [1.056673, 1.184828] |
| rssBytesAtEnd | 45760512.000000 [45531136.000000, 45875200.000000] | 115703808.000000 [115310592.000000, 127942656.000000] | 0.395605 [0.357024, 0.396846] |
| cpuThroughFirstValidHealthMs | 39.362499 [37.555708, 45.137541] | 70.308792 [65.878416, 73.776875] | 0.570266 [0.535446, 0.627495] |
| cpuThroughAllPathsReadyMs | 42.289271 [40.228541, 48.146500] | 78.615791 [73.373416, 82.123958] | 0.544493 [0.519353, 0.599031] |
| peakRssBytesThroughLoad | 45760512.000000 [45531136.000000, 45875200.000000] | 115703808.000000 [115310592.000000, 127942656.000000] | 0.395605 [0.357024, 0.396846] |
| peakRssBytesBeforeShutdown | 45760512.000000 [45531136.000000, 45875200.000000] | 115703808.000000 [115310592.000000, 127942656.000000] | 0.395605 [0.357024, 0.396846] |

### cpp-tiered-jit / public-read / 120000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 45.442291 [43.282125, 66.859834] | 68.470709 [59.737458, 94.332209] | 0.654895 [0.467149, 0.997104] |
| timeToAllPathsReadyMs | 53.364812 [51.007875, 74.597250] | 78.487772 [69.055750, 104.695667] | 0.686676 [0.491935, 0.961947] |
| throughputRequestsPerSecond | 21417.979993 [19329.570101, 22474.139640] | 17019.484336 [16293.342441, 18066.218676] | 1.231077 [1.180366, 1.271970] |
| latencyP95Ms | 1.524541 [1.427000, 1.666166] | 1.646542 [1.549250, 1.726291] | 0.929801 [0.906909, 0.967623] |
| cpuMsPerValidatedResponse | 0.067030 [0.064193, 0.073469] | 0.060667 [0.057220, 0.063188] | 1.132526 [1.093761, 1.165791] |
| rssBytesAtEnd | 82755584.000000 [81838080.000000, 83214336.000000] | 115580928.000000 [115228672.000000, 128598016.000000] | 0.716201 [0.636387, 0.722167] |
| cpuThroughFirstValidHealthMs | 44.861063 [40.445666, 46.467375] | 71.387541 [67.352958, 81.010750] | 0.637077 [0.540993, 0.657051] |
| cpuThroughAllPathsReadyMs | 54.285875 [46.374750, 56.258333] | 79.363541 [75.020708, 94.423791] | 0.683602 [0.575694, 0.726154] |
| peakRssBytesThroughLoad | 82755584.000000 [81838080.000000, 83214336.000000] | 115580928.000000 [115228672.000000, 128598016.000000] | 0.716201 [0.636387, 0.722167] |
| peakRssBytesBeforeShutdown | 82755584.000000 [81838080.000000, 83214336.000000] | 115580928.000000 [115228672.000000, 128598016.000000] | 0.716201 [0.636387, 0.722167] |

### cpp-trace-jit / public-read / 120000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 45.526333 [39.238083, 69.611667] | 67.740020 [59.154834, 98.004583] | 0.665209 [0.462230, 1.058205] |
| timeToAllPathsReadyMs | 53.268917 [46.274333, 77.282542] | 77.907021 [69.287750, 108.344708] | 0.682376 [0.488343, 1.001499] |
| throughputRequestsPerSecond | 19528.563479 [17505.340223, 20647.753728] | 16985.505676 [16362.684259, 18147.001142] | 1.132531 [1.063155, 1.181584] |
| latencyP95Ms | 1.654958 [1.562708, 1.778209] | 1.647771 [1.540166, 1.723417] | 1.015969 [0.987363, 1.037689] |
| cpuMsPerValidatedResponse | 0.069967 [0.065671, 0.075932] | 0.060757 [0.056984, 0.063014] | 1.166907 [1.111854, 1.215251] |
| rssBytesAtEnd | 45465600.000000 [45236224.000000, 45957120.000000] | 115638272.000000 [114802688.000000, 128663552.000000] | 0.393072 [0.352349, 0.400314] |
| cpuThroughFirstValidHealthMs | 39.976354 [38.035875, 44.901333] | 69.529312 [65.620041, 73.313166] | 0.574033 [0.546447, 0.640011] |
| cpuThroughAllPathsReadyMs | 43.138125 [40.861750, 47.516833] | 78.147750 [73.435125, 81.721833] | 0.551348 [0.523551, 0.606187] |
| peakRssBytesThroughLoad | 45465600.000000 [45236224.000000, 45957120.000000] | 115638272.000000 [114802688.000000, 128663552.000000] | 0.393072 [0.352349, 0.400314] |
| peakRssBytesBeforeShutdown | 45465600.000000 [45236224.000000, 45957120.000000] | 115638272.000000 [114802688.000000, 128663552.000000] | 0.393072 [0.352349, 0.400314] |

### cpp-whole-program-aot / public-read / 120000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 52.069625 [50.059792, 77.818584] | 68.026312 [60.525917, 94.007042] | 0.855077 [0.539090, 1.170680] |
| timeToAllPathsReadyMs | 58.882083 [57.389083, 85.116125] | 78.027250 [70.176875, 104.311833] | 0.828503 [0.555463, 1.107774] |
| throughputRequestsPerSecond | 19095.335600 [17651.784030, 21470.439264] | 17642.943959 [16300.046640, 17964.021995] | 1.166725 [0.994244, 1.206275] |
| latencyP95Ms | 1.702375 [1.508250, 1.758541] | 1.574229 [1.556417, 1.732541] | 0.986714 [0.960541, 1.120061] |
| cpuMsPerValidatedResponse | 0.071750 [0.063571, 0.074773] | 0.058521 [0.057556, 0.063193] | 1.140191 [1.095968, 1.284342] |
| rssBytesAtEnd | 53100544.000000 [53018624.000000, 53329920.000000] | 115367936.000000 [115064832.000000, 120307712.000000] | 0.460429 [0.441509, 0.461615] |
| cpuThroughFirstValidHealthMs | 47.196062 [44.693208, 52.325458] | 70.194292 [65.727375, 74.074166] | 0.673380 [0.633535, 0.745360] |
| cpuThroughAllPathsReadyMs | 49.820166 [47.036916, 54.891750] | 78.675166 [73.455416, 82.588666] | 0.635046 [0.600213, 0.692533] |
| peakRssBytesThroughLoad | 53100544.000000 [53018624.000000, 53329920.000000] | 115367936.000000 [115064832.000000, 120307712.000000] | 0.460429 [0.441509, 0.461615] |
| peakRssBytesBeforeShutdown | 53100544.000000 [53018624.000000, 53329920.000000] | 115367936.000000 [115064832.000000, 120307712.000000] | 0.460429 [0.441509, 0.461615] |

### cpp-native-baseline / category-edit / 10000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 44.355687 [39.188459, 48.049750] | 61.595958 [59.985583, 80.070584] | 0.653573 [0.553551, 0.764198] |
| timeToAllPathsReadyMs | 101.383938 [95.297167, 124.332959] | 139.032542 [135.811833, 159.018167] | 0.699275 [0.657908, 0.844125] |
| throughputRequestsPerSecond | 3818.661795 [3690.061353, 3873.438371] | 3024.543903 [2874.992005, 3069.520888] | 1.261673 [1.225238, 1.325544] |
| latencyP95Ms | 4.876812 [4.765083, 5.154709] | 9.117541 [9.039292, 9.482292] | 0.531980 [0.520330, 0.563710] |
| cpuMsPerValidatedResponse | 0.329513 [0.323916, 0.334163] | 0.305397 [0.302179, 0.318636] | 1.073909 [1.037106, 1.088812] |
| rssBytesAtEnd | 45842432.000000 [45629440.000000, 46202880.000000] | 99540992.000000 [99467264.000000, 99794944.000000] | 0.460728 [0.457560, 0.464121] |
| cpuThroughFirstValidHealthMs | 39.170041 [38.701541, 43.660833] | 67.780333 [66.202041, 74.652666] | 0.577502 [0.530723, 0.626155] |
| cpuThroughAllPathsReadyMs | 90.878417 [90.398625, 108.202458] | 146.377042 [144.672708, 157.662208] | 0.622663 [0.593432, 0.700137] |
| peakRssBytesThroughLoad | 45842432.000000 [45629440.000000, 46202880.000000] | 99540992.000000 [99467264.000000, 99794944.000000] | 0.460728 [0.457560, 0.464121] |
| peakRssBytesBeforeShutdown | 45932544.000000 [45760512.000000, 46284800.000000] | 99614720.000000 [99516416.000000, 99827712.000000] | 0.461216 [0.458723, 0.464791] |

### cpp-typed-slot-interpreter / category-edit / 10000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 43.165145 [38.934958, 46.123125] | 60.386667 [58.858333, 74.137041] | 0.656945 [0.597642, 0.763987] |
| timeToAllPathsReadyMs | 100.500271 [95.110792, 102.576250] | 136.405563 [134.949458, 149.947458] | 0.702387 [0.669925, 0.748080] |
| throughputRequestsPerSecond | 3789.205141 [3618.787950, 3857.811547] | 3027.468554 [2904.258399, 3055.624084] | 1.260231 [1.197876, 1.281030] |
| latencyP95Ms | 4.861959 [4.723792, 5.038584] | 9.228209 [9.013167, 9.820959] | 0.521754 [0.500235, 0.549180] |
| cpuMsPerValidatedResponse | 0.333792 [0.329696, 0.342721] | 0.307766 [0.304162, 0.311540] | 1.081060 [1.070831, 1.120595] |
| rssBytesAtEnd | 45129728.000000 [45056000.000000, 45416448.000000] | 99581952.000000 [99221504.000000, 99827712.000000] | 0.453984 [0.451782, 0.456418] |
| cpuThroughFirstValidHealthMs | 38.087146 [37.659333, 40.054041] | 66.334520 [65.529958, 69.841541] | 0.577438 [0.544705, 0.598618] |
| cpuThroughAllPathsReadyMs | 89.136062 [88.825583, 91.199333] | 144.662396 [144.071416, 148.860083] | 0.616592 [0.600526, 0.620796] |
| peakRssBytesThroughLoad | 45129728.000000 [45056000.000000, 45416448.000000] | 99581952.000000 [99221504.000000, 99827712.000000] | 0.453984 [0.451782, 0.456418] |
| peakRssBytesBeforeShutdown | 45211648.000000 [45154304.000000, 45498368.000000] | 99631104.000000 [99287040.000000, 99876864.000000] | 0.454605 [0.452471, 0.456926] |

### cpp-tiered-jit / category-edit / 10000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 39.177437 [38.929000, 45.787208] | 61.470667 [58.775458, 100.511833] | 0.648253 [0.439696, 0.767579] |
| timeToAllPathsReadyMs | 96.309104 [95.556125, 103.841292] | 137.371438 [134.540000, 176.221500] | 0.704121 [0.589266, 0.756171] |
| throughputRequestsPerSecond | 3927.745891 [2946.128675, 3986.192095] | 3026.210337 [2799.301915, 3061.764516] | 1.292957 [1.052451, 1.317483] |
| latencyP95Ms | 4.756771 [4.603333, 9.220792] | 9.169396 [9.018542, 9.940750] | 0.521357 [0.506243, 0.927575] |
| cpuMsPerValidatedResponse | 0.346209 [0.343753, 0.367909] | 0.307976 [0.304649, 0.308965] | 1.127430 [1.114219, 1.206110] |
| rssBytesAtEnd | 96002048.000000 [94552064.000000, 96534528.000000] | 99614720.000000 [99450880.000000, 100007936.000000] | 0.964204 [0.946920, 0.968601] |
| cpuThroughFirstValidHealthMs | 40.479667 [40.257250, 43.789291] | 66.582937 [65.724250, 68.024416] | 0.609853 [0.592434, 0.660728] |
| cpuThroughAllPathsReadyMs | 105.952896 [105.337000, 115.178833] | 144.962499 [143.734875, 146.208375] | 0.732089 [0.720760, 0.790547] |
| peakRssBytesThroughLoad | 96002048.000000 [94552064.000000, 96534528.000000] | 99614720.000000 [99450880.000000, 100007936.000000] | 0.964204 [0.946920, 0.968601] |
| peakRssBytesBeforeShutdown | 96002048.000000 [94601216.000000, 96550912.000000] | 99672064.000000 [99516416.000000, 100040704.000000] | 0.963966 [0.946937, 0.968288] |

### cpp-trace-jit / category-edit / 10000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 43.249625 [38.969208, 48.551459] | 60.979417 [60.104458, 62.260333] | 0.716252 [0.634869, 0.779814] |
| timeToAllPathsReadyMs | 99.334813 [94.979625, 119.098417] | 137.394334 [136.125250, 138.421417] | 0.725124 [0.691123, 0.870666] |
| throughputRequestsPerSecond | 3756.917498 [3686.525973, 3785.824310] | 3050.007310 [2877.316959, 3091.593122] | 1.223932 [1.214767, 1.315748] |
| latencyP95Ms | 4.906208 [4.845459, 5.169041] | 9.059938 [8.866500, 9.348292] | 0.544699 [0.521547, 0.569152] |
| cpuMsPerValidatedResponse | 0.335869 [0.333086, 0.341319] | 0.305039 [0.301188, 0.311193] | 1.104498 [1.074979, 1.117346] |
| rssBytesAtEnd | 45268992.000000 [45023232.000000, 45481984.000000] | 99647488.000000 [99401728.000000, 99975168.000000] | 0.454434 [0.451873, 0.457105] |
| cpuThroughFirstValidHealthMs | 38.170041 [38.004666, 42.859083] | 66.336792 [65.517708, 68.641375] | 0.578959 [0.568922, 0.624391] |
| cpuThroughAllPathsReadyMs | 89.090708 [88.724250, 98.014750] | 144.908208 [143.644166, 147.210583] | 0.616153 [0.610927, 0.665813] |
| peakRssBytesThroughLoad | 45268992.000000 [45023232.000000, 45481984.000000] | 99647488.000000 [99401728.000000, 99975168.000000] | 0.454434 [0.451873, 0.457105] |
| peakRssBytesBeforeShutdown | 45309952.000000 [45088768.000000, 45563904.000000] | 99688448.000000 [99467264.000000, 100007936.000000] | 0.454710 [0.452158, 0.457853] |

### cpp-whole-program-aot / category-edit / 10000 requests

| Metric | VJ | Node | Paired VJ/Node |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 50.789855 [45.478875, 57.890375] | 61.423938 [59.120167, 61.796334] | 0.838363 [0.740651, 0.940620] |
| timeToAllPathsReadyMs | 106.867813 [101.817708, 114.039875] | 136.890312 [134.948709, 138.474167] | 0.785237 [0.740910, 0.835317] |
| throughputRequestsPerSecond | 3773.215896 [1829.057184, 3833.208904] | 2990.607387 [2919.235872, 3056.909101] | 1.255581 [0.613361, 1.307999] |
| latencyP95Ms | 4.850542 [4.752041, 35.770167] | 9.145542 [9.053500, 9.213667] | 0.532677 [0.517546, 3.914031] |
| cpuMsPerValidatedResponse | 0.329046 [0.326889, 0.338449] | 0.306893 [0.305008, 0.314217] | 1.074160 [1.044877, 1.102458] |
| rssBytesAtEnd | 52641792.000000 [52494336.000000, 52903936.000000] | 99516416.000000 [99336192.000000, 100007936.000000] | 0.528651 [0.525885, 0.531960] |
| cpuThroughFirstValidHealthMs | 44.641312 [44.163833, 46.881958] | 66.506208 [65.268916, 67.677916] | 0.671550 [0.664216, 0.692722] |
| cpuThroughAllPathsReadyMs | 95.549125 [94.520083, 97.649166] | 144.702999 [143.678916, 146.477500] | 0.661023 [0.653674, 0.666650] |
| peakRssBytesThroughLoad | 52641792.000000 [52494336.000000, 52903936.000000] | 99516416.000000 [99336192.000000, 100007936.000000] | 0.528651 [0.525885, 0.531960] |
| peakRssBytesBeforeShutdown | 52699136.000000 [52576256.000000, 52953088.000000] | 99581952.000000 [99401728.000000, 100057088.000000] | 0.529257 [0.526445, 0.532388] |
