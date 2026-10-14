# Five C++ strategies: checked program instance generation

## Qualified scope

Ten cohorts, 100 alternating VJ/Node pairs and 13 million validated responses
completed on macOS ARM64. Each selected C++ ReleaseFast product ran ten pairs for
19 fixed public-read routes (120,000 requests/process) and ten for authenticated
persisted category edits (10,000 requests/process), concurrency 16, rollback-full
SQLite (DELETE journal, synchronous FULL). Node v24.21.0 used the pinned equivalent
application. All runs use ordinary source execution, eager startup, empty source
cache, and no startup/tier/client trace or prepared image. This is cold source and
new-process evidence; it is not cold filesystem evidence.

The generation separates compilation-owned layout plans/checked tables/literal
bytes from instance-owned value arenas and bound execution views. All five products
passed 60 ordinary source cases; Native frontend and Release/ASan/UBSan value/literal
tests passed separately. No matched causal experiment attributes a speedup to this
owner split. Earlier generations retain their own results.

## Median paired VJ/Node ratios

Costs must be <= 2 and throughput >= 0.5. Passing median confidence intervals do
not erase individual failed pairs. Every failed pair is retained below.

| Strategy | Workload | First health | Throughput | p95 | CPU/response | Peak RSS |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | public-read | 0.638 | 1.188 | 0.974 | 1.116 | 0.427 |
| cpp-typed-slot-interpreter | public-read | 0.726 | 1.120 | 1.024 | 1.191 | 0.419 |
| cpp-tiered-jit | public-read | 0.744 | 1.205 | 0.959 | 1.166 | 0.761 |
| cpp-trace-jit | public-read | 0.728 | 1.083 | 1.054 | 1.226 | 0.442 |
| cpp-whole-program-aot | public-read | 0.842 | 1.162 | 0.992 | 1.151 | 0.473 |
| cpp-native-baseline | category-edit | 0.731 | 1.207 | 0.602 | 1.070 | 0.484 |
| cpp-typed-slot-interpreter | category-edit | 0.702 | 1.191 | 0.612 | 1.109 | 0.477 |
| cpp-tiered-jit | category-edit | 0.722 | 1.234 | 0.602 | 1.128 | 1.008 |
| cpp-trace-jit | category-edit | 0.743 | 1.190 | 0.613 | 1.115 | 0.504 |
| cpp-whole-program-aot | category-edit | 0.826 | 1.100 | 0.585 | 1.068 | 0.543 |

## Individual threshold failures

| Strategy/workload | Pair | Metric | VJ | Node | VJ/Node |
| --- | ---: | --- | ---: | ---: | ---: |
| trace-category-edit | 6 | Throughput (requests/s) | 1281.856491 | 2726.977160 | 0.470 |
| trace-category-edit | 6 | p95 (ms) | 35.182375 | 9.938334 | 3.540 |

There are 2 failed metric-pair entries. Strategies with no individual
threshold failures and passing median confidence gates in both acquired workloads:
cpp-native-baseline, cpp-typed-slot-interpreter, cpp-tiered-jit, cpp-whole-program-aot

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
| First valid health (ms) | 49.263625 [43.125834, 71.898375] | 68.129292 [65.836375, 98.585042] | 0.638 [0.486, 1.041] | Pass | None |
| All paths ready (ms) | 56.889750 [51.158250, 80.157875] | 78.102521 [76.020917, 108.888083] | 0.673 [0.510, 1.003] | Pass | None |
| Throughput (requests/s) | 20883.605716 [17823.009386, 20964.006700] | 17555.986539 [16244.872868, 17781.925358] | 1.188 [1.178, 1.195] | Pass | None |
| p95 (ms) | 1.545167 [1.541959, 1.795500] | 1.590979 [1.572834, 1.681791] | 0.974 [0.969, 0.979] | Pass | None |
| CPU per valid response (ms) | 0.065569 [0.065366, 0.076531] | 0.058813 [0.058142, 0.062725] | 1.116 [1.111, 1.125] | Pass | None |
| End RSS (bytes) | 49029120.000000 [48922624.000000, 49119232.000000] | 114827264.000000 [114130944.000000, 127434752.000000] | 0.427 [0.425, 0.428] | Pass | None |
| CPU through first health (ms) | 43.069916 [39.914791, 47.860583] | 71.756874 [66.488750, 75.309166] | 0.602 [0.583, 0.669] | Pass | None |
| CPU through all paths (ms) | 46.648916 [43.732416, 51.491458] | 80.793166 [74.709166, 83.651958] | 0.586 [0.565, 0.640] | Pass | None |
| Peak RSS through load (bytes) | 49029120.000000 [48922624.000000, 49119232.000000] | 114843648.000000 [114130944.000000, 127434752.000000] | 0.427 [0.425, 0.428] | Pass | None |
| Peak RSS before shutdown (bytes) | 49029120.000000 [48922624.000000, 49119232.000000] | 114843648.000000 [114130944.000000, 127434752.000000] | 0.427 [0.425, 0.428] | Pass | None |

### cpp-typed-slot-interpreter — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 45.136396 [42.935125, 49.914417] | 66.479583 [59.041875, 68.153875] | 0.726 [0.679, 0.743] | Pass | None |
| All paths ready (ms) | 52.053854 [50.145375, 57.929625] | 76.369749 [68.532416, 78.463625] | 0.729 [0.682, 0.747] | Pass | None |
| Throughput (requests/s) | 18067.194437 [17849.198811, 18108.158331] | 16110.296168 [16015.697519, 16171.673636] | 1.120 [1.115, 1.124] | Pass | None |
| p95 (ms) | 1.789541 [1.785250, 1.793042] | 1.750459 [1.742958, 1.758667] | 1.024 [1.020, 1.024] | Pass | None |
| CPU per valid response (ms) | 0.076081 [0.075856, 0.076617] | 0.063906 [0.063644, 0.064326] | 1.191 [1.186, 1.193] | Pass | None |
| End RSS (bytes) | 48095232.000000 [47808512.000000, 48283648.000000] | 114688000.000000 [114294784.000000, 115523584.000000] | 0.419 [0.418, 0.420] | Pass | None |
| CPU through first health (ms) | 40.672083 [40.451458, 43.241083] | 68.541875 [66.838750, 69.447583] | 0.598 [0.592, 0.611] | Pass | None |
| CPU through all paths (ms) | 43.373542 [43.036750, 46.127458] | 77.193791 [75.245125, 78.112041] | 0.570 [0.560, 0.578] | Pass | None |
| Peak RSS through load (bytes) | 48095232.000000 [47808512.000000, 48283648.000000] | 114688000.000000 [114294784.000000, 115523584.000000] | 0.419 [0.418, 0.420] | Pass | None |
| Peak RSS before shutdown (bytes) | 48095232.000000 [47808512.000000, 48283648.000000] | 114688000.000000 [114294784.000000, 115523584.000000] | 0.419 [0.418, 0.420] | Pass | None |

### cpp-tiered-jit — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 45.263688 [42.902417, 48.685084] | 61.119355 [58.506625, 67.447833] | 0.744 [0.688, 0.761] | Pass | None |
| All paths ready (ms) | 53.065105 [50.558375, 59.343125] | 71.147126 [68.364334, 77.485666] | 0.751 [0.698, 0.778] | Pass | None |
| Throughput (requests/s) | 19399.217682 [16452.996985, 19508.026802] | 16122.599763 [16065.312188, 16190.368420] | 1.205 [1.197, 1.208] | Pass | None |
| p95 (ms) | 1.675083 [1.666541, 1.683209] | 1.749084 [1.738458, 1.753916] | 0.959 [0.955, 0.961] | Pass | None |
| CPU per valid response (ms) | 0.074429 [0.074101, 0.075515] | 0.063853 [0.063442, 0.064190] | 1.166 [1.162, 1.172] | Pass | None |
| End RSS (bytes) | 87326720.000000 [86409216.000000, 87867392.000000] | 114950144.000000 [114212864.000000, 127860736.000000] | 0.761 [0.753, 0.764] | Pass | None |
| CPU through first health (ms) | 46.594937 [44.158625, 47.195375] | 67.841853 [66.380916, 69.813541] | 0.677 [0.662, 0.697] | Pass | None |
| CPU through all paths (ms) | 57.196791 [50.132333, 58.481500] | 75.934583 [74.357791, 78.498833] | 0.743 [0.719, 0.761] | Pass | None |
| Peak RSS through load (bytes) | 87326720.000000 [86409216.000000, 87867392.000000] | 114950144.000000 [114212864.000000, 127860736.000000] | 0.761 [0.753, 0.764] | Pass | None |
| Peak RSS before shutdown (bytes) | 87326720.000000 [86409216.000000, 87867392.000000] | 114950144.000000 [114212864.000000, 127860736.000000] | 0.761 [0.753, 0.764] | Pass | None |

### cpp-trace-jit — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 44.593583 [43.163667, 77.377208] | 60.424229 [59.154125, 67.213792] | 0.728 [0.672, 0.815] | Pass | None |
| All paths ready (ms) | 51.757646 [49.921417, 84.928750] | 70.407417 [68.498833, 77.283625] | 0.721 [0.681, 0.812] | Pass | None |
| Throughput (requests/s) | 17488.496157 [17235.691965, 17531.784653] | 16138.554505 [16076.859086, 16200.984827] | 1.083 [1.080, 1.086] | Pass | None |
| p95 (ms) | 1.840667 [1.837667, 1.861792] | 1.747083 [1.716458, 1.752833] | 1.054 [1.052, 1.055] | Pass | None |
| CPU per valid response (ms) | 0.078116 [0.078050, 0.078705] | 0.063813 [0.063619, 0.064144] | 1.226 [1.222, 1.227] | Pass | None |
| End RSS (bytes) | 50741248.000000 [50610176.000000, 50954240.000000] | 114786304.000000 [114327552.000000, 116113408.000000] | 0.442 [0.440, 0.443] | Pass | None |
| CPU through first health (ms) | 41.096646 [40.577250, 47.891291] | 67.560021 [66.661208, 70.449750] | 0.609 [0.600, 0.633] | Pass | None |
| CPU through all paths (ms) | 43.743166 [43.409500, 51.044416] | 76.290104 [74.584208, 78.533916] | 0.577 [0.568, 0.598] | Pass | None |
| Peak RSS through load (bytes) | 50741248.000000 [50610176.000000, 50954240.000000] | 114786304.000000 [114327552.000000, 116113408.000000] | 0.442 [0.440, 0.443] | Pass | None |
| Peak RSS before shutdown (bytes) | 50741248.000000 [50610176.000000, 50954240.000000] | 114786304.000000 [114327552.000000, 116113408.000000] | 0.442 [0.440, 0.443] | Pass | None |

### cpp-whole-program-aot — public-read

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 51.282729 [49.344542, 56.588542] | 60.492063 [58.776250, 74.306750] | 0.842 [0.787, 0.865] | Pass | None |
| All paths ready (ms) | 58.338313 [56.194667, 65.970500] | 70.177354 [68.427042, 84.252584] | 0.820 [0.783, 0.840] | Pass | None |
| Throughput (requests/s) | 18715.988250 [18376.800445, 18788.085257] | 16091.057781 [16032.669324, 16179.110938] | 1.162 [1.160, 1.166] | Pass | None |
| p95 (ms) | 1.738687 [1.732417, 1.750667] | 1.751417 [1.742542, 1.756416] | 0.992 [0.990, 0.995] | Pass | None |
| CPU per valid response (ms) | 0.073599 [0.073292, 0.074224] | 0.064013 [0.063692, 0.064182] | 1.151 [1.148, 1.152] | Pass | None |
| End RSS (bytes) | 54263808.000000 [54067200.000000, 54624256.000000] | 114630656.000000 [114032640.000000, 115277824.000000] | 0.473 [0.472, 0.475] | Pass | None |
| CPU through first health (ms) | 47.210645 [46.601750, 48.899291] | 67.769875 [66.585666, 69.996083] | 0.700 [0.689, 0.705] | Pass | None |
| CPU through all paths (ms) | 49.585895 [48.911916, 51.417958] | 76.281291 [74.201500, 77.781500] | 0.656 [0.642, 0.661] | Pass | None |
| Peak RSS through load (bytes) | 54263808.000000 [54067200.000000, 54624256.000000] | 114630656.000000 [114032640.000000, 115277824.000000] | 0.473 [0.472, 0.475] | Pass | None |
| Peak RSS before shutdown (bytes) | 54263808.000000 [54067200.000000, 54624256.000000] | 114630656.000000 [114032640.000000, 115277824.000000] | 0.473 [0.472, 0.475] | Pass | None |

### cpp-native-baseline — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 44.719708 [43.608875, 50.622875] | 60.508896 [59.445625, 65.222583] | 0.731 [0.717, 0.757] | Pass | None |
| All paths ready (ms) | 103.122187 [101.777750, 112.749041] | 137.108604 [135.977042, 142.454583] | 0.748 [0.741, 0.787] | Pass | None |
| Throughput (requests/s) | 3336.018807 [3222.950372, 3365.617081] | 2741.409412 [2709.426596, 2779.109531] | 1.207 [1.195, 1.221] | Pass | None |
| p95 (ms) | 5.902417 [5.767458, 6.233708] | 9.855896 [9.758958, 10.001834] | 0.602 [0.591, 0.611] | Pass | None |
| CPU per valid response (ms) | 0.365844 [0.363802, 0.377047] | 0.342189 [0.335333, 0.347429] | 1.070 [1.060, 1.090] | Pass | None |
| End RSS (bytes) | 48259072.000000 [48218112.000000, 48611328.000000] | 99737600.000000 [99319808.000000, 100057088.000000] | 0.484 [0.483, 0.486] | Pass | None |
| CPU through first health (ms) | 41.380854 [41.049541, 43.778583] | 68.132063 [67.410958, 69.087166] | 0.609 [0.604, 0.610] | Pass | None |
| CPU through all paths (ms) | 95.058499 [94.512416, 97.480250] | 146.865145 [146.266583, 148.970250] | 0.645 [0.642, 0.650] | Pass | None |
| Peak RSS through load (bytes) | 48259072.000000 [48218112.000000, 48611328.000000] | 99737600.000000 [99319808.000000, 100057088.000000] | 0.484 [0.483, 0.486] | Pass | None |
| Peak RSS before shutdown (bytes) | 48349184.000000 [48300032.000000, 48709632.000000] | 99745792.000000 [99352576.000000, 100073472.000000] | 0.485 [0.484, 0.487] | Pass | None |

### cpp-typed-slot-interpreter — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 44.800416 [42.782625, 48.364000] | 66.250646 [59.877917, 67.489875] | 0.702 [0.669, 0.729] | Pass | None |
| All paths ready (ms) | 102.790542 [100.942000, 108.466209] | 142.394271 [135.726792, 144.667333] | 0.735 [0.720, 0.748] | Pass | None |
| Throughput (requests/s) | 3265.233798 [3194.351025, 3291.585469] | 2735.345864 [2702.814589, 2771.811902] | 1.191 [1.182, 1.201] | Pass | None |
| p95 (ms) | 6.033125 [5.926541, 6.176875] | 9.883104 [9.627750, 9.992709] | 0.612 [0.605, 0.618] | Pass | None |
| CPU per valid response (ms) | 0.380092 [0.376702, 0.383821] | 0.343820 [0.338483, 0.349142] | 1.109 [1.091, 1.116] | Pass | None |
| End RSS (bytes) | 47554560.000000 [47431680.000000, 47955968.000000] | 99729408.000000 [99385344.000000, 99975168.000000] | 0.477 [0.476, 0.479] | Pass | None |
| CPU through first health (ms) | 40.466708 [40.019291, 42.944333] | 68.464208 [66.930750, 71.589750] | 0.591 [0.581, 0.600] | Pass | None |
| CPU through all paths (ms) | 93.290792 [92.196583, 95.934916] | 147.647375 [145.400958, 150.653583] | 0.632 [0.623, 0.638] | Pass | None |
| Peak RSS through load (bytes) | 47554560.000000 [47431680.000000, 47955968.000000] | 99729408.000000 [99385344.000000, 99975168.000000] | 0.477 [0.476, 0.479] | Pass | None |
| Peak RSS before shutdown (bytes) | 47652864.000000 [47480832.000000, 48021504.000000] | 99770368.000000 [99418112.000000, 100007936.000000] | 0.477 [0.476, 0.480] | Pass | None |

### cpp-tiered-jit — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 44.825333 [42.952792, 47.367084] | 60.944729 [59.263375, 65.926084] | 0.722 [0.706, 0.748] | Pass | None |
| All paths ready (ms) | 103.919916 [102.167042, 108.726584] | 137.967541 [135.388292, 143.677333] | 0.753 [0.738, 0.770] | Pass | None |
| Throughput (requests/s) | 3371.371486 [1778.217155, 3440.996769] | 2729.401852 [2661.631570, 2751.816081] | 1.234 [1.217, 1.253] | Pass | None |
| p95 (ms) | 5.952041 [5.772208, 6.582334] | 9.868333 [9.789334, 10.040292] | 0.602 [0.591, 0.613] | Pass | None |
| CPU per valid response (ms) | 0.386590 [0.381965, 0.425028] | 0.342689 [0.340603, 0.346905] | 1.128 [1.118, 1.138] | Pass | None |
| End RSS (bytes) | 100941824.000000 [99106816.000000, 101859328.000000] | 99893248.000000 [99516416.000000, 100253696.000000] | 1.008 [1.001, 1.015] | Pass | None |
| CPU through first health (ms) | 45.978833 [44.378333, 47.049000] | 67.651000 [67.107791, 69.063208] | 0.679 [0.658, 0.694] | Pass | None |
| CPU through all paths (ms) | 112.010812 [99.662000, 119.154750] | 147.405417 [146.075375, 148.972000] | 0.759 [0.750, 0.768] | Pass | None |
| Peak RSS through load (bytes) | 100941824.000000 [99106816.000000, 101859328.000000] | 99893248.000000 [99516416.000000, 100253696.000000] | 1.008 [1.001, 1.015] | Pass | None |
| Peak RSS before shutdown (bytes) | 100941824.000000 [99106816.000000, 101859328.000000] | 99926016.000000 [99549184.000000, 100253696.000000] | 1.008 [1.001, 1.014] | Pass | None |

### cpp-trace-jit — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 44.754604 [44.178625, 48.274834] | 60.714146 [58.944208, 66.890541] | 0.743 [0.688, 0.766] | Pass | None |
| All paths ready (ms) | 103.637729 [102.718459, 109.508375] | 138.310875 [135.891583, 144.633416] | 0.747 [0.724, 0.771] | Pass | None |
| Throughput (requests/s) | 3212.343702 [1281.856491, 3272.710731] | 2715.980738 [2662.056280, 2747.261395] | 1.190 [1.167, 1.205] | Pass | 6 |
| p95 (ms) | 6.120584 [5.941875, 35.182375] | 9.946500 [9.739666, 10.332292] | 0.613 [0.611, 0.624] | Pass | 6 |
| CPU per valid response (ms) | 0.384555 [0.379653, 0.395397] | 0.345771 [0.337342, 0.350031] | 1.115 [1.109, 1.136] | Pass | None |
| End RSS (bytes) | 50241536.000000 [50069504.000000, 50429952.000000] | 99729408.000000 [99500032.000000, 100352000.000000] | 0.504 [0.503, 0.505] | Pass | None |
| CPU through first health (ms) | 41.159979 [40.640000, 42.854375] | 68.505042 [66.926750, 70.791541] | 0.603 [0.589, 0.613] | Pass | None |
| CPU through all paths (ms) | 94.170603 [93.462875, 98.616500] | 148.112167 [146.723541, 150.106916] | 0.636 [0.630, 0.647] | Pass | None |
| Peak RSS through load (bytes) | 50241536.000000 [50069504.000000, 50429952.000000] | 99729408.000000 [99500032.000000, 100352000.000000] | 0.504 [0.503, 0.505] | Pass | None |
| Peak RSS before shutdown (bytes) | 50339840.000000 [50167808.000000, 50528256.000000] | 99745792.000000 [99516416.000000, 100368384.000000] | 0.505 [0.504, 0.506] | Pass | None |

### cpp-whole-program-aot — category-edit

| Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% CI] | Median gate | Failed pairs |
| --- | ---: | ---: | ---: | --- | --- |
| First valid health (ms) | 53.394520 [49.260542, 57.460500] | 62.988958 [59.885667, 69.478875] | 0.826 [0.757, 0.925] | Pass | None |
| All paths ready (ms) | 111.039666 [106.798000, 118.635584] | 141.701792 [136.190083, 149.889625] | 0.776 [0.744, 0.853] | Pass | None |
| Throughput (requests/s) | 2118.072395 [1591.270734, 2506.258362] | 1831.898095 [1443.470241, 2727.133829] | 1.100 [1.003, 1.208] | Pass | None |
| p95 (ms) | 6.963083 [6.452084, 29.731666] | 12.361125 [10.002375, 56.434292] | 0.585 [0.466, 0.723] | Pass | None |
| CPU per valid response (ms) | 0.360167 [0.352891, 0.370298] | 0.338383 [0.334501, 0.343009] | 1.068 [1.057, 1.076] | Pass | None |
| End RSS (bytes) | 54157312.000000 [54001664.000000, 54329344.000000] | 99770368.000000 [92684288.000000, 100139008.000000] | 0.543 [0.542, 0.546] | Pass | None |
| CPU through first health (ms) | 47.503917 [46.817125, 50.252875] | 67.673645 [66.705875, 76.024291] | 0.705 [0.663, 0.722] | Pass | None |
| CPU through all paths (ms) | 99.585667 [98.585666, 105.508875] | 147.072354 [145.653375, 158.916708] | 0.681 [0.651, 0.708] | Pass | None |
| Peak RSS through load (bytes) | 54157312.000000 [54001664.000000, 54329344.000000] | 99770368.000000 [92684288.000000, 100139008.000000] | 0.543 [0.542, 0.546] | Pass | None |
| Peak RSS before shutdown (bytes) | 54206464.000000 [54001664.000000, 54411264.000000] | 99803136.000000 [92733440.000000, 100155392.000000] | 0.544 [0.542, 0.547] | Pass | None |

## Evidence and limits

Evidence: `docs/plan/evidence/cpp-checked-program-instance-node-2026-10-04/`.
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
zig-out/tools/node-fixed-comparator-v24.21.0/bin/node docs/plan/evidence/cpp-checked-program-instance-node-2026-10-04/qualify.mjs
```

Fresh acquisition must use a new sibling evidence directory and retained run roots.
Copy acquire.py and qualify.mjs there; retain the pinned products, receipts and
helpers. The driver refuses to overwrite existing reports. Record fresh source and
binary identities after any rebuild or workload/contract change.
