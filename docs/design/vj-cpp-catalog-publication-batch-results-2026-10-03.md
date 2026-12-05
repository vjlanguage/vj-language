# Catalog batch-lookup experiment: rejected

The candidate was implemented and independently reviewed, built under all five
C++ product flags, and passed 65 native component tests plus 175 ordinary-source
gates. The ordered 33-entry component fixture covers permuted declarations,
multi-digit symbols and repeated source pointers. No Rust/Cargo changes occurred.

Fifty alternating old/new pairs completed through ordinary source commands at c16,
with 19 populated routes and 1,000 measured responses/process: 100 normal exits and
100,000 body/header/status-validated responses. Observer JSON/conversions and Mach
admission-before-application ordering were independently checked for all runs.
Source artifact caching, optional performance selectors and profiling were disabled.
OS caches were not purged. These are startup and early-load controls, not sustained
acceptance or a new Node qualification. Complete application differential parity,
valid-artifact startup and complete-lifetime resource claims remain outside scope.

## Decision

All 20 core startup/throughput/p95/CPU comparisons have intervals containing no
change. Application benefit is unproved. Reject the production candidate and restore
the exact two changed files to the sealed admission-state generation. This does not
prove zero effect; it establishes that the fixed experiment failed to demonstrate
the required practical benefit. Ancillary positives and negatives are retained.
Per-metric intervals are exploratory, not a family-wise multiple-testing guarantee.
The historical AOT 149.213291 ms startup failure remains unexplained and retained.

## All policy metrics

Times and CPU are milliseconds, memory bytes, throughput valid responses/s.
Each row has ten paired ratios, 10,000 bootstrap samples and seed 20260927.
Ratios are medians of pair ratios, not quotients of marginal medians.

| Policy | Metric | Before median (range) | Candidate median (range) | Candidate/before [95% interval] | Evidence |
| --- | --- | ---: | ---: | ---: | --- |
| cpp-native-baseline | timeToReadyMs | 46.390208 (42.503459--56.700084) | 44.132188 (42.401791--50.961792) | 0.953261 [0.868697, 1.009552] | Unresolved |
| cpp-native-baseline | timeToAllPathsReadyMs | 57.466645 (52.274125--65.948792) | 54.784021 (52.249041--60.356667) | 0.949693 [0.882618, 1.043144] | Unresolved |
| cpp-native-baseline | throughputRequestsPerSecond | 14787.525599 (14572.612596--16318.826261) | 14780.419062 (14463.242111--15462.662340) | 1.000118 [0.958610, 1.027387] | Unresolved |
| cpp-native-baseline | latencyP95Ms | 2.115166 (1.929750--2.216334) | 2.142396 (2.032750--2.188791) | 1.011590 [0.964018, 1.050896] | Unresolved |
| cpp-native-baseline | cpuMsPerValidatedResponse | 0.086355 (0.083982--0.095761) | 0.087417 (0.084702--0.090189) | 1.021567 [0.948133, 1.031106] | Unresolved |
| cpp-native-baseline | rssBytesAtEnd | 61014016.000000 (60768256.000000--61292544.000000) | 61071360.000000 (60637184.000000--61194240.000000) | 0.999330 [0.997060, 1.001344] | Unresolved |
| cpp-native-baseline | cpuThroughFirstValidHealthMs | 47.535708 (40.969291--52.254250) | 46.452208 (43.817916--52.584541) | 0.976041 [0.938255, 1.062668] | Unresolved |
| cpp-native-baseline | cpuThroughAllPathsReadyMs | 60.933666 (53.530458--64.517583) | 59.390062 (56.562125--64.857125) | 0.977981 [0.926014, 1.078488] | Unresolved |
| cpp-native-baseline | peakRssBytesThroughLoad | 61014016.000000 (60768256.000000--61292544.000000) | 61071360.000000 (60637184.000000--61194240.000000) | 0.999330 [0.997060, 1.001344] | Unresolved |
| cpp-native-baseline | peakRssBytesBeforeShutdown | 61014016.000000 (60768256.000000--61292544.000000) | 61071360.000000 (60637184.000000--61194240.000000) | 0.999330 [0.997060, 1.001344] | Unresolved |
| cpp-typed-slot-interpreter | timeToReadyMs | 46.327312 (42.028791--50.372834) | 44.999021 (41.615167--55.039958) | 0.982348 [0.898341, 1.058201] | Unresolved |
| cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 57.284020 (53.217833--60.676375) | 56.288229 (52.202333--65.029875) | 1.019629 [0.920001, 1.062840] | Unresolved |
| cpp-typed-slot-interpreter | throughputRequestsPerSecond | 15550.624065 (15015.259182--16168.791577) | 15783.049874 (15169.174139--16044.110522) | 1.013005 [0.949048, 1.058325] | Unresolved |
| cpp-typed-slot-interpreter | latencyP95Ms | 2.010104 (1.925416--2.117167) | 1.977416 (1.939500--2.110917) | 0.996945 [0.956005, 1.047898] | Unresolved |
| cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.078745 (0.077983--0.080073) | 0.078955 (0.078266--0.079798) | 1.003381 [0.988949, 1.010315] | Unresolved |
| cpp-typed-slot-interpreter | rssBytesAtEnd | 44933120.000000 (44826624.000000--45105152.000000) | 45187072.000000 (45088768.000000--45285376.000000) | 1.004745 [1.003272, 1.006377] | Regressed |
| cpp-typed-slot-interpreter | cpuThroughFirstValidHealthMs | 39.329812 (38.571583--41.409250) | 39.216125 (38.399250--40.877458) | 0.988387 [0.976111, 1.033775] | Unresolved |
| cpp-typed-slot-interpreter | cpuThroughAllPathsReadyMs | 42.745853 (41.638000--44.736541) | 42.588978 (41.565916--44.097458) | 0.988846 [0.981597, 1.029199] | Unresolved |
| cpp-typed-slot-interpreter | peakRssBytesThroughLoad | 44933120.000000 (44826624.000000--45105152.000000) | 45187072.000000 (45088768.000000--45285376.000000) | 1.004745 [1.003272, 1.006377] | Regressed |
| cpp-typed-slot-interpreter | peakRssBytesBeforeShutdown | 44933120.000000 (44826624.000000--45105152.000000) | 45187072.000000 (45088768.000000--45285376.000000) | 1.004745 [1.003272, 1.006377] | Regressed |
| cpp-tiered-jit | timeToReadyMs | 44.994000 (41.090500--50.823458) | 44.786041 (42.406708--51.127417) | 0.987173 [0.923117, 1.040419] | Unresolved |
| cpp-tiered-jit | timeToAllPathsReadyMs | 56.613500 (54.095625--61.071084) | 54.800103 (52.504292--60.621958) | 0.974952 [0.917641, 0.993029] | Improved |
| cpp-tiered-jit | throughputRequestsPerSecond | 12236.928561 (8769.836680--12887.179190) | 12318.866892 (11820.686009--13495.489193) | 1.010364 [0.950537, 1.141601] | Unresolved |
| cpp-tiered-jit | latencyP95Ms | 2.613271 (2.504584--3.439166) | 2.598979 (2.403208--2.806250) | 0.975738 [0.855917, 1.079146] | Unresolved |
| cpp-tiered-jit | cpuMsPerValidatedResponse | 0.180247 (0.175812--0.252925) | 0.180864 (0.168514--0.184137) | 0.995413 [0.910245, 1.028986] | Unresolved |
| cpp-tiered-jit | rssBytesAtEnd | 68018176.000000 (67633152.000000--68583424.000000) | 67805184.000000 (67502080.000000--68272128.000000) | 0.996380 [0.991014, 1.000862] | Unresolved |
| cpp-tiered-jit | cpuThroughFirstValidHealthMs | 45.072125 (42.729958--47.100041) | 45.201750 (42.776125--48.160166) | 0.997129 [0.978762, 1.013509] | Unresolved |
| cpp-tiered-jit | cpuThroughAllPathsReadyMs | 57.210750 (56.344041--65.070375) | 56.960228 (56.024333--59.595958) | 0.993048 [0.966823, 1.005422] | Unresolved |
| cpp-tiered-jit | peakRssBytesThroughLoad | 67977216.000000 (66895872.000000--68567040.000000) | 67788800.000000 (67469312.000000--68239360.000000) | 0.996378 [0.992528, 1.001349] | Unresolved |
| cpp-tiered-jit | peakRssBytesBeforeShutdown | 68018176.000000 (67633152.000000--68583424.000000) | 67805184.000000 (67502080.000000--68272128.000000) | 0.996139 [0.991017, 1.000983] | Unresolved |
| cpp-trace-jit | timeToReadyMs | 44.761771 (42.628667--52.924167) | 44.887980 (42.661708--50.599000) | 1.009784 [0.965693, 1.120624] | Unresolved |
| cpp-trace-jit | timeToAllPathsReadyMs | 56.288167 (53.374458--62.508833) | 56.650084 (53.733625--61.334875) | 0.982705 [0.949401, 1.073115] | Unresolved |
| cpp-trace-jit | throughputRequestsPerSecond | 15204.382967 (10916.702828--15663.915039) | 15213.884224 (14586.251921--15613.229089) | 1.022069 [0.946632, 1.051665] | Unresolved |
| cpp-trace-jit | latencyP95Ms | 2.041354 (2.003416--2.907375) | 2.065896 (1.993750--2.153167) | 1.014158 [0.966071, 1.033049] | Unresolved |
| cpp-trace-jit | cpuMsPerValidatedResponse | 0.081103 (0.079681--0.110176) | 0.081044 (0.080006--0.082180) | 0.997586 [0.981169, 1.008333] | Unresolved |
| cpp-trace-jit | rssBytesAtEnd | 45154304.000000 (45072384.000000--45367296.000000) | 45309952.000000 (45023232.000000--45596672.000000) | 1.004176 [1.000000, 1.005617] | Unresolved |
| cpp-trace-jit | cpuThroughFirstValidHealthMs | 40.062354 (38.972666--41.970708) | 39.855021 (39.443250--42.031166) | 0.994446 [0.956788, 1.015584] | Unresolved |
| cpp-trace-jit | cpuThroughAllPathsReadyMs | 43.330166 (42.601875--45.766291) | 43.314312 (42.876333--45.550958) | 0.996974 [0.963013, 1.014118] | Unresolved |
| cpp-trace-jit | peakRssBytesThroughLoad | 45154304.000000 (45072384.000000--45367296.000000) | 45309952.000000 (45023232.000000--45596672.000000) | 1.004176 [1.000000, 1.005617] | Unresolved |
| cpp-trace-jit | peakRssBytesBeforeShutdown | 45154304.000000 (45072384.000000--45367296.000000) | 45309952.000000 (45023232.000000--45596672.000000) | 1.004176 [1.000000, 1.005617] | Unresolved |
| cpp-whole-program-aot | timeToReadyMs | 77.054958 (75.893417--84.632500) | 75.274438 (71.163292--81.931709) | 0.978259 [0.927910, 1.041255] | Unresolved |
| cpp-whole-program-aot | timeToAllPathsReadyMs | 86.739812 (85.490084--94.569000) | 84.955542 (80.760167--91.537875) | 0.981264 [0.936805, 1.032122] | Unresolved |
| cpp-whole-program-aot | throughputRequestsPerSecond | 15964.707620 (15851.168183--16249.758793) | 16071.626499 (15536.122456--16448.878850) | 1.004753 [0.992968, 1.014132] | Unresolved |
| cpp-whole-program-aot | latencyP95Ms | 1.939062 (1.899750--1.980583) | 1.945209 (1.909875--2.026083) | 1.005008 [0.987781, 1.019833] | Unresolved |
| cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.078814 (0.077776--0.079573) | 0.078184 (0.076227--0.079294) | 0.993620 [0.987255, 1.002400] | Unresolved |
| cpp-whole-program-aot | rssBytesAtEnd | 86687744.000000 (85770240.000000--86867968.000000) | 86302720.000000 (85950464.000000--87097344.000000) | 0.999999 [0.995446, 1.004346] | Unresolved |
| cpp-whole-program-aot | cpuThroughFirstValidHealthMs | 70.204916 (68.962208--76.013583) | 69.918896 (68.513291--71.770416) | 0.994402 [0.978680, 1.014217] | Unresolved |
| cpp-whole-program-aot | cpuThroughAllPathsReadyMs | 73.193667 (72.002000--79.064958) | 73.044541 (71.434000--74.786916) | 0.994959 [0.979410, 1.013136] | Unresolved |
| cpp-whole-program-aot | peakRssBytesThroughLoad | 86687744.000000 (85770240.000000--86867968.000000) | 86302720.000000 (85950464.000000--87097344.000000) | 0.999999 [0.995446, 1.004346] | Unresolved |
| cpp-whole-program-aot | peakRssBytesBeforeShutdown | 86687744.000000 (85770240.000000--86867968.000000) | 86302720.000000 (85950464.000000--87097344.000000) | 0.999999 [0.995446, 1.004346] | Unresolved |

## Component observations and remaining cost

Five fresh non-scoring AOT captures independently validate 5,000 responses, five normal exits, profile owner identities and unchanged emitted catalog work. These are unpaired diagnostic wall intervals, not causal application speedups.

| Catalog phase | Predecessor median (range), ms | Candidate median (range), ms |
| --- | ---: | ---: |
| native_emission | 14.435875 (13.739250--14.734375) | 14.152500 (13.728500--17.286125) |
| machine_object_generation | 4.518000 (4.288084--4.789292) | 4.685958 (4.424208--4.746291) |
| object_loading_lookup | 5.721875 (5.165083--6.195375) | 5.172333 (4.380959--5.598750) |
| catalog_total | 25.338958 (24.734000--26.792542) | 25.282792 (23.683083--28.472083) |

The component medians suggest only a small combined admission/lookup difference while catalog total is essentially unchanged; the unpaired captures cannot assign that difference causally. Repeated symbol queries are not established as the dominant startup root. The larger remaining normal catalog owner is direct machine-instruction emission. Its instruction-count expansion and cursor/resume scaffolding require CPU attribution before another implementation is chosen; static code counts are not CPU shares.

The initial analysis replay failed because extracted strict-probe code lacked its `re` and `near` globals. Its driver, failure receipt and stderr are retained. A separate corrected replay validates the unchanged finished acquisitions; there was no observer bypass, recapture or discarded application round.

[Design and bounded budget](vj-cpp-catalog-publication-batch-decision-2026-10-03.md). [Raw results, commands and restoration proof](../plan/evidence/cpp-catalog-batch-lookup-2026-10-03/README.md) (unavailable).
