# Five C++ strategies: compiler publication generation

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
| cpp-native-baseline | public-read | 0.743 | 1.152 | 0.999 | 1.158 | 0.425 |
| cpp-typed-slot-interpreter | public-read | 0.745 | 1.133 | 1.014 | 1.160 | 0.419 |
| cpp-tiered-jit | public-read | 0.701 | 1.233 | 0.924 | 1.136 | 0.757 |
| cpp-trace-jit | public-read | 0.711 | 1.097 | 1.043 | 1.190 | 0.441 |
| cpp-whole-program-aot | public-read | 0.847 | 1.181 | 0.978 | 1.125 | 0.472 |
| cpp-native-baseline | category-edit | 0.714 | 1.200 | 0.598 | 1.062 | 0.484 |
| cpp-typed-slot-interpreter | category-edit | 0.737 | 1.184 | 0.616 | 1.105 | 0.476 |
| cpp-tiered-jit | category-edit | 0.728 | 1.243 | 0.595 | 1.118 | 1.007 |
| cpp-trace-jit | category-edit | 0.740 | 1.211 | 0.601 | 1.097 | 0.501 |
| cpp-whole-program-aot | category-edit | 0.827 | 1.288 | 0.570 | 1.070 | 0.543 |

## Individual threshold failures

| Strategy/workload | Pair | Metric | VJ | Node | VJ/Node |
| --- | ---: | --- | ---: | ---: | ---: |
| aot-category-edit | 3 | p95 (ms) | 31.871625 | 11.346584 | 2.809 |

There are 1 failed metric-pair entries. Strategies with no individual
threshold failures and passing median confidence gates in both acquired workloads:
cpp-native-baseline, cpp-typed-slot-interpreter, cpp-tiered-jit, cpp-trace-jit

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
| First valid health (ms) | 45.427354 [44.016375, 70.978458] | 66.458771 [59.942333, 94.548833] | 0.743 [0.579, 0.895] | Pass | None |
| All paths ready (ms) | 52.896146 [51.214083, 79.059958] | 76.517270 [70.011875, 105.035625] | 0.740 [0.595, 0.895] | Pass | None |
| Throughput (requests/s) | 19199.902609 [17755.397428, 20947.853265] | 16241.135473 [16007.269257, 17689.771057] | 1.152 [1.134, 1.183] | Pass | None |
| p95 (ms) | 1.666187 [1.541709, 1.806750] | 1.700105 [1.578667, 1.754875] | 0.999 [0.976, 1.007] | Pass | None |
| CPU per valid response (ms) | 0.071244 [0.065423, 0.076779] | 0.062908 [0.058245, 0.064388] | 1.158 [1.120, 1.170] | Pass | None |
| End RSS (bytes) | 48848896.000000 [48627712.000000, 48988160.000000] | 114835456.000000 [114229248.000000, 127942656.000000] | 0.425 [0.403, 0.427] | Pass | None |
| CPU through first health (ms) | 42.467000 [41.312958, 48.481875] | 69.645333 [66.444416, 74.323375] | 0.616 [0.592, 0.652] | Pass | None |
| CPU through all paths (ms) | 46.134603 [44.888125, 52.166125] | 78.013187 [75.073750, 82.877416] | 0.595 [0.576, 0.632] | Pass | None |
| Peak RSS through load (bytes) | 48848896.000000 [48627712.000000, 48988160.000000] | 114835456.000000 [114229248.000000, 127942656.000000] | 0.425 [0.403, 0.427] | Pass | None |
| Peak RSS before shutdown (bytes) | 48848896.000000 [48627712.000000, 48988160.000000] | 114835456.000000 [114229248.000000, 127942656.000000] | 0.425 [0.403, 0.427] | Pass | None |

### cpp-typed-slot-interpreter — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 47.241855 [43.978500, 72.273958] | 67.226062 [60.267042, 99.130500] | 0.745 [0.475, 1.066] | Pass | None |
| All paths ready (ms) | 55.458104 [51.745625, 80.047083] | 77.584104 [69.988750, 109.470625] | 0.755 [0.501, 1.020] | Pass | None |
| Throughput (requests/s) | 20027.864480 [17040.146443, 20134.762665] | 17651.002359 [16135.596470, 17731.129365] | 1.133 [1.117, 1.141] | Pass | None |
| p95 (ms) | 1.602083 [1.593333, 1.804208] | 1.582896 [1.576792, 1.746167] | 1.014 [1.010, 1.022] | Pass | None |
| CPU per valid response (ms) | 0.067846 [0.067570, 0.077987] | 0.058500 [0.058290, 0.063848] | 1.160 [1.157, 1.179] | Pass | None |
| End RSS (bytes) | 48111616.000000 [48037888.000000, 48267264.000000] | 114876416.000000 [114442240.000000, 127827968.000000] | 0.419 [0.399, 0.420] | Pass | None |
| CPU through first health (ms) | 42.527416 [40.369375, 47.443583] | 71.032958 [68.118625, 75.416250] | 0.604 [0.571, 0.663] | Pass | None |
| CPU through all paths (ms) | 45.564895 [42.889000, 50.572458] | 80.419166 [75.947041, 83.999583] | 0.575 [0.545, 0.623] | Pass | None |
| Peak RSS through load (bytes) | 48111616.000000 [48037888.000000, 48267264.000000] | 114876416.000000 [114442240.000000, 127811584.000000] | 0.419 [0.399, 0.420] | Pass | None |
| Peak RSS before shutdown (bytes) | 48111616.000000 [48037888.000000, 48267264.000000] | 114876416.000000 [114442240.000000, 127827968.000000] | 0.419 [0.399, 0.420] | Pass | None |

### cpp-tiered-jit — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 49.880062 [43.511833, 72.220542] | 67.584937 [60.591584, 98.027333] | 0.701 [0.578, 0.794] | Pass | None |
| All paths ready (ms) | 57.526729 [51.323958, 80.025875] | 77.873729 [70.590709, 108.414833] | 0.708 [0.599, 0.895] | Pass | None |
| Throughput (requests/s) | 21639.197284 [16367.245619, 22139.745010] | 17546.206696 [16102.016202, 17717.784158] | 1.233 [1.215, 1.251] | Pass | None |
| p95 (ms) | 1.462271 [1.446584, 1.682917] | 1.587500 [1.577167, 1.750334] | 0.924 [0.914, 0.949] | Pass | None |
| CPU per valid response (ms) | 0.066617 [0.065497, 0.075595] | 0.058846 [0.058228, 0.063955] | 1.136 [1.119, 1.156] | Pass | None |
| End RSS (bytes) | 87023616.000000 [86196224.000000, 88031232.000000] | 115146752.000000 [114409472.000000, 127811584.000000] | 0.757 [0.680, 0.762] | Pass | None |
| CPU through first health (ms) | 46.291229 [44.877125, 52.846083] | 70.499792 [67.556666, 73.625958] | 0.660 [0.648, 0.692] | Pass | None |
| CPU through all paths (ms) | 56.432417 [48.058583, 78.453375] | 78.772374 [76.315416, 82.803333] | 0.709 [0.694, 0.724] | Pass | None |
| Peak RSS through load (bytes) | 87023616.000000 [86196224.000000, 88031232.000000] | 115146752.000000 [114409472.000000, 127811584.000000] | 0.757 [0.680, 0.762] | Pass | None |
| Peak RSS before shutdown (bytes) | 87023616.000000 [86196224.000000, 88031232.000000] | 115146752.000000 [114409472.000000, 127811584.000000] | 0.757 [0.680, 0.762] | Pass | None |

### cpp-trace-jit — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 49.892291 [44.489250, 70.786833] | 67.435750 [60.862917, 99.119417] | 0.711 [0.537, 0.885] | Pass | None |
| All paths ready (ms) | 57.964729 [51.943083, 78.521417] | 78.068792 [71.237375, 109.240458] | 0.731 [0.559, 0.873] | Pass | None |
| Throughput (requests/s) | 19288.858795 [17238.853340, 19612.790133] | 17504.920991 [15985.991476, 17759.108897] | 1.097 [1.091, 1.109] | Pass | None |
| p95 (ms) | 1.651375 [1.640167, 1.844416] | 1.594604 [1.573750, 1.760167] | 1.043 [1.034, 1.047] | Pass | None |
| CPU per valid response (ms) | 0.069856 [0.068955, 0.078686] | 0.059003 [0.058269, 0.064408] | 1.190 [1.179, 1.212] | Pass | None |
| End RSS (bytes) | 50651136.000000 [50462720.000000, 50872320.000000] | 114876416.000000 [114425856.000000, 115228672.000000] | 0.441 [0.440, 0.442] | Pass | None |
| CPU through first health (ms) | 43.192833 [40.962666, 47.866416] | 71.211708 [68.042708, 74.441041] | 0.604 [0.587, 0.645] | Pass | None |
| CPU through all paths (ms) | 46.304625 [44.029166, 51.130083] | 80.445604 [76.942875, 83.398583] | 0.574 [0.561, 0.613] | Pass | None |
| Peak RSS through load (bytes) | 50651136.000000 [50462720.000000, 50872320.000000] | 114876416.000000 [114425856.000000, 115228672.000000] | 0.441 [0.440, 0.442] | Pass | None |
| Peak RSS before shutdown (bytes) | 50651136.000000 [50462720.000000, 50872320.000000] | 114876416.000000 [114425856.000000, 115228672.000000] | 0.441 [0.440, 0.442] | Pass | None |

### cpp-whole-program-aot — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 56.618271 [49.158791, 75.872083] | 66.587688 [60.502125, 98.813375] | 0.847 [0.606, 0.922] | Pass | None |
| All paths ready (ms) | 63.869062 [56.520666, 83.126375] | 77.100625 [70.853375, 109.269042] | 0.824 [0.615, 0.897] | Pass | None |
| Throughput (requests/s) | 20907.317029 [18303.592423, 21018.791174] | 17616.363094 [16073.032108, 17798.582121] | 1.181 [1.162, 1.186] | Pass | None |
| p95 (ms) | 1.543250 [1.539250, 1.758500] | 1.584396 [1.571667, 1.754292] | 0.978 [0.976, 0.994] | Pass | None |
| CPU per valid response (ms) | 0.065598 [0.065271, 0.074509] | 0.058636 [0.058044, 0.064152] | 1.125 [1.122, 1.147] | Pass | None |
| End RSS (bytes) | 54239232.000000 [54149120.000000, 54378496.000000] | 114991104.000000 [114622464.000000, 128090112.000000] | 0.472 [0.448, 0.473] | Pass | None |
| CPU through first health (ms) | 49.420771 [46.974500, 54.411000] | 70.877208 [67.650916, 75.579791] | 0.685 [0.665, 0.718] | Pass | None |
| CPU through all paths (ms) | 52.058166 [49.549500, 56.998625] | 80.389666 [76.282416, 84.931541] | 0.638 [0.626, 0.668] | Pass | None |
| Peak RSS through load (bytes) | 54239232.000000 [54149120.000000, 54378496.000000] | 114991104.000000 [114622464.000000, 128090112.000000] | 0.472 [0.448, 0.473] | Pass | None |
| Peak RSS before shutdown (bytes) | 54239232.000000 [54149120.000000, 54378496.000000] | 114991104.000000 [114622464.000000, 128090112.000000] | 0.472 [0.448, 0.473] | Pass | None |

### cpp-native-baseline — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 45.707145 [44.306125, 81.504166] | 66.789625 [60.036208, 103.641166] | 0.714 [0.575, 0.757] | Pass | None |
| All paths ready (ms) | 106.745020 [103.587458, 145.585625] | 144.176104 [137.054541, 184.545958] | 0.753 [0.666, 0.775] | Pass | None |
| Throughput (requests/s) | 3211.026212 [3028.447838, 3341.143581] | 2658.198585 [2425.491062, 2758.873460] | 1.200 [1.184, 1.226] | Pass | None |
| p95 (ms) | 6.116625 [5.882709, 6.407959] | 10.144875 [9.872209, 11.276417] | 0.598 [0.574, 0.620] | Pass | None |
| CPU per valid response (ms) | 0.378065 [0.365027, 0.389927] | 0.351288 [0.340095, 0.376883] | 1.062 [1.047, 1.083] | Pass | None |
| End RSS (bytes) | 48267264.000000 [48070656.000000, 48381952.000000] | 99753984.000000 [99434496.000000, 99827712.000000] | 0.484 [0.483, 0.485] | Pass | None |
| CPU through first health (ms) | 42.909104 [41.296166, 49.797833] | 69.939249 [67.214666, 76.917916] | 0.610 [0.593, 0.639] | Pass | None |
| CPU through all paths (ms) | 98.247250 [95.794416, 108.347291] | 149.218771 [146.822041, 159.613250] | 0.654 [0.643, 0.671] | Pass | None |
| Peak RSS through load (bytes) | 48267264.000000 [48070656.000000, 48381952.000000] | 99753984.000000 [99434496.000000, 99827712.000000] | 0.484 [0.483, 0.485] | Pass | None |
| Peak RSS before shutdown (bytes) | 48398336.000000 [48168960.000000, 48463872.000000] | 99770368.000000 [99467264.000000, 99860480.000000] | 0.485 [0.484, 0.486] | Pass | None |

### cpp-typed-slot-interpreter — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 44.512312 [43.635583, 49.131375] | 60.798812 [59.837375, 67.594791] | 0.737 [0.671, 0.787] | Pass | None |
| All paths ready (ms) | 104.079499 [102.870083, 110.652167] | 138.402500 [137.148541, 145.545625] | 0.751 [0.723, 0.780] | Pass | None |
| Throughput (requests/s) | 3255.031723 [3196.752440, 3329.663998] | 2738.633867 [2705.269754, 2793.973381] | 1.184 [1.173, 1.199] | Pass | None |
| p95 (ms) | 6.017021 [5.947875, 6.253250] | 9.838354 [9.637042, 9.957500] | 0.616 [0.608, 0.628] | Pass | None |
| CPU per valid response (ms) | 0.375808 [0.371984, 0.385993] | 0.340926 [0.334989, 0.347385] | 1.105 [1.097, 1.115] | Pass | None |
| End RSS (bytes) | 47464448.000000 [47382528.000000, 47644672.000000] | 99819520.000000 [99647488.000000, 100089856.000000] | 0.476 [0.475, 0.477] | Pass | None |
| CPU through first health (ms) | 40.796625 [40.048916, 43.390291] | 68.524354 [67.811083, 70.716166] | 0.591 [0.587, 0.606] | Pass | None |
| CPU through all paths (ms) | 94.933604 [94.177208, 98.051291] | 148.862020 [146.432750, 150.378041] | 0.637 [0.632, 0.648] | Pass | None |
| Peak RSS through load (bytes) | 47464448.000000 [47382528.000000, 47644672.000000] | 99819520.000000 [99647488.000000, 100089856.000000] | 0.476 [0.475, 0.477] | Pass | None |
| Peak RSS before shutdown (bytes) | 47562752.000000 [47497216.000000, 47759360.000000] | 99827712.000000 [99680256.000000, 100106240.000000] | 0.477 [0.476, 0.478] | Pass | None |

### cpp-tiered-jit — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 44.512062 [43.691500, 50.042041] | 63.034042 [60.195291, 67.583458] | 0.728 [0.676, 0.750] | Pass | None |
| All paths ready (ms) | 104.794438 [103.396958, 112.550083] | 139.928896 [136.754583, 144.219750] | 0.758 [0.734, 0.779] | Pass | None |
| Throughput (requests/s) | 3340.099459 [3259.649722, 3404.223642] | 2692.868865 [2654.748703, 2741.992930] | 1.243 [1.225, 1.255] | Pass | None |
| p95 (ms) | 5.978312 [5.854792, 6.052166] | 10.043167 [9.884667, 10.182958] | 0.595 [0.590, 0.602] | Pass | None |
| CPU per valid response (ms) | 0.387507 [0.383275, 0.393452] | 0.347971 [0.339522, 0.352674] | 1.118 [1.104, 1.125] | Pass | None |
| End RSS (bytes) | 100466688.000000 [98910208.000000, 101122048.000000] | 99737600.000000 [99385344.000000, 100171776.000000] | 1.007 [1.003, 1.010] | Pass | None |
| CPU through first health (ms) | 45.797249 [44.259500, 47.830333] | 68.361291 [66.750625, 71.932083] | 0.664 [0.654, 0.690] | Pass | None |
| CPU through all paths (ms) | 113.398396 [112.305166, 123.270041] | 147.424020 [145.731375, 151.907875] | 0.765 [0.760, 0.779] | Pass | None |
| Peak RSS through load (bytes) | 100466688.000000 [98910208.000000, 101122048.000000] | 99737600.000000 [99385344.000000, 100171776.000000] | 1.007 [1.003, 1.010] | Pass | None |
| Peak RSS before shutdown (bytes) | 100507648.000000 [98910208.000000, 101154816.000000] | 99770368.000000 [99434496.000000, 100188160.000000] | 1.007 [1.003, 1.009] | Pass | None |

### cpp-trace-jit — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 44.427813 [42.929959, 50.525875] | 63.534396 [59.183666, 67.213875] | 0.740 [0.665, 0.745] | Pass | None |
| All paths ready (ms) | 103.768417 [102.538542, 112.285083] | 140.515938 [136.656666, 146.567167] | 0.756 [0.722, 0.763] | Pass | None |
| Throughput (requests/s) | 3229.989714 [1684.639205, 3334.664003] | 2674.650014 [1514.946519, 2720.717498] | 1.211 [1.191, 1.231] | Pass | None |
| p95 (ms) | 6.031521 [5.833958, 18.759750] | 10.104396 [9.845083, 23.797167] | 0.601 [0.579, 0.609] | Pass | None |
| CPU per valid response (ms) | 0.382389 [0.374308, 0.389731] | 0.347890 [0.340892, 0.352063] | 1.097 [1.080, 1.119] | Pass | None |
| End RSS (bytes) | 50012160.000000 [49905664.000000, 50331648.000000] | 99704832.000000 [99319808.000000, 100007936.000000] | 0.501 [0.500, 0.503] | Pass | None |
| CPU through first health (ms) | 41.048104 [40.682791, 43.757583] | 68.473291 [67.169791, 71.249041] | 0.602 [0.579, 0.613] | Pass | None |
| CPU through all paths (ms) | 95.276041 [94.702666, 98.402250] | 147.988875 [146.589041, 151.397375] | 0.647 [0.632, 0.654] | Pass | None |
| Peak RSS through load (bytes) | 50012160.000000 [49905664.000000, 50331648.000000] | 99704832.000000 [99319808.000000, 100007936.000000] | 0.501 [0.500, 0.503] | Pass | None |
| Peak RSS before shutdown (bytes) | 50135040.000000 [49987584.000000, 50413568.000000] | 99745792.000000 [99352576.000000, 100040704.000000] | 0.502 [0.501, 0.504] | Pass | None |

### cpp-whole-program-aot — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 51.715041 [49.574208, 55.923750] | 63.352458 [59.722500, 67.764875] | 0.827 [0.772, 0.851] | Pass | None |
| All paths ready (ms) | 109.953167 [106.665875, 117.139542] | 140.252729 [136.126583, 144.703792] | 0.788 [0.764, 0.808] | Pass | None |
| Throughput (requests/s) | 2182.911605 [1452.417302, 3268.496130] | 1711.855088 [1285.367186, 2689.695450] | 1.288 [0.852, 1.560] | Pass | None |
| p95 (ms) | 7.164312 [6.063500, 31.871625] | 13.983291 [9.859958, 56.598625] | 0.570 [0.329, 0.751] | Pass | 3 |
| CPU per valid response (ms) | 0.372419 [0.365348, 0.381224] | 0.349226 [0.343186, 0.353221] | 1.070 [1.059, 1.083] | Pass | None |
| End RSS (bytes) | 54124544.000000 [53903360.000000, 54247424.000000] | 99696640.000000 [98959360.000000, 100122624.000000] | 0.543 [0.541, 0.545] | Pass | None |
| CPU through first health (ms) | 47.423125 [46.805291, 49.302958] | 69.383312 [67.605166, 70.411375] | 0.685 [0.677, 0.708] | Pass | None |
| CPU through all paths (ms) | 100.268374 [99.319750, 103.316125] | 148.563458 [146.609583, 149.806375] | 0.676 [0.671, 0.686] | Pass | None |
| Peak RSS through load (bytes) | 54124544.000000 [53903360.000000, 54247424.000000] | 99696640.000000 [98959360.000000, 100122624.000000] | 0.543 [0.541, 0.545] | Pass | None |
| Peak RSS before shutdown (bytes) | 54157312.000000 [53936128.000000, 54280192.000000] | 99729408.000000 [98959360.000000, 100253696.000000] | 0.543 [0.542, 0.545] | Pass | None |

## Evidence and limits

Evidence: `docs/plan/evidence/cpp-compiler-publication-node-retry-1-2026-10-04/`.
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
zig-out/tools/node-fixed-comparator-v24.21.0/bin/node docs/plan/evidence/cpp-compiler-publication-node-retry-1-2026-10-04/qualify.mjs
```

Fresh acquisition must use a new sibling evidence directory and retained run roots.
Copy acquire.py and qualify.mjs there; retain the pinned products, receipts and
helpers. The driver refuses to overwrite existing reports. Record fresh source and
binary identities after any rebuild or workload/contract change.
