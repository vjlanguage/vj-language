# Five C++ strategies: strict checked types and direct host-call generation

## Qualified scope

Ten cohorts, 100 alternating VJ/Node pairs and 13 million validated responses
completed on macOS ARM64. Each selected C++ ReleaseFast product ran ten pairs for
19 fixed public-read routes (120,000 requests/process) and ten for authenticated
persisted category edits (10,000 requests/process), concurrency 16, rollback-full
SQLite (DELETE journal, synchronous FULL). Node v24.21.0 used the pinned equivalent
application. All runs use ordinary source execution, eager startup, empty source
cache, and no startup/tier/client trace or prepared image. This is cold source and
new-process evidence; it is not cold filesystem evidence.

This generation enforces complete required SSA/local types and uses static host identities for direct calls.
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
| cpp-native-baseline | public-read | 0.828 | 1.119 | 1.016 | 1.153 | 0.430 |
| cpp-typed-slot-interpreter | public-read | 0.780 | 1.119 | 1.022 | 1.190 | 0.420 |
| cpp-tiered-jit | public-read | 0.907 | 1.237 | 0.919 | 1.132 | 0.759 |
| cpp-trace-jit | public-read | 0.839 | 1.098 | 1.039 | 1.216 | 0.439 |
| cpp-whole-program-aot | public-read | 0.911 | 1.165 | 0.988 | 1.147 | 0.475 |
| cpp-native-baseline | category-edit | 0.781 | 1.155 | 0.718 | 1.062 | 0.491 |
| cpp-typed-slot-interpreter | category-edit | 0.784 | 1.140 | 0.736 | 1.094 | 0.481 |
| cpp-tiered-jit | category-edit | 0.747 | 1.115 | 0.808 | 1.137 | 1.006 |
| cpp-trace-jit | category-edit | 0.757 | 1.031 | 0.866 | 1.106 | 0.507 |
| cpp-whole-program-aot | category-edit | 0.870 | 1.168 | 0.717 | 1.066 | 0.541 |

## Individual threshold failures

| Strategy/workload | Pair | Metric | VJ | Node | VJ/Node |
| --- | ---: | --- | ---: | ---: | ---: |
| typed-category-edit | 8 | p95 (ms) | 22.280292 | 10.561166 | 2.110 |
| typed-category-edit | 9 | p95 (ms) | 57.195208 | 26.262000 | 2.178 |
| tiered-category-edit | 6 | p95 (ms) | 63.921958 | 16.632584 | 3.843 |
| tiered-category-edit | 7 | p95 (ms) | 63.915375 | 14.207959 | 4.499 |
| tiered-category-edit | 9 | p95 (ms) | 63.911583 | 12.288458 | 5.201 |
| trace-category-edit | 8 | p95 (ms) | 63.734542 | 21.182250 | 3.009 |
| aot-category-edit | 10 | p95 (ms) | 30.193333 | 13.931666 | 2.167 |

There are 7 failed metric-pair entries. Strategies with no individual
threshold failures and passing median confidence gates in both acquired workloads:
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

### cpp-native-baseline — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 78.062771 [52.082042, 102.633458] | 94.712917 [67.577042, 248.620708] | 0.828 [0.491, 1.218] | Pass | None |
| All paths ready (ms) | 87.827459 [59.686916, 111.000583] | 106.100063 [77.744583, 259.635666] | 0.935 [0.511, 1.166] | Pass | None |
| Throughput (requests/s) | 18331.268264 [14363.948214, 20778.717952] | 16380.299823 [15270.377300, 17403.580915] | 1.119 [1.024, 1.192] | Pass | None |
| p95 (ms) | 1.691645 [1.531500, 2.484167] | 1.688146 [1.591875, 1.795708] | 1.016 [0.952, 1.177] | Pass | None |
| CPU per valid response (ms) | 0.071586 [0.066206, 0.086870] | 0.062491 [0.059413, 0.066152] | 1.153 [1.106, 1.225] | Pass | None |
| End RSS (bytes) | 49102848.000000 [19349504.000000, 49627136.000000] | 114417664.000000 [97959936.000000, 127451136.000000] | 0.427 [0.297, 0.449] | Pass | None |
| CPU through first health (ms) | 54.874375 [48.659000, 70.083291] | 80.571771 [72.677583, 96.340166] | 0.737 [0.585, 0.763] | Pass | None |
| CPU through all paths (ms) | 58.612125 [52.223291, 77.538166] | 90.076999 [81.306416, 105.966791] | 0.714 [0.567, 0.732] | Pass | None |
| Peak RSS through load (bytes) | 49463296.000000 [49152000.000000, 49627136.000000] | 114909184.000000 [112672768.000000, 127451136.000000] | 0.430 [0.428, 0.432] | Pass | None |
| Peak RSS before shutdown (bytes) | 49463296.000000 [49152000.000000, 49627136.000000] | 114909184.000000 [112672768.000000, 127451136.000000] | 0.430 [0.428, 0.432] | Pass | None |

### cpp-typed-slot-interpreter — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 52.288438 [51.492292, 56.729792] | 67.538500 [60.115833, 97.700334] | 0.780 [0.660, 0.829] | Pass | None |
| All paths ready (ms) | 59.584020 [58.675709, 67.257417] | 77.627229 [70.385292, 107.628625] | 0.774 [0.666, 0.820] | Pass | None |
| Throughput (requests/s) | 17854.074600 [16443.402467, 18162.805943] | 15816.106544 [15566.120087, 16142.858467] | 1.119 [1.073, 1.133] | Pass | None |
| p95 (ms) | 1.791292 [1.780041, 1.879083] | 1.769313 [1.735958, 1.786042] | 1.022 [1.011, 1.029] | Pass | None |
| CPU per valid response (ms) | 0.076385 [0.073410, 0.080081] | 0.064909 [0.063764, 0.065551] | 1.190 [1.165, 1.214] | Pass | None |
| End RSS (bytes) | 48201728.000000 [47775744.000000, 48562176.000000] | 115154944.000000 [114540544.000000, 115605504.000000] | 0.418 [0.416, 0.421] | Pass | None |
| CPU through first health (ms) | 45.806812 [45.302583, 50.418500] | 71.437292 [68.092541, 79.632791] | 0.661 [0.616, 0.675] | Pass | None |
| CPU through all paths (ms) | 48.627104 [47.989375, 54.064333] | 80.373229 [76.932916, 89.305583] | 0.619 [0.584, 0.635] | Pass | None |
| Peak RSS through load (bytes) | 48373760.000000 [48234496.000000, 48562176.000000] | 115154944.000000 [114540544.000000, 115605504.000000] | 0.420 [0.419, 0.421] | Pass | None |
| Peak RSS before shutdown (bytes) | 48373760.000000 [48234496.000000, 48562176.000000] | 115154944.000000 [114540544.000000, 115605504.000000] | 0.420 [0.419, 0.421] | Pass | None |

### cpp-tiered-jit — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 60.723250 [49.935333, 76.998209] | 67.475250 [59.669167, 101.045208] | 0.907 [0.529, 1.130] | Pass | None |
| All paths ready (ms) | 68.349063 [57.440792, 84.700292] | 77.721292 [69.529125, 110.949625] | 0.890 [0.548, 1.082] | Pass | None |
| Throughput (requests/s) | 21855.788778 [17357.209380, 22223.346250] | 17645.599899 [16172.718161, 17882.355227] | 1.237 [1.169, 1.252] | Pass | None |
| p95 (ms) | 1.460896 [1.442334, 1.773500] | 1.585230 [1.565500, 1.747833] | 0.919 [0.916, 0.975] | Pass | None |
| CPU per valid response (ms) | 0.066392 [0.065156, 0.078103] | 0.058494 [0.057842, 0.063733] | 1.132 [1.123, 1.176] | Pass | None |
| End RSS (bytes) | 87187456.000000 [86638592.000000, 87818240.000000] | 115154944.000000 [114049024.000000, 127795200.000000] | 0.759 [0.753, 0.762] | Pass | None |
| CPU through first health (ms) | 54.860813 [51.307125, 61.543666] | 71.765583 [67.659750, 74.569500] | 0.777 [0.725, 0.799] | Pass | None |
| CPU through all paths (ms) | 62.211146 [60.146791, 70.182041] | 81.055688 [76.423208, 83.117583] | 0.765 [0.744, 0.829] | Pass | None |
| Peak RSS through load (bytes) | 87187456.000000 [86638592.000000, 87818240.000000] | 115154944.000000 [114049024.000000, 127795200.000000] | 0.759 [0.753, 0.762] | Pass | None |
| Peak RSS before shutdown (bytes) | 87187456.000000 [86638592.000000, 87818240.000000] | 115154944.000000 [114049024.000000, 127795200.000000] | 0.759 [0.753, 0.762] | Pass | None |

### cpp-trace-jit — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 51.875417 [47.273916, 52.860666] | 61.811396 [60.186125, 72.784959] | 0.839 [0.771, 0.851] | Pass | None |
| All paths ready (ms) | 59.322437 [54.649666, 62.789833] | 71.668937 [70.559000, 83.157125] | 0.826 [0.767, 0.837] | Pass | None |
| Throughput (requests/s) | 17766.347334 [16066.780055, 17864.269515] | 16175.152975 [16070.079205, 16215.194091] | 1.098 [1.095, 1.102] | Pass | None |
| p95 (ms) | 1.815001 [1.805666, 1.927917] | 1.746916 [1.744000, 1.758792] | 1.039 [1.036, 1.041] | Pass | None |
| CPU per valid response (ms) | 0.077399 [0.077106, 0.081477] | 0.063702 [0.063497, 0.064022] | 1.216 [1.213, 1.217] | Pass | None |
| End RSS (bytes) | 50552832.000000 [50495488.000000, 51134464.000000] | 115122176.000000 [114868224.000000, 127549440.000000] | 0.439 [0.438, 0.440] | Pass | None |
| CPU through first health (ms) | 45.852896 [45.309041, 49.736416] | 68.019125 [66.822083, 71.457666] | 0.671 [0.666, 0.686] | Pass | None |
| CPU through all paths (ms) | 48.791646 [48.133458, 53.131083] | 76.841228 [74.990833, 80.523375] | 0.637 [0.627, 0.649] | Pass | None |
| Peak RSS through load (bytes) | 50552832.000000 [50495488.000000, 51134464.000000] | 115122176.000000 [114868224.000000, 127516672.000000] | 0.439 [0.438, 0.440] | Pass | None |
| Peak RSS before shutdown (bytes) | 50552832.000000 [50495488.000000, 51134464.000000] | 115122176.000000 [114868224.000000, 127549440.000000] | 0.439 [0.438, 0.440] | Pass | None |

### cpp-whole-program-aot — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 57.932063 [56.614833, 67.528375] | 63.857229 [59.674458, 70.541375] | 0.911 [0.855, 0.960] | Pass | None |
| All paths ready (ms) | 64.483625 [63.384084, 77.142750] | 74.028188 [69.648000, 79.439958] | 0.877 [0.830, 0.914] | Pass | None |
| Throughput (requests/s) | 18895.467984 [17851.020515, 18947.418781] | 16219.008792 [16102.156553, 16299.769606] | 1.165 [1.159, 1.171] | Pass | None |
| p95 (ms) | 1.722104 [1.718083, 1.755125] | 1.743229 [1.734750, 1.756583] | 0.988 [0.984, 0.992] | Pass | None |
| CPU per valid response (ms) | 0.072820 [0.072624, 0.074553] | 0.063499 [0.063122, 0.063936] | 1.147 [1.141, 1.152] | Pass | None |
| End RSS (bytes) | 54460416.000000 [54034432.000000, 54738944.000000] | 114589696.000000 [114098176.000000, 115376128.000000] | 0.475 [0.473, 0.477] | Pass | None |
| CPU through first health (ms) | 52.055104 [51.624041, 60.285041] | 68.792000 [67.804583, 72.333083] | 0.757 [0.739, 0.768] | Pass | None |
| CPU through all paths (ms) | 54.354395 [53.955708, 63.279833] | 77.297978 [76.034000, 80.916875] | 0.701 [0.686, 0.713] | Pass | None |
| Peak RSS through load (bytes) | 54460416.000000 [54034432.000000, 54738944.000000] | 114589696.000000 [114098176.000000, 115376128.000000] | 0.475 [0.473, 0.477] | Pass | None |
| Peak RSS before shutdown (bytes) | 54460416.000000 [54034432.000000, 54738944.000000] | 114589696.000000 [114098176.000000, 115376128.000000] | 0.475 [0.473, 0.477] | Pass | None |

### cpp-native-baseline — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 52.278771 [50.528042, 60.159334] | 66.639041 [62.635750, 78.255875] | 0.781 [0.720, 0.843] | Pass | None |
| All paths ready (ms) | 112.548271 [111.118917, 138.356625] | 146.144063 [141.815250, 167.529875] | 0.780 [0.710, 0.811] | Pass | None |
| Throughput (requests/s) | 3022.511648 [2938.344641, 3083.806845] | 2613.504199 [2563.959765, 2645.453539] | 1.155 [1.141, 1.173] | Pass | None |
| p95 (ms) | 7.643209 [7.392500, 7.888834] | 10.650980 [10.446333, 10.792959] | 0.718 [0.707, 0.729] | Pass | None |
| CPU per valid response (ms) | 0.379628 [0.374008, 0.388004] | 0.356865 [0.354633, 0.359988] | 1.062 [1.055, 1.079] | Pass | None |
| End RSS (bytes) | 49029120.000000 [48955392.000000, 49070080.000000] | 99893248.000000 [99532800.000000, 100204544.000000] | 0.491 [0.490, 0.492] | Pass | None |
| CPU through first health (ms) | 48.444229 [47.090833, 53.115583] | 71.852271 [69.888041, 76.469083] | 0.676 [0.661, 0.700] | Pass | None |
| CPU through all paths (ms) | 104.667479 [102.785958, 112.335000] | 155.117916 [151.809875, 157.638208] | 0.674 [0.663, 0.700] | Pass | None |
| Peak RSS through load (bytes) | 49029120.000000 [48955392.000000, 49070080.000000] | 99893248.000000 [99532800.000000, 100204544.000000] | 0.491 [0.490, 0.492] | Pass | None |
| Peak RSS before shutdown (bytes) | 49111040.000000 [49037312.000000, 49168384.000000] | 99926016.000000 [99581952.000000, 100237312.000000] | 0.491 [0.491, 0.492] | Pass | None |

### cpp-typed-slot-interpreter — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 51.420417 [48.860625, 67.634375] | 65.186937 [60.862042, 81.277583] | 0.784 [0.734, 0.838] | Pass | None |
| All paths ready (ms) | 119.174146 [109.783333, 156.670084] | 143.422897 [138.525125, 170.562750] | 0.800 [0.737, 0.884] | Pass | None |
| Throughput (requests/s) | 2959.783805 [1575.011281, 3084.528021] | 2638.712971 [1578.461836, 2651.182113] | 1.140 [0.890, 1.154] | Pass | None |
| p95 (ms) | 7.687875 [7.289917, 57.195208] | 10.466000 [10.358958, 26.262000] | 0.736 [0.704, 1.501] | Pass | 8, 9 |
| CPU per valid response (ms) | 0.382540 [0.377938, 0.403499] | 0.352281 [0.349745, 0.361104] | 1.094 [1.079, 1.111] | Pass | None |
| End RSS (bytes) | 47996928.000000 [47890432.000000, 48087040.000000] | 99835904.000000 [99581952.000000, 100237312.000000] | 0.481 [0.480, 0.482] | Pass | None |
| CPU through first health (ms) | 47.301874 [46.955541, 56.031208] | 73.102833 [68.481541, 76.215791] | 0.656 [0.634, 0.679] | Pass | None |
| CPU through all paths (ms) | 103.754437 [102.022166, 112.884625] | 154.072354 [149.222166, 160.764458] | 0.675 [0.655, 0.686] | Pass | None |
| Peak RSS through load (bytes) | 47996928.000000 [47890432.000000, 48087040.000000] | 99835904.000000 [99581952.000000, 100237312.000000] | 0.481 [0.480, 0.482] | Pass | None |
| Peak RSS before shutdown (bytes) | 48119808.000000 [48021504.000000, 48201728.000000] | 99917824.000000 [99647488.000000, 100270080.000000] | 0.482 [0.481, 0.483] | Pass | None |

### cpp-tiered-jit — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 56.658583 [49.257584, 72.880583] | 74.775000 [61.074500, 186.517750] | 0.747 [0.550, 0.821] | Pass | None |
| All paths ready (ms) | 120.141229 [110.012334, 137.188666] | 163.460625 [139.407208, 287.439208] | 0.730 [0.651, 0.799] | Pass | None |
| Throughput (requests/s) | 1828.662751 [1437.642060, 3054.217437] | 1421.991134 [1191.225144, 2580.304478] | 1.115 [0.884, 1.577] | Pass | None |
| p95 (ms) | 18.758417 [7.397209, 63.921958] | 24.186126 [10.745959, 58.522125] | 0.808 [0.338, 3.843] | Unstable | 6, 7, 9 |
| CPU per valid response (ms) | 0.420593 [0.396798, 0.442123] | 0.371523 [0.359280, 0.385932] | 1.137 [1.104, 1.164] | Pass | None |
| End RSS (bytes) | 100868096.000000 [99532800.000000, 101531648.000000] | 100048896.000000 [97927168.000000, 105119744.000000] | 1.006 [0.997, 1.010] | Pass | None |
| CPU through first health (ms) | 54.620499 [50.633750, 60.080333] | 76.040583 [69.295750, 87.744916] | 0.712 [0.680, 0.754] | Pass | None |
| CPU through all paths (ms) | 127.780646 [120.339416, 138.552583] | 160.771583 [151.512500, 172.937000] | 0.794 [0.767, 0.818] | Pass | None |
| Peak RSS through load (bytes) | 100868096.000000 [99532800.000000, 101531648.000000] | 100048896.000000 [97927168.000000, 105119744.000000] | 1.006 [0.997, 1.010] | Pass | None |
| Peak RSS before shutdown (bytes) | 100868096.000000 [99532800.000000, 101531648.000000] | 100073472.000000 [97959936.000000, 105152512.000000] | 1.006 [0.997, 1.010] | Pass | None |

### cpp-trace-jit — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 52.690562 [50.049833, 72.033250] | 71.298520 [64.490375, 100.055459] | 0.757 [0.692, 0.843] | Pass | None |
| All paths ready (ms) | 119.889042 [111.031375, 171.456584] | 157.921812 [145.582292, 180.664250] | 0.747 [0.736, 0.801] | Pass | None |
| Throughput (requests/s) | 1870.877219 [1522.194789, 2196.280087] | 1712.777863 [1389.943138, 2020.806221] | 1.031 [0.948, 1.293] | Pass | None |
| p95 (ms) | 11.154146 [9.509583, 63.734542] | 15.486833 [11.212458, 56.903583] | 0.866 [0.403, 1.346] | Pass | 8 |
| CPU per valid response (ms) | 0.402090 [0.385546, 0.412335] | 0.364298 [0.357907, 0.369217] | 1.106 [1.083, 1.132] | Pass | None |
| End RSS (bytes) | 50749440.000000 [50626560.000000, 50921472.000000] | 99901440.000000 [99172352.000000, 100384768.000000] | 0.507 [0.506, 0.511] | Pass | None |
| CPU through first health (ms) | 48.325625 [46.887541, 51.963458] | 75.160937 [71.600541, 80.086083] | 0.651 [0.618, 0.663] | Pass | None |
| CPU through all paths (ms) | 104.517541 [102.261708, 109.821083] | 160.659562 [156.445166, 165.336041] | 0.661 [0.636, 0.671] | Pass | None |
| Peak RSS through load (bytes) | 50749440.000000 [50626560.000000, 50921472.000000] | 99901440.000000 [99172352.000000, 100384768.000000] | 0.507 [0.506, 0.511] | Pass | None |
| Peak RSS before shutdown (bytes) | 50774016.000000 [50642944.000000, 51036160.000000] | 99926016.000000 [99221504.000000, 100401152.000000] | 0.508 [0.506, 0.512] | Pass | None |

### cpp-whole-program-aot — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 57.956667 [56.692084, 63.174500] | 67.988459 [63.226292, 74.178042] | 0.870 [0.846, 0.905] | Pass | None |
| All paths ready (ms) | 122.547479 [117.044042, 138.510333] | 148.509104 [141.848292, 180.955042] | 0.821 [0.765, 0.859] | Pass | None |
| Throughput (requests/s) | 3001.593010 [1619.727034, 3110.365850] | 2530.937447 [1572.203247, 2614.625481] | 1.168 [1.089, 1.258] | Pass | None |
| p95 (ms) | 7.741542 [6.929417, 30.193333] | 10.787521 [10.614875, 17.607208] | 0.717 [0.663, 0.981] | Pass | 10 |
| CPU per valid response (ms) | 0.378140 [0.372438, 0.397550] | 0.358728 [0.353200, 0.367862] | 1.066 [1.041, 1.086] | Pass | None |
| End RSS (bytes) | 54140928.000000 [54067200.000000, 54280192.000000] | 100122624.000000 [99254272.000000, 105152512.000000] | 0.541 [0.541, 0.543] | Pass | None |
| CPU through first health (ms) | 54.231312 [52.894583, 57.886916] | 71.900146 [70.521875, 74.446000] | 0.752 [0.740, 0.763] | Pass | None |
| CPU through all paths (ms) | 110.107979 [107.547208, 113.512666] | 156.198167 [151.587208, 161.215833] | 0.713 [0.700, 0.718] | Pass | None |
| Peak RSS through load (bytes) | 54140928.000000 [54067200.000000, 54280192.000000] | 100122624.000000 [99254272.000000, 105152512.000000] | 0.541 [0.541, 0.543] | Pass | None |
| Peak RSS before shutdown (bytes) | 54157312.000000 [54099968.000000, 54312960.000000] | 100139008.000000 [99287040.000000, 105168896.000000] | 0.541 [0.541, 0.543] | Pass | None |

## Evidence and limits

Evidence: `docs/plan/evidence/cpp-direct-host-call-node-comparison-retry-2-2026-10-05/`.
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
zig-out/tools/node-fixed-comparator-v24.21.0/bin/node docs/plan/evidence/cpp-direct-host-call-node-comparison-retry-2-2026-10-05/qualify.mjs
```

Fresh acquisition must use a new sibling evidence directory and retained run roots.
Copy the reviewed acquire.py and qualify.mjs there; retain the pinned products, receipts and
helpers. The driver refuses to overwrite existing reports. Record fresh source and
binary identities after any rebuild or workload/contract change.

## Observed execution environment

Apple M4, 10 CPU cores, 24 GiB RAM; macOS 27.0.1 (26A434). The environment
record was captured during this acquisition. Homebrew Clang 18.1.8 and Zig
0.16.0 were observed; exact product and loaded-input hashes remain authoritative.
See `execution-environment.json` in the evidence directory. These observations
do not assert isolation from every background system task.
