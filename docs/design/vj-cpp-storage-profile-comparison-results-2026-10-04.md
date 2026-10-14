# C++ Five-Policy Equivalent Storage Profile Comparison

Status: complete acquisition and independent strict replay; scope is the fixed application on ARM64/macOS.

## Evidence and interpretation

All thirty cohorts retain ten alternating VJ/Node pairs at concurrency 16: five build-selected C++ strategies, two explicit storage profiles, and three workload phases. The 600 comparative application processes validate 26,200,000 load responses. Seven component tests and four diagnostic admission processes precede the comparison. No Rust or Cargo input changed across the 3,399 pinned inputs.

VJ uses ordinary `vj run --sqlite-profile=<profile> app.vj` with complete static checking. Compiler source caching and startup, tier, and client diagnostic traces are disabled in scored cohorts. Node uses its original synchronous database path. Both implementations use the same populated persistent fixture, journal profile, FULL synchronous mode, and SQLite dependency. Fixture journal provisioning closes before each child timer and spawn; application connection setup remains inside startup.

The workload phases use 1,000 startup, 120,000 sustained-read, and 10,000 persisted-write requests per process. Response status, headers, and content are checked by the pinned tested harness. Readiness health records and integer process-resource conversions independently replay. Persisted category rows are checked before shutdown, after graceful shutdown, and by an independent database reopen. All thirty final cohort databases are retained as independently integrity-checked logical SQLite backups; archived write rows also match the expected committed state. The replay does not independently reconstruct every raw load response or bootstrap confidence interval.

Each table cell is median [minimum, maximum] across ten observations. Paired ratios are computed per VJ/Node pair before summarizing. They need not equal the ratio of absolute medians. Lower is better except throughput. RSS is the observed sampled maximum, not proof of an unsampled process maximum.

This source generation is evaluated on its own. Different-source historical scores cannot establish causal gains from storage-profile changes. A nonrecurring historical latency failure is not proof that its cause has been eliminated. Warm valid-artifact startup and broader applications/platforms remain unqualified.

## startup: rollback-full

### First valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.440687 [37.896750, 43.581834] | 59.411479 [56.962083, 67.252291] | 0.730288 [0.578189, 0.762696] |
| cpp-typed-slot-interpreter | 43.384646 [38.337125, 44.146167] | 59.472542 [56.603958, 64.427208] | 0.730789 [0.631698, 0.766206] |
| cpp-tiered-jit | 43.645542 [41.799959, 45.490583] | 59.921125 [57.981333, 70.313417] | 0.724678 [0.622317, 0.784573] |
| cpp-trace-jit | 43.636605 [40.938666, 44.143417] | 59.334166 [57.981792, 67.052042] | 0.732360 [0.650351, 0.748310] |
| cpp-whole-program-aot | 49.934167 [44.803791, 50.828958] | 59.063874 [56.845125, 62.158084] | 0.830827 [0.720804, 0.894166] |

### All representative paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 49.779042 [44.416667, 53.753625] | 68.061605 [65.976250, 80.162000] | 0.728604 [0.564849, 0.789655] |
| cpp-typed-slot-interpreter | 50.096688 [44.527125, 53.108417] | 68.574250 [65.411542, 77.130542] | 0.728191 [0.640799, 0.778709] |
| cpp-tiered-jit | 50.567687 [49.546000, 52.196500] | 68.942625 [66.512333, 79.976917] | 0.733836 [0.634624, 0.784764] |
| cpp-trace-jit | 50.100313 [47.675000, 51.219292] | 68.178771 [66.568584, 76.646083] | 0.734845 [0.652119, 0.746732] |
| cpp-whole-program-aot | 56.094459 [51.021083, 57.560041] | 67.857313 [65.664625, 74.786500] | 0.823504 [0.682223, 0.861147] |

### CPU through first valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 37.340271 [36.353666, 37.657458] | 65.034583 [63.346416, 68.847458] | 0.573534 [0.533821, 0.590514] |
| cpp-typed-slot-interpreter | 36.886291 [36.087166, 37.874958] | 64.981375 [63.746625, 68.041208] | 0.569879 [0.530372, 0.581446] |
| cpp-tiered-jit | 42.339375 [38.575041, 44.063791] | 65.459645 [63.896333, 77.353125] | 0.646801 [0.545147, 0.680948] |
| cpp-trace-jit | 37.090792 [36.644666, 38.774416] | 65.971687 [63.856041, 68.589125] | 0.568104 [0.541596, 0.580730] |
| cpp-whole-program-aot | 43.487208 [42.919500, 44.111250] | 65.153583 [64.061083, 68.984375] | 0.668835 [0.622163, 0.683715] |

### CPU through all paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 40.885791 [39.981333, 41.296875] | 73.541333 [71.704958, 79.195541] | 0.554323 [0.509207, 0.573036] |
| cpp-typed-slot-interpreter | 39.662270 [38.871500, 40.714625] | 73.023750 [72.041291, 77.513375] | 0.542470 [0.501481, 0.555222] |
| cpp-tiered-jit | 51.914167 [47.321750, 53.509666] | 73.978166 [71.802000, 86.531125] | 0.697659 [0.597381, 0.734981] |
| cpp-trace-jit | 39.935583 [39.529333, 42.090833] | 74.542499 [71.917750, 78.218541] | 0.539396 [0.508004, 0.555453] |
| cpp-whole-program-aot | 45.949125 [45.392666, 46.654583] | 73.185166 [72.621000, 80.255583] | 0.629609 [0.566771, 0.638861] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.476562 [43.437500, 43.625000] | 89.585938 [87.609375, 89.734375] | 0.485961 [0.484068, 0.495987] |
| cpp-typed-slot-interpreter | 43.085938 [42.953125, 43.203125] | 89.687500 [89.359375, 89.906250] | 0.480680 [0.478971, 0.483301] |
| cpp-tiered-jit | 63.968750 [63.437500, 64.250000] | 89.625000 [84.406250, 89.796875] | 0.714971 [0.709588, 0.755831] |
| cpp-trace-jit | 43.109375 [42.906250, 43.312500] | 89.640625 [84.781250, 89.890625] | 0.481310 [0.478064, 0.506635] |
| cpp-whole-program-aot | 49.765625 [49.703125, 50.203125] | 89.593750 [89.500000, 89.859375] | 0.555711 [0.553314, 0.559993] |

## startup: wal-full-local

### First valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.468666 [42.159792, 43.852166] | 59.650354 [58.131500, 68.368000] | 0.725543 [0.626738, 0.744114] |
| cpp-typed-slot-interpreter | 43.542520 [38.376959, 44.233792] | 59.473271 [57.772541, 69.414625] | 0.718032 [0.628771, 0.763469] |
| cpp-tiered-jit | 43.984646 [38.116250, 44.569958] | 58.463562 [57.500625, 66.401916] | 0.740062 [0.574023, 0.765255] |
| cpp-trace-jit | 43.283667 [41.332833, 44.000167] | 59.500687 [57.847875, 73.484542] | 0.726305 [0.590267, 0.746805] |
| cpp-whole-program-aot | 49.971375 [48.084375, 50.695625] | 59.163313 [56.805000, 65.548583] | 0.840011 [0.763056, 0.892450] |

### All representative paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 49.875563 [49.148958, 52.368084] | 68.257375 [66.626916, 81.155459] | 0.731433 [0.607924, 0.772217] |
| cpp-typed-slot-interpreter | 49.615875 [45.114250, 52.826958] | 68.673958 [66.135416, 82.683084] | 0.725015 [0.603653, 0.762140] |
| cpp-tiered-jit | 50.722333 [44.771292, 53.669792] | 67.523500 [65.893250, 79.234833] | 0.747102 [0.565046, 0.804580] |
| cpp-trace-jit | 49.809375 [47.435166, 53.262166] | 68.332145 [66.276459, 86.142583] | 0.725612 [0.577817, 0.803636] |
| cpp-whole-program-aot | 55.953938 [54.399750, 60.089875] | 67.828479 [65.943875, 78.272542] | 0.825912 [0.713666, 0.910755] |

### CPU through first valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 37.573145 [36.579166, 37.932791] | 64.940042 [63.816875, 69.416541] | 0.577171 [0.529578, 0.594401] |
| cpp-typed-slot-interpreter | 36.826208 [36.531583, 37.367000] | 65.490521 [64.331166, 70.835833] | 0.567824 [0.517703, 0.577673] |
| cpp-tiered-jit | 42.565000 [39.445791, 43.172041] | 65.139521 [63.685916, 69.873500] | 0.653746 [0.564531, 0.676879] |
| cpp-trace-jit | 37.053979 [36.473375, 37.601083] | 65.889667 [65.418000, 70.949458] | 0.561101 [0.514075, 0.572063] |
| cpp-whole-program-aot | 43.540520 [42.943666, 44.360250] | 65.289896 [64.526125, 70.235791] | 0.665672 [0.631590, 0.675089] |

### CPU through all paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 41.031187 [40.201958, 41.435875] | 72.899958 [71.817000, 78.638458] | 0.561023 [0.513286, 0.576309] |
| cpp-typed-slot-interpreter | 39.669937 [39.322041, 40.148166] | 74.167624 [72.350125, 80.385375] | 0.537449 [0.489169, 0.549637] |
| cpp-tiered-jit | 51.751833 [48.963583, 54.368416] | 73.423541 [71.901250, 79.522125] | 0.703165 [0.615723, 0.741516] |
| cpp-trace-jit | 39.844833 [39.222541, 40.421750] | 74.415937 [73.370958, 80.396000] | 0.538352 [0.487867, 0.543206] |
| cpp-whole-program-aot | 46.110125 [45.249416, 46.750916] | 73.510917 [72.482291, 79.606208] | 0.624753 [0.587277, 0.635081] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.609375 [43.421875, 43.828125] | 89.687500 [85.000000, 89.875000] | 0.485946 [0.484405, 0.511765] |
| cpp-typed-slot-interpreter | 43.140625 [43.046875, 43.375000] | 89.617188 [85.250000, 89.859375] | 0.481469 [0.479047, 0.505499] |
| cpp-tiered-jit | 63.773438 [61.906250, 64.343750] | 89.617188 [89.390625, 90.109375] | 0.709949 [0.689883, 0.718603] |
| cpp-trace-jit | 43.031250 [42.906250, 43.234375] | 89.656250 [89.437500, 89.984375] | 0.480042 [0.477815, 0.482813] |
| cpp-whole-program-aot | 49.875000 [49.750000, 50.015625] | 89.617188 [89.468750, 89.796875] | 0.556795 [0.554028, 0.557864] |

## sustained-read: rollback-full

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 18583.047719 [18169.899691, 18612.270533] | 16398.809937 [16229.378828, 16456.125493] | 1.133441 [1.107169, 1.146241] |
| cpp-typed-slot-interpreter | 18546.907341 [18304.585791, 21066.310666] | 16409.576746 [16221.482352, 18050.496941] | 1.132073 [1.033902, 1.174324] |
| cpp-tiered-jit | 19538.762125 [19014.570667, 21872.455497] | 16329.706635 [16280.690501, 17953.964688] | 1.196511 [1.108999, 1.218252] |
| cpp-trace-jit | 20081.463959 [18020.861964, 20508.053849] | 16369.583047 [16282.941161, 18001.934419] | 1.134847 [1.100769, 1.241574] |
| cpp-whole-program-aot | 19065.295715 [18675.057700, 21316.122855] | 17338.115175 [16335.750125, 18044.912999] | 1.155563 [1.070532, 1.203522] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 1.747000 [1.744292, 1.766708] | 1.719125 [1.709500, 1.737125] | 1.016888 [1.004126, 1.028776] |
| cpp-typed-slot-interpreter | 1.736896 [1.530208, 1.749042] | 1.716083 [1.550000, 1.736875] | 1.009017 [0.982687, 1.109368] |
| cpp-tiered-jit | 1.667166 [1.447750, 1.694000] | 1.727438 [1.559167, 1.735792] | 0.964695 [0.928541, 1.048410] |
| cpp-trace-jit | 1.584146 [1.573250, 1.771542] | 1.715688 [1.552542, 1.734875] | 1.010538 [0.917107, 1.027900] |
| cpp-whole-program-aot | 1.694500 [1.517416, 1.722709] | 1.606333 [1.551042, 1.726375] | 0.996444 [0.959276, 1.077575] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.073899 [0.073791, 0.075006] | 0.062841 [0.062490, 0.063517] | 1.177097 [1.161752, 1.193320] |
| cpp-typed-slot-interpreter | 0.073697 [0.064561, 0.074562] | 0.062728 [0.057264, 0.063449] | 1.172920 [1.121232, 1.247762] |
| cpp-tiered-jit | 0.073042 [0.065617, 0.074371] | 0.063117 [0.057545, 0.063232] | 1.157230 [1.140275, 1.209012] |
| cpp-trace-jit | 0.067164 [0.066126, 0.075478] | 0.062695 [0.057414, 0.063253] | 1.164257 [1.061673, 1.199534] |
| cpp-whole-program-aot | 0.070737 [0.063975, 0.072811] | 0.059569 [0.057281, 0.063019] | 1.153060 [1.096942, 1.198332] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 44.320312 [44.281250, 44.359375] | 110.140625 [109.953125, 122.359375] | 0.402327 [0.362534, 0.403297] |
| cpp-typed-slot-interpreter | 43.765625 [43.640625, 43.890625] | 110.406250 [110.140625, 122.578125] | 0.396173 [0.356624, 0.397763] |
| cpp-tiered-jit | 78.656250 [77.921875, 79.390625] | 110.085938 [109.828125, 110.500000] | 0.716125 [0.705275, 0.719353] |
| cpp-trace-jit | 43.531250 [43.437500, 43.984375] | 110.085938 [109.875000, 110.406250] | 0.395002 [0.393995, 0.400313] |
| cpp-whole-program-aot | 50.640625 [50.250000, 50.718750] | 110.273438 [109.671875, 122.468750] | 0.457333 [0.414136, 0.459904] |

## sustained-read: wal-full-local

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 19091.527955 [18847.303992, 19162.925106] | 17274.545833 [17222.938784, 17431.414708] | 1.104388 [1.093490, 1.111928] |
| cpp-typed-slot-interpreter | 19075.296170 [18832.794902, 19190.445203] | 17342.593191 [17251.402866, 17442.344587] | 1.098344 [1.086526, 1.112399] |
| cpp-tiered-jit | 20182.349289 [19894.245233, 20326.481403] | 17333.336898 [16963.445083, 17725.628540] | 1.160895 [1.146728, 1.193209] |
| cpp-trace-jit | 18706.349653 [18409.429038, 20810.863050] | 17296.787135 [17223.279401, 19166.486886] | 1.079915 [1.062126, 1.208299] |
| cpp-whole-program-aot | 21619.733592 [18400.790375, 21894.343282] | 18977.614237 [17004.357260, 19100.014988] | 1.139373 [1.065248, 1.268330] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 1.688167 [1.682750, 1.701375] | 1.630104 [1.614833, 1.634292] | 1.036932 [1.029651, 1.043684] |
| cpp-typed-slot-interpreter | 1.681125 [1.675541, 1.686917] | 1.619562 [1.611000, 1.628958] | 1.038352 [1.028597, 1.047098] |
| cpp-tiered-jit | 1.604688 [1.599917, 1.614625] | 1.624542 [1.562250, 1.648375] | 0.988442 [0.972144, 1.026084] |
| cpp-trace-jit | 1.716417 [1.541459, 1.732583] | 1.626542 [1.455500, 1.634209] | 1.054704 [0.949905, 1.066150] |
| cpp-whole-program-aot | 1.487354 [1.473250, 1.677375] | 1.468395 [1.458834, 1.640584] | 1.013327 [0.904429, 1.029670] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.069382 [0.069146, 0.069473] | 0.059711 [0.059199, 0.059839] | 1.161945 [1.155793, 1.170153] |
| cpp-typed-slot-interpreter | 0.069171 [0.068880, 0.069583] | 0.059427 [0.059187, 0.059867] | 1.163382 [1.150559, 1.175656] |
| cpp-tiered-jit | 0.068839 [0.068028, 0.069245] | 0.059562 [0.058128, 0.060202] | 1.157918 [1.140148, 1.170309] |
| cpp-trace-jit | 0.070606 [0.063053, 0.071211] | 0.059561 [0.054064, 0.059866] | 1.183122 [1.064917, 1.195398] |
| cpp-whole-program-aot | 0.060958 [0.060348, 0.069622] | 0.054558 [0.054245, 0.060148] | 1.116888 [1.014772, 1.165265] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 44.328125 [44.250000, 44.453125] | 110.335938 [109.812500, 122.656250] | 0.401756 [0.361656, 0.404809] |
| cpp-typed-slot-interpreter | 43.765625 [43.640625, 44.093750] | 110.320312 [109.734375, 122.656250] | 0.396714 [0.357452, 0.399117] |
| cpp-tiered-jit | 79.023438 [77.890625, 79.390625] | 110.632812 [109.953125, 122.687500] | 0.710640 [0.636248, 0.720762] |
| cpp-trace-jit | 43.507812 [43.390625, 44.062500] | 110.226562 [109.968750, 122.250000] | 0.394365 [0.355956, 0.400398] |
| cpp-whole-program-aot | 50.570312 [50.328125, 50.875000] | 110.117188 [109.859375, 110.781250] | 0.457994 [0.457264, 0.461909] |

## persisted-write: rollback-full

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 3764.294241 [3570.887731, 3829.900093] | 2945.827275 [2854.188433, 3037.449897] | 1.256081 [1.213362, 1.340892] |
| cpp-typed-slot-interpreter | 3804.033626 [3736.725283, 3850.081237] | 3037.644534 [2920.846485, 3084.814269] | 1.260572 [1.227754, 1.299785] |
| cpp-tiered-jit | 3874.979036 [2845.055470, 4048.426125] | 2993.536616 [2787.836641, 3060.145516] | 1.291120 [1.020524, 1.354444] |
| cpp-trace-jit | 3817.468448 [3373.018726, 3918.490756] | 3093.870805 [2951.049685, 3147.746980] | 1.253005 [1.134417, 1.282139] |
| cpp-whole-program-aot | 3966.678364 [3935.627371, 4019.659688] | 3124.002448 [3096.419324, 3155.624057] | 1.274145 [1.253417, 1.287313] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 4.911583 [4.805166, 5.351041] | 9.359854 [9.077584, 9.619750] | 0.530149 [0.505367, 0.556256] |
| cpp-typed-slot-interpreter | 4.825812 [4.781250, 4.885709] | 9.114104 [8.931916, 9.374916] | 0.527856 [0.521147, 0.544965] |
| cpp-tiered-jit | 4.773312 [4.576542, 9.110166] | 9.189480 [9.024500, 10.068791] | 0.521686 [0.492170, 0.904792] |
| cpp-trace-jit | 4.780812 [4.662417, 7.705750] | 8.945729 [8.894542, 9.475541] | 0.526064 [0.507636, 0.814181] |
| cpp-whole-program-aot | 4.540542 [4.473292, 4.636500] | 8.990792 [8.768500, 9.097541] | 0.503288 [0.496265, 0.523688] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.331499 [0.327511, 0.343310] | 0.316170 [0.306967, 0.324110] | 1.059614 [1.027725, 1.080657] |
| cpp-typed-slot-interpreter | 0.331183 [0.329408, 0.333838] | 0.307569 [0.302459, 0.317411] | 1.074787 [1.042588, 1.093460] |
| cpp-tiered-jit | 0.346868 [0.338569, 0.361134] | 0.308877 [0.302115, 0.320730] | 1.129141 [1.097717, 1.172971] |
| cpp-trace-jit | 0.333820 [0.325496, 0.358614] | 0.299606 [0.295502, 0.316409] | 1.101240 [1.059285, 1.152075] |
| cpp-whole-program-aot | 0.317110 [0.316107, 0.320032] | 0.297681 [0.295511, 0.301022] | 1.065063 [1.050114, 1.077919] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.593750 [43.515625, 43.859375] | 95.078125 [94.703125, 95.515625] | 0.459315 [0.456241, 0.461564] |
| cpp-typed-slot-interpreter | 43.148438 [42.968750, 43.421875] | 94.953125 [94.828125, 95.406250] | 0.454359 [0.452455, 0.457901] |
| cpp-tiered-jit | 91.039062 [89.859375, 92.000000] | 95.000000 [94.640625, 95.343750] | 0.957313 [0.946199, 0.967466] |
| cpp-trace-jit | 43.304688 [43.218750, 43.578125] | 95.000000 [94.734375, 95.296875] | 0.455682 [0.454486, 0.459508] |
| cpp-whole-program-aot | 50.195312 [50.109375, 50.265625] | 94.953125 [94.765625, 95.515625] | 0.528420 [0.525479, 0.530420] |

## persisted-write: wal-full-local

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 7178.909958 [6834.941794, 7303.691829] | 6787.535860 [6676.073071, 6836.926067] | 1.058385 [1.023797, 1.079418] |
| cpp-typed-slot-interpreter | 7005.543495 [6633.383299, 7302.826427] | 6710.564500 [6254.987211, 6786.964674] | 1.046738 [0.998611, 1.111480] |
| cpp-tiered-jit | 7992.151008 [7204.876120, 8162.733895] | 6783.435797 [6584.466191, 6827.133315] | 1.178349 [1.092862, 1.197463] |
| cpp-trace-jit | 6783.938018 [6401.859612, 6937.367968] | 6788.400706 [6716.979264, 6819.953455] | 1.003405 [0.949391, 1.026710] |
| cpp-whole-program-aot | 7210.942343 [6827.598475, 7348.785422] | 6805.865384 [6729.645308, 6846.029795] | 1.060622 [1.014555, 1.076788] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 2.386021 [2.311084, 2.501541] | 4.129022 [4.093875, 4.159750] | 0.578162 [0.558289, 0.609086] |
| cpp-typed-slot-interpreter | 2.436896 [2.408667, 2.614083] | 4.161812 [4.115291, 4.481417] | 0.583173 [0.552355, 0.631338] |
| cpp-tiered-jit | 2.272730 [2.224000, 2.816000] | 4.132333 [4.106459, 4.183750] | 0.552905 [0.535393, 0.679468] |
| cpp-trace-jit | 2.544688 [2.429125, 2.643958] | 4.129854 [4.118834, 4.152458] | 0.616592 [0.587111, 0.636721] |
| cpp-whole-program-aot | 2.387229 [2.317042, 2.511458] | 4.119375 [4.102542, 4.148833] | 0.577943 [0.564782, 0.605341] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.160336 [0.159129, 0.164838] | 0.146187 [0.145062, 0.149519] | 1.096006 [1.090528, 1.105146] |
| cpp-typed-slot-interpreter | 0.165439 [0.163233, 0.169444] | 0.146906 [0.146063, 0.155508] | 1.118403 [1.068797, 1.139536] |
| cpp-tiered-jit | 0.181380 [0.179538, 0.189661] | 0.145907 [0.144711, 0.150349] | 1.245149 [1.224196, 1.301702] |
| cpp-trace-jit | 0.168670 [0.167616, 0.173453] | 0.146108 [0.145063, 0.147833] | 1.156403 [1.138996, 1.173299] |
| cpp-whole-program-aot | 0.160217 [0.159285, 0.164529] | 0.145700 [0.144982, 0.148168] | 1.099632 [1.092293, 1.110422] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.742188 [43.593750, 43.890625] | 99.992188 [95.562500, 100.421875] | 0.436822 [0.435195, 0.458143] |
| cpp-typed-slot-interpreter | 43.289062 [43.062500, 43.562500] | 100.015625 [95.578125, 100.421875] | 0.433754 [0.430329, 0.453817] |
| cpp-tiered-jit | 91.546875 [90.484375, 92.406250] | 95.656250 [95.312500, 100.437500] | 0.955898 [0.908480, 0.969508] |
| cpp-trace-jit | 43.382812 [43.234375, 43.531250] | 100.257812 [95.531250, 100.453125] | 0.432986 [0.430527, 0.454203] |
| cpp-whole-program-aot | 50.242188 [50.109375, 50.390625] | 95.812500 [95.453125, 100.625000] | 0.524136 [0.500776, 0.526746] |

## Individual core gate failures

The initial gate requires each retained startup time/CPU/RSS ratio to be at most 2. For both sustained-read and persisted-write cohorts, each p95 latency, CPU per validated response, and peak-RSS ratio must be at most 2, and throughput must be at least 0.5 of Node. Every failing pair is retained below; passing medians do not cancel a failed pair.

No individual core pair fails the initial gate in this capture. This does not establish the broader language goal or resolve historical outliers.

## Reproduction and provenance

The retained evidence directory is `docs/plan/evidence/cpp-storage-profile-comparison-2026-10-04/`. `acquisition/commands.json` records exact commands, environments, producer identity, report hashes, terminal outcomes, and process-group cleanup. The manifests bind C++ products and sources, Node and workload dependencies, the resource observer, Rust/Cargo inputs, and the actual internal APFS database location.

`replay_profile_comparison.py` requires the complete terminal matrix before writing `strict-replayed-results.json`. `publish_replayed_comparison.py` consumes that complete replay and rechecks each report hash. `archive_final_databases.py` preserves final cohort state after successful replay; publication verifies all archive identities and hashes. The detailed JSON retains all ten metrics for every cohort; tables show the core startup or sustained metrics appropriate to each workload phase.

Independent replay result SHA-256: `6d73e95c60d0012b0bc00ab2b485e1a4c0a41e4b9de72d6638fe2fcb77dbd702`.

Do not rerun acquisition into this evidence directory. A new generation requires a new directory, a fresh identity snapshot, and independent replay.
