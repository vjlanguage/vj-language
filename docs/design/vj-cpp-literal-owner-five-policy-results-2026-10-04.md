# C++ Checked Literal Ownership: Five-Policy Equivalent Application Comparison

Status: complete acquisition and independent strict replay; scope is the fixed application on ARM64/macOS.

## Evidence and interpretation

All thirty cohorts retain ten alternating VJ/Node pairs at concurrency 16: five build-selected C++ strategies, two explicit storage profiles, and three workload phases. The 600 comparative application processes validate 26,200,000 load responses. Seven component tests and four diagnostic admission processes precede the comparison. No Rust or Cargo input changed across the 3,399 pinned inputs.

VJ uses ordinary `vj run --sqlite-profile=<profile> app.vj` with complete static checking. Compiler source caching and startup, tier, and client diagnostic traces are disabled in scored cohorts. Node uses its original synchronous database path. Both implementations use the same populated persistent fixture, journal profile, FULL synchronous mode, and SQLite dependency. Fixture journal provisioning closes before each child timer and spawn; application connection setup remains inside startup.

The workload phases use 1,000 startup, 120,000 sustained-read, and 10,000 persisted-write requests per process. Response status, headers, and content are checked by the pinned tested harness. Readiness health records and integer process-resource conversions independently replay. Persisted category rows are checked before shutdown, after graceful shutdown, and by an independent database reopen. All thirty final cohort databases are retained as independently integrity-checked logical SQLite backups; archived write rows also match the expected committed state. The replay does not independently reconstruct every raw load response or bootstrap confidence interval.

Each table cell is median [minimum, maximum] across ten observations. Paired ratios are computed per VJ/Node pair before summarizing. They need not equal the ratio of absolute medians. Lower is better except throughput. RSS is the observed sampled maximum, not proof of an unsampled process maximum.

This source generation includes the checked literal ownership replacement and is evaluated on its own. Different-source historical scores cannot establish causal gains from this replacement. A nonrecurring historical latency failure is not proof that its cause has been eliminated. Warm valid-artifact startup and broader applications/platforms remain unqualified.

## startup: rollback-full

### First valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 44.106042 [39.061625, 45.850500] | 59.389688 [57.723750, 65.108917] | 0.742467 [0.602816, 0.769480] |
| cpp-typed-slot-interpreter | 44.033313 [41.914459, 44.547334] | 59.526833 [56.704500, 69.185875] | 0.733843 [0.627203, 0.776595] |
| cpp-tiered-jit | 44.243146 [41.283166, 44.641916] | 59.774167 [57.495167, 60.622917] | 0.737705 [0.690865, 0.767191] |
| cpp-trace-jit | 44.240229 [43.230250, 48.707458] | 62.827000 [57.865042, 68.963375] | 0.718997 [0.665805, 0.779936] |
| cpp-whole-program-aot | 50.119396 [49.221541, 53.749958] | 59.065000 [57.625375, 64.451334] | 0.856985 [0.777898, 0.905680] |

### All representative paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 50.344459 [45.517250, 57.558417] | 68.307291 [66.352125, 77.815334] | 0.740758 [0.584939, 0.867469] |
| cpp-typed-slot-interpreter | 50.261979 [47.786625, 54.079708] | 68.106646 [65.187542, 82.214167] | 0.740867 [0.602291, 0.775372] |
| cpp-tiered-jit | 51.111021 [49.666875, 52.488167] | 68.866542 [65.899250, 69.293875] | 0.741902 [0.716757, 0.796491] |
| cpp-trace-jit | 50.928854 [49.377291, 57.404209] | 71.903437 [66.242584, 78.454833] | 0.724450 [0.668683, 0.774948] |
| cpp-whole-program-aot | 56.094021 [55.303166, 63.249042] | 68.609292 [66.384375, 73.945792] | 0.831535 [0.762389, 0.921010] |

### CPU through first valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 38.301645 [38.024625, 41.063708] | 65.788854 [64.369625, 69.563458] | 0.584591 [0.546618, 0.631008] |
| cpp-typed-slot-interpreter | 37.503604 [36.539541, 37.861458] | 64.994749 [64.431375, 71.306583] | 0.576770 [0.512429, 0.584482] |
| cpp-tiered-jit | 42.838833 [37.912291, 43.078541] | 64.998417 [63.678583, 67.458833] | 0.653216 [0.595370, 0.671407] |
| cpp-trace-jit | 38.687812 [37.463291, 41.658375] | 67.974583 [64.916833, 72.961958] | 0.573724 [0.559449, 0.580999] |
| cpp-whole-program-aot | 45.821729 [45.528625, 46.317083] | 65.697916 [65.127583, 72.005166] | 0.697384 [0.635826, 0.711175] |

### CPU through all paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 42.040437 [41.561708, 45.159125] | 74.076520 [72.853041, 79.108958] | 0.566107 [0.525560, 0.613274] |
| cpp-typed-slot-interpreter | 40.234875 [39.280000, 40.563791] | 73.842624 [72.608791, 81.917375] | 0.546537 [0.479508, 0.555512] |
| cpp-tiered-jit | 52.259603 [40.815375, 54.287208] | 73.713458 [71.496708, 75.703708] | 0.701714 [0.570871, 0.742926] |
| cpp-trace-jit | 41.789750 [40.387958, 44.531541] | 76.589437 [73.256750, 81.553708] | 0.548755 [0.532982, 0.557399] |
| cpp-whole-program-aot | 48.355979 [48.063541, 48.883625] | 74.145729 [73.391041, 80.953708] | 0.654382 [0.597041, 0.659267] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 45.359375 [45.187500, 45.625000] | 89.468750 [84.593750, 89.796875] | 0.508680 [0.503657, 0.537597] |
| cpp-typed-slot-interpreter | 44.789062 [44.468750, 45.031250] | 89.640625 [89.375000, 89.921875] | 0.499739 [0.495387, 0.503142] |
| cpp-tiered-jit | 65.484375 [64.468750, 66.406250] | 89.546875 [85.187500, 89.890625] | 0.731408 [0.719944, 0.769259] |
| cpp-trace-jit | 44.937500 [44.750000, 45.093750] | 89.476562 [84.640625, 89.968750] | 0.502836 [0.499739, 0.529814] |
| cpp-whole-program-aot | 51.335938 [51.093750, 51.437500] | 89.484375 [84.796875, 89.906250] | 0.573136 [0.570733, 0.605307] |

## startup: wal-full-local

### First valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 44.043688 [41.949875, 44.982875] | 59.517250 [58.271500, 74.780291] | 0.733206 [0.600587, 0.763151] |
| cpp-typed-slot-interpreter | 43.241334 [38.403959, 44.523958] | 60.293583 [57.016959, 73.304292] | 0.719137 [0.523898, 0.779903] |
| cpp-tiered-jit | 44.623312 [43.059916, 45.056750] | 59.756270 [58.252833, 68.585666] | 0.739415 [0.637551, 0.757581] |
| cpp-trace-jit | 43.893625 [42.959625, 45.386416] | 59.756333 [57.703542, 61.418375] | 0.737745 [0.713892, 0.774533] |
| cpp-whole-program-aot | 50.405980 [49.061833, 52.755000] | 59.228708 [58.474042, 69.153708] | 0.848329 [0.732851, 0.895652] |

### All representative paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 50.655292 [48.628625, 52.605125] | 68.244438 [66.761375, 84.630125] | 0.746214 [0.605996, 0.775539] |
| cpp-typed-slot-interpreter | 49.917521 [44.719500, 50.625958] | 69.129188 [65.823167, 86.008375] | 0.720497 [0.519944, 0.769073] |
| cpp-tiered-jit | 51.564583 [50.059042, 53.360458] | 68.425562 [67.398458, 81.476166] | 0.749069 [0.622356, 0.791716] |
| cpp-trace-jit | 50.346521 [49.177000, 54.428583] | 68.640812 [66.668541, 73.906750] | 0.724898 [0.681877, 0.813893] |
| cpp-whole-program-aot | 56.220917 [54.737667, 62.413083] | 68.288125 [67.362125, 78.194250] | 0.821014 [0.722558, 0.911484] |

### CPU through first valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 38.179666 [37.945083, 38.958125] | 65.796124 [64.032416, 71.280666] | 0.581379 [0.542875, 0.595689] |
| cpp-typed-slot-interpreter | 37.534937 [36.535541, 37.721750] | 66.148708 [64.674166, 71.386291] | 0.567951 [0.511801, 0.580909] |
| cpp-tiered-jit | 43.302146 [42.208166, 43.553708] | 65.457291 [64.658416, 72.712583] | 0.661994 [0.591886, 0.667339] |
| cpp-trace-jit | 37.849563 [36.992833, 40.662458] | 65.931396 [64.740125, 70.578916] | 0.578867 [0.524134, 0.611891] |
| cpp-whole-program-aot | 46.164291 [45.921625, 47.476416] | 66.507833 [64.624000, 70.251708] | 0.698258 [0.659572, 0.712410] |

### CPU through all paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 41.707978 [41.539416, 42.557000] | 73.714395 [72.261166, 80.908583] | 0.566878 [0.521889, 0.577643] |
| cpp-typed-slot-interpreter | 40.222042 [39.284916, 40.475333] | 74.131062 [72.549250, 80.410000] | 0.543348 [0.488558, 0.553383] |
| cpp-tiered-jit | 52.504583 [51.732791, 55.154041] | 73.661708 [73.116625, 81.515791] | 0.715096 [0.636761, 0.751651] |
| cpp-trace-jit | 40.670458 [39.906541, 44.002875] | 74.228396 [73.158375, 81.576458] | 0.550523 [0.489192, 0.585419] |
| cpp-whole-program-aot | 48.672125 [48.317083, 50.030166] | 74.725020 [72.577708, 80.003000] | 0.651600 [0.609339, 0.669958] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 45.359375 [45.234375, 45.500000] | 89.585938 [85.187500, 89.953125] | 0.505893 [0.503561, 0.533199] |
| cpp-typed-slot-interpreter | 44.726562 [44.609375, 44.937500] | 89.617188 [89.328125, 89.843750] | 0.499172 [0.496870, 0.501920] |
| cpp-tiered-jit | 65.328125 [63.640625, 65.875000] | 89.570312 [84.468750, 90.515625] | 0.729160 [0.703090, 0.775435] |
| cpp-trace-jit | 44.937500 [44.750000, 45.109375] | 89.710938 [89.390625, 90.140625] | 0.500696 [0.498180, 0.504632] |
| cpp-whole-program-aot | 51.343750 [51.125000, 51.390625] | 89.578125 [84.765625, 89.781250] | 0.572586 [0.570136, 0.605714] |

## sustained-read: rollback-full

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 18643.984132 [18409.548715, 18699.313052] | 16346.697153 [16232.604566, 16480.145467] | 1.141698 [1.117074, 1.149612] |
| cpp-typed-slot-interpreter | 19021.105110 [18193.336954, 21173.276223] | 17711.605133 [16184.788838, 18095.495927] | 1.158598 [1.023733, 1.199508] |
| cpp-tiered-jit | 20207.313289 [19438.134118, 22332.337187] | 17533.972233 [16185.367234, 18139.696295] | 1.222666 [1.150758, 1.250336] |
| cpp-trace-jit | 18418.360244 [17865.086440, 20256.632116] | 16441.244214 [16282.519626, 17832.649832] | 1.120868 [1.062902, 1.215202] |
| cpp-whole-program-aot | 19422.862408 [18442.483359, 21464.261513] | 17368.686586 [16306.270533, 18082.339969] | 1.167813 [1.094490, 1.198652] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 1.740125 [1.735166, 1.745250] | 1.726730 [1.713459, 1.738958] | 1.006116 [0.997820, 1.018554] |
| cpp-typed-slot-interpreter | 1.710125 [1.525417, 1.741208] | 1.567833 [1.548167, 1.741583] | 0.992724 [0.969057, 1.111349] |
| cpp-tiered-jit | 1.554000 [1.428458, 1.657708] | 1.578396 [1.542375, 1.746000] | 0.942891 [0.914298, 1.026401] |
| cpp-trace-jit | 1.749500 [1.571166, 1.780167] | 1.716104 [1.560417, 1.727166] | 1.019075 [0.959307, 1.098630] |
| cpp-whole-program-aot | 1.691354 [1.509333, 1.766584] | 1.587000 [1.546583, 1.730417] | 0.986672 [0.966440, 1.081160] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.073712 [0.073412, 0.074103] | 0.063053 [0.062604, 0.063445] | 1.167725 [1.158608, 1.183684] |
| cpp-typed-slot-interpreter | 0.072200 [0.064313, 0.074639] | 0.058208 [0.057148, 0.063600] | 1.149222 [1.100697, 1.287153] |
| cpp-tiered-jit | 0.070032 [0.064507, 0.073052] | 0.058851 [0.057006, 0.063620] | 1.138731 [1.117366, 1.205152] |
| cpp-trace-jit | 0.074254 [0.066677, 0.075769] | 0.062684 [0.057918, 0.063243] | 1.185742 [1.087312, 1.253529] |
| cpp-whole-program-aot | 0.070553 [0.063590, 0.072923] | 0.059215 [0.057148, 0.063013] | 1.141007 [1.101406, 1.212091] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 46.078125 [45.937500, 46.250000] | 110.132812 [109.656250, 110.703125] | 0.418414 [0.416301, 0.420455] |
| cpp-typed-slot-interpreter | 45.171875 [45.046875, 45.484375] | 110.039062 [109.750000, 122.015625] | 0.410183 [0.372135, 0.414436] |
| cpp-tiered-jit | 80.664062 [79.531250, 80.984375] | 110.218750 [109.765625, 123.000000] | 0.729954 [0.649390, 0.735516] |
| cpp-trace-jit | 45.562500 [45.484375, 45.750000] | 110.375000 [109.953125, 110.859375] | 0.412614 [0.410712, 0.416086] |
| cpp-whole-program-aot | 52.007812 [51.906250, 52.156250] | 110.312500 [105.375000, 122.812500] | 0.471397 [0.423791, 0.494217] |

## sustained-read: wal-full-local

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 19988.455417 [18860.609370, 21724.450035] | 18397.580138 [17141.825878, 19188.283634] | 1.117609 [1.058530, 1.153370] |
| cpp-typed-slot-interpreter | 19331.551967 [18822.313095, 21523.040925] | 17361.172002 [17010.294701, 19205.955767] | 1.112102 [1.022260, 1.262752] |
| cpp-tiered-jit | 20382.174977 [20223.702803, 20468.173217] | 17289.548365 [17231.194399, 17425.513811] | 1.179124 [1.168609, 1.187254] |
| cpp-trace-jit | 19715.561927 [18428.058224, 20887.186432] | 18019.928594 [17125.238331, 19234.964549] | 1.094525 [1.064350, 1.116697] |
| cpp-whole-program-aot | 19391.198485 [18572.133611, 21890.648322] | 17412.510393 [17339.339834, 19152.426522] | 1.113019 [0.976886, 1.163129] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 1.589667 [1.485625, 1.697291] | 1.491437 [1.451709, 1.638542] | 1.028939 [1.004839, 1.124050] |
| cpp-typed-slot-interpreter | 1.633417 [1.494500, 1.695542] | 1.621001 [1.452666, 1.641917] | 1.028605 [0.910217, 1.079363] |
| cpp-tiered-jit | 1.589917 [1.585459, 1.597000] | 1.628250 [1.614417, 1.634583] | 0.975676 [0.971432, 0.985856] |
| cpp-trace-jit | 1.587979 [1.538834, 1.728666] | 1.550958 [1.449875, 1.646375] | 1.043837 [0.989700, 1.063943] |
| cpp-whole-program-aot | 1.665542 [1.474583, 1.692167] | 1.617230 [1.458250, 1.624000] | 1.030608 [0.999209, 1.154669] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.065587 [0.060628, 0.069695] | 0.055919 [0.054096, 0.059969] | 1.147150 [1.101871, 1.223939] |
| cpp-typed-slot-interpreter | 0.066656 [0.061133, 0.069860] | 0.059445 [0.053956, 0.059897] | 1.148238 [1.022035, 1.189500] |
| cpp-tiered-jit | 0.068204 [0.068068, 0.068483] | 0.059678 [0.059189, 0.059939] | 1.142292 [1.135664, 1.152597] |
| cpp-trace-jit | 0.065568 [0.062821, 0.071074] | 0.057444 [0.053937, 0.060243] | 1.163207 [1.120754, 1.192421] |
| cpp-whole-program-aot | 0.068257 [0.060322, 0.069023] | 0.059147 [0.054097, 0.059568] | 1.151006 [1.097406, 1.268724] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 46.179688 [46.015625, 46.359375] | 110.406250 [109.875000, 122.500000] | 0.418294 [0.378444, 0.419849] |
| cpp-typed-slot-interpreter | 45.429688 [45.218750, 45.609375] | 110.359375 [110.156250, 122.421875] | 0.411399 [0.370900, 0.413984] |
| cpp-tiered-jit | 80.187500 [79.375000, 81.000000] | 110.304688 [109.953125, 110.484375] | 0.728719 [0.719343, 0.733343] |
| cpp-trace-jit | 45.578125 [45.500000, 45.718750] | 110.117188 [109.531250, 110.468750] | 0.413798 [0.411881, 0.415977] |
| cpp-whole-program-aot | 52.023438 [51.750000, 52.156250] | 110.453125 [109.984375, 123.000000] | 0.469668 [0.424035, 0.472368] |

## persisted-write: rollback-full

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 3605.641904 [3515.060651, 3745.399888] | 2879.574011 [2804.894255, 2939.431183] | 1.255042 [1.202740, 1.327001] |
| cpp-typed-slot-interpreter | 3713.271270 [3579.843227, 3779.572794] | 2987.054397 [2946.642095, 3091.841848] | 1.238517 [1.190492, 1.280489] |
| cpp-tiered-jit | 3844.933220 [3699.128145, 3947.993672] | 2981.401624 [2940.181565, 3009.139735] | 1.293999 [1.239782, 1.332254] |
| cpp-trace-jit | 3873.173023 [2292.984269, 3916.645941] | 3089.054057 [2971.459245, 3135.547566] | 1.255622 [0.731890, 1.283882] |
| cpp-whole-program-aot | 3920.611186 [3889.968608, 3937.997347] | 3096.018830 [3027.265827, 3111.578805] | 1.266517 [1.251075, 1.300843] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 5.203917 [4.979083, 5.432916] | 9.435042 [9.188583, 9.713375] | 0.552218 [0.512601, 0.573012] |
| cpp-typed-slot-interpreter | 5.011062 [4.854791, 5.685958] | 9.194750 [8.989750, 9.329750] | 0.543649 [0.528746, 0.618552] |
| cpp-tiered-jit | 4.891334 [4.742916, 5.039209] | 9.213271 [9.013458, 9.243250] | 0.534810 [0.513379, 0.553590] |
| cpp-trace-jit | 4.734104 [4.617208, 19.145792] | 8.998062 [8.909750, 9.292625] | 0.525875 [0.511247, 2.148858] |
| cpp-whole-program-aot | 4.668292 [4.604833, 4.776208] | 9.032355 [8.886917, 9.207666] | 0.516798 [0.500584, 0.534533] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.344922 [0.336034, 0.351219] | 0.325338 [0.319979, 0.332677] | 1.056480 [1.010089, 1.091835] |
| cpp-typed-slot-interpreter | 0.338653 [0.332729, 0.348540] | 0.311489 [0.299764, 0.316581] | 1.090506 [1.054232, 1.125703] |
| cpp-tiered-jit | 0.350757 [0.344256, 0.359298] | 0.312240 [0.306499, 0.317987] | 1.117118 [1.085603, 1.164281] |
| cpp-trace-jit | 0.328650 [0.324734, 0.335598] | 0.299859 [0.296832, 0.310371] | 1.087848 [1.073109, 1.114114] |
| cpp-whole-program-aot | 0.322341 [0.320023, 0.324051] | 0.300786 [0.299014, 0.304677] | 1.069542 [1.055107, 1.081926] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 45.554688 [45.359375, 45.750000] | 95.039062 [94.890625, 95.343750] | 0.478696 [0.476237, 0.481737] |
| cpp-typed-slot-interpreter | 44.804688 [44.734375, 45.000000] | 95.070312 [94.843750, 95.421875] | 0.471357 [0.468806, 0.472982] |
| cpp-tiered-jit | 93.414062 [91.234375, 93.984375] | 95.054688 [94.765625, 95.218750] | 0.982259 [0.959888, 0.988659] |
| cpp-trace-jit | 44.953125 [44.937500, 45.250000] | 95.070312 [94.750000, 95.281250] | 0.473424 [0.471707, 0.475594] |
| cpp-whole-program-aot | 51.484375 [51.437500, 51.703125] | 95.046875 [94.656250, 95.484375] | 0.542029 [0.539192, 0.543909] |

## persisted-write: wal-full-local

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 7089.470868 [6847.943524, 7175.043409] | 6750.109038 [6284.272687, 6820.888469] | 1.054515 [1.016549, 1.101500] |
| cpp-typed-slot-interpreter | 6942.166648 [6691.823090, 7282.512098] | 6769.118726 [6591.192568, 6818.792216] | 1.025853 [0.989027, 1.068679] |
| cpp-tiered-jit | 8168.579529 [7546.625173, 8312.968293] | 6772.989093 [6717.901490, 6814.876213] | 1.203211 [1.123360, 1.229270] |
| cpp-trace-jit | 6824.582378 [6504.265283, 6915.446991] | 6745.724489 [6691.477550, 6787.609810] | 1.013909 [0.972022, 1.025430] |
| cpp-whole-program-aot | 7226.021672 [6801.722420, 7343.840349] | 6723.019458 [6508.805182, 6774.195160] | 1.077379 [1.015887, 1.110624] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 2.432375 [2.357833, 2.524958] | 4.133229 [4.109458, 4.331583] | 0.586581 [0.571244, 0.609550] |
| cpp-typed-slot-interpreter | 2.496896 [2.386750, 2.575875] | 4.137812 [4.123583, 4.175333] | 0.603435 [0.576655, 0.618735] |
| cpp-tiered-jit | 2.246688 [2.171792, 2.597500] | 4.127229 [4.107000, 4.160250] | 0.543518 [0.524313, 0.625753] |
| cpp-trace-jit | 2.514000 [2.457542, 2.627250] | 4.148041 [4.122292, 4.181500] | 0.605953 [0.592863, 0.635157] |
| cpp-whole-program-aot | 2.385416 [2.324125, 2.517667] | 4.155396 [4.125208, 4.177333] | 0.575728 [0.560745, 0.604833] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.162617 [0.160973, 0.167178] | 0.146854 [0.145227, 0.157740] | 1.107771 [1.059830, 1.127248] |
| cpp-typed-slot-interpreter | 0.164991 [0.163671, 0.168414] | 0.146316 [0.145039, 0.147807] | 1.129124 [1.113609, 1.149638] |
| cpp-tiered-jit | 0.178820 [0.177614, 0.185480] | 0.146470 [0.145111, 0.147358] | 1.222668 [1.208824, 1.258721] |
| cpp-trace-jit | 0.168315 [0.166993, 0.172868] | 0.147027 [0.144757, 0.148076] | 1.144926 [1.133933, 1.167423] |
| cpp-whole-program-aot | 0.159635 [0.158317, 0.163595] | 0.146837 [0.145737, 0.148669] | 1.087266 [1.069415, 1.105807] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 45.710938 [45.453125, 45.906250] | 100.226562 [95.500000, 100.531250] | 0.456657 [0.452129, 0.478403] |
| cpp-typed-slot-interpreter | 44.906250 [44.765625, 45.156250] | 97.859375 [95.093750, 100.671875] | 0.459206 [0.446567, 0.474860] |
| cpp-tiered-jit | 93.195312 [91.921875, 94.234375] | 99.953125 [95.640625, 100.593750] | 0.937912 [0.914414, 0.975331] |
| cpp-trace-jit | 45.070312 [44.984375, 45.500000] | 100.054688 [95.203125, 100.718750] | 0.452597 [0.448805, 0.473494] |
| cpp-whole-program-aot | 51.593750 [51.515625, 51.875000] | 97.859375 [95.468750, 100.343750] | 0.527717 [0.515213, 0.542062] |

## Individual core gate failures

The initial gate requires each retained startup time/CPU/RSS ratio to be at most 2. For both sustained-read and persisted-write cohorts, each p95 latency, CPU per validated response, and peak-RSS ratio must be at most 2, and throughput must be at least 0.5 of Node. Every failing pair is retained below; passing medians do not cancel a failed pair.

| Cohort | Profile | Strategy | Round | Metric | VJ | Node | VJ / Node |
|---|---|---|---:|---|---:|---:|---:|
| persisted-write | rollback-full | cpp-trace-jit | 10 | latencyP95Ms | 19.145792 | 8.909750 | 2.148858 |

## Reproduction and provenance

The retained evidence directory is `docs/plan/evidence/cpp-literal-owner-replacement-2026-10-04/`. `acquisition/commands.json` records exact commands, environments, producer identity, report hashes, terminal outcomes, and process-group cleanup. The manifests bind C++ products and sources, Node and workload dependencies, the resource observer, Rust/Cargo inputs, and the actual internal APFS database location.

`replay_profile_comparison.py` requires the complete terminal matrix before writing `strict-replayed-results.json`. `publish_replayed_comparison.py` consumes that complete replay and rechecks each report hash. `archive_final_databases.py` preserves final cohort state after successful replay; publication verifies all archive identities and hashes. The detailed JSON retains all ten metrics for every cohort; tables show the core startup or sustained metrics appropriate to each workload phase.

Independent replay result SHA-256: `4272209a4cfb2aaf7d5c5e786bfc1c6dc7334ad715e234c4a1b9a774681dd54e`.

Do not rerun acquisition into this evidence directory. A new generation requires a new directory, a fresh identity snapshot, and independent replay.
