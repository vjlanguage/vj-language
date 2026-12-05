# C++ Process Resource Metrics: Five Policies

Status: independent replay complete on unchanged C++ products. This is measurement tooling and new acceptance evidence, not an engine improvement. Rust/Cargo and all production compiler/runtime inputs are unchanged.

## Workload and evidence

Five native ARM64 macOS ReleaseFast policies each complete ten alternating VJ/Node pairs on the populated nineteen-route public-read contract, concurrency sixteen, 120,000 validated responses per process. Ordinary source execution, complete checking and empty source cache remain required. OS caches are not purged. All twelve million measured responses qualify, all one hundred application processes exit normally, and all five hundred resource snapshots independently replay. The generation retains 7,403 source identities and the unchanged 124 product files. Thirty-five observer/response/statistics tests and 155 ordinary-source gates pass.

Independent Python replay reconstructs fifty metric rows and 150 bootstrap intervals from raw paired data. Raw gate arithmetic includes two preliminary-readiness metrics per policy; those do not qualify first fully validated response acceptance. All-routes wall/CPU, sustained throughput, p95, precise load CPU and RSS metrics retain their actual contract scope.

## Measurement boundary and limitation

The first health boundary checks HTTP 200 and top-level JSON status=ok only. The exact first response does not undergo the complete fixture header/body oracle. Later route checking cannot prove that earlier response. Legacy fields timeToReadyMs and cpuThroughFirstValidHealthMs are reported below as predicate-only; their computed gates are arithmetic classifications and are excluded from fully qualified first-response acceptance. This finding requires an owning-loop correction and fresh startup cohort, with no old-score transfer.

The read-only Darwin observer decodes Mach CPU ticks using the returned timebase, includes live and terminated threads, and queries a kernel-maintained RSS high-water mark. This is RSS, not physical footprint or periodic sampled maximum. Five same-user queries run outside sustained-load timing. Helper/query delay affects subsequent startup/warmup boundaries; raw request-to-observation lag remains visible. These wall times are observer-cohort results, not uninstrumented performance gains. Peak through load includes startup and load, but excludes later shutdown spikes; the before-shutdown boundary still does not establish complete lifetime peak.

## Absolute metrics and paired uncertainty

All entries use ten pairs. VJ and Node medians and min–max ranges are marginal statistics. Ratios and intervals use matched pairs, deterministic 10,000-sample percentile bootstrap and seed 20260927. Quotients of marginal medians are not substituted for paired ratios.

| Policy | Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [95% CI] | Computed gate | Qualification |
| --- | --- | ---: | ---: | ---: | --- | --- |
| cpp-native-baseline | timeToReadyMs | 41.476521 (40.138334–70.950000) | 61.459730 (60.004417–104.864167) | 0.675403 [0.629918, 0.690463] | Pass | Predicate only |
| cpp-native-baseline | timeToAllPathsReadyMs | 49.064312 (47.836375–78.601000) | 71.027354 (69.698709–114.541375) | 0.685311 [0.666479, 0.701993] | Pass | Explicit route/load contract |
| cpp-native-baseline | throughputRequestsPerSecond | 20436.212408 (19108.103651–20531.594782) | 16324.291326 (15165.975329–16432.289161) | 1.251859 [1.237413, 1.263535] | Pass | Explicit route/load contract |
| cpp-native-baseline | latencyP95Ms | 1.550771 (1.544084–1.614916) | 1.716271 (1.707917–1.791625) | 0.903668 [0.899302, 0.907059] | Pass | Explicit route/load contract |
| cpp-native-baseline | cpuMsPerValidatedResponse | 0.065607 (0.065365–0.068791) | 0.062967 (0.062596–0.066315) | 1.042376 [1.035158, 1.047592] | Pass | Explicit route/load contract |
| cpp-native-baseline | rssBytesAtEnd | 72556544.000000 (71008256.000000–72941568.000000) | 114688000.000000 (113983488.000000–115064832.000000) | 0.632504 [0.625237, 0.634821] | Pass | Explicit route/load contract |
| cpp-native-baseline | cpuThroughFirstValidHealthMs | 43.452958 (42.210791–44.643125) | 66.982458 (64.474125–84.493916) | 0.651024 [0.615897, 0.664925] | Pass | Predicate only |
| cpp-native-baseline | cpuThroughAllPathsReadyMs | 53.761708 (48.689750–56.087291) | 74.745499 (72.407041–93.151500) | 0.724621 [0.699221, 0.734566] | Pass | Explicit route/load contract |
| cpp-native-baseline | peakRssBytesThroughLoad | 72556544.000000 (71008256.000000–72941568.000000) | 114688000.000000 (113983488.000000–115064832.000000) | 0.632504 [0.625237, 0.634821] | Pass | Explicit route/load contract |
| cpp-native-baseline | peakRssBytesBeforeShutdown | 72556544.000000 (71008256.000000–72941568.000000) | 114688000.000000 (113983488.000000–115064832.000000) | 0.632504 [0.625237, 0.634821] | Pass | Explicit route/load contract |
| cpp-typed-slot-interpreter | timeToReadyMs | 41.721438 (41.138458–53.422583) | 61.762375 (60.302667–65.944500) | 0.683213 [0.652481, 0.711693] | Pass | Predicate only |
| cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 48.710938 (47.826416–63.610916) | 71.571855 (69.805083–75.864500) | 0.687612 [0.659826, 0.712300] | Pass | Explicit route/load contract |
| cpp-typed-slot-interpreter | throughputRequestsPerSecond | 18796.822161 (18513.791025–18963.639599) | 16390.362869 (16153.315424–16532.541353) | 1.147244 [1.141979, 1.152744] | Pass | Explicit route/load contract |
| cpp-typed-slot-interpreter | latencyP95Ms | 1.702625 (1.691042–1.715166) | 1.711584 (1.700292–1.730416) | 0.994861 [0.991990, 0.998881] | Pass | Explicit route/load contract |
| cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.068952 (0.068477–0.069715) | 0.062716 (0.062220–0.063478) | 1.099927 [1.098423, 1.103107] | Pass | Explicit route/load contract |
| cpp-typed-slot-interpreter | rssBytesAtEnd | 45654016.000000 (45547520.000000–45776896.000000) | 114614272.000000 (114130944.000000–126074880.000000) | 0.398142 [0.397429, 0.399369] | Pass | Explicit route/load contract |
| cpp-typed-slot-interpreter | cpuThroughFirstValidHealthMs | 38.057229 (37.594083–43.021708) | 66.457229 (65.085041–68.064791) | 0.575203 [0.568167, 0.580331] | Pass | Predicate only |
| cpp-typed-slot-interpreter | cpuThroughAllPathsReadyMs | 40.654249 (40.096583–46.363500) | 74.054333 (73.090666–76.014958) | 0.549229 [0.542315, 0.553480] | Pass | Explicit route/load contract |
| cpp-typed-slot-interpreter | peakRssBytesThroughLoad | 45654016.000000 (45547520.000000–45776896.000000) | 114614272.000000 (114130944.000000–126074880.000000) | 0.398142 [0.397429, 0.399369] | Pass | Explicit route/load contract |
| cpp-typed-slot-interpreter | peakRssBytesBeforeShutdown | 45654016.000000 (45547520.000000–45776896.000000) | 114614272.000000 (114130944.000000–126074880.000000) | 0.398142 [0.397429, 0.399369] | Pass | Explicit route/load contract |
| cpp-tiered-jit | timeToReadyMs | 44.586166 (41.910959–46.042334) | 61.203250 (58.739416–79.200417) | 0.729805 [0.692121, 0.741625] | Pass | Predicate only |
| cpp-tiered-jit | timeToAllPathsReadyMs | 52.322833 (49.330375–55.443417) | 70.909333 (68.407916–115.556875) | 0.739789 [0.704096, 0.759466] | Pass | Explicit route/load contract |
| cpp-tiered-jit | throughputRequestsPerSecond | 20231.268986 (20011.777765–20564.311119) | 16391.684184 (16215.467804–16540.480034) | 1.236037 [1.222727, 1.247812] | Pass | Explicit route/load contract |
| cpp-tiered-jit | latencyP95Ms | 1.554458 (1.541042–1.562333) | 1.711021 (1.698375–1.721958) | 0.909503 [0.901700, 0.914371] | Pass | Explicit route/load contract |
| cpp-tiered-jit | cpuMsPerValidatedResponse | 0.068064 (0.067597–0.068842) | 0.062722 (0.062153–0.063349) | 1.085492 [1.080753, 1.092560] | Pass | Explicit route/load contract |
| cpp-tiered-jit | rssBytesAtEnd | 84410368.000000 (83607552.000000–84885504.000000) | 114753536.000000 (109723648.000000–126156800.000000) | 0.735614 [0.731711, 0.739792] | Pass | Explicit route/load contract |
| cpp-tiered-jit | cpuThroughFirstValidHealthMs | 43.875291 (42.098041–44.404666) | 66.966146 (66.122125–78.877875) | 0.657304 [0.635292, 0.660095] | Pass | Predicate only |
| cpp-tiered-jit | cpuThroughAllPathsReadyMs | 54.016666 (53.272416–55.505666) | 74.610020 (73.782916–99.007208) | 0.723481 [0.715642, 0.729914] | Pass | Explicit route/load contract |
| cpp-tiered-jit | peakRssBytesThroughLoad | 84410368.000000 (83607552.000000–84885504.000000) | 114737152.000000 (109723648.000000–126156800.000000) | 0.735614 [0.731711, 0.739792] | Pass | Explicit route/load contract |
| cpp-tiered-jit | peakRssBytesBeforeShutdown | 84410368.000000 (83607552.000000–84885504.000000) | 114753536.000000 (109723648.000000–126156800.000000) | 0.735614 [0.731711, 0.739792] | Pass | Explicit route/load contract |
| cpp-trace-jit | timeToReadyMs | 45.676313 (42.104250–49.734250) | 61.415750 (59.284250–65.770500) | 0.746805 [0.712839, 0.758489] | Pass | Predicate only |
| cpp-trace-jit | timeToAllPathsReadyMs | 52.901562 (49.070083–58.184084) | 71.316875 (69.358833–75.753500) | 0.746142 [0.720523, 0.764706] | Pass | Explicit route/load contract |
| cpp-trace-jit | throughputRequestsPerSecond | 18482.372455 (17963.243724–18623.513846) | 16366.985727 (15997.316627–16417.384548) | 1.132583 [1.113819, 1.138783] | Pass | Explicit route/load contract |
| cpp-trace-jit | latencyP95Ms | 1.727937 (1.720334–1.747166) | 1.715708 (1.709583–1.737292) | 1.006025 [1.003352, 1.010869] | Pass | Explicit route/load contract |
| cpp-trace-jit | cpuMsPerValidatedResponse | 0.069833 (0.069443–0.071204) | 0.062807 (0.062683–0.063966) | 1.111113 [1.104992, 1.119920] | Pass | Explicit route/load contract |
| cpp-trace-jit | rssBytesAtEnd | 45858816.000000 (45727744.000000–46088192.000000) | 114647040.000000 (114130944.000000–125829120.000000) | 0.400701 [0.388462, 0.401174] | Pass | Explicit route/load contract |
| cpp-trace-jit | cpuThroughFirstValidHealthMs | 39.261729 (38.506291–43.733291) | 67.144375 (66.263083–69.171000) | 0.581791 [0.577811, 0.612430] | Pass | Predicate only |
| cpp-trace-jit | cpuThroughAllPathsReadyMs | 42.014271 (41.220083–47.139916) | 75.349500 (73.991875–77.139500) | 0.558811 [0.550111, 0.587965] | Pass | Explicit route/load contract |
| cpp-trace-jit | peakRssBytesThroughLoad | 45858816.000000 (45727744.000000–46088192.000000) | 114647040.000000 (114130944.000000–125829120.000000) | 0.400701 [0.388462, 0.401174] | Pass | Explicit route/load contract |
| cpp-trace-jit | peakRssBytesBeforeShutdown | 45858816.000000 (45727744.000000–46088192.000000) | 114647040.000000 (114130944.000000–125829120.000000) | 0.400701 [0.388462, 0.401174] | Pass | Explicit route/load contract |
| cpp-whole-program-aot | timeToReadyMs | 73.875812 (70.000500–89.235542) | 64.412354 (60.896625–79.341083) | 1.138459 [1.093492, 1.195272] | Pass | Predicate only |
| cpp-whole-program-aot | timeToAllPathsReadyMs | 80.794166 (76.826333–99.341459) | 74.002751 (70.344125–91.191542) | 1.084510 [1.051733, 1.136603] | Pass | Explicit route/load contract |
| cpp-whole-program-aot | throughputRequestsPerSecond | 19070.224004 (17753.085099–19323.211235) | 16003.150302 (15612.865723–16405.941882) | 1.179441 [1.152510, 1.193340] | Pass | Explicit route/load contract |
| cpp-whole-program-aot | latencyP95Ms | 1.667729 (1.659667–1.724625) | 1.733583 (1.709417–1.769417) | 0.967565 [0.960890, 0.974699] | Pass | Explicit route/load contract |
| cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.067614 (0.067057–0.071248) | 0.064040 (0.062668–0.065189) | 1.068006 [1.061007, 1.078724] | Pass | Explicit route/load contract |
| cpp-whole-program-aot | rssBytesAtEnd | 86122496.000000 (85409792.000000–86278144.000000) | 114581504.000000 (113999872.000000–114999296.000000) | 0.751218 [0.749877, 0.752610] | Pass | Explicit route/load contract |
| cpp-whole-program-aot | cpuThroughFirstValidHealthMs | 69.663853 (67.463291–80.971166) | 69.003083 (66.492208–81.533625) | 1.011057 [0.989535, 1.034345] | Pass | Predicate only |
| cpp-whole-program-aot | cpuThroughAllPathsReadyMs | 72.080354 (69.820625–84.009875) | 77.398604 (74.022166–91.762791) | 0.937940 [0.915511, 0.955958] | Pass | Explicit route/load contract |
| cpp-whole-program-aot | peakRssBytesThroughLoad | 86122496.000000 (85409792.000000–86278144.000000) | 114581504.000000 (113999872.000000–114999296.000000) | 0.751218 [0.749877, 0.752610] | Pass | Explicit route/load contract |
| cpp-whole-program-aot | peakRssBytesBeforeShutdown | 86122496.000000 (85409792.000000–86278144.000000) | 114581504.000000 (113999872.000000–114999296.000000) | 0.751218 [0.749877, 0.752610] | Pass | Explicit route/load contract |

Units: startup and latency milliseconds; CPU milliseconds per valid response or cumulative process milliseconds; throughput valid responses/second; memory bytes. Lower is better except throughput. The initial gate is at most 2× for time/resources and at least 0.5× throughput.

## Work selection and remaining gaps

The historical roughly 44 ms semantics and 75 ms generic-IR startup profile does not describe these products. The generic-IR production route has already been replaced by checked-graph-to-typed-CFG lowering. Current diagnostic admission is approximately 19.8945 ms, nested dependency parsing 4.081 ms, validation 4.342 ms and effect propagation 0.474 ms, with overlapping and instrumented scopes. Deleting complete checks or repeatedly tuning these small leaves is not selected from the historical profile.

Correct the first-response measurement owner and independently qualify fresh startup CPU/wall boundaries next. Full language/application parity, valid-artifact warm startup, complete-lifetime peak, independent x86 execution/unwind and wider platform/profile coverage remain unknown. The broad goal stays active. A new product optimization requires current root-cost evidence and a controlled old/new comparison; this observer cohort supplies no causal engine-gain claim.

[Measurement ownership and official references](vj-cpp-process-resource-measurement-decision-2026-10-03.md). [First-response correction contract](vj-cpp-first-response-qualification-decision-2026-10-03.md). [Retained evidence and exact reproduction](../plan/evidence/cpp-process-resource-metrics-2026-10-03/README.md) (unavailable).
