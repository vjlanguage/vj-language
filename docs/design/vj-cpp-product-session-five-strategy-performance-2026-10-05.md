# Five C++ strategies: product-session ordinary source and artifacts

## Qualified scope

Twenty cohorts, 200 alternating VJ/Node pairs and 26 million validated responses
completed on macOS ARM64. Each selected C++ ReleaseFast product ran ten pairs for
19 fixed public-read routes (120,000 requests/process) and ten for authenticated
persisted category edits (10,000 requests/process), concurrency 16, rollback-full
SQLite (DELETE journal, synchronous FULL). Each workload was measured separately
with ordinary cold-source compilation and explicit validated checked artifacts.
Node v24.21.0 ran the pinned equivalent application in every cohort. Measured
startup/tier/client traces and prepared application snapshots were disabled.

Cold source means a new process and empty VJ source caches, not cold filesystem
caches. Explicit artifacts still execute application initializers; they do not
qualify automatic artifact selection for `vj run app.vj`. Every artifact is bound
by source path, bytes and producer to the accepted corresponding product archive.

This generation contains the extracted stable product-session runtime owner.
All five products passed 60 ordinary source cases, 25 artifact execution cases
and 2,100 valid API responses before measurement. There is no matched causal
experiment isolating the session extraction cost; old generation scores remain
historical and are not substituted for these measurements.

## Median paired VJ/Node ratios

Costs must be <= 2 and throughput >= 0.5. Passing median confidence intervals do
not erase individual failed pairs. Every failed pair is retained below.

| Strategy | Path | Workload | First health | Throughput | p95 | CPU/response | Peak RSS |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | source | public-read | 0.780 | 1.194 | 0.982 | 1.111 | 0.430 |
| cpp-typed-slot-interpreter | source | public-read | 0.775 | 1.142 | 1.003 | 1.160 | 0.418 |
| cpp-tiered-jit | source | public-read | 0.760 | 1.219 | 0.949 | 1.147 | 0.760 |
| cpp-trace-jit | source | public-read | 0.762 | 1.116 | 1.025 | 1.186 | 0.438 |
| cpp-whole-program-aot | source | public-read | 0.867 | 1.174 | 0.982 | 1.130 | 0.469 |
| cpp-native-baseline | source | category-edit | 0.778 | 1.236 | 0.594 | 1.053 | 0.489 |
| cpp-typed-slot-interpreter | source | category-edit | 0.769 | 1.248 | 0.583 | 1.054 | 0.477 |
| cpp-tiered-jit | source | category-edit | 0.753 | 1.264 | 0.662 | 1.107 | 1.007 |
| cpp-trace-jit | source | category-edit | 0.766 | 1.125 | 0.484 | 1.077 | 0.504 |
| cpp-whole-program-aot | source | category-edit | 0.848 | 1.164 | 0.660 | 1.044 | 0.541 |
| cpp-native-baseline | artifact | public-read | 0.873 | 1.165 | 0.993 | 1.138 | 0.241 |
| cpp-typed-slot-interpreter | artifact | public-read | 0.857 | 1.146 | 1.006 | 1.157 | 0.233 |
| cpp-tiered-jit | artifact | public-read | 0.898 | 1.214 | 0.951 | 1.146 | 0.562 |
| cpp-trace-jit | artifact | public-read | 0.867 | 1.112 | 1.029 | 1.185 | 0.250 |
| cpp-whole-program-aot | artifact | public-read | 0.972 | 1.201 | 0.961 | 1.103 | 0.276 |
| cpp-native-baseline | artifact | category-edit | 0.866 | 1.223 | 0.586 | 1.056 | 0.273 |
| cpp-typed-slot-interpreter | artifact | category-edit | 0.882 | 1.241 | 0.587 | 1.061 | 0.265 |
| cpp-tiered-jit | artifact | category-edit | 0.655 | 1.056 | 0.661 | 1.118 | 0.780 |
| cpp-trace-jit | artifact | category-edit | 0.830 | 1.138 | 0.540 | 1.076 | 0.288 |
| cpp-whole-program-aot | artifact | category-edit | 0.962 | 1.261 | 0.593 | 1.036 | 0.318 |

## Individual threshold failures

| Strategy/workload | Pair | Metric | VJ | Node | VJ/Node |
| --- | ---: | --- | ---: | ---: | ---: |
| typed-category-edit-source | 8 | p95 (ms) | 28.315667 | 11.415750 | 2.480 |
| tiered-category-edit-source | 7 | p95 (ms) | 63.061500 | 11.469167 | 5.498 |
| trace-category-edit-source | 2 | p95 (ms) | 52.831417 | 12.160958 | 4.344 |
| aot-category-edit-source | 6 | p95 (ms) | 63.839833 | 11.854334 | 5.385 |
| tiered-category-edit-artifact | 5 | p95 (ms) | 26.855084 | 11.866500 | 2.263 |
| tiered-category-edit-artifact | 7 | p95 (ms) | 63.913666 | 12.266875 | 5.210 |
| trace-category-edit-artifact | 3 | p95 (ms) | 46.249208 | 15.923166 | 2.905 |
| trace-category-edit-artifact | 8 | p95 (ms) | 63.961625 | 12.654417 | 5.054 |

## Per-path acceptance

| Path | Strategies passing every published metric and individual threshold |
| --- | --- |
| source | cpp-native-baseline |
| artifact | cpp-native-baseline, cpp-typed-slot-interpreter, cpp-whole-program-aot |

There are 8 failed metric-pair entries. Strategies with no individual
threshold failures and passing median confidence gates in both workloads and paths:
cpp-native-baseline

This is a fixed-workload qualification, not a universal strategy ranking. The
build default remains legacy; full product cutover is incomplete. Rust fallback
is not activated. Tail causes require separate diagnostics rather than inference
from timing alone.

## Absolute values and variation

Each entry is median [minimum, maximum] of ten runs. Paired ratio intervals are
deterministic 95% bootstrap intervals, 10,000 resamples, seed 20260927. Absolute
medians divided together need not equal the paired median. No slow samples were
excluded. All ten measured metrics are published for every cohort.

### cpp-native-baseline — source — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 66.367374 [52.208292, 110.374334] | 99.065542 [65.945250, 238.806041] | 0.780 [0.536, 1.123] | Pass | None |
| All paths ready (ms) | 77.117708 [59.080667, 120.002625] | 111.071375 [76.756666, 250.885583] | 0.792 [0.547, 1.117] | Pass | None |
| Throughput (requests/s) | 17892.112805 [13438.345668, 19678.952511] | 15250.497488 [14758.644053, 15583.025423] | 1.194 [1.125, 1.246] | Pass | None |
| p95 (ms) | 1.789709 [1.578041, 2.968750] | 1.791980 [1.750542, 1.846875] | 0.982 [0.917, 1.064] | Pass | None |
| CPU per valid response (ms) | 0.074307 [0.068553, 0.094031] | 0.066079 [0.064895, 0.068729] | 1.111 [1.069, 1.154] | Pass | None |
| End RSS (bytes) | 49250304.000000 [30326784.000000, 49496064.000000] | 110567424.000000 [98140160.000000, 127614976.000000] | 0.430 [0.408, 0.480] | Pass | None |
| CPU through first health (ms) | 55.102103 [49.968791, 76.241291] | 82.678395 [73.775833, 134.801916] | 0.673 [0.620, 0.752] | Pass | None |
| CPU through all paths (ms) | 58.644833 [53.749541, 80.685666] | 91.390874 [83.697000, 145.568666] | 0.645 [0.598, 0.717] | Pass | None |
| Peak RSS through load (bytes) | 49250304.000000 [49233920.000000, 49496064.000000] | 114769920.000000 [105938944.000000, 127614976.000000] | 0.430 [0.427, 0.447] | Pass | None |
| Peak RSS before shutdown (bytes) | 49250304.000000 [49233920.000000, 49496064.000000] | 114769920.000000 [105938944.000000, 127614976.000000] | 0.430 [0.427, 0.447] | Pass | None |

### cpp-typed-slot-interpreter — source — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 54.230083 [50.151917, 83.622125] | 68.555375 [65.949000, 75.219375] | 0.775 [0.747, 0.840] | Pass | None |
| All paths ready (ms) | 62.239062 [57.202542, 91.702417] | 79.273125 [76.762584, 86.999500] | 0.785 [0.741, 0.825] | Pass | None |
| Throughput (requests/s) | 17132.057899 [15706.935546, 18978.237272] | 15026.231146 [14865.113420, 16181.726268] | 1.142 [1.087, 1.153] | Pass | None |
| p95 (ms) | 1.825354 [1.632917, 1.944625] | 1.818334 [1.673750, 1.831083] | 1.003 [0.996, 1.040] | Pass | None |
| CPU per valid response (ms) | 0.078597 [0.070478, 0.081394] | 0.067576 [0.062767, 0.068152] | 1.160 [1.154, 1.185] | Pass | None |
| End RSS (bytes) | 48152576.000000 [48054272.000000, 48218112.000000] | 115195904.000000 [114311168.000000, 127483904.000000] | 0.418 [0.417, 0.420] | Pass | None |
| CPU through first health (ms) | 48.536687 [47.470958, 54.969083] | 74.107062 [71.896375, 76.682458] | 0.658 [0.654, 0.687] | Pass | None |
| CPU through all paths (ms) | 51.464479 [50.129500, 58.199416] | 83.745083 [80.919416, 85.567375] | 0.617 [0.611, 0.649] | Pass | None |
| Peak RSS through load (bytes) | 48152576.000000 [48054272.000000, 48218112.000000] | 115195904.000000 [114311168.000000, 127483904.000000] | 0.418 [0.417, 0.420] | Pass | None |
| Peak RSS before shutdown (bytes) | 48152576.000000 [48054272.000000, 48218112.000000] | 115195904.000000 [114311168.000000, 127483904.000000] | 0.418 [0.417, 0.420] | Pass | None |

### cpp-tiered-jit — source — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 54.288000 [50.035958, 81.688458] | 68.567021 [65.710459, 119.205750] | 0.760 [0.755, 0.788] | Pass | None |
| All paths ready (ms) | 62.066646 [57.492250, 89.131875] | 79.240292 [75.951875, 129.731083] | 0.765 [0.750, 0.790] | Pass | None |
| Throughput (requests/s) | 18229.898703 [17068.629130, 18357.365238] | 14996.841582 [14622.398642, 15052.944971] | 1.219 [1.201, 1.236] | Pass | None |
| p95 (ms) | 1.726250 [1.718541, 1.849209] | 1.822729 [1.804875, 1.855750] | 0.949 [0.940, 0.957] | Pass | None |
| CPU per valid response (ms) | 0.077780 [0.077485, 0.079568] | 0.067812 [0.067603, 0.068954] | 1.147 [1.137, 1.157] | Pass | None |
| End RSS (bytes) | 87121920.000000 [86179840.000000, 87605248.000000] | 114950144.000000 [109314048.000000, 115261440.000000] | 0.760 [0.754, 0.762] | Pass | None |
| CPU through first health (ms) | 52.860270 [51.139166, 72.362583] | 73.328146 [70.693333, 82.895916] | 0.723 [0.700, 0.753] | Pass | None |
| CPU through all paths (ms) | 63.612062 [57.629708, 82.792833] | 82.922687 [81.156375, 92.461416] | 0.778 [0.741, 0.798] | Pass | None |
| Peak RSS through load (bytes) | 87121920.000000 [86179840.000000, 87605248.000000] | 114950144.000000 [109314048.000000, 115261440.000000] | 0.760 [0.754, 0.762] | Pass | None |
| Peak RSS before shutdown (bytes) | 87121920.000000 [86179840.000000, 87605248.000000] | 114950144.000000 [109314048.000000, 115261440.000000] | 0.760 [0.754, 0.762] | Pass | None |

### cpp-trace-jit — source — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 51.983521 [50.786750, 56.124875] | 68.230228 [66.543959, 73.685042] | 0.762 [0.752, 0.809] | Pass | None |
| All paths ready (ms) | 60.205292 [58.322917, 68.530250] | 79.319145 [76.901584, 85.181583] | 0.759 [0.746, 0.805] | Pass | None |
| Throughput (requests/s) | 16712.349692 [15512.863591, 16831.236418] | 15012.897547 [14812.902853, 15128.081747] | 1.116 [1.105, 1.119] | Pass | None |
| p95 (ms) | 1.869125 [1.861959, 1.960583] | 1.822125 [1.806709, 1.842750] | 1.025 [1.022, 1.034] | Pass | None |
| CPU per valid response (ms) | 0.080426 [0.079939, 0.082714] | 0.067710 [0.067264, 0.068515] | 1.186 [1.181, 1.196] | Pass | None |
| End RSS (bytes) | 50446336.000000 [50184192.000000, 50872320.000000] | 114827264.000000 [114278400.000000, 128057344.000000] | 0.438 [0.416, 0.442] | Pass | None |
| CPU through first health (ms) | 48.297833 [47.669791, 51.619791] | 72.812583 [71.676166, 74.034291] | 0.662 [0.654, 0.667] | Pass | None |
| CPU through all paths (ms) | 51.369104 [50.807625, 55.491958] | 82.823688 [79.985791, 83.919750] | 0.618 [0.613, 0.632] | Pass | None |
| Peak RSS through load (bytes) | 50446336.000000 [50184192.000000, 50872320.000000] | 114827264.000000 [114278400.000000, 128057344.000000] | 0.438 [0.416, 0.442] | Pass | None |
| Peak RSS before shutdown (bytes) | 50446336.000000 [50184192.000000, 50872320.000000] | 114827264.000000 [114278400.000000, 128057344.000000] | 0.438 [0.416, 0.442] | Pass | None |

### cpp-whole-program-aot — source — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 59.213417 [56.728792, 62.925417] | 68.244771 [66.132709, 74.432167] | 0.867 [0.843, 0.909] | Pass | None |
| All paths ready (ms) | 66.661230 [63.870792, 73.625083] | 79.032750 [77.143875, 86.171084] | 0.844 [0.818, 0.885] | Pass | None |
| Throughput (requests/s) | 17674.542059 [16712.950805, 17735.913685] | 15046.345157 [14935.139335, 15124.615090] | 1.174 [1.164, 1.178] | Pass | None |
| p95 (ms) | 1.785708 [1.781458, 1.871208] | 1.820187 [1.809459, 1.826708] | 0.982 [0.979, 0.988] | Pass | None |
| CPU per valid response (ms) | 0.076430 [0.076178, 0.077911] | 0.067632 [0.067344, 0.067957] | 1.130 [1.128, 1.137] | Pass | None |
| End RSS (bytes) | 53616640.000000 [53493760.000000, 54460416.000000] | 114900992.000000 [109608960.000000, 115556352.000000] | 0.469 [0.466, 0.471] | Pass | None |
| CPU through first health (ms) | 54.639541 [53.984875, 58.382916] | 72.277229 [71.763708, 76.739875] | 0.758 [0.746, 0.759] | Pass | None |
| CPU through all paths (ms) | 57.393291 [56.557000, 61.506250] | 81.762583 [80.711166, 87.633125] | 0.702 [0.695, 0.708] | Pass | None |
| Peak RSS through load (bytes) | 53616640.000000 [53493760.000000, 54460416.000000] | 114900992.000000 [109608960.000000, 115556352.000000] | 0.469 [0.466, 0.471] | Pass | None |
| Peak RSS before shutdown (bytes) | 53616640.000000 [53493760.000000, 54460416.000000] | 114900992.000000 [109608960.000000, 115556352.000000] | 0.469 [0.466, 0.471] | Pass | None |

### cpp-native-baseline — source — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 52.130250 [50.038334, 57.548375] | 67.454291 [65.390916, 73.866833] | 0.778 [0.752, 0.798] | Pass | None |
| All paths ready (ms) | 113.597354 [111.335584, 123.592917] | 147.687146 [145.253541, 154.589625] | 0.771 [0.765, 0.794] | Pass | None |
| Throughput (requests/s) | 3293.498932 [2914.343333, 3335.449352] | 2665.814762 [2549.142502, 2686.766125] | 1.236 [1.214, 1.245] | Pass | None |
| p95 (ms) | 6.080271 [5.950708, 7.445292] | 10.248812 [10.070667, 10.886500] | 0.594 [0.587, 0.608] | Pass | None |
| CPU per valid response (ms) | 0.368492 [0.364860, 0.403287] | 0.351167 [0.348913, 0.358085] | 1.053 [1.041, 1.066] | Pass | None |
| End RSS (bytes) | 48750592.000000 [48578560.000000, 48857088.000000] | 99811328.000000 [99450880.000000, 100220928.000000] | 0.489 [0.487, 0.490] | Pass | None |
| CPU through first health (ms) | 48.837771 [48.446166, 54.550625] | 73.357187 [72.223541, 76.904750] | 0.671 [0.661, 0.675] | Pass | None |
| CPU through all paths (ms) | 104.705208 [103.720458, 112.243250] | 155.974270 [154.015291, 159.934083] | 0.671 [0.668, 0.680] | Pass | None |
| Peak RSS through load (bytes) | 48750592.000000 [48578560.000000, 48857088.000000] | 99811328.000000 [99450880.000000, 100220928.000000] | 0.489 [0.487, 0.490] | Pass | None |
| Peak RSS before shutdown (bytes) | 48807936.000000 [48594944.000000, 48922624.000000] | 99835904.000000 [99483648.000000, 100253696.000000] | 0.489 [0.488, 0.490] | Pass | None |

### cpp-typed-slot-interpreter — source — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 53.905979 [50.037542, 58.277875] | 67.867709 [65.933084, 86.853875] | 0.769 [0.753, 0.826] | Pass | None |
| All paths ready (ms) | 117.348041 [111.262792, 153.117250] | 147.180396 [145.798709, 170.409459] | 0.770 [0.743, 0.817] | Pass | None |
| Throughput (requests/s) | 3279.537090 [1535.934415, 3341.539086] | 2629.924000 [1219.561318, 2720.160466] | 1.248 [1.126, 1.522] | Pass | None |
| p95 (ms) | 6.073750 [5.889792, 28.315667] | 10.465167 [10.014250, 64.062333] | 0.583 [0.345, 0.613] | Pass | 8 |
| CPU per valid response (ms) | 0.373313 [0.368210, 0.400754] | 0.353203 [0.344367, 0.381568] | 1.054 [1.043, 1.087] | Pass | None |
| End RSS (bytes) | 47702016.000000 [47464448.000000, 47824896.000000] | 99827712.000000 [99205120.000000, 100433920.000000] | 0.477 [0.476, 0.478] | Pass | None |
| CPU through first health (ms) | 49.622270 [47.440833, 53.733750] | 74.298375 [71.686458, 78.893916] | 0.667 [0.642, 0.686] | Pass | None |
| CPU through all paths (ms) | 106.380083 [102.618250, 111.784208] | 156.716750 [153.507125, 164.772416] | 0.669 [0.658, 0.683] | Pass | None |
| Peak RSS through load (bytes) | 47702016.000000 [47464448.000000, 47824896.000000] | 99827712.000000 [99205120.000000, 100433920.000000] | 0.477 [0.476, 0.478] | Pass | None |
| Peak RSS before shutdown (bytes) | 47759360.000000 [47513600.000000, 47906816.000000] | 99852288.000000 [99221504.000000, 100450304.000000] | 0.478 [0.477, 0.479] | Pass | None |

### cpp-tiered-jit — source — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 55.521709 [51.974416, 57.831333] | 71.807646 [66.048959, 98.485125] | 0.753 [0.697, 0.816] | Pass | None |
| All paths ready (ms) | 118.919230 [114.206375, 122.410958] | 153.822105 [147.843500, 182.045625] | 0.766 [0.736, 0.796] | Pass | None |
| Throughput (requests/s) | 2076.537743 [1375.328177, 3397.622726] | 1680.656517 [1062.128188, 2646.221052] | 1.264 [1.152, 1.565] | Pass | None |
| p95 (ms) | 8.796499 [5.960042, 63.907584] | 11.949250 [10.401166, 112.187500] | 0.662 [0.369, 1.228] | Pass | 7 |
| CPU per valid response (ms) | 0.411486 [0.386044, 0.442728] | 0.365703 [0.353974, 0.387313] | 1.107 [1.083, 1.138] | Pass | None |
| End RSS (bytes) | 100524032.000000 [99057664.000000, 100810752.000000] | 99737600.000000 [99500032.000000, 100614144.000000] | 1.007 [0.999, 1.011] | Pass | None |
| CPU through first health (ms) | 54.632333 [51.529333, 58.956541] | 76.710854 [73.123458, 84.725083] | 0.716 [0.700, 0.758] | Pass | None |
| CPU through all paths (ms) | 125.948291 [123.349166, 133.835291] | 161.072520 [154.832208, 169.621916] | 0.793 [0.767, 0.801] | Pass | None |
| Peak RSS through load (bytes) | 100524032.000000 [99057664.000000, 100810752.000000] | 99737600.000000 [99500032.000000, 100614144.000000] | 1.007 [0.999, 1.011] | Pass | None |
| Peak RSS before shutdown (bytes) | 100540416.000000 [99074048.000000, 100859904.000000] | 99753984.000000 [99532800.000000, 100614144.000000] | 1.007 [0.999, 1.012] | Pass | None |

### cpp-trace-jit — source — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 56.400833 [51.821750, 57.769125] | 73.066209 [68.355334, 90.321125] | 0.766 [0.670, 0.788] | Pass | None |
| All paths ready (ms) | 118.259875 [113.127625, 121.236917] | 155.670958 [149.861292, 172.079375] | 0.744 [0.698, 0.783] | Pass | None |
| Throughput (requests/s) | 1867.872027 [1428.094369, 2306.213914] | 1603.825788 [1024.324213, 2545.696769] | 1.125 [0.899, 1.552] | Pass | None |
| p95 (ms) | 7.824188 [7.108250, 63.934667] | 35.779646 [10.674958, 63.614041] | 0.484 [0.130, 1.015] | Pass | 2 |
| CPU per valid response (ms) | 0.398295 [0.389767, 0.405764] | 0.368570 [0.360205, 0.389348] | 1.077 [1.047, 1.097] | Pass | None |
| End RSS (bytes) | 50339840.000000 [50184192.000000, 50479104.000000] | 99909632.000000 [96960512.000000, 100483072.000000] | 0.504 [0.502, 0.507] | Pass | None |
| CPU through first health (ms) | 49.765249 [48.536750, 54.140375] | 77.786103 [73.652875, 83.582375] | 0.648 [0.627, 0.665] | Pass | None |
| CPU through all paths (ms) | 105.540875 [103.586125, 109.955708] | 162.408271 [158.669375, 176.886625] | 0.656 [0.630, 0.669] | Pass | None |
| Peak RSS through load (bytes) | 50339840.000000 [50184192.000000, 50479104.000000] | 99909632.000000 [96960512.000000, 100483072.000000] | 0.504 [0.502, 0.507] | Pass | None |
| Peak RSS before shutdown (bytes) | 50397184.000000 [50184192.000000, 50577408.000000] | 99942400.000000 [96976896.000000, 100515840.000000] | 0.505 [0.503, 0.508] | Pass | None |

### cpp-whole-program-aot — source — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 63.898083 [57.453625, 120.418667] | 72.374479 [65.800750, 110.558792] | 0.848 [0.730, 0.992] | Pass | None |
| All paths ready (ms) | 127.288041 [117.879792, 183.166083] | 154.939541 [145.010375, 190.725083] | 0.798 [0.736, 0.880] | Pass | None |
| Throughput (requests/s) | 1916.290425 [1298.849739, 3264.574680] | 1553.725879 [1108.127872, 2609.785606] | 1.164 [0.961, 1.466] | Pass | None |
| p95 (ms) | 7.968958 [6.060791, 63.839833] | 13.109105 [10.443083, 56.997875] | 0.660 [0.529, 1.033] | Pass | 6 |
| CPU per valid response (ms) | 0.385346 [0.365958, 0.409762] | 0.367970 [0.359857, 0.382116] | 1.044 [1.017, 1.064] | Pass | None |
| End RSS (bytes) | 53968896.000000 [53739520.000000, 55574528.000000] | 99737600.000000 [99024896.000000, 100171776.000000] | 0.541 [0.540, 0.543] | Pass | None |
| CPU through first health (ms) | 56.173583 [55.032083, 87.786958] | 76.604479 [74.215208, 83.260875] | 0.743 [0.711, 0.840] | Pass | None |
| CPU through all paths (ms) | 112.637729 [109.134041, 143.618875] | 159.645604 [156.570000, 169.306791] | 0.709 [0.681, 0.758] | Pass | None |
| Peak RSS through load (bytes) | 53968896.000000 [53739520.000000, 55574528.000000] | 99737600.000000 [99024896.000000, 100171776.000000] | 0.541 [0.540, 0.543] | Pass | None |
| Peak RSS before shutdown (bytes) | 53985280.000000 [53755904.000000, 55607296.000000] | 99762176.000000 [99024896.000000, 100204544.000000] | 0.541 [0.540, 0.543] | Pass | None |

### cpp-native-baseline — artifact — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 61.682375 [57.620833, 71.904084] | 67.498458 [65.090792, 126.410167] | 0.873 [0.784, 0.909] | Pass | None |
| All paths ready (ms) | 69.726708 [65.054375, 80.764667] | 78.874541 [76.452500, 137.554417] | 0.848 [0.783, 0.884] | Pass | None |
| Throughput (requests/s) | 17610.648044 [16626.392503, 17672.703085] | 15065.363980 [14917.595204, 15182.071707] | 1.165 [1.153, 1.171] | Pass | None |
| p95 (ms) | 1.803209 [1.796833, 1.911334] | 1.819813 [1.809750, 1.834125] | 0.993 [0.989, 1.013] | Pass | None |
| CPU per valid response (ms) | 0.076689 [0.076493, 0.078724] | 0.067673 [0.067114, 0.068028] | 1.138 [1.132, 1.144] | Pass | None |
| End RSS (bytes) | 27713536.000000 [27623424.000000, 27901952.000000] | 115081216.000000 [114360320.000000, 127680512.000000] | 0.241 [0.240, 0.243] | Pass | None |
| CPU through first health (ms) | 56.557354 [55.984416, 59.037333] | 73.781208 [71.814416, 82.931541] | 0.766 [0.755, 0.780] | Pass | None |
| CPU through all paths (ms) | 60.487104 [59.635666, 63.093916] | 83.725208 [81.258708, 93.335041] | 0.724 [0.716, 0.737] | Pass | None |
| Peak RSS through load (bytes) | 27713536.000000 [27623424.000000, 27901952.000000] | 115081216.000000 [114376704.000000, 127680512.000000] | 0.241 [0.240, 0.243] | Pass | None |
| Peak RSS before shutdown (bytes) | 27713536.000000 [27623424.000000, 27901952.000000] | 115081216.000000 [114376704.000000, 127680512.000000] | 0.241 [0.240, 0.243] | Pass | None |

### cpp-typed-slot-interpreter — artifact — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 60.974021 [57.940667, 73.252250] | 68.884563 [66.387042, 99.749083] | 0.857 [0.825, 0.906] | Pass | None |
| All paths ready (ms) | 69.069000 [65.808583, 81.519666] | 80.382125 [76.617000, 110.922000] | 0.850 [0.819, 0.892] | Pass | None |
| Throughput (requests/s) | 17277.550501 [15871.661481, 18940.144625] | 15081.412740 [15006.714253, 16151.990048] | 1.146 [1.100, 1.156] | Pass | None |
| p95 (ms) | 1.833604 [1.647792, 1.918542] | 1.821646 [1.683625, 1.833625] | 1.006 [0.995, 1.029] | Pass | None |
| CPU per valid response (ms) | 0.078230 [0.070626, 0.081269] | 0.067567 [0.062999, 0.067883] | 1.157 [1.139, 1.178] | Pass | None |
| End RSS (bytes) | 26755072.000000 [26722304.000000, 27000832.000000] | 114753536.000000 [114540544.000000, 127844352.000000] | 0.233 [0.232, 0.234] | Pass | None |
| CPU through first health (ms) | 55.350938 [54.603166, 59.550250] | 73.640270 [72.035708, 78.675750] | 0.752 [0.738, 0.765] | Pass | None |
| CPU through all paths (ms) | 58.505499 [57.901083, 62.733333] | 83.632333 [81.147041, 88.938958] | 0.709 [0.695, 0.718] | Pass | None |
| Peak RSS through load (bytes) | 26755072.000000 [26722304.000000, 27000832.000000] | 114753536.000000 [114540544.000000, 127844352.000000] | 0.233 [0.232, 0.234] | Pass | None |
| Peak RSS before shutdown (bytes) | 26755072.000000 [26722304.000000, 27000832.000000] | 114753536.000000 [114540544.000000, 127844352.000000] | 0.233 [0.232, 0.234] | Pass | None |

### cpp-tiered-jit — artifact — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 59.243375 [57.946458, 68.710416] | 67.972333 [64.924958, 70.708125] | 0.898 [0.858, 0.936] | Pass | None |
| All paths ready (ms) | 67.631750 [66.138916, 80.472541] | 78.833084 [75.318625, 81.508375] | 0.885 [0.840, 0.914] | Pass | None |
| Throughput (requests/s) | 18282.594139 [18000.241879, 18454.749008] | 15038.465764 [14761.927022, 15104.779180] | 1.214 [1.211, 1.222] | Pass | None |
| p95 (ms) | 1.736437 [1.720917, 1.758458] | 1.828479 [1.818542, 1.853125] | 0.951 [0.947, 0.952] | Pass | None |
| CPU per valid response (ms) | 0.077621 [0.076851, 0.078437] | 0.067769 [0.067478, 0.068827] | 1.146 [1.139, 1.149] | Pass | None |
| End RSS (bytes) | 64536576.000000 [63782912.000000, 65159168.000000] | 114614272.000000 [114376704.000000, 115048448.000000] | 0.562 [0.561, 0.566] | Pass | None |
| CPU through first health (ms) | 60.287416 [59.055208, 63.723083] | 72.982124 [72.526958, 75.468875] | 0.825 [0.814, 0.857] | Pass | None |
| CPU through all paths (ms) | 71.952708 [70.210958, 76.634083] | 82.195020 [81.100708, 85.049583] | 0.877 [0.862, 0.908] | Pass | None |
| Peak RSS through load (bytes) | 64536576.000000 [63782912.000000, 65159168.000000] | 114614272.000000 [114376704.000000, 115048448.000000] | 0.562 [0.561, 0.566] | Pass | None |
| Peak RSS before shutdown (bytes) | 64536576.000000 [63782912.000000, 65159168.000000] | 114614272.000000 [114376704.000000, 115048448.000000] | 0.562 [0.561, 0.566] | Pass | None |

### cpp-trace-jit — artifact — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 62.625584 [57.578250, 71.633750] | 67.953459 [67.602292, 98.754292] | 0.867 [0.849, 0.937] | Pass | None |
| All paths ready (ms) | 71.193687 [65.075792, 79.324291] | 78.889229 [77.735958, 108.558833] | 0.863 [0.836, 0.914] | Pass | None |
| Throughput (requests/s) | 16769.835508 [15487.509783, 17515.080546] | 15008.010188 [14748.022206, 15990.041402] | 1.112 [1.067, 1.127] | Pass | None |
| p95 (ms) | 1.881813 [1.790250, 1.979125] | 1.832229 [1.697708, 1.849167] | 1.029 [1.023, 1.065] | Pass | None |
| CPU per valid response (ms) | 0.080482 [0.075090, 0.083116] | 0.067884 [0.063532, 0.068443] | 1.185 [1.178, 1.203] | Pass | None |
| End RSS (bytes) | 28696576.000000 [28590080.000000, 29229056.000000] | 114933760.000000 [114606080.000000, 115654656.000000] | 0.250 [0.249, 0.252] | Pass | None |
| CPU through first health (ms) | 56.224750 [55.325458, 59.042000] | 73.318083 [71.630958, 78.715708] | 0.766 [0.756, 0.775] | Pass | None |
| CPU through all paths (ms) | 59.476124 [58.223000, 62.120458] | 82.471770 [80.836791, 87.338166] | 0.722 [0.714, 0.727] | Pass | None |
| Peak RSS through load (bytes) | 28696576.000000 [28590080.000000, 29229056.000000] | 114933760.000000 [114606080.000000, 115654656.000000] | 0.250 [0.249, 0.252] | Pass | None |
| Peak RSS before shutdown (bytes) | 28696576.000000 [28590080.000000, 29229056.000000] | 114933760.000000 [114606080.000000, 115654656.000000] | 0.250 [0.249, 0.252] | Pass | None |

### cpp-whole-program-aot — artifact — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 71.885458 [65.090000, 78.748792] | 73.077729 [67.366666, 106.178625] | 0.972 [0.733, 1.059] | Pass | None |
| All paths ready (ms) | 79.540000 [72.833375, 86.315000] | 84.084083 [78.620625, 117.594083] | 0.936 [0.732, 1.016] | Pass | None |
| Throughput (requests/s) | 19209.229973 [16237.510852, 19524.267761] | 15985.468958 [14844.895277, 16248.576592] | 1.201 [1.132, 1.210] | Pass | None |
| p95 (ms) | 1.633042 [1.604041, 1.905750] | 1.697854 [1.670417, 1.849542] | 0.961 [0.954, 1.003] | Pass | None |
| CPU per valid response (ms) | 0.069872 [0.068821, 0.079230] | 0.063527 [0.062596, 0.068485] | 1.103 [1.093, 1.138] | Pass | None |
| End RSS (bytes) | 31670272.000000 [31588352.000000, 32112640.000000] | 115032064.000000 [114589696.000000, 121929728.000000] | 0.276 [0.275, 0.276] | Pass | None |
| CPU through first health (ms) | 64.116958 [62.474333, 67.205166] | 76.463687 [73.328291, 80.739375] | 0.848 [0.809, 0.881] | Pass | None |
| CPU through all paths (ms) | 66.782375 [65.387458, 69.880791] | 85.785645 [82.935916, 89.570625] | 0.781 [0.757, 0.813] | Pass | None |
| Peak RSS through load (bytes) | 31670272.000000 [31588352.000000, 32112640.000000] | 115032064.000000 [114589696.000000, 121929728.000000] | 0.276 [0.275, 0.276] | Pass | None |
| Peak RSS before shutdown (bytes) | 31670272.000000 [31588352.000000, 32112640.000000] | 115032064.000000 [114589696.000000, 121929728.000000] | 0.276 [0.275, 0.276] | Pass | None |

### cpp-native-baseline — artifact — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 60.013250 [57.178333, 62.902084] | 68.645146 [65.995167, 75.183375] | 0.866 [0.841, 0.890] | Pass | None |
| All paths ready (ms) | 122.941063 [118.995959, 131.578083] | 148.747792 [146.829042, 155.581583] | 0.814 [0.808, 0.838] | Pass | None |
| Throughput (requests/s) | 3242.339692 [3218.015912, 3320.053121] | 2664.600923 [2598.253300, 2687.891452] | 1.223 [1.212, 1.239] | Pass | None |
| p95 (ms) | 6.031188 [5.898917, 6.232375] | 10.295271 [10.142541, 10.622125] | 0.586 [0.577, 0.592] | Pass | None |
| CPU per valid response (ms) | 0.372278 [0.367023, 0.374819] | 0.351072 [0.348907, 0.357431] | 1.056 [1.047, 1.064] | Pass | None |
| End RSS (bytes) | 27271168.000000 [27115520.000000, 27525120.000000] | 99753984.000000 [99450880.000000, 99958784.000000] | 0.273 [0.272, 0.275] | Pass | None |
| CPU through first health (ms) | 56.349083 [55.929833, 60.754541] | 73.519188 [72.345000, 77.894833] | 0.770 [0.750, 0.780] | Pass | None |
| CPU through all paths (ms) | 112.806978 [112.320041, 120.756125] | 157.058333 [155.186166, 160.109083] | 0.722 [0.713, 0.731] | Pass | None |
| Peak RSS through load (bytes) | 27271168.000000 [27115520.000000, 27525120.000000] | 99753984.000000 [99450880.000000, 99958784.000000] | 0.273 [0.272, 0.275] | Pass | None |
| Peak RSS before shutdown (bytes) | 27353088.000000 [27197440.000000, 27623424.000000] | 99762176.000000 [99483648.000000, 99975168.000000] | 0.274 [0.273, 0.276] | Pass | None |

### cpp-typed-slot-interpreter — artifact — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 60.254375 [56.877000, 66.486208] | 68.071021 [64.175833, 73.551375] | 0.882 [0.859, 0.950] | Pass | None |
| All paths ready (ms) | 123.058604 [118.200208, 135.635416] | 148.669437 [143.985375, 167.379500] | 0.828 [0.810, 0.872] | Pass | None |
| Throughput (requests/s) | 3127.827341 [1883.092561, 3349.746205] | 2639.087356 [1484.625120, 2700.956905] | 1.241 [1.059, 1.257] | Pass | None |
| p95 (ms) | 6.252125 [5.885959, 32.059334] | 10.489667 [10.047000, 56.388500] | 0.587 [0.567, 0.607] | Pass | None |
| CPU per valid response (ms) | 0.380332 [0.367331, 0.395146] | 0.354951 [0.345070, 0.378127] | 1.061 [1.048, 1.087] | Pass | None |
| End RSS (bytes) | 26492928.000000 [26214400.000000, 26673152.000000] | 99966976.000000 [99205120.000000, 100286464.000000] | 0.265 [0.263, 0.266] | Pass | None |
| CPU through first health (ms) | 56.137354 [54.617000, 58.616958] | 73.374499 [71.961625, 79.542416] | 0.754 [0.748, 0.767] | Pass | None |
| CPU through all paths (ms) | 112.524604 [110.113666, 117.604958] | 157.078792 [154.346333, 174.707208] | 0.715 [0.709, 0.727] | Pass | None |
| Peak RSS through load (bytes) | 26492928.000000 [26214400.000000, 26673152.000000] | 99966976.000000 [99205120.000000, 100286464.000000] | 0.265 [0.263, 0.266] | Pass | None |
| Peak RSS before shutdown (bytes) | 26599424.000000 [26312704.000000, 26755072.000000] | 99991552.000000 [99237888.000000, 100302848.000000] | 0.266 [0.264, 0.267] | Pass | None |

### cpp-tiered-jit — artifact — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 62.623396 [58.192083, 64.720667] | 95.822687 [67.961541, 311.290209] | 0.655 [0.491, 0.856] | Pass | None |
| All paths ready (ms) | 126.621916 [120.401750, 141.927750] | 184.213541 [148.633625, 392.822334] | 0.686 [0.564, 0.811] | Pass | None |
| Throughput (requests/s) | 2033.411014 [1443.315784, 2762.664214] | 1588.227469 [1274.707753, 2640.302425] | 1.056 [0.927, 1.504] | Pass | None |
| p95 (ms) | 10.137479 [6.581209, 63.961500] | 24.429583 [10.305375, 57.059541] | 0.661 [0.218, 1.609] | Pass | 5, 7 |
| CPU per valid response (ms) | 0.418150 [0.403199, 0.431732] | 0.376789 [0.355593, 0.388005] | 1.118 [1.083, 1.139] | Pass | None |
| End RSS (bytes) | 77799424.000000 [76759040.000000, 78299136.000000] | 99909632.000000 [98009088.000000, 100286464.000000] | 0.780 [0.775, 0.783] | Pass | None |
| CPU through first health (ms) | 60.832354 [57.760958, 64.217708] | 77.535104 [74.136166, 90.852458] | 0.787 [0.705, 0.813] | Pass | None |
| CPU through all paths (ms) | 134.015917 [131.333166, 162.413250] | 163.730312 [158.150750, 177.068833] | 0.812 [0.771, 0.845] | Pass | None |
| Peak RSS through load (bytes) | 77799424.000000 [76759040.000000, 78299136.000000] | 99909632.000000 [98009088.000000, 100286464.000000] | 0.780 [0.775, 0.783] | Pass | None |
| Peak RSS before shutdown (bytes) | 77815808.000000 [76808192.000000, 78315520.000000] | 99926016.000000 [98025472.000000, 100302848.000000] | 0.780 [0.775, 0.783] | Pass | None |

### cpp-trace-jit — artifact — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 63.392708 [57.845541, 64.271625] | 72.249249 [67.872417, 90.322917] | 0.830 [0.773, 0.921] | Pass | None |
| All paths ready (ms) | 126.451125 [119.263500, 128.999291] | 155.053791 [149.088416, 219.867375] | 0.798 [0.773, 0.840] | Pass | None |
| Throughput (requests/s) | 1878.216137 [1430.645328, 2185.742404] | 1536.569584 [1386.682387, 2003.821873] | 1.138 [1.011, 1.270] | Pass | None |
| p95 (ms) | 8.240521 [6.786792, 63.961625] | 16.382229 [11.351167, 56.572875] | 0.540 [0.305, 1.776] | Pass | 3, 8 |
| CPU per valid response (ms) | 0.398835 [0.384655, 0.403935] | 0.370823 [0.360226, 0.374889] | 1.076 [1.063, 1.080] | Pass | None |
| End RSS (bytes) | 28704768.000000 [28508160.000000, 28852224.000000] | 99704832.000000 [92667904.000000, 100253696.000000] | 0.288 [0.287, 0.292] | Pass | None |
| CPU through first health (ms) | 56.221374 [55.674541, 57.213791] | 78.230396 [73.512291, 87.874291] | 0.721 [0.694, 0.738] | Pass | None |
| CPU through all paths (ms) | 112.772916 [110.878208, 114.233708] | 162.578624 [156.236375, 204.678208] | 0.693 [0.678, 0.706] | Pass | None |
| Peak RSS through load (bytes) | 28704768.000000 [28508160.000000, 28852224.000000] | 99704832.000000 [92667904.000000, 100253696.000000] | 0.288 [0.287, 0.292] | Pass | None |
| Peak RSS before shutdown (bytes) | 28721152.000000 [28540928.000000, 28934144.000000] | 99737600.000000 [92733440.000000, 100270080.000000] | 0.288 [0.287, 0.292] | Pass | None |

### cpp-whole-program-aot — artifact — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 67.534437 [64.166083, 72.320375] | 69.864729 [65.518833, 73.955708] | 0.962 [0.951, 0.979] | Pass | None |
| All paths ready (ms) | 130.473333 [125.566750, 134.765292] | 150.652583 [146.600083, 187.853833] | 0.855 [0.836, 0.871] | Pass | None |
| Throughput (requests/s) | 3278.520966 [1692.927368, 3329.735415] | 2599.710250 [873.730239, 2700.600827] | 1.261 [1.221, 1.325] | Pass | None |
| p95 (ms) | 6.062791 [5.943833, 61.629750] | 10.416729 [10.126042, 63.393000] | 0.593 [0.569, 0.622] | Pass | None |
| CPU per valid response (ms) | 0.367317 [0.364119, 0.387392] | 0.355757 [0.346099, 0.386339] | 1.036 [1.021, 1.059] | Pass | None |
| End RSS (bytes) | 31768576.000000 [31473664.000000, 31916032.000000] | 99729408.000000 [97599488.000000, 100040704.000000] | 0.318 [0.316, 0.322] | Pass | None |
| CPU through first health (ms) | 62.497937 [61.814291, 64.381416] | 74.636583 [71.530458, 81.421500] | 0.842 [0.805, 0.859] | Pass | None |
| CPU through all paths (ms) | 118.278145 [117.050375, 121.273791] | 157.725666 [155.641708, 166.880416] | 0.751 [0.726, 0.759] | Pass | None |
| Peak RSS through load (bytes) | 31768576.000000 [31473664.000000, 31916032.000000] | 99729408.000000 [97599488.000000, 100040704.000000] | 0.318 [0.316, 0.322] | Pass | None |
| Peak RSS before shutdown (bytes) | 31858688.000000 [31490048.000000, 31981568.000000] | 99745792.000000 [97615872.000000, 100089856.000000] | 0.319 [0.316, 0.323] | Pass | None |

## Evidence and limits

Evidence: `docs/plan/evidence/cpp-session-node-comparison-2026-10-05/`.
The replay authenticates actual invocations, identities, response/storage/exit
contracts, raw CPU and peak-memory snapshots, seeded summaries and final retained
write databases. Runtime input files are authenticated around every cohort.
The original producer rejected artifact pairs with its source-only lane rule.
That rejection and its empty Unknown summaries remain intact in the raw reports.
The versioned replay authenticates this exact failure, admits only exact verified
artifact invocations and reconstructs all artifact summaries from the retained
ten complete pairs. Source summaries are independently replayed against the
original producer summaries. No measured row or request was changed or excluded.

P95/end RSS and per-round persistence are authenticated producer measurements;
raw latency samples are not retained for independent percentile reconstruction.
The final database for each write cohort is independently read after acquisition.

The separately pinned fixture migrator is outside measured startup; its build
version is unknown. Full application differential parity, other profiles/platforms,
automatic source-path artifact selection, REPL/debug/default cutover remain unqualified.
Artifact startup results qualify only the explicit ordinary checked-artifact command.

Replay command:

```sh
zig-out/tools/node-fixed-comparator-v24.21.0/bin/node docs/plan/evidence/cpp-session-node-comparison-2026-10-05/qualify-artifact-contract-v2.mjs
```

Fresh acquisition must use a new sibling evidence directory and retained run roots.
Copy the reviewed acquire.py and qualify-artifact-contract-v2.mjs there; retain the pinned products, receipts and
helpers. The driver refuses to overwrite existing reports. Record fresh source and
binary identities after any rebuild or workload/contract change.
