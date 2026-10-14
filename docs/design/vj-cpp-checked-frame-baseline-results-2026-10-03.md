# Canonical checked-frame baseline results

## Status and measured scope

This measured candidate replaces the native product's scalar subset compiler with
a single background owner reading immutable canonical checked functions and emitting
machine code directly into interpreter-compatible continuation frames. Rust/Cargo
are unchanged. The ordinary product command and complete static checking remain.
LLVM IR and general instruction selection are removed from this first native tier;
LLVM MC/object storage remains. Tiered, trace and AOT policies retain their explicit
contracts. The scalar embedding APIs are not claimed to have been removed.

This is the source/product generation `cpp-checked-frame-baseline-2026-10-03`.
It is a measured healthy-path candidate. Review identified a remaining failure-mode
defect: a boolean admission result conflates ring pressure and thread-start failure.
Thread-start failure must become sticky and visible; saturated admissions must
retry on capacity progress or later entry rather than every interpreter instruction.
No such failure occurred in these captures. A correction creates a new source
generation and requires separate qualification; these results must not be assigned
to that changed version.

The broader goal remains active. Complete cross-runtime application differential
parity, valid-artifact startup, complete lifetime CPU/peak memory, CPU-heavy workloads,
and other platforms remain unknown. Passing sampled VJBlog contracts does not qualify
the whole language. OS caches were not purged. CPU/response covers the load interval;
RSS high-water covers startup through load/before shutdown, not the full lifecycle.

## Correctness and evidence admission

- Five fresh, explicitly controlled-environment ReleaseFast product builds pass.
- The full native CMake cohort passes 64 tests; 175 ordinary-source gates pass.
- Fresh early Node comparison: 100 normal processes and 100,000 load responses.
- Fresh old/new controls: 50 alternating pairs, 100 normal processes and 100,000 load responses.
- Extended Node comparison: 200 normal processes, 12 million reads and one million persisted edits.
- Independent extended replay reproduces 300 bootstrap intervals; all 100 paired metric gates and 1,000 individual gates pass.
- Three separate non-scoring owner captures validate 30,000 responses and generated synchronous/asynchronous computation.
- Supplemental observer replay proves helper initialization precedes all 403 measured process creations across 118 reports.

Reads cover 19 populated paths at c16, including expected error responses. Edits
validate every response, exact per-client persisted state before and after graceful
exit, and a public read. Each policy has ten alternating VJ/Node pairs. Early/control
processes have 1,000 load responses; extended reads 120,000 and edits 10,000 per process.
Node v24.14.1 and Express 5.2.1 are pinned. Ordinary cold-source commands use no source
artifact cache, prepared path, optional performance shortcut or scored diagnostics.

## Causal old/new controls

The predecessor admitted scalar-eligible direct synchronous calls; this candidate
also admits synchronous entry points, initializers, closures and indirect callees.
Both retain first-entry synchronous/hot64 asynchronous thresholds. This comparison
measures the whole owner replacement, including changed compilation coverage. It
does not isolate instruction selection or establish equal emitted function work.
Early throughput, p95 and CPU improvements do not establish sustained old/new gains.
The startup interval includes one, so no startup improvement is established.

| Native metric | Before median (range) | After median (range) | Paired after/before [95% interval] | Result |
| --- | ---: | ---: | ---: | --- |
| timeToReadyMs | 45.173625 (41.570833--58.222917) | 48.248854 (44.544375--58.323417) | 1.088432 [0.922369, 1.195311] | Unresolved |
| throughputRequestsPerSecond | 12088.309017 (11656.200370--15193.844973) | 14452.465360 (13813.458580--15338.472069) | 1.208154 [1.146954, 1.236706] | Improved |
| latencyP95Ms | 2.631500 (2.090916--2.773083) | 2.153459 (2.045209--2.435375) | 0.802549 [0.783083, 0.882190] | Improved |
| cpuMsPerValidatedResponse | 0.182911 (0.150494--0.191610) | 0.092496 (0.085648--0.097562) | 0.493007 [0.480368, 0.519080] | Improved |

## Extended Node comparisons

Ratios are medians of matched-pair ratios, not quotients of marginal medians.
Time and CPU use milliseconds; throughput is validated responses/s; memory uses bytes.
All rows include ten pairs. Intervals use 10,000 bootstrap samples and seed 20260927.

| Profile | Policy | Metric | VJ median (range) | Node median (range) | Paired VJ/Node [95% interval] | Gate |
| --- | --- | --- | ---: | ---: | ---: | --- |
| public-read | cpp-native-baseline | timeToReadyMs | 44.694916 (39.230209--50.415167) | 62.650959 (59.324666--68.603291) | 0.730525 [0.655621, 0.746259] | Pass |
| public-read | cpp-native-baseline | timeToAllPathsReadyMs | 52.457875 (46.308792--57.777209) | 72.143125 (68.224958--79.601917) | 0.739232 [0.684637, 0.754568] | Pass |
| public-read | cpp-native-baseline | throughputRequestsPerSecond | 18945.929133 (18434.961039--19142.804492) | 16529.030263 (16215.767725--16675.704551) | 1.147697 [1.142465, 1.153674] | Pass |
| public-read | cpp-native-baseline | latencyP95Ms | 1.697563 (1.680792--1.716542) | 1.703041 (1.692083--1.718459) | 0.996421 [0.992120, 1.002385] | Pass |
| public-read | cpp-native-baseline | cpuMsPerValidatedResponse | 0.068498 (0.067791--0.069915) | 0.062278 (0.061735--0.063039) | 1.100432 [1.095635, 1.104096] | Pass |
| public-read | cpp-native-baseline | rssBytesAtEnd | 61841408.000000 (61751296.000000--62095360.000000) | 114393088.000000 (114016256.000000--126222336.000000) | 0.540650 [0.538758, 0.541595] | Pass |
| public-read | cpp-native-baseline | cpuThroughFirstValidHealthMs | 46.686666 (41.275708--48.053541) | 67.339124 (64.796041--76.122333) | 0.703896 [0.647789, 0.709454] | Pass |
| public-read | cpp-native-baseline | cpuThroughAllPathsReadyMs | 57.260041 (50.978041--59.367625) | 75.020521 (72.329541--85.393000) | 0.773550 [0.721138, 0.780200] | Pass |
| public-read | cpp-native-baseline | peakRssBytesThroughLoad | 61841408.000000 (61751296.000000--62095360.000000) | 114393088.000000 (114016256.000000--126222336.000000) | 0.540650 [0.538758, 0.541595] | Pass |
| public-read | cpp-native-baseline | peakRssBytesBeforeShutdown | 61841408.000000 (61751296.000000--62095360.000000) | 114393088.000000 (114016256.000000--126222336.000000) | 0.540650 [0.538758, 0.541595] | Pass |
| public-read | cpp-typed-slot-interpreter | timeToReadyMs | 45.322146 (44.290625--46.010792) | 61.289647 (58.684500--72.576083) | 0.736481 [0.691607, 0.750477] | Pass |
| public-read | cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 51.765417 (50.927417--55.857792) | 71.003917 (68.233417--82.456250) | 0.729624 [0.689661, 0.736351] | Pass |
| public-read | cpp-typed-slot-interpreter | throughputRequestsPerSecond | 19123.170305 (18796.616466--19295.353004) | 16661.546606 (16586.868853--16725.176619) | 1.147949 [1.142905, 1.154685] | Pass |
| public-read | cpp-typed-slot-interpreter | latencyP95Ms | 1.679563 (1.662750--1.697167) | 1.691396 (1.687833--1.701791) | 0.992708 [0.986897, 0.997193] | Pass |
| public-read | cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.067975 (0.067447--0.068901) | 0.061697 (0.061556--0.062053) | 1.101246 [1.094670, 1.105382] | Pass |
| public-read | cpp-typed-slot-interpreter | rssBytesAtEnd | 45031424.000000 (44941312.000000--45252608.000000) | 114737152.000000 (114507776.000000--126222336.000000) | 0.392301 [0.358041, 0.393403] | Pass |
| public-read | cpp-typed-slot-interpreter | cpuThroughFirstValidHealthMs | 38.501083 (37.998208--42.610958) | 66.427020 (64.581500--68.162250) | 0.580908 [0.573057, 0.589853] | Pass |
| public-read | cpp-typed-slot-interpreter | cpuThroughAllPathsReadyMs | 40.780375 (40.357208--45.860708) | 73.990604 (72.481666--75.732791) | 0.553381 [0.546369, 0.558916] | Pass |
| public-read | cpp-typed-slot-interpreter | peakRssBytesThroughLoad | 45031424.000000 (44941312.000000--45252608.000000) | 114737152.000000 (114507776.000000--126222336.000000) | 0.392301 [0.358041, 0.393403] | Pass |
| public-read | cpp-typed-slot-interpreter | peakRssBytesBeforeShutdown | 45031424.000000 (44941312.000000--45252608.000000) | 114737152.000000 (114507776.000000--126222336.000000) | 0.392301 [0.358041, 0.393403] | Pass |
| public-read | cpp-tiered-jit | timeToReadyMs | 45.585749 (40.963208--50.795708) | 60.381312 (59.183791--68.235667) | 0.745876 [0.685601, 0.757672] | Pass |
| public-read | cpp-tiered-jit | timeToAllPathsReadyMs | 52.902833 (48.547166--60.612875) | 70.086875 (69.055750--78.029500) | 0.751905 [0.702243, 0.760514] | Pass |
| public-read | cpp-tiered-jit | throughputRequestsPerSecond | 21146.357259 (20576.858362--21273.145614) | 16641.733167 (16581.517598--16718.421112) | 1.269081 [1.263620, 1.275290] | Pass |
| public-read | cpp-tiered-jit | latencyP95Ms | 1.511646 (1.504166--1.534250) | 1.693729 (1.686625--1.703375) | 0.894165 [0.889505, 0.897068] | Pass |
| public-read | cpp-tiered-jit | cpuMsPerValidatedResponse | 0.065869 (0.065453--0.067172) | 0.061891 (0.061500--0.062125) | 1.066614 [1.057726, 1.068923] | Pass |
| public-read | cpp-tiered-jit | rssBytesAtEnd | 82812928.000000 (82018304.000000--83312640.000000) | 114540544.000000 (114196480.000000--126173184.000000) | 0.719725 [0.710898, 0.725577] | Pass |
| public-read | cpp-tiered-jit | cpuThroughFirstValidHealthMs | 44.052853 (42.225916--52.547791) | 66.923438 (65.484500--68.355125) | 0.662513 [0.653155, 0.672296] | Pass |
| public-read | cpp-tiered-jit | cpuThroughAllPathsReadyMs | 53.708583 (52.788625--65.346583) | 74.658874 (73.334708--76.269041) | 0.720963 [0.712353, 0.731992] | Pass |
| public-read | cpp-tiered-jit | peakRssBytesThroughLoad | 82812928.000000 (82018304.000000--83312640.000000) | 114540544.000000 (114196480.000000--126173184.000000) | 0.719725 [0.710898, 0.725577] | Pass |
| public-read | cpp-tiered-jit | peakRssBytesBeforeShutdown | 82812928.000000 (82018304.000000--83312640.000000) | 114540544.000000 (114196480.000000--126173184.000000) | 0.719725 [0.710898, 0.725577] | Pass |
| public-read | cpp-trace-jit | timeToReadyMs | 45.757979 (44.150958--84.946584) | 60.394062 (58.531834--67.914084) | 0.762041 [0.746333, 0.773877] | Pass |
| public-read | cpp-trace-jit | timeToAllPathsReadyMs | 52.445583 (50.947458--92.602917) | 70.088042 (68.245167--78.020459) | 0.750108 [0.737632, 0.784388] | Pass |
| public-read | cpp-trace-jit | throughputRequestsPerSecond | 18707.288018 (18372.542690--18874.420522) | 16687.151801 (16637.490496--16753.464252) | 1.120930 [1.117126, 1.125202] | Pass |
| public-read | cpp-trace-jit | latencyP95Ms | 1.712645 (1.702875--1.718875) | 1.690167 (1.662708--1.695458) | 1.014573 [1.011255, 1.016615] | Pass |
| public-read | cpp-trace-jit | cpuMsPerValidatedResponse | 0.069052 (0.068220--0.069565) | 0.061653 (0.061400--0.061885) | 1.121435 [1.116732, 1.123793] | Pass |
| public-read | cpp-trace-jit | rssBytesAtEnd | 45555712.000000 (45219840.000000--45760512.000000) | 114630656.000000 (110018560.000000--126238720.000000) | 0.397556 [0.378844, 0.398654] | Pass |
| public-read | cpp-trace-jit | cpuThroughFirstValidHealthMs | 38.360646 (38.123000--46.427833) | 66.659437 (65.335458--69.762625) | 0.578632 [0.571019, 0.626085] | Pass |
| public-read | cpp-trace-jit | cpuThroughAllPathsReadyMs | 40.836270 (40.588041--49.895666) | 74.280958 (73.222875--78.749708) | 0.551727 [0.547730, 0.591530] | Pass |
| public-read | cpp-trace-jit | peakRssBytesThroughLoad | 45555712.000000 (45219840.000000--45760512.000000) | 114630656.000000 (110018560.000000--126238720.000000) | 0.397556 [0.378844, 0.398654] | Pass |
| public-read | cpp-trace-jit | peakRssBytesBeforeShutdown | 45555712.000000 (45219840.000000--45760512.000000) | 114630656.000000 (110018560.000000--126238720.000000) | 0.397556 [0.378844, 0.398654] | Pass |
| public-read | cpp-whole-program-aot | timeToReadyMs | 71.192042 (68.638958--99.060084) | 61.391083 (60.255084--80.289292) | 1.154262 [1.131778, 1.198717] | Pass |
| public-read | cpp-whole-program-aot | timeToAllPathsReadyMs | 78.020229 (75.320250--109.054417) | 71.158500 (69.878917--90.263709) | 1.091580 [1.073817, 1.135336] | Pass |
| public-read | cpp-whole-program-aot | throughputRequestsPerSecond | 19545.735774 (19390.666356--19613.252004) | 16699.256986 (16652.464178--16784.549960) | 1.169629 [1.166273, 1.171936] | Pass |
| public-read | cpp-whole-program-aot | latencyP95Ms | 1.645001 (1.639208--1.654208) | 1.684792 (1.658959--1.694834) | 0.974825 [0.972785, 0.979854] | Pass |
| public-read | cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.066446 (0.066080--0.066849) | 0.061551 (0.061231--0.061847) | 1.079681 [1.075493, 1.082864] | Pass |
| public-read | cpp-whole-program-aot | rssBytesAtEnd | 85909504.000000 (85032960.000000--86687744.000000) | 114581504.000000 (114081792.000000--114802688.000000) | 0.749946 [0.746965, 0.751914] | Pass |
| public-read | cpp-whole-program-aot | cpuThroughFirstValidHealthMs | 67.476167 (67.056625--78.432083) | 66.325291 (65.456041--70.651208) | 1.020992 [1.005437, 1.034015] | Pass |
| public-read | cpp-whole-program-aot | cpuThroughAllPathsReadyMs | 69.794167 (69.379791--81.297458) | 73.879708 (73.135625--78.359083) | 0.946425 [0.931835, 0.958025] | Pass |
| public-read | cpp-whole-program-aot | peakRssBytesThroughLoad | 85909504.000000 (85032960.000000--86687744.000000) | 114581504.000000 (114081792.000000--114802688.000000) | 0.749946 [0.746965, 0.751914] | Pass |
| public-read | cpp-whole-program-aot | peakRssBytesBeforeShutdown | 85909504.000000 (85032960.000000--86687744.000000) | 114581504.000000 (114081792.000000--114802688.000000) | 0.749946 [0.746965, 0.751914] | Pass |
| category-edit | cpp-native-baseline | timeToReadyMs | 44.438521 (39.061584--60.646250) | 60.572125 (59.073792--66.324208) | 0.734000 [0.670027, 0.745929] | Pass |
| category-edit | cpp-native-baseline | timeToAllPathsReadyMs | 103.220000 (98.091875--124.832167) | 136.743124 (134.441500--142.237125) | 0.753521 [0.728300, 0.761841] | Pass |
| category-edit | cpp-native-baseline | throughputRequestsPerSecond | 3766.840749 (3643.229026--3875.138266) | 3208.126360 (3117.738147--3258.696908) | 1.178052 [1.161185, 1.204150] | Pass |
| category-edit | cpp-native-baseline | latencyP95Ms | 4.924667 (4.683667--5.126375) | 8.669375 (8.495334--8.800291) | 0.570254 [0.562343, 0.584445] | Pass |
| category-edit | cpp-native-baseline | cpuMsPerValidatedResponse | 0.330208 (0.323598--0.343671) | 0.288628 (0.284850--0.292352) | 1.147612 [1.134284, 1.162652] | Pass |
| category-edit | cpp-native-baseline | rssBytesAtEnd | 61038592.000000 (60735488.000000--61505536.000000) | 99549184.000000 (99205120.000000--99909632.000000) | 0.613441 [0.610608, 0.615182] | Pass |
| category-edit | cpp-native-baseline | cpuThroughFirstValidHealthMs | 46.650624 (41.157333--52.094750) | 66.441187 (65.413041--68.684083) | 0.699862 [0.658014, 0.718265] | Pass |
| category-edit | cpp-native-baseline | cpuThroughAllPathsReadyMs | 112.592646 (111.580416--126.021041) | 144.262958 (143.456083--146.957041) | 0.780652 [0.775523, 0.784287] | Pass |
| category-edit | cpp-native-baseline | peakRssBytesThroughLoad | 61038592.000000 (60735488.000000--61505536.000000) | 99549184.000000 (99205120.000000--99909632.000000) | 0.613441 [0.610608, 0.615182] | Pass |
| category-edit | cpp-native-baseline | peakRssBytesBeforeShutdown | 61210624.000000 (60899328.000000--61751296.000000) | 99573760.000000 (99237888.000000--99942400.000000) | 0.614854 [0.612053, 0.617308] | Pass |
| category-edit | cpp-typed-slot-interpreter | timeToReadyMs | 44.699604 (39.054375--60.734750) | 60.408041 (58.818875--65.998291) | 0.722244 [0.669014, 0.762271] | Pass |
| category-edit | cpp-typed-slot-interpreter | timeToAllPathsReadyMs | 102.120688 (96.335125--124.272542) | 136.099875 (134.416208--142.145708) | 0.738430 [0.714602, 0.768708] | Pass |
| category-edit | cpp-typed-slot-interpreter | throughputRequestsPerSecond | 3765.705665 (3562.697894--3795.594459) | 3205.302786 (3094.710840--3233.268479) | 1.177470 [1.161981, 1.187848] | Pass |
| category-edit | cpp-typed-slot-interpreter | latencyP95Ms | 4.850812 (4.813208--4.953000) | 8.670208 (8.495333--8.816708) | 0.561912 [0.549898, 0.572574] | Pass |
| category-edit | cpp-typed-slot-interpreter | cpuMsPerValidatedResponse | 0.335957 (0.332201--0.344052) | 0.290990 (0.286988--0.294260) | 1.155691 [1.142531, 1.165196] | Pass |
| category-edit | cpp-typed-slot-interpreter | rssBytesAtEnd | 44908544.000000 (44744704.000000--45154304.000000) | 99500032.000000 (99041280.000000--99860480.000000) | 0.451263 [0.450641, 0.452565] | Pass |
| category-edit | cpp-typed-slot-interpreter | cpuThroughFirstValidHealthMs | 38.253208 (37.803333--46.820958) | 66.664146 (65.089500--68.639333) | 0.576841 [0.569277, 0.580161] | Pass |
| category-edit | cpp-typed-slot-interpreter | cpuThroughAllPathsReadyMs | 90.290270 (89.699791--102.600583) | 144.560812 (143.024583--146.705666) | 0.624924 [0.622669, 0.630316] | Pass |
| category-edit | cpp-typed-slot-interpreter | peakRssBytesThroughLoad | 44908544.000000 (44744704.000000--45154304.000000) | 99500032.000000 (99041280.000000--99860480.000000) | 0.451263 [0.450641, 0.452565] | Pass |
| category-edit | cpp-typed-slot-interpreter | peakRssBytesBeforeShutdown | 44957696.000000 (44826624.000000--45187072.000000) | 99549184.000000 (99106816.000000--99909632.000000) | 0.451740 [0.451021, 0.452651] | Pass |
| category-edit | cpp-tiered-jit | timeToReadyMs | 45.082417 (39.037291--59.589791) | 60.555437 (59.284500--66.306333) | 0.734096 [0.658474, 0.755331] | Pass |
| category-edit | cpp-tiered-jit | timeToAllPathsReadyMs | 102.914687 (97.164833--123.935916) | 136.157812 (134.491333--141.799208) | 0.751447 [0.721507, 0.763441] | Pass |
| category-edit | cpp-tiered-jit | throughputRequestsPerSecond | 3915.024513 (3664.854213--3980.735893) | 3176.917203 (3134.586324--3245.797993) | 1.228432 [1.193182, 1.248283] | Pass |
| category-edit | cpp-tiered-jit | latencyP95Ms | 4.813541 (4.611750--5.193209) | 8.701354 (8.586042--8.941333) | 0.553745 [0.531399, 0.569476] | Pass |
| category-edit | cpp-tiered-jit | cpuMsPerValidatedResponse | 0.348715 (0.343412--0.357413) | 0.290889 (0.286008--0.297586) | 1.192445 [1.182577, 1.221439] | Pass |
| category-edit | cpp-tiered-jit | rssBytesAtEnd | 95543296.000000 (93437952.000000--96321536.000000) | 99491840.000000 (99155968.000000--99680256.000000) | 0.961024 [0.949679, 0.968440] | Pass |
| category-edit | cpp-tiered-jit | cpuThroughFirstValidHealthMs | 44.018833 (40.489708--54.950375) | 66.727458 (65.391750--68.506666) | 0.660478 [0.639885, 0.671559] | Pass |
| category-edit | cpp-tiered-jit | cpuThroughAllPathsReadyMs | 108.001666 (106.581166--127.817083) | 144.561104 (143.004875--146.334833) | 0.751830 [0.742244, 0.755985] | Pass |
| category-edit | cpp-tiered-jit | peakRssBytesThroughLoad | 95543296.000000 (93437952.000000--96321536.000000) | 99491840.000000 (99155968.000000--99680256.000000) | 0.961024 [0.949679, 0.968440] | Pass |
| category-edit | cpp-tiered-jit | peakRssBytesBeforeShutdown | 95576064.000000 (93437952.000000--96354304.000000) | 99540992.000000 (99188736.000000--99713024.000000) | 0.960245 [0.949055, 0.968781] | Pass |
| category-edit | cpp-trace-jit | timeToReadyMs | 45.361271 (43.400458--63.021875) | 60.697917 (58.185625--67.308625) | 0.756625 [0.740159, 0.774172] | Pass |
| category-edit | cpp-trace-jit | timeToAllPathsReadyMs | 103.377021 (101.237625--128.335791) | 137.290250 (134.018042--146.217417) | 0.761244 [0.748922, 0.772360] | Pass |
| category-edit | cpp-trace-jit | throughputRequestsPerSecond | 3703.807352 (3662.282442--3788.967876) | 3158.542562 (3087.145129--3261.428927) | 1.178369 [1.157345, 1.192560] | Pass |
| category-edit | cpp-trace-jit | latencyP95Ms | 4.880042 (4.821458--5.073750) | 8.809375 (8.489292--8.931375) | 0.561654 [0.553878, 0.569279] | Pass |
| category-edit | cpp-trace-jit | cpuMsPerValidatedResponse | 0.339251 (0.335669--0.341640) | 0.293544 (0.284889--0.298231) | 1.155162 [1.144635, 1.171882] | Pass |
| category-edit | cpp-trace-jit | rssBytesAtEnd | 45228032.000000 (45170688.000000--45481984.000000) | 99688448.000000 (99024896.000000--99876864.000000) | 0.454486 [0.453246, 0.455829] | Pass |
| category-edit | cpp-trace-jit | cpuThroughFirstValidHealthMs | 38.610458 (38.260666--44.826250) | 66.694750 (65.541583--71.722583) | 0.582250 [0.576161, 0.604511] | Pass |
| category-edit | cpp-trace-jit | cpuThroughAllPathsReadyMs | 91.452875 (90.789666--99.855041) | 145.207896 (143.637750--153.410958) | 0.632308 [0.627433, 0.642348] | Pass |
| category-edit | cpp-trace-jit | peakRssBytesThroughLoad | 45228032.000000 (45170688.000000--45481984.000000) | 99688448.000000 (99024896.000000--99876864.000000) | 0.454486 [0.453246, 0.455829] | Pass |
| category-edit | cpp-trace-jit | peakRssBytesBeforeShutdown | 45326336.000000 (45187072.000000--45514752.000000) | 99713024.000000 (99074048.000000--99926016.000000) | 0.454986 [0.453351, 0.456008] | Pass |
| category-edit | cpp-whole-program-aot | timeToReadyMs | 74.455146 (69.727000--76.484333) | 62.684167 (59.834833--73.323791) | 1.157990 [1.093093, 1.224660] | Pass |
| category-edit | cpp-whole-program-aot | timeToAllPathsReadyMs | 131.492354 (126.823459--142.730000) | 139.889542 (135.734042--150.448458) | 0.924867 [0.905881, 0.977371] | Pass |
| category-edit | cpp-whole-program-aot | throughputRequestsPerSecond | 3756.970408 (3476.504026--3836.069716) | 3154.712804 (3083.091751--3199.564006) | 1.182655 [1.167336, 1.221241] | Pass |
| category-edit | cpp-whole-program-aot | latencyP95Ms | 4.932958 (4.799292--5.607625) | 8.732458 (8.571542--8.847458) | 0.564467 [0.555623, 0.589871] | Pass |
| category-edit | cpp-whole-program-aot | cpuMsPerValidatedResponse | 0.331353 (0.325947--0.349000) | 0.291498 (0.289116--0.299482) | 1.133257 [1.125578, 1.139236] | Pass |
| category-edit | cpp-whole-program-aot | rssBytesAtEnd | 85737472.000000 (85082112.000000--86097920.000000) | 99606528.000000 (99155968.000000--99713024.000000) | 0.860054 [0.855709, 0.863472] | Pass |
| category-edit | cpp-whole-program-aot | cpuThroughFirstValidHealthMs | 68.198271 (67.584208--72.488666) | 68.040083 (66.456000--68.642416) | 1.010099 [0.996016, 1.030854] | Pass |
| category-edit | cpp-whole-program-aot | cpuThroughAllPathsReadyMs | 120.839958 (119.191333--128.202083) | 146.573792 (145.232083--148.508625) | 0.825793 [0.816115, 0.833968] | Pass |
| category-edit | cpp-whole-program-aot | peakRssBytesThroughLoad | 85737472.000000 (85082112.000000--86097920.000000) | 99606528.000000 (99155968.000000--99713024.000000) | 0.860054 [0.855709, 0.863472] | Pass |
| category-edit | cpp-whole-program-aot | peakRssBytesBeforeShutdown | 85753856.000000 (85098496.000000--86130688.000000) | 99655680.000000 (99172352.000000--99762176.000000) | 0.859865 [0.855451, 0.863068] | Pass |

## Generated execution and remaining work

Each owner observation publishes 164 entries. The ordinary application actually
executes generated computation in 97 synchronous and 17 asynchronous bodies;
publication counts are not execution counts. Retired scalar calls and compilation
failures are zero. Worker thread CPU is 28.965502--30.164882 ms. These instrumented
costs are not score values or equal-work comparisons to old scalar compilation.

Complete the admission state-machine correction and its resource-failure checks,
then requalify that new generation. Startup is within the fixed source-contract
gate, but its causal improvement is unresolved. Broader cold/warm startup and
CPU-heavy value-representation costs need current evidence before selecting the
next architectural component. Historical generic-IR timings are obsolete for this
path; changing implementation language is not the selected root-cause remedy.

[Preserved evidence and reproduction](../plan/evidence/cpp-checked-frame-baseline-2026-10-03/README.md).
[Mechanism and ownership design](vj-cpp-fast-baseline-owner-redesign-2026-10-03.md).
