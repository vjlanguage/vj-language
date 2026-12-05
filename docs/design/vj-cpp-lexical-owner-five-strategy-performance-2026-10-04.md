# Five C++ strategies: lexical owner generation performance

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Independently replayed October 2026 workload generation.
> Its strategy recommendation is historical and does not define current product routing.

## Qualified scope

This is a completed comparison of the five actual C++ ReleaseFast products on
macOS ARM64. Each strategy ran ten VJ/Node pairs for a fixed 19-route public-read
workload (120,000 requests per process) and authenticated persisted category edits
(10,000 requests per process), at concurrency 16. Total: 100 pairs, 200 measured
application processes, 12 million read responses and one million write responses.
The SQLite contract was rollback-full: DELETE journal, synchronous FULL, persisted
database, and no autocheckpoint. Every response passed status, header and body
checks. The write producer verified committed state before and after shutdown;
post-acquisition replay also read the final retained database for every write cohort.

All measured VJ invocations used ordinary `vj run --sqlite-profile=rollback-full app.vj`
on the selected product, eager startup policy, and an empty source cache. No prepared
image or benchmark-only execution path was used. Node v24.21.0 ran the pinned equivalent
application. This is cold source/process evidence; it is not a cold filesystem claim.
Valid-artifact hot startup, other storage profiles, complete application differential
parity, other platforms and default product cutover remain unqualified.

The build default is still `legacy` in `build/options.zig`; the measured C++ products
were selected explicitly with `-Dcpp-solution=<strategy>`. Ordinary source execution
inside these products is qualified, not a default-build switch.

## Median paired ratios

All ratios are VJ / Node. Lower is better for costs; higher is better for throughput.
Acceptance thresholds are costs <= 2 and throughput >= 0.5. A passing bootstrap median
interval does not erase an individual failed pair.

| Strategy | Workload | First health | Throughput | p95 | CPU/response | Peak RSS |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | public-read | 0.724 | 1.170 | 0.979 | 1.131 | 0.426 |
| cpp-typed-slot-interpreter | public-read | 0.710 | 1.116 | 1.027 | 1.196 | 0.419 |
| cpp-tiered-jit | public-read | 0.696 | 1.213 | 0.950 | 1.157 | 0.758 |
| cpp-trace-jit | public-read | 0.678 | 1.084 | 1.053 | 1.226 | 0.440 |
| cpp-whole-program-aot | public-read | 0.827 | 1.160 | 0.994 | 1.151 | 0.470 |
| cpp-native-baseline | category-edit | 0.691 | 1.211 | 0.602 | 1.075 | 0.486 |
| cpp-typed-slot-interpreter | category-edit | 0.736 | 1.202 | 0.601 | 1.102 | 0.477 |
| cpp-tiered-jit | category-edit | 0.736 | 1.242 | 0.597 | 1.133 | 1.007 |
| cpp-trace-jit | category-edit | 0.725 | 1.221 | 0.620 | 1.116 | 0.504 |
| cpp-whole-program-aot | category-edit | 0.856 | 1.168 | 0.621 | 1.077 | 0.543 |

## Retained individual failures

| Strategy/workload | Pair | Metric | VJ | Node | VJ/Node |
| --- | ---: | --- | ---: | ---: | ---: |
| cpp-tiered-jit/category-edit | 10 | Throughput (requests/s) | 1222.739 | 2815.442 | 0.434 |
| cpp-tiered-jit/category-edit | 10 | p95 (ms) | 64.011 | 9.646 | 6.636 |
| cpp-whole-program-aot/category-edit | 3 | p95 (ms) | 63.972 | 11.671 | 5.481 |
| cpp-whole-program-aot/category-edit | 4 | p95 (ms) | 28.529 | 11.871 | 2.403 |

All bootstrap median confidence gates pass. Tiered pair 10 nevertheless fails both
throughput and p95; AOT pairs 3 and 4 fail p95. Native, Typed and Trace have no individual
threshold failures in this acquired matrix. Do not label Tiered or AOT stable from
their passing medians alone.

Tiered write pair 10 has 8.178 s VJ load wall time and 3.827 s server CPU, versus
3.552 s and 3.274 s for Node. The CPU difference does not explain the entire wall-time
gap. VJ p95/p99 are approximately 64/128 ms. AOT write pair 3 also has a roughly 64 ms
p95, while Node has 64 ms-scale p99 delays. This is a measured attribution gap; it
does not establish whether filesystem waits, scheduling, compilation or another
mechanism caused the delays. Separate diagnostics and controlled reruns are required.

The October report selected Native as its candidate for the next product
integration gate because it had no individual failure in these two workloads.
That scoped decision did not establish a universal strategy winner or current
product routing. The [current architecture map](vj-current-architecture-2026-11-09.md)
owns product selection. The retained Tiered and AOT tail failures remain
unresolved; this report makes no claim about their current cause.

## Absolute values, variation and confidence intervals

Each entry reports the median [minimum, maximum] of ten runs. Ratios are paired
medians with deterministic 95% bootstrap confidence intervals (10,000 resamples,
seed 20260927). Absolute medians divided together need not equal the paired median.
P95 and end RSS are authenticated producer measurements; raw task CPU and peak RSS
are recomputed from retained ticks and memory snapshots. No samples were dropped.

### cpp-native-baseline — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Individual failed pairs |
| --- | ---: | ---: | ---: | --- |
| First valid health (ms) | 49.514 [41.916, 71.396] | 67.593 [59.097, 98.645] | 0.724 [0.496, 1.056] | None |
| All paths ready (ms) | 56.888 [52.031, 79.667] | 78.007 [68.680, 108.924] | 0.749 [0.516, 1.010] | None |
| Throughput (requests/s) | 20644.970 [17755.272, 21001.270] | 17657.186 [16114.499, 17803.510] | 1.170 [1.162, 1.186] | None |
| p95 (ms) | 1.547 [1.540, 1.808] | 1.580 [1.570, 1.748] | 0.979 [0.974, 0.982] | None |
| CPU per valid response (ms) | 0.066 [0.065, 0.077] | 0.058 [0.058, 0.064] | 1.131 [1.118, 1.137] | None |
| End RSS (bytes) | 48,857,088 [48,824,320, 49,233,920] | 114,876,416 [114,491,392, 128,253,952] | 0.426 [0.404, 0.427] | None |
| CPU through first health (ms) | 43.399 [40.161, 47.896] | 71.328 [65.502, 75.917] | 0.629 [0.576, 0.671] | None |
| CPU through all paths (ms) | 47.040 [43.953, 51.620] | 80.535 [73.039, 85.109] | 0.610 [0.556, 0.642] | None |
| Peak RSS through load (bytes) | 48,857,088 [48,824,320, 49,233,920] | 114,876,416 [114,491,392, 128,253,952] | 0.426 [0.404, 0.427] | None |
| Peak RSS before shutdown (bytes) | 48,857,088 [48,824,320, 49,233,920] | 114,876,416 [114,491,392, 128,253,952] | 0.426 [0.404, 0.427] | None |

### cpp-typed-slot-interpreter — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Individual failed pairs |
| --- | ---: | ---: | ---: | --- |
| First valid health (ms) | 44.786 [43.039, 48.167] | 63.501 [59.720, 68.094] | 0.710 [0.666, 0.741] | None |
| All paths ready (ms) | 52.090 [49.923, 57.615] | 73.696 [69.895, 78.122] | 0.715 [0.675, 0.745] | None |
| Throughput (requests/s) | 18025.591 [17512.535, 18117.745] | 16147.058 [16084.498, 16224.143] | 1.116 [1.112, 1.120] | None |
| p95 (ms) | 1.791 [1.784, 1.808] | 1.745 [1.740, 1.751] | 1.027 [1.022, 1.030] | None |
| CPU per valid response (ms) | 0.076 [0.076, 0.077] | 0.064 [0.063, 0.064] | 1.196 [1.191, 1.199] | None |
| End RSS (bytes) | 48,275,456 [48,119,808, 48,480,256] | 115,073,024 [114,622,464, 115,277,824] | 0.419 [0.419, 0.421] | None |
| CPU through first health (ms) | 40.857 [40.198, 43.032] | 68.943 [66.971, 70.056] | 0.594 [0.586, 0.609] | None |
| CPU through all paths (ms) | 43.591 [42.805, 46.138] | 77.138 [74.758, 78.979] | 0.567 [0.557, 0.580] | None |
| Peak RSS through load (bytes) | 48,275,456 [48,119,808, 48,480,256] | 115,073,024 [114,622,464, 115,277,824] | 0.419 [0.419, 0.421] | None |
| Peak RSS before shutdown (bytes) | 48,275,456 [48,119,808, 48,480,256] | 115,073,024 [114,622,464, 115,277,824] | 0.419 [0.419, 0.421] | None |

### cpp-tiered-jit — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Individual failed pairs |
| --- | ---: | ---: | ---: | --- |
| First valid health (ms) | 45.022 [42.842, 50.612] | 67.552 [59.455, 73.295] | 0.696 [0.651, 0.735] | None |
| All paths ready (ms) | 52.711 [50.647, 60.369] | 77.821 [69.311, 82.639] | 0.704 [0.663, 0.739] | None |
| Throughput (requests/s) | 19424.405 [16182.178, 19597.695] | 15973.461 [15676.612, 16171.775] | 1.213 [1.207, 1.228] | None |
| p95 (ms) | 1.671 [1.656, 1.705] | 1.761 [1.736, 1.801] | 0.950 [0.939, 0.954] | None |
| CPU per valid response (ms) | 0.074 [0.074, 0.076] | 0.064 [0.064, 0.066] | 1.157 [1.144, 1.160] | None |
| End RSS (bytes) | 87,220,224 [86,392,832, 87,670,784] | 115,122,176 [114,589,696, 127,877,120] | 0.758 [0.752, 0.760] | None |
| CPU through first health (ms) | 46.270 [44.092, 48.451] | 70.719 [67.300, 77.312] | 0.656 [0.636, 0.671] | None |
| CPU through all paths (ms) | 56.484 [47.051, 58.231] | 79.603 [75.380, 85.469] | 0.711 [0.679, 0.726] | None |
| Peak RSS through load (bytes) | 87,220,224 [86,392,832, 87,670,784] | 115,122,176 [114,589,696, 127,877,120] | 0.758 [0.752, 0.760] | None |
| Peak RSS before shutdown (bytes) | 87,220,224 [86,392,832, 87,670,784] | 115,122,176 [114,589,696, 127,877,120] | 0.758 [0.752, 0.760] | None |

### cpp-trace-jit — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Individual failed pairs |
| --- | ---: | ---: | ---: | --- |
| First valid health (ms) | 44.293 [43.221, 48.848] | 66.298 [60.771, 74.510] | 0.678 [0.652, 0.703] | None |
| All paths ready (ms) | 51.760 [50.565, 60.063] | 76.535 [70.569, 85.191] | 0.687 [0.662, 0.706] | None |
| Throughput (requests/s) | 17508.772 [16595.315, 17636.205] | 16057.635 [15478.972, 16186.404] | 1.084 [1.079, 1.096] | None |
| p95 (ms) | 1.839 [1.829, 1.921] | 1.757 [1.743, 1.817] | 1.053 [1.045, 1.054] | None |
| CPU per valid response (ms) | 0.078 [0.078, 0.082] | 0.064 [0.064, 0.066] | 1.226 [1.214, 1.229] | None |
| End RSS (bytes) | 50,585,600 [50,413,568, 50,839,552] | 115,015,680 [114,491,392, 127,582,208] | 0.440 [0.398, 0.441] | None |
| CPU through first health (ms) | 41.121 [40.535, 44.538] | 70.046 [67.206, 75.055] | 0.603 [0.580, 0.608] | None |
| CPU through all paths (ms) | 44.084 [43.221, 47.923] | 78.525 [75.826, 83.700] | 0.569 [0.554, 0.579] | None |
| Peak RSS through load (bytes) | 50,585,600 [50,413,568, 50,839,552] | 115,015,680 [114,491,392, 127,549,440] | 0.440 [0.398, 0.441] | None |
| Peak RSS before shutdown (bytes) | 50,585,600 [50,413,568, 50,839,552] | 115,015,680 [114,491,392, 127,582,208] | 0.440 [0.398, 0.441] | None |

### cpp-whole-program-aot — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Individual failed pairs |
| --- | ---: | ---: | ---: | --- |
| First valid health (ms) | 50.512 [48.835, 55.967] | 60.974 [59.335, 67.694] | 0.827 [0.802, 0.878] | None |
| All paths ready (ms) | 57.201 [55.715, 65.516] | 70.924 [69.037, 78.580] | 0.804 [0.787, 0.850] | None |
| Throughput (requests/s) | 18672.117 [18355.628, 18726.362] | 16112.015 [16043.797, 16184.981] | 1.160 [1.156, 1.162] | None |
| p95 (ms) | 1.738 [1.735, 1.754] | 1.749 [1.744, 1.758] | 0.994 [0.991, 0.996] | None |
| CPU per valid response (ms) | 0.074 [0.073, 0.074] | 0.064 [0.064, 0.064] | 1.151 [1.149, 1.155] | None |
| End RSS (bytes) | 54,124,544 [54,034,432, 54,476,800] | 115,130,368 [114,229,248, 128,122,880] | 0.470 [0.469, 0.472] | None |
| CPU through first health (ms) | 47.114 [46.606, 49.930] | 68.628 [66.712, 70.592] | 0.688 [0.681, 0.705] | None |
| CPU through all paths (ms) | 49.528 [49.061, 52.759] | 77.143 [74.342, 79.640] | 0.643 [0.638, 0.662] | None |
| Peak RSS through load (bytes) | 54,124,544 [54,034,432, 54,476,800] | 115,130,368 [114,229,248, 128,122,880] | 0.470 [0.469, 0.472] | None |
| Peak RSS before shutdown (bytes) | 54,124,544 [54,034,432, 54,476,800] | 115,130,368 [114,229,248, 128,122,880] | 0.470 [0.469, 0.472] | None |

### cpp-native-baseline — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Individual failed pairs |
| --- | ---: | ---: | ---: | --- |
| First valid health (ms) | 45.035 [43.972, 77.531] | 65.578 [60.246, 118.119] | 0.691 [0.666, 0.767] | None |
| All paths ready (ms) | 103.755 [102.287, 139.540] | 141.974 [137.424, 199.578] | 0.729 [0.721, 0.764] | None |
| Throughput (requests/s) | 3425.956 [3138.033, 3461.880] | 2810.881 [2630.319, 2856.667] | 1.211 [1.191, 1.221] | None |
| p95 (ms) | 5.842 [5.752, 6.058] | 9.621 [9.482, 10.362] | 0.602 [0.587, 0.612] | None |
| CPU per valid response (ms) | 0.357 [0.353, 0.384] | 0.332 [0.328, 0.359] | 1.075 [1.069, 1.086] | None |
| End RSS (bytes) | 48,439,296 [48,218,112, 48,562,176] | 99,803,136 [99,418,112, 100,204,544] | 0.486 [0.483, 0.486] | None |
| CPU through first health (ms) | 41.696 [41.102, 48.821] | 68.858 [67.203, 76.658] | 0.607 [0.603, 0.614] | None |
| CPU through all paths (ms) | 95.537 [94.016, 105.721] | 148.358 [146.579, 160.050] | 0.646 [0.639, 0.650] | None |
| Peak RSS through load (bytes) | 48,439,296 [48,218,112, 48,562,176] | 99,803,136 [99,418,112, 100,204,544] | 0.486 [0.483, 0.486] | None |
| Peak RSS before shutdown (bytes) | 48,603,136 [48,365,568, 48,742,400] | 99,819,520 [99,434,496, 100,220,928] | 0.487 [0.485, 0.488] | None |

### cpp-typed-slot-interpreter — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Individual failed pairs |
| --- | ---: | ---: | ---: | --- |
| First valid health (ms) | 44.127 [43.270, 56.299] | 59.953 [59.075, 73.418] | 0.736 [0.711, 0.751] | None |
| All paths ready (ms) | 101.946 [101.183, 117.155] | 136.196 [134.825, 149.918] | 0.747 [0.739, 0.761] | None |
| Throughput (requests/s) | 3421.671 [3301.801, 3454.762] | 2844.314 [2674.186, 2873.025] | 1.202 [1.193, 1.208] | None |
| p95 (ms) | 5.735 [5.658, 5.847] | 9.573 [9.397, 9.737] | 0.601 [0.589, 0.605] | None |
| CPU per valid response (ms) | 0.361 [0.359, 0.365] | 0.328 [0.325, 0.333] | 1.102 [1.097, 1.105] | None |
| End RSS (bytes) | 47,595,520 [47,546,368, 47,857,664] | 99,696,640 [99,467,264, 100,057,088] | 0.477 [0.477, 0.479] | None |
| CPU through first health (ms) | 40.588 [40.077, 43.818] | 67.801 [66.166, 70.044] | 0.600 [0.593, 0.608] | None |
| CPU through all paths (ms) | 93.399 [92.741, 97.115] | 146.580 [144.290, 148.933] | 0.636 [0.634, 0.644] | None |
| Peak RSS through load (bytes) | 47,595,520 [47,546,368, 47,857,664] | 99,696,640 [99,467,264, 100,057,088] | 0.477 [0.477, 0.479] | None |
| Peak RSS before shutdown (bytes) | 47,652,864 [47,628,288, 47,955,968] | 99,770,368 [99,516,416, 100,089,856] | 0.478 [0.477, 0.480] | None |

### cpp-tiered-jit — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Individual failed pairs |
| --- | ---: | ---: | ---: | --- |
| First valid health (ms) | 44.466 [43.029, 55.985] | 60.486 [59.560, 64.925] | 0.736 [0.709, 0.761] | None |
| All paths ready (ms) | 103.841 [102.094, 118.779] | 137.162 [135.926, 143.939] | 0.757 [0.745, 0.773] | None |
| Throughput (requests/s) | 3537.444 [1222.739, 3609.857] | 2833.604 [2815.442, 2852.272] | 1.242 [1.227, 1.262] | 10 |
| p95 (ms) | 5.702 [5.592, 64.011] | 9.594 [9.458, 9.682] | 0.597 [0.591, 0.603] | 10 |
| CPU per valid response (ms) | 0.371 [0.365, 0.383] | 0.329 [0.327, 0.331] | 1.133 [1.116, 1.143] | None |
| End RSS (bytes) | 100,171,776 [98,697,216, 101,072,896] | 99,549,184 [98,828,288, 99,860,480] | 1.007 [0.999, 1.014] | None |
| CPU through first health (ms) | 45.415 [44.200, 47.082] | 67.882 [66.512, 68.777] | 0.679 [0.658, 0.689] | None |
| CPU through all paths (ms) | 112.051 [110.904, 117.079] | 147.420 [145.385, 148.253] | 0.760 [0.756, 0.770] | None |
| Peak RSS through load (bytes) | 100,171,776 [98,697,216, 101,072,896] | 99,549,184 [98,828,288, 99,860,480] | 1.007 [0.999, 1.014] | None |
| Peak RSS before shutdown (bytes) | 100,229,120 [98,697,216, 101,138,432] | 99,590,144 [98,861,056, 99,893,248] | 1.007 [0.999, 1.014] | None |

### cpp-trace-jit — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Individual failed pairs |
| --- | ---: | ---: | ---: | --- |
| First valid health (ms) | 45.554 [42.777, 54.429] | 60.811 [59.482, 68.112] | 0.725 [0.677, 0.806] | None |
| All paths ready (ms) | 104.205 [100.183, 113.889] | 137.374 [135.884, 146.157] | 0.744 [0.725, 0.776] | None |
| Throughput (requests/s) | 2348.775 [1670.991, 3407.192] | 2104.374 [1473.632, 2855.822] | 1.221 [1.004, 1.367] | None |
| p95 (ms) | 7.348 [5.798, 12.019] | 11.792 [9.504, 19.182] | 0.620 [0.564, 0.791] | None |
| CPU per valid response (ms) | 0.368 [0.365, 0.373] | 0.331 [0.326, 0.336] | 1.116 [1.106, 1.120] | None |
| End RSS (bytes) | 50,192,384 [49,905,664, 50,511,872] | 99,729,408 [92,700,672, 100,335,616] | 0.504 [0.502, 0.506] | None |
| CPU through first health (ms) | 40.787 [40.421, 43.882] | 67.757 [67.056, 70.577] | 0.600 [0.590, 0.618] | None |
| CPU through all paths (ms) | 93.749 [92.828, 97.046] | 146.603 [145.687, 151.264] | 0.638 [0.629, 0.654] | None |
| Peak RSS through load (bytes) | 50,192,384 [49,905,664, 50,511,872] | 99,729,408 [92,700,672, 100,335,616] | 0.504 [0.502, 0.506] | None |
| Peak RSS before shutdown (bytes) | 50,298,880 [50,003,968, 50,642,944] | 99,762,176 [92,733,440, 100,352,000] | 0.505 [0.503, 0.507] | None |

### cpp-whole-program-aot — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Individual failed pairs |
| --- | ---: | ---: | ---: | --- |
| First valid health (ms) | 51.360 [48.915, 62.527] | 61.250 [59.217, 66.912] | 0.856 [0.772, 0.933] | None |
| All paths ready (ms) | 109.453 [106.349, 125.231] | 138.287 [135.624, 143.682] | 0.802 [0.760, 0.850] | None |
| Throughput (requests/s) | 2142.818 [1528.260, 2545.285] | 1712.385 [1432.147, 2806.600] | 1.168 [0.914, 1.348] | None |
| p95 (ms) | 8.224 [6.154, 63.972] | 12.751 [9.644, 55.136] | 0.621 [0.378, 1.533] | 3, 4 |
| CPU per valid response (ms) | 0.361 [0.356, 0.365] | 0.336 [0.330, 0.339] | 1.077 [1.062, 1.081] | None |
| End RSS (bytes) | 54,124,544 [53,854,208, 54,263,808] | 99,778,560 [93,061,120, 99,909,632] | 0.543 [0.542, 0.544] | None |
| CPU through first health (ms) | 47.279 [46.869, 50.765] | 68.428 [66.027, 72.116] | 0.708 [0.680, 0.733] | None |
| CPU through all paths (ms) | 100.255 [98.147, 106.082] | 147.522 [144.703, 152.148] | 0.687 [0.665, 0.703] | None |
| Peak RSS through load (bytes) | 54,124,544 [53,854,208, 54,263,808] | 99,778,560 [93,061,120, 99,909,632] | 0.543 [0.542, 0.544] | None |
| Peak RSS before shutdown (bytes) | 54,140,928 [53,870,592, 54,280,192] | 99,794,944 [93,077,504, 99,958,784] | 0.543 [0.542, 0.544] | None |

## Reproduction and evidence

Evidence: `docs/plan/evidence/cpp-lexical-module-node-retained-2026-10-04/`.
The acquisition driver, command/environment journal, frozen source hashes, product
build identities, copied runtime-input manifests, raw reports, process-group receipts,
retained databases, and post-acquisition qualifier are available there. The qualifier
passed on all ten cohorts and replays exact response readiness, execution paths,
storage diagnostics, pairing, clean shutdown, raw CPU/peak accounting, all seeded
summary values and confidence intervals, and final persisted category rows.

Five product builds and 60 ordinary positive/rejection source cases are qualified
in `cpp-lexical-module-products-2026-10-04`. Its authenticated source archive contains
7,093 C++/frontend/build/fixture files; the complete pin list also identifies unchanged
Rust/Cargo files. Runtime-input file hashes match their original immutable build receipts
and were rechecked after acquisition. The driver itself guarded executables and receipts
around each cohort, not every runtime-input file; that distinction is retained.

Replay the retained acquisition with the first command. For a fresh acquisition, copy
the driver and qualifier to a new sibling directory; the pinned products, helpers
and their original receipts must still be present and match. The driver refuses
to overwrite existing reports. Do not reuse the completed evidence directory.

```sh
zig-out/tools/node-fixed-comparator-v24.21.0/bin/node docs/plan/evidence/cpp-lexical-module-node-retained-2026-10-04/qualify.mjs

fresh_evidence="docs/plan/evidence/cpp-five-strategy-rerun-$(date -u +%Y%m%dT%H%M%SZ)"
mkdir "$fresh_evidence"
mkdir "$fresh_evidence/run-roots"
cp docs/plan/evidence/cpp-lexical-module-node-retained-2026-10-04/acquire.py "$fresh_evidence/"
cp docs/plan/evidence/cpp-lexical-module-node-retained-2026-10-04/qualify.mjs "$fresh_evidence/"
python3 "$fresh_evidence/acquire.py"
zig-out/tools/node-fixed-comparator-v24.21.0/bin/node "$fresh_evidence/qualify.mjs"
```

The fixture migrator is a separately pinned preexisting provisioner outside measured
startup; its build version is unknown. This result does not certify that provisioner
as the new engine. There is no matched before/after experiment attributing performance
improvement to the lexical semantic correction. Its correctness progress is qualified
separately. Broader semantics, default/REPL/build/debug routing, artifact startup and
the remaining tail failures require their owning acceptance gates.

The selected application, standard-library, benchmark and Node dependency source
bytes are additionally retained in `pinned-application-benchmark-source.tar.gz`:
13,073 files were independently read back from the archive and matched against
`source-pins.json`. `application-source-archive.json` records its hash and scope.
This archive complements the compiler archive; it is not a full toolchain export.
