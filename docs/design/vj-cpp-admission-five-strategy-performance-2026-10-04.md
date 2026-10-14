# Five C++ strategies: owned metadata and CFG admission generation

## Qualified scope

Ten cohorts, 100 alternating VJ/Node pairs and 13 million validated responses
completed on macOS ARM64. Each selected C++ ReleaseFast product ran ten pairs for
19 fixed public-read routes (120,000 requests/process) and ten for authenticated
persisted category edits (10,000 requests/process), concurrency 16, rollback-full
SQLite (DELETE journal, synchronous FULL). Node v24.21.0 used the pinned equivalent
application. All runs use ordinary source execution, eager startup, empty source
cache, and no startup/tier/client trace or prepared image. This is cold source and
new-process evidence; it is not cold filesystem evidence.

The generation publishes immutable checked programs through a compiler API.
The ordinary source command destroys its analyzer, AST arena and source buffer
before runtime instantiation. All five products passed 60 fixed ordinary source
cases and actual flag/runtime/retirement authentication. No matched causal
experiment attributes a speedup to this change. Earlier generations retain their
own source-specific correctness and performance results.

## Median paired VJ/Node ratios

Costs must be <= 2 and throughput >= 0.5. Passing median confidence intervals do
not erase individual failed pairs. Every failed pair is retained below.

| Strategy | Workload | First health | Throughput | p95 | CPU/response | Peak RSS |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | public-read | 0.695 | 1.167 | 0.984 | 1.140 | 0.425 |
| cpp-typed-slot-interpreter | public-read | 0.763 | 1.129 | 1.012 | 1.178 | 0.420 |
| cpp-tiered-jit | public-read | 0.754 | 1.244 | 0.916 | 1.129 | 0.763 |
| cpp-trace-jit | public-read | 0.746 | 1.116 | 1.029 | 1.173 | 0.443 |
| cpp-whole-program-aot | public-read | 0.859 | 1.189 | 0.973 | 1.117 | 0.474 |
| cpp-native-baseline | category-edit | 0.744 | 1.178 | 0.642 | 1.062 | 0.488 |
| cpp-typed-slot-interpreter | category-edit | 0.699 | 1.164 | 0.633 | 1.099 | 0.478 |
| cpp-tiered-jit | category-edit | 0.748 | 1.217 | 0.634 | 1.119 | 1.010 |
| cpp-trace-jit | category-edit | 0.764 | 1.032 | 0.783 | 1.099 | 0.506 |
| cpp-whole-program-aot | category-edit | 0.653 | 1.145 | 0.711 | 1.043 | 0.544 |

## Individual threshold failures

| Strategy/workload | Pair | Metric | VJ | Node | VJ/Node |
| --- | ---: | --- | ---: | ---: | ---: |
| trace-category-edit | 2 | p95 (ms) | 28.698375 | 10.387584 | 2.763 |
| trace-category-edit | 3 | p95 (ms) | 40.511000 | 12.730917 | 3.182 |
| trace-category-edit | 5 | p95 (ms) | 56.679875 | 12.834292 | 4.416 |
| trace-category-edit | 7 | p95 (ms) | 63.906916 | 13.160250 | 4.856 |
| aot-category-edit | 5 | p95 (ms) | 63.841041 | 23.869666 | 2.675 |

There are 5 failed metric-pair entries. Strategies with no individual
threshold failures and passing median confidence gates in both acquired workloads:
cpp-native-baseline, cpp-typed-slot-interpreter, cpp-tiered-jit

This is a fixed-workload qualification, not a universal strategy ranking. The
build default remains legacy; full product cutover is incomplete. Rust fallback
is not activated. Tail causes require separate diagnostics rather than inference
from timing alone.

## Absolute values and variation

Each entry is median [minimum, maximum] of ten runs. Paired ratio intervals are
deterministic 95% bootstrap intervals, 10,000 resamples, seed 20260927. Absolute
medians divided together need not equal the paired median. No slow samples were
excluded. All ten measured metrics are published for every cohort.

### cpp-native-baseline — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 51.017854 [44.298125, 71.073833] | 69.958666 [65.583125, 98.008000] | 0.695 [0.524, 0.849] | Pass | None |
| All paths ready (ms) | 58.389313 [51.758750, 79.070041] | 79.985500 [75.122917, 108.409625] | 0.721 [0.550, 0.839] | Pass | None |
| Throughput (requests/s) | 18864.934074 [17519.238053, 20577.393958] | 16464.899425 [15339.982427, 17214.568629] | 1.167 [1.139, 1.192] | Pass | None |
| p95 (ms) | 1.673271 [1.553958, 1.794167] | 1.689625 [1.605375, 1.798083] | 0.984 [0.968, 0.996] | Pass | None |
| CPU per valid response (ms) | 0.071760 [0.066449, 0.076490] | 0.062569 [0.059730, 0.066075] | 1.140 [1.113, 1.155] | Pass | None |
| End RSS (bytes) | 48840704.000000 [48627712.000000, 49332224.000000] | 114892800.000000 [114638848.000000, 115425280.000000] | 0.425 [0.424, 0.426] | Pass | None |
| CPU through first health (ms) | 45.348854 [43.081041, 50.561125] | 72.315312 [69.003458, 75.522916] | 0.610 [0.603, 0.684] | Pass | None |
| CPU through all paths (ms) | 48.997729 [46.601833, 54.362125] | 81.767916 [77.523041, 85.032250] | 0.586 [0.583, 0.651] | Pass | None |
| Peak RSS through load (bytes) | 48840704.000000 [48627712.000000, 49332224.000000] | 114892800.000000 [114638848.000000, 115425280.000000] | 0.425 [0.424, 0.426] | Pass | None |
| Peak RSS before shutdown (bytes) | 48840704.000000 [48627712.000000, 49332224.000000] | 114892800.000000 [114638848.000000, 115425280.000000] | 0.425 [0.424, 0.426] | Pass | None |

### cpp-typed-slot-interpreter — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 51.394688 [44.452333, 73.699959] | 73.093396 [63.584750, 100.949792] | 0.763 [0.587, 0.864] | Pass | None |
| All paths ready (ms) | 59.606291 [51.728208, 80.834709] | 83.306271 [74.204666, 111.839792] | 0.750 [0.609, 0.845] | Pass | None |
| Throughput (requests/s) | 17827.404801 [16855.056947, 19792.986934] | 15820.367472 [15300.115672, 17201.383726] | 1.129 [1.112, 1.142] | Pass | None |
| p95 (ms) | 1.797000 [1.609583, 1.871959] | 1.763896 [1.609375, 1.791500] | 1.012 [1.005, 1.021] | Pass | None |
| CPU per valid response (ms) | 0.076685 [0.068456, 0.079224] | 0.064980 [0.059680, 0.066502] | 1.178 [1.158, 1.186] | Pass | None |
| End RSS (bytes) | 48308224.000000 [48267264.000000, 48447488.000000] | 115073024.000000 [114638848.000000, 128057344.000000] | 0.420 [0.379, 0.421] | Pass | None |
| CPU through first health (ms) | 44.990145 [41.524875, 49.407458] | 72.882000 [69.807083, 78.685541] | 0.608 [0.593, 0.639] | Pass | None |
| CPU through all paths (ms) | 48.061166 [44.413083, 52.329541] | 81.764729 [78.257583, 88.901750] | 0.580 [0.562, 0.606] | Pass | None |
| Peak RSS through load (bytes) | 48308224.000000 [48267264.000000, 48447488.000000] | 115073024.000000 [114638848.000000, 128057344.000000] | 0.420 [0.379, 0.421] | Pass | None |
| Peak RSS before shutdown (bytes) | 48308224.000000 [48267264.000000, 48447488.000000] | 115073024.000000 [114638848.000000, 128057344.000000] | 0.420 [0.379, 0.421] | Pass | None |

### cpp-tiered-jit — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 52.209625 [48.967000, 75.610209] | 67.727209 [64.497417, 101.482958] | 0.754 [0.642, 1.052] | Pass | None |
| All paths ready (ms) | 60.275000 [56.219834, 83.725209] | 77.925000 [74.704000, 111.463541] | 0.756 [0.651, 1.011] | Pass | None |
| Throughput (requests/s) | 21161.996313 [16094.495521, 21500.419623] | 17058.256649 [15273.342153, 17205.267715] | 1.244 [1.220, 1.253] | Pass | None |
| p95 (ms) | 1.479875 [1.466625, 1.700667] | 1.619458 [1.609292, 1.801792] | 0.916 [0.909, 0.940] | Pass | None |
| CPU per valid response (ms) | 0.067846 [0.067077, 0.076234] | 0.060270 [0.059656, 0.066008] | 1.129 [1.119, 1.142] | Pass | None |
| End RSS (bytes) | 87449600.000000 [86360064.000000, 87752704.000000] | 114704384.000000 [111624192.000000, 128008192.000000] | 0.763 [0.756, 0.767] | Pass | None |
| CPU through first health (ms) | 51.330729 [46.090750, 53.473208] | 72.233791 [69.076541, 77.224208] | 0.692 [0.674, 0.727] | Pass | None |
| CPU through all paths (ms) | 58.871938 [49.421625, 61.818333] | 81.507417 [77.389166, 86.658541] | 0.714 [0.706, 0.730] | Pass | None |
| Peak RSS through load (bytes) | 87449600.000000 [86360064.000000, 87752704.000000] | 114704384.000000 [111624192.000000, 128008192.000000] | 0.763 [0.756, 0.767] | Pass | None |
| Peak RSS before shutdown (bytes) | 87449600.000000 [86360064.000000, 87752704.000000] | 114704384.000000 [111624192.000000, 128008192.000000] | 0.763 [0.756, 0.767] | Pass | None |

### cpp-trace-jit — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 51.021584 [45.996875, 76.900583] | 73.058084 [66.859250, 99.924042] | 0.746 [0.518, 1.018] | Pass | None |
| All paths ready (ms) | 58.828355 [53.642625, 84.520750] | 83.256875 [76.588417, 111.519167] | 0.757 [0.530, 0.991] | Pass | None |
| Throughput (requests/s) | 19182.757079 [16239.114190, 19658.527018] | 17122.038377 [15709.564366, 17256.257668] | 1.116 [1.086, 1.122] | Pass | None |
| p95 (ms) | 1.653625 [1.635083, 1.885416] | 1.611792 [1.603958, 1.779541] | 1.029 [1.023, 1.049] | Pass | None |
| CPU per valid response (ms) | 0.070260 [0.068968, 0.080758] | 0.060019 [0.059600, 0.065371] | 1.173 [1.168, 1.216] | Pass | None |
| End RSS (bytes) | 50823168.000000 [50692096.000000, 50937856.000000] | 114884608.000000 [114556928.000000, 115179520.000000] | 0.443 [0.441, 0.444] | Pass | None |
| CPU through first health (ms) | 45.393187 [42.976833, 51.099625] | 73.373854 [69.386708, 77.461958] | 0.646 [0.591, 0.671] | Pass | None |
| CPU through all paths (ms) | 48.559812 [46.104500, 54.184250] | 82.226979 [77.834333, 87.884333] | 0.614 [0.564, 0.636] | Pass | None |
| Peak RSS through load (bytes) | 50823168.000000 [50692096.000000, 50937856.000000] | 114876416.000000 [114556928.000000, 115179520.000000] | 0.443 [0.441, 0.444] | Pass | None |
| Peak RSS before shutdown (bytes) | 50823168.000000 [50692096.000000, 50937856.000000] | 114884608.000000 [114556928.000000, 115179520.000000] | 0.443 [0.441, 0.444] | Pass | None |

### cpp-whole-program-aot — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 58.005292 [54.974041, 78.205042] | 70.350291 [64.948875, 102.654584] | 0.859 [0.578, 1.133] | Pass | None |
| All paths ready (ms) | 65.622854 [61.929500, 85.619500] | 81.010125 [75.522709, 113.203000] | 0.853 [0.589, 1.076] | Pass | None |
| Throughput (requests/s) | 20930.946094 [18042.503627, 21106.993195] | 17629.073016 [16063.827655, 17738.105084] | 1.189 [1.182, 1.195] | Pass | None |
| p95 (ms) | 1.540083 [1.533250, 1.755625] | 1.584396 [1.575750, 1.750042] | 0.973 [0.968, 0.975] | Pass | None |
| CPU per valid response (ms) | 0.065514 [0.065056, 0.074620] | 0.058614 [0.058209, 0.064018] | 1.117 [1.112, 1.123] | Pass | None |
| End RSS (bytes) | 54337536.000000 [54149120.000000, 54853632.000000] | 114966528.000000 [114229248.000000, 127090688.000000] | 0.474 [0.471, 0.475] | Pass | None |
| CPU through first health (ms) | 51.156624 [50.044625, 55.890125] | 71.982771 [69.084166, 76.331083] | 0.729 [0.673, 0.775] | Pass | None |
| CPU through all paths (ms) | 53.982124 [52.714666, 58.597250] | 81.316063 [78.319625, 84.227500] | 0.678 [0.636, 0.720] | Pass | None |
| Peak RSS through load (bytes) | 54337536.000000 [54149120.000000, 54853632.000000] | 114966528.000000 [114229248.000000, 127090688.000000] | 0.474 [0.471, 0.475] | Pass | None |
| Peak RSS before shutdown (bytes) | 54337536.000000 [54149120.000000, 54853632.000000] | 114966528.000000 [114229248.000000, 127090688.000000] | 0.474 [0.471, 0.475] | Pass | None |

### cpp-native-baseline — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 49.278729 [44.015708, 51.589709] | 66.691000 [59.628959, 68.758958] | 0.744 [0.718, 0.768] | Pass | None |
| All paths ready (ms) | 110.057041 [104.370291, 125.916083] | 145.067563 [137.071625, 148.757750] | 0.770 [0.754, 0.783] | Pass | None |
| Throughput (requests/s) | 3025.274142 [2859.442462, 3162.767354] | 2556.824876 [2499.420421, 2625.502722] | 1.178 [1.142, 1.241] | Pass | None |
| p95 (ms) | 6.731479 [6.310000, 9.171875] | 10.506771 [10.386209, 10.969333] | 0.642 [0.608, 0.677] | Pass | None |
| CPU per valid response (ms) | 0.387210 [0.369716, 0.404145] | 0.363363 [0.355759, 0.371604] | 1.062 [1.035, 1.094] | Pass | None |
| End RSS (bytes) | 48578560.000000 [48316416.000000, 48824320.000000] | 99778560.000000 [99155968.000000, 100073472.000000] | 0.488 [0.486, 0.489] | Pass | None |
| CPU through first health (ms) | 45.011145 [42.853833, 46.819500] | 69.923958 [67.710291, 73.375916] | 0.634 [0.620, 0.653] | Pass | None |
| CPU through all paths (ms) | 99.974958 [97.332458, 105.408333] | 150.140187 [147.880666, 154.280083] | 0.662 [0.651, 0.677] | Pass | None |
| Peak RSS through load (bytes) | 48578560.000000 [48316416.000000, 48824320.000000] | 99778560.000000 [99155968.000000, 100073472.000000] | 0.488 [0.486, 0.489] | Pass | None |
| Peak RSS before shutdown (bytes) | 48676864.000000 [48365568.000000, 48939008.000000] | 99819520.000000 [99188736.000000, 100073472.000000] | 0.488 [0.487, 0.490] | Pass | None |

### cpp-typed-slot-interpreter — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 48.122271 [43.590833, 58.617000] | 66.858458 [60.899000, 71.716791] | 0.699 [0.649, 0.815] | Pass | None |
| All paths ready (ms) | 108.808291 [102.837333, 120.138916] | 146.308437 [137.725208, 152.044833] | 0.731 [0.708, 0.792] | Pass | None |
| Throughput (requests/s) | 3017.753735 [2651.927401, 3084.961300] | 2575.398600 [2540.482402, 2690.186157] | 1.164 [1.119, 1.184] | Pass | None |
| p95 (ms) | 6.699104 [6.388750, 10.992542] | 10.533625 [10.132833, 10.774125] | 0.633 [0.617, 0.668] | Pass | None |
| CPU per valid response (ms) | 0.397208 [0.390485, 0.430614] | 0.362890 [0.348433, 0.367659] | 1.099 [1.082, 1.154] | Pass | None |
| End RSS (bytes) | 47841280.000000 [47579136.000000, 47939584.000000] | 99893248.000000 [99532800.000000, 105447424.000000] | 0.478 [0.477, 0.480] | Pass | None |
| CPU through first health (ms) | 43.017083 [41.435541, 47.615208] | 70.552854 [68.916916, 74.508708] | 0.615 [0.572, 0.645] | Pass | None |
| CPU through all paths (ms) | 98.129041 [95.573916, 103.367458] | 152.071979 [148.422166, 157.446750] | 0.643 [0.626, 0.667] | Pass | None |
| Peak RSS through load (bytes) | 47841280.000000 [47579136.000000, 47939584.000000] | 99893248.000000 [99532800.000000, 105447424.000000] | 0.478 [0.477, 0.480] | Pass | None |
| Peak RSS before shutdown (bytes) | 47939584.000000 [47693824.000000, 48021504.000000] | 99909632.000000 [99581952.000000, 105512960.000000] | 0.479 [0.478, 0.481] | Pass | None |

### cpp-tiered-jit — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 49.953834 [44.183125, 52.230125] | 67.607270 [59.392667, 79.103875] | 0.748 [0.668, 0.810] | Pass | None |
| All paths ready (ms) | 110.279375 [102.657791, 122.337750] | 145.009750 [136.080584, 157.000625] | 0.778 [0.722, 0.804] | Pass | None |
| Throughput (requests/s) | 3084.060417 [2313.109744, 3173.714283] | 2557.159105 [2487.352203, 2586.925131] | 1.217 [1.191, 1.230] | Pass | None |
| p95 (ms) | 6.660813 [6.355500, 8.620208] | 10.444854 [10.304959, 11.090625] | 0.634 [0.612, 0.655] | Pass | None |
| CPU per valid response (ms) | 0.408557 [0.401546, 0.413063] | 0.364184 [0.357659, 0.372913] | 1.119 [1.106, 1.124] | Pass | None |
| End RSS (bytes) | 100786176.000000 [99221504.000000, 101482496.000000] | 99819520.000000 [99483648.000000, 100024320.000000] | 1.010 [1.000, 1.016] | Pass | None |
| CPU through first health (ms) | 49.104666 [45.657958, 51.400208] | 70.261979 [67.374916, 73.113583] | 0.696 [0.658, 0.717] | Pass | None |
| CPU through all paths (ms) | 116.247938 [112.720333, 132.572416] | 150.497083 [146.608375, 155.390583] | 0.772 [0.761, 0.795] | Pass | None |
| Peak RSS through load (bytes) | 100786176.000000 [99221504.000000, 101482496.000000] | 99819520.000000 [99483648.000000, 100024320.000000] | 1.010 [1.000, 1.016] | Pass | None |
| Peak RSS before shutdown (bytes) | 100818944.000000 [99270656.000000, 101564416.000000] | 99917824.000000 [99532800.000000, 100024320.000000] | 1.011 [0.999, 1.016] | Pass | None |

### cpp-trace-jit — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 50.744125 [44.359542, 58.100291] | 61.546833 [59.805541, 101.053042] | 0.764 [0.720, 0.847] | Pass | None |
| All paths ready (ms) | 110.947229 [103.915292, 138.227791] | 138.714125 [136.442166, 181.639708] | 0.775 [0.749, 0.815] | Pass | None |
| Throughput (requests/s) | 1937.289865 [1395.322878, 2843.320057] | 1899.319596 [1342.346789, 2602.460496] | 1.032 [0.795, 1.329] | Pass | None |
| p95 (ms) | 15.560313 [7.653125, 63.906916] | 12.997271 [10.387584, 50.654000] | 0.783 [0.261, 3.590] | Unstable | 2, 3, 5, 7 |
| CPU per valid response (ms) | 0.407077 [0.391352, 0.422301] | 0.368876 [0.354755, 0.372460] | 1.099 [1.083, 1.143] | Pass | None |
| End RSS (bytes) | 50593792.000000 [50315264.000000, 50642944.000000] | 99950592.000000 [99319808.000000, 100532224.000000] | 0.506 [0.505, 0.507] | Pass | None |
| CPU through first health (ms) | 43.967687 [42.450208, 47.719208] | 69.580916 [67.852125, 73.341375] | 0.629 [0.616, 0.660] | Pass | None |
| CPU through all paths (ms) | 98.640062 [96.675625, 105.253291] | 149.148479 [146.734083, 157.317208] | 0.663 [0.653, 0.685] | Pass | None |
| Peak RSS through load (bytes) | 50593792.000000 [50315264.000000, 50642944.000000] | 99950592.000000 [99319808.000000, 100532224.000000] | 0.506 [0.505, 0.507] | Pass | None |
| Peak RSS before shutdown (bytes) | 50642944.000000 [50380800.000000, 50692096.000000] | 99966976.000000 [99336192.000000, 100532224.000000] | 0.506 [0.505, 0.508] | Pass | None |

### cpp-whole-program-aot — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 57.219417 [54.799083, 63.322709] | 86.913562 [66.632333, 117.499958] | 0.653 [0.573, 0.790] | Pass | None |
| All paths ready (ms) | 119.687624 [114.619375, 285.023875] | 169.663250 [146.775500, 197.840625] | 0.703 [0.647, 0.866] | Pass | None |
| Throughput (requests/s) | 2022.373143 [1396.455211, 2308.439132] | 1544.834818 [1258.003648, 2431.615327] | 1.145 [0.966, 1.355] | Pass | None |
| p95 (ms) | 12.430833 [8.295125, 63.841041] | 19.094959 [10.871750, 56.620458] | 0.711 [0.410, 1.025] | Pass | 5 |
| CPU per valid response (ms) | 0.392756 [0.383935, 0.401507] | 0.377645 [0.363187, 0.386203] | 1.043 [1.028, 1.055] | Pass | None |
| End RSS (bytes) | 54370304.000000 [53821440.000000, 55476224.000000] | 99819520.000000 [99205120.000000, 100220928.000000] | 0.544 [0.543, 0.547] | Pass | None |
| CPU through first health (ms) | 50.086062 [48.559500, 55.305708] | 72.221333 [68.869958, 80.009500] | 0.688 [0.656, 0.743] | Pass | None |
| CPU through all paths (ms) | 105.353916 [102.981583, 111.840375] | 153.705396 [149.607833, 163.093041] | 0.682 [0.664, 0.716] | Pass | None |
| Peak RSS through load (bytes) | 54370304.000000 [53821440.000000, 55476224.000000] | 99819520.000000 [99205120.000000, 100220928.000000] | 0.544 [0.543, 0.547] | Pass | None |
| Peak RSS before shutdown (bytes) | 54403072.000000 [53837824.000000, 55525376.000000] | 99852288.000000 [99237888.000000, 100220928.000000] | 0.544 [0.543, 0.548] | Pass | None |

## Evidence and limits

Evidence: `docs/plan/evidence/cpp-admission-node-comparison-2026-10-04/`.
The replay authenticates actual invocations, identities, response/storage/exit
contracts, raw CPU and peak-memory snapshots, seeded summaries and final retained
write databases. Runtime input files are authenticated around every cohort.
P95/end RSS and per-round persistence are authenticated producer measurements;
raw latency samples are not retained for independent percentile reconstruction.
The final database for each write cohort is independently read after acquisition.

The separately pinned fixture migrator is outside measured startup; its build
version is unknown. Full application differential parity, other profiles/platforms,
valid-artifact hot startup, REPL/debug/build/package/default cutover remain unqualified.
No source-run result qualifies the proposed checked artifact format.

Replay command:

```sh
zig-out/tools/node-fixed-comparator-v24.21.0/bin/node docs/plan/evidence/cpp-admission-node-comparison-2026-10-04/qualify.mjs
```

Fresh acquisition must use a new sibling evidence directory and retained run roots.
Copy acquire.py and qualify.mjs there; retain the pinned products, receipts and
helpers. The driver refuses to overwrite existing reports. Record fresh source and
binary identities after any rebuild or workload/contract change.
