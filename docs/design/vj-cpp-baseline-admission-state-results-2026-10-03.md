# Checked baseline admission-state results

## Implemented architecture and qualification

The ordinary native product owns one background compiler reading canonical checked
functions and emitting directly into interpreter-compatible continuation frames.
It no longer builds scalar subsets or LLVM IR for the first native tier. LLVM
MC/object storage remains. Complete static checking, business work and normal
source commands are preserved. Rust/Cargo were not changed.

This source/product generation is `cpp-baseline-admission-state-2026-10-03`.
Admission explicitly distinguishes Submitted, Busy, Unavailable and Closed.
Thread-start failure is sticky. The runtime reports terminal unavailability once
and remains interpreted. A saturated function retries only on capacity progress or
a later function entry. Worker code/bodies remain lifetime-pinned through shutdown.

Five explicitly controlled ReleaseFast builds pass, as do 65 native component tests
and 175 ordinary-source gates. An isolated checked C ABI program under pthread
EAGAIN returns Int314 correctly for 100 executions, with one actual OS thread-start
attempt and exactly one runtime diagnostic. This is a resource-failure correctness
proof, not an HTTP fault test or performance score. Three separate ordinary-source
owner observations establish generated synchronous/asynchronous computation and
complete publication/shutdown accounting with no scalar calls or compiler failures.

The preceding owner-replacement generation's ten-pair controls demonstrated early
throughput, p95 and CPU benefits, but did not establish startup improvement. They
remain [version-specific historical evidence](vj-cpp-checked-frame-baseline-results-2026-10-03.md).
This admission correction has no separate causal speedup claim. Its current Node
comparisons below use newly built products and fresh processes; old scores are not
assigned to this version.

## Equivalent workload and evidence boundaries

All policies use ten alternating VJ/Node pairs at c16. Extended public reads cover
19 populated routes, including specified error responses, with 120,000 measured
responses/process. Authenticated category edits use 10,000 responses/process and
exact per-client persistence validation before/after normal shutdown plus public
HTTP reads. Every load response has its body, headers and status checked. Node
v24.14.1 and Express 5.2.1 are pinned. Source artifact caching and optional performance
selectors/diagnostics are disabled in scored captures. OS caches were not purged.

CPU/response covers load. RSS high-water covers startup through load/before shutdown.
Neither is a complete lifetime resource claim. Readiness is the callback completion
of the exact fully qualified first health response; later route readiness includes
resource-query lag. CPU/RSS samples are taken in helper queries after their named
boundaries, not atomically at the response callback. Complete application differential parity, valid-artifact startup,
CPU-heavy workload acceptance, other platforms and complete lifetime resources remain
unknown. Passing these fixed contracts does not complete the broader language goal.

Extended independent replay validates 13,000,000 load responses and 200 normal exits, reconstructs 300 intervals, and records 998 individual passes / 2 failures. Early-load replay separately retains 0 individual failures. Observer admission is independently proved before all 303 measured process creations.

The original AOT diagnostic analysis replay lacked scored-report identity binding and explicit refusal/gap gates. It is retained as incomplete analysis; the separate resolved replay pins completed capture/replay inputs, authenticates the exact raw acquisition receipt and verifies both retained failed gates and polling facts.

A separate strict helper-probe replay verifies exact JSON fields/types, canonical uint64 strings, uint32 timebases, CPU/RSS conversions and Mach ordering for this generation's 303 and the sealed predecessor's 403 processes. Eight malformed probes are rejected. The original frozen acquisition and supplemental scripts are unchanged.

## Extended five-policy metrics

All rows have ten matched pairs. Ratios are medians of pair ratios rather than
quotients of marginal medians. Times/CPU are milliseconds, memory bytes, and
throughput validated responses/s. Intervals use 10,000 bootstrap samples, seed
20260927. No passing metric cancels a failed one.

| Profile | Policy | Metric | VJ median (range) | Node median (range) | Paired VJ/Node [95% interval] | Gate |
| --- | --- | --- | ---: | ---: | ---: | --- |
| public-read | cpp-native-baseline | timeToReadyMs | 44.201417 (39.134459--45.956334) | 59.670896 (58.066375--62.142625) | 0.737462 [0.659127, 0.766668] | Pass |
| public-read | cpp-native-baseline | timeToAllPathsReadyMs | 51.840375 (46.153541--54.449667) | 69.396708 (68.045666--71.952833) | 0.743086 [0.667646, 0.761795] | Pass |
| public-read | cpp-native-baseline | throughputRequestsPerSecond | 18937.454454 (18613.086452--19158.417164) | 16661.956146 (16589.455518--16707.159000) | 1.135018 [1.130180, 1.140582] | Pass |
| public-read | cpp-native-baseline | latencyP95Ms | 1.695042 (1.680042--1.713042) | 1.691354 (1.684084--1.700125) | 1.003147 [1.000098, 1.008313] | Pass |
| public-read | cpp-native-baseline | cpuMsPerValidatedResponse | 0.068677 (0.067628--0.069518) | 0.061764 (0.061485--0.061944) | 1.114457 [1.107154, 1.117236] | Pass |
| public-read | cpp-native-baseline | rssBytesAtEnd | 61628416.000000 (61374464.000000--61865984.000000) | 114630656.000000 (113999872.000000--126189568.000000) | 0.537060 [0.514459, 0.539387] | Pass |
| public-read | cpp-native-baseline | cpuThroughFirstValidHealthMs | 46.402375 (41.106041--48.075583) | 65.591125 (63.838916--67.072500) | 0.712653 [0.642756, 0.726209] | Pass |
| public-read | cpp-native-baseline | cpuThroughAllPathsReadyMs | 56.563874 (50.817041--60.469416) | 73.206854 (71.493375--74.684750) | 0.774259 [0.709454, 0.798633] | Pass |
| public-read | cpp-native-baseline | peakRssBytesThroughLoad | 61628416.000000 (61374464.000000--61865984.000000) | 114630656.000000 (113999872.000000--126189568.000000) | 0.537060 [0.514459, 0.539387] | Pass |
| public-read | cpp-native-baseline | peakRssBytesBeforeShutdown | 61628416.000000 (61374464.000000--61865984.000000) | 114630656.000000 (113999872.000000--126189568.000000) | 0.537060 [0.514459, 0.539387] | Pass |
| public-read | cpp-typed-slot-interpreter | timeToReadyMs | 44.665062 (39.019417--45.632208) | 61.099584 (59.303750--64.699750) | 0.717678 [0.659826, 0.742791] | Pass |
| public-read | cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 51.417479 (45.736792--52.749000) | 70.409646 (69.111958--74.223084) | 0.729173 [0.667324, 0.734279] | Pass |
| public-read | cpp-typed-slot-interpreter | throughputRequestsPerSecond | 19149.580897 (18878.337419--19255.131422) | 16644.908749 (16514.903495--16715.301131) | 1.149394 [1.140920, 1.155822] | Pass |
| public-read | cpp-typed-slot-interpreter | latencyP95Ms | 1.674479 (1.666833--1.686250) | 1.694292 (1.683209--1.703167) | 0.989066 [0.984677, 0.993319] | Pass |
| public-read | cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.067779 (0.067492--0.068490) | 0.061799 (0.061591--0.062222) | 1.097421 [1.093156, 1.099111] | Pass |
| public-read | cpp-typed-slot-interpreter | rssBytesAtEnd | 45285376.000000 (45105152.000000--45432832.000000) | 114450432.000000 (113983488.000000--125747200.000000) | 0.395277 [0.393717, 0.396621] | Pass |
| public-read | cpp-typed-slot-interpreter | cpuThroughFirstValidHealthMs | 38.143292 (37.861416--38.396166) | 66.017229 (65.091041--67.138625) | 0.576297 [0.571894, 0.581329] | Pass |
| public-read | cpp-typed-slot-interpreter | cpuThroughAllPathsReadyMs | 40.557000 (40.224458--40.723291) | 73.562687 (72.592833--74.758666) | 0.550499 [0.545133, 0.554904] | Pass |
| public-read | cpp-typed-slot-interpreter | peakRssBytesThroughLoad | 45285376.000000 (45105152.000000--45432832.000000) | 114450432.000000 (113983488.000000--125747200.000000) | 0.395277 [0.393717, 0.396621] | Pass |
| public-read | cpp-typed-slot-interpreter | peakRssBytesBeforeShutdown | 45285376.000000 (45105152.000000--45432832.000000) | 114450432.000000 (113983488.000000--125747200.000000) | 0.395277 [0.393717, 0.396621] | Pass |
| public-read | cpp-tiered-jit | timeToReadyMs | 45.613917 (43.343250--47.355083) | 60.806625 (59.046833--66.284125) | 0.742542 [0.706715, 0.759716] | Pass |
| public-read | cpp-tiered-jit | timeToAllPathsReadyMs | 52.893104 (51.254084--55.946167) | 70.713583 (68.876958--76.085709) | 0.743626 [0.718875, 0.774371] | Pass |
| public-read | cpp-tiered-jit | throughputRequestsPerSecond | 21081.117797 (20762.187247--21216.140090) | 16665.326693 (16556.235045--16710.241813) | 1.263846 [1.259001, 1.269725] | Pass |
| public-read | cpp-tiered-jit | latencyP95Ms | 1.517292 (1.507334--1.523416) | 1.693771 (1.686000--1.705709) | 0.895659 [0.891604, 0.899186] | Pass |
| public-read | cpp-tiered-jit | cpuMsPerValidatedResponse | 0.065936 (0.065611--0.066632) | 0.061771 (0.061589--0.062118) | 1.069477 [1.064505, 1.073541] | Pass |
| public-read | cpp-tiered-jit | rssBytesAtEnd | 83206144.000000 (82411520.000000--83623936.000000) | 114507776.000000 (114049024.000000--125779968.000000) | 0.725068 [0.692118, 0.729334] | Pass |
| public-read | cpp-tiered-jit | cpuThroughFirstValidHealthMs | 44.025062 (43.671291--47.582833) | 66.603729 (66.150000--67.888750) | 0.660450 [0.652813, 0.671180] | Pass |
| public-read | cpp-tiered-jit | cpuThroughAllPathsReadyMs | 53.380874 (52.792416--59.786583) | 74.401020 (73.876250--75.766958) | 0.716435 [0.709206, 0.759091] | Pass |
| public-read | cpp-tiered-jit | peakRssBytesThroughLoad | 83206144.000000 (82411520.000000--83623936.000000) | 114507776.000000 (114049024.000000--125779968.000000) | 0.725068 [0.692118, 0.729334] | Pass |
| public-read | cpp-tiered-jit | peakRssBytesBeforeShutdown | 83206144.000000 (82411520.000000--83623936.000000) | 114507776.000000 (114049024.000000--125779968.000000) | 0.725068 [0.692118, 0.729334] | Pass |
| public-read | cpp-trace-jit | timeToReadyMs | 44.564312 (39.256334--46.017917) | 61.060812 (59.440083--64.788917) | 0.731772 [0.702577, 0.746941] | Pass |
| public-read | cpp-trace-jit | timeToAllPathsReadyMs | 51.869500 (46.119084--52.434209) | 70.938854 (69.098916--73.931375) | 0.726419 [0.716726, 0.733697] | Pass |
| public-read | cpp-trace-jit | throughputRequestsPerSecond | 18714.153130 (18377.090196--18792.141256) | 16630.163354 (16579.889748--16690.427152) | 1.123622 [1.116044, 1.128479] | Pass |
| public-read | cpp-trace-jit | latencyP95Ms | 1.711730 (1.704208--1.724917) | 1.694562 (1.689000--1.703125) | 1.010500 [1.005508, 1.013321] | Pass |
| public-read | cpp-trace-jit | cpuMsPerValidatedResponse | 0.069138 (0.068954--0.069669) | 0.061880 (0.061676--0.062063) | 1.120129 [1.114018, 1.122558] | Pass |
| public-read | cpp-trace-jit | rssBytesAtEnd | 45449216.000000 (45383680.000000--46006272.000000) | 114917376.000000 (109608960.000000--116391936.000000) | 0.396165 [0.391366, 0.399914] | Pass |
| public-read | cpp-trace-jit | cpuThroughFirstValidHealthMs | 38.379145 (37.908541--39.091125) | 66.554687 (65.470666--68.509791) | 0.577348 [0.571589, 0.585554] | Pass |
| public-read | cpp-trace-jit | cpuThroughAllPathsReadyMs | 40.903708 (40.428000--41.699500) | 74.290791 (73.237041--75.686875) | 0.553152 [0.544638, 0.557820] | Pass |
| public-read | cpp-trace-jit | peakRssBytesThroughLoad | 45449216.000000 (45383680.000000--46006272.000000) | 114917376.000000 (109608960.000000--116391936.000000) | 0.396165 [0.391366, 0.399914] | Pass |
| public-read | cpp-trace-jit | peakRssBytesBeforeShutdown | 45449216.000000 (45383680.000000--46006272.000000) | 114917376.000000 (109608960.000000--116391936.000000) | 0.396165 [0.391366, 0.399914] | Pass |
| public-read | cpp-whole-program-aot | timeToReadyMs | 71.181416 (70.052125--149.213291) | 61.207437 (59.596917--67.831375) | 1.161968 [1.056386, 1.209338] | Pass |
| public-read | cpp-whole-program-aot | timeToAllPathsReadyMs | 78.254105 (76.792042--156.423416) | 70.780146 (69.255458--77.435750) | 1.102240 [1.013602, 1.139417] | Pass |
| public-read | cpp-whole-program-aot | throughputRequestsPerSecond | 19501.842906 (19340.284628--19641.049319) | 16676.122599 (16576.140315--16769.123294) | 1.169979 [1.167838, 1.172920] | Pass |
| public-read | cpp-whole-program-aot | latencyP95Ms | 1.646625 (1.637084--1.651417) | 1.690354 (1.662833--1.700458) | 0.974763 [0.971177, 0.976087] | Pass |
| public-read | cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.066597 (0.066089--0.066934) | 0.061712 (0.061369--0.062086) | 1.078731 [1.076790, 1.081184] | Pass |
| public-read | cpp-whole-program-aot | rssBytesAtEnd | 86532096.000000 (85966848.000000--87130112.000000) | 114507776.000000 (113852416.000000--126058496.000000) | 0.756135 [0.751274, 0.760103] | Pass |
| public-read | cpp-whole-program-aot | cpuThroughFirstValidHealthMs | 68.481562 (67.126750--84.180083) | 67.610062 (65.474750--69.567291) | 1.019446 [0.986773, 1.041372] | Pass |
| public-read | cpp-whole-program-aot | cpuThroughAllPathsReadyMs | 70.862500 (69.365541--86.699750) | 75.327958 (73.049958--77.284000) | 0.946622 [0.917320, 0.963656] | Pass |
| public-read | cpp-whole-program-aot | peakRssBytesThroughLoad | 86532096.000000 (85966848.000000--87130112.000000) | 114507776.000000 (113852416.000000--126058496.000000) | 0.756135 [0.751274, 0.760103] | Pass |
| public-read | cpp-whole-program-aot | peakRssBytesBeforeShutdown | 86532096.000000 (85966848.000000--87130112.000000) | 114507776.000000 (113852416.000000--126058496.000000) | 0.756135 [0.751274, 0.760103] | Pass |
| category-edit | cpp-native-baseline | timeToReadyMs | 43.347437 (39.012792--45.880667) | 60.140208 (58.388709--71.416833) | 0.678500 [0.656745, 0.751318] | Pass |
| category-edit | cpp-native-baseline | timeToAllPathsReadyMs | 104.017708 (97.677500--105.023666) | 136.538854 (134.374292--148.236208) | 0.730055 [0.720413, 0.762627] | Pass |
| category-edit | cpp-native-baseline | throughputRequestsPerSecond | 3769.896613 (3537.653613--3804.229710) | 3201.170663 (3126.710002--3255.581148) | 1.171841 [1.154301, 1.187823] | Pass |
| category-edit | cpp-native-baseline | latencyP95Ms | 4.899501 (4.797709--5.238292) | 8.662229 (8.519833--8.848833) | 0.567265 [0.559528, 0.587687] | Pass |
| category-edit | cpp-native-baseline | cpuMsPerValidatedResponse | 0.331709 (0.328642--0.337048) | 0.289107 (0.283777--0.294527) | 1.151936 [1.136735, 1.163967] | Pass |
| category-edit | cpp-native-baseline | rssBytesAtEnd | 60973056.000000 (60571648.000000--61358080.000000) | 99450880.000000 (98926592.000000--99827712.000000) | 0.612511 [0.611139, 0.615445] | Pass |
| category-edit | cpp-native-baseline | cpuThroughFirstValidHealthMs | 44.167312 (40.618000--48.080333) | 66.468625 (65.025041--69.996541) | 0.651112 [0.618780, 0.721717] | Pass |
| category-edit | cpp-native-baseline | cpuThroughAllPathsReadyMs | 112.360854 (111.123458--119.052291) | 144.733854 (143.274000--148.431833) | 0.776161 [0.768115, 0.789265] | Pass |
| category-edit | cpp-native-baseline | peakRssBytesThroughLoad | 60973056.000000 (60571648.000000--61358080.000000) | 99450880.000000 (98926592.000000--99827712.000000) | 0.612511 [0.611139, 0.615398] | Pass |
| category-edit | cpp-native-baseline | peakRssBytesBeforeShutdown | 61128704.000000 (60801024.000000--61521920.000000) | 99516416.000000 (98959360.000000--99844096.000000) | 0.614036 [0.612660, 0.616804] | Pass |
| category-edit | cpp-typed-slot-interpreter | timeToReadyMs | 44.400167 (38.986959--61.928292) | 59.776750 (58.370750--61.547750) | 0.730146 [0.670768, 0.755690] | Pass |
| category-edit | cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 101.770688 (96.289458--131.017625) | 135.699646 (134.605000--137.142500) | 0.744478 [0.725945, 0.756189] | Pass |
| category-edit | cpp-typed-slot-interpreter | throughputRequestsPerSecond | 3759.563049 (3717.887905--3822.872552) | 3207.726082 (3173.696278--3263.984409) | 1.173762 [1.163212, 1.182155] | Pass |
| category-edit | cpp-typed-slot-interpreter | latencyP95Ms | 4.907271 (4.818791--5.068167) | 8.648104 (8.479042--8.689791) | 0.575254 [0.563049, 0.578387] | Pass |
| category-edit | cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.336665 (0.330103--0.338974) | 0.289024 (0.285281--0.292699) | 1.159460 [1.152831, 1.171199] | Pass |
| category-edit | cpp-typed-slot-interpreter | rssBytesAtEnd | 45006848.000000 (44924928.000000--45137920.000000) | 99368960.000000 (99106816.000000--99614720.000000) | 0.452873 [0.452121, 0.453916] | Pass |
| category-edit | cpp-typed-slot-interpreter | cpuThroughFirstValidHealthMs | 38.079708 (37.793333--42.528083) | 66.372124 (65.454833--67.096208) | 0.574484 [0.572495, 0.577396] | Pass |
| category-edit | cpp-typed-slot-interpreter | cpuThroughAllPathsReadyMs | 90.310291 (89.604333--99.178083) | 144.238437 (142.899208--145.161666) | 0.624757 [0.623353, 0.629412] | Pass |
| category-edit | cpp-typed-slot-interpreter | peakRssBytesThroughLoad | 45006848.000000 (44924928.000000--45137920.000000) | 99368960.000000 (99106816.000000--99614720.000000) | 0.452861 [0.452121, 0.453916] | Pass |
| category-edit | cpp-typed-slot-interpreter | peakRssBytesBeforeShutdown | 45056000.000000 (44974080.000000--45236224.000000) | 99426304.000000 (99139584.000000--99762176.000000) | 0.453263 [0.452720, 0.454112] | Pass |
| category-edit | cpp-tiered-jit | timeToReadyMs | 41.131458 (39.712416--44.925292) | 61.357667 (58.592000--67.982042) | 0.671305 [0.662723, 0.680017] | Pass |
| category-edit | cpp-tiered-jit | timeToAllPathsReadyMs | 99.491396 (98.618291--106.196541) | 137.120334 (134.063542--142.812000) | 0.726638 [0.722723, 0.736769] | Pass |
| category-edit | cpp-tiered-jit | throughputRequestsPerSecond | 3846.056360 (3672.472612--3926.200261) | 3160.217512 (3108.623424--3239.559995) | 1.211485 [1.187994, 1.228859] | Pass |
| category-edit | cpp-tiered-jit | latencyP95Ms | 4.876333 (4.701042--5.179792) | 8.785480 (8.593959--8.931791) | 0.554546 [0.548033, 0.567305] | Pass |
| category-edit | cpp-tiered-jit | cpuMsPerValidatedResponse | 0.351170 (0.344824--0.363877) | 0.294266 (0.285515--0.299452) | 1.194900 [1.185121, 1.211512] | Pass |
| category-edit | cpp-tiered-jit | rssBytesAtEnd | 96043008.000000 (94437376.000000--96600064.000000) | 99680256.000000 (99385344.000000--99844096.000000) | 0.962009 [0.947753, 0.968804] | Pass |
| category-edit | cpp-tiered-jit | cpuThroughFirstValidHealthMs | 42.512937 (41.122083--44.496875) | 66.908000 (65.579041--69.879458) | 0.632896 [0.624164, 0.652266] | Pass |
| category-edit | cpp-tiered-jit | cpuThroughAllPathsReadyMs | 108.353187 (107.486583--120.122791) | 144.776353 (143.475333--147.672666) | 0.749605 [0.744940, 0.758052] | Pass |
| category-edit | cpp-tiered-jit | peakRssBytesThroughLoad | 96043008.000000 (94437376.000000--96600064.000000) | 99680256.000000 (99385344.000000--99844096.000000) | 0.962009 [0.947753, 0.968804] | Pass |
| category-edit | cpp-tiered-jit | peakRssBytesBeforeShutdown | 96059392.000000 (94502912.000000--96632832.000000) | 99753984.000000 (99450880.000000--99893248.000000) | 0.961857 [0.947905, 0.968326] | Pass |
| category-edit | cpp-trace-jit | timeToReadyMs | 41.054187 (39.886166--57.898125) | 61.115792 (59.719917--70.717375) | 0.673369 [0.630233, 0.687119] | Pass |
| category-edit | cpp-trace-jit | timeToAllPathsReadyMs | 98.859813 (97.479541--122.106000) | 137.456458 (135.127334--150.051541) | 0.722164 [0.689795, 0.732049] | Pass |
| category-edit | cpp-trace-jit | throughputRequestsPerSecond | 3700.191705 (3316.601218--3759.189634) | 3166.187976 (3105.418517--3225.983967) | 1.174983 [1.157200, 1.185331] | Pass |
| category-edit | cpp-trace-jit | latencyP95Ms | 4.976354 (4.826542--5.536208) | 8.650854 (8.581167--8.937583) | 0.578327 [0.555267, 0.582019] | Pass |
| category-edit | cpp-trace-jit | cpuMsPerValidatedResponse | 0.342179 (0.337188--0.374998) | 0.294144 (0.290208--0.297936) | 1.159651 [1.154380, 1.169853] | Pass |
| category-edit | cpp-trace-jit | rssBytesAtEnd | 45334528.000000 (45154304.000000--45498368.000000) | 99467264.000000 (98893824.000000--99794944.000000) | 0.455564 [0.454747, 0.456766] | Pass |
| category-edit | cpp-trace-jit | cpuThroughFirstValidHealthMs | 38.529687 (38.280250--43.418416) | 66.344813 (65.555250--71.141958) | 0.582968 [0.569629, 0.585999] | Pass |
| category-edit | cpp-trace-jit | cpuThroughAllPathsReadyMs | 91.087812 (90.648000--99.148208) | 144.452708 (143.835416--157.262791) | 0.631172 [0.624559, 0.632446] | Pass |
| category-edit | cpp-trace-jit | peakRssBytesThroughLoad | 45334528.000000 (45154304.000000--45498368.000000) | 99467264.000000 (98893824.000000--99794944.000000) | 0.455564 [0.454747, 0.456766] | Pass |
| category-edit | cpp-trace-jit | peakRssBytesBeforeShutdown | 45391872.000000 (45203456.000000--45531136.000000) | 99516416.000000 (98959360.000000--99860480.000000) | 0.455833 [0.454911, 0.457616] | Pass |
| category-edit | cpp-whole-program-aot | timeToReadyMs | 72.079000 (68.776792--76.373667) | 60.998396 (58.736625--101.780541) | 1.170037 [1.133350, 1.243213] | Pass |
| category-edit | cpp-whole-program-aot | timeToAllPathsReadyMs | 129.738896 (125.901542--136.732417) | 137.125896 (134.808708--178.672750) | 0.937200 [0.921830, 0.973392] | Pass |
| category-edit | cpp-whole-program-aot | throughputRequestsPerSecond | 3807.240952 (3693.322788--3873.702201) | 3190.162381 (3080.028140--3243.087181) | 1.197007 [1.187547, 1.209284] | Pass |
| category-edit | cpp-whole-program-aot | latencyP95Ms | 4.859438 (4.696250--5.123833) | 8.678812 (8.564250--8.940583) | 0.557978 [0.547775, 0.573098] | Pass |
| category-edit | cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.326056 (0.322343--0.331979) | 0.290262 (0.286086--0.298489) | 1.117699 [1.102303, 1.135021] | Pass |
| category-edit | cpp-whole-program-aot | rssBytesAtEnd | 86704128.000000 (86048768.000000--87130112.000000) | 99573760.000000 (98959360.000000--100073472.000000) | 0.869448 [0.866685, 0.874038] | Pass |
| category-edit | cpp-whole-program-aot | cpuThroughFirstValidHealthMs | 68.204562 (66.873500--71.446750) | 66.844520 (65.856041--69.088166) | 1.022063 [1.012945, 1.033956] | Pass |
| category-edit | cpp-whole-program-aot | cpuThroughAllPathsReadyMs | 120.551833 (118.877458--126.157666) | 145.199770 (144.059708--148.580125) | 0.826812 [0.824070, 0.838430] | Pass |
| category-edit | cpp-whole-program-aot | peakRssBytesThroughLoad | 86704128.000000 (86048768.000000--87130112.000000) | 99573760.000000 (98959360.000000--100073472.000000) | 0.869448 [0.866685, 0.874038] | Pass |
| category-edit | cpp-whole-program-aot | peakRssBytesBeforeShutdown | 86728704.000000 (86065152.000000--87146496.000000) | 99614720.000000 (98975744.000000--100106240.000000) | 0.869430 [0.866700, 0.873926] | Pass |

## Retained failures and next work

The first standalone resource fixture compile omitted the shared engine include path and failed before execution. Its command/logs remain. The corrected driver reads actual CMake includes and defines and independently proves fallback results/logging; the original is not reported as passing.

Early individual gate failures: []

Extended individual gate failures: [{"profile": "public-read", "policy": "cpp-whole-program-aot", "metric": "timeToReadyMs", "round": 10, "vj": 149.213291, "node": 59.596917, "ratio": 2.5037082203430088}, {"profile": "public-read", "policy": "cpp-whole-program-aot", "metric": "timeToAllPathsReadyMs", "round": 10, "vj": 156.423416, "node": 69.255458, "ratio": 2.25864387468205}]

The failed AOT read round retained 23 refused connection attempts, including a
refusal at 142.303750 ms, before its valid response at
149.213291 ms. The maximum consecutive attempt gap is
6.909541 ms. This verified polling history excludes a single long missing client poll as the explanation.
The exact frontend/provider/kernel/wait root remains unresolved: that scored child
had no phase trace, and queried CPU is not an atomic response-time observation.
No attribution to redundant IR, OS noise or a particular allocator is established.

Five fresh, non-scoring AOT diagnostics validate 5,000 responses and normal exits.
They retain child-PID startup traces and the four direct-MC profile owners. The
failed scored round is not replaced by these successful observations. Their nested
wall intervals must not be added or used as comparative scores.

Fresh AOT phase medians: semantic checking 17.656000 ms, checked lowering 4.916000 ms, scheduler/code preparation 30.937000 ms. Direct catalog wall is 24.734000--26.792542 ms; all five catalogs build zero LLVM IR instructions. These establish the normal eager-AOT preparation owner, not the exceptional scored delay's root.

The complete scalar first-tier owner replacement has established historical causal
benefit and current sampled-contract qualification. The historical 44/75 ms generic-IR
profile is obsolete for the current source path. Startup still requires broader
source/artifact and lifecycle contracts. CPU-heavy JSON/value construction requires
fresh representation/cost evidence on this version before selecting the next owner.

[Retained evidence and reproduction](../plan/evidence/cpp-baseline-admission-state-2026-10-03/README.md).
[Compiler ownership design](vj-cpp-fast-baseline-owner-redesign-2026-10-03.md).
