# C++ Persistent Journal Policy: Five-Policy Equivalent Application Comparison

Status: complete acquisition and independent strict replay; scope is the fixed application on ARM64/macOS.

## Evidence and interpretation

All forty-five cohorts retain ten alternating VJ/Node pairs at concurrency 16: five build-selected C++ strategies, three explicit storage profiles, and three workload phases. The 900 comparative application processes validate 39,300,000 load responses. Seven component tests and six diagnostic admission processes precede the comparison. No Rust or Cargo input changed across the 3,399 pinned inputs.

VJ uses ordinary `vj run --sqlite-profile=<profile> app.vj` with complete static checking. Compiler source caching and startup, tier, and client diagnostic traces are disabled in scored cohorts. Node uses its original synchronous database path. Both implementations use the same populated persistent fixture, journal profile, FULL synchronous mode, and SQLite dependency. Fixture preparation closes before each child timer and spawn. Rollback fixtures begin in DELETE mode; PERSIST is configured on the measured application connection. WAL fixture preparation uses WAL. All application connection configuration remains inside startup.

The workload phases use 1,000 startup, 120,000 sustained-read, and 10,000 persisted-write requests per process. Response status, headers, and content are checked by the pinned tested harness. Readiness health records and integer process-resource conversions independently replay. Persisted category rows are checked before shutdown, after graceful shutdown, and by an independent database reopen. All forty-five final cohort databases and existing sidecars are preserved as byte-identical raw archives, with separate independently integrity-checked verification copies. These describe only final cohort states, not all 900 process databases; archived write rows match the expected committed state. The replay does not independently reconstruct every raw load response or bootstrap confidence interval.

Each table cell is median [minimum, maximum] across ten observations. Paired ratios are computed per VJ/Node pair before summarizing. They need not equal the ratio of absolute medians. Lower is better except throughput. RSS is the observed sampled maximum, not proof of an unsampled process maximum.

This source generation includes the immutable C++ and Node storage-policy owners, including PERSIST/FULL/NORMAL and is evaluated on its own. Different-source historical scores cannot establish causal gains from this replacement. A nonrecurring historical latency failure is not proof that its cause has been eliminated. Default-build cutover, valid-artifact warm startup and broader applications/platforms remain unqualified. DELETE/FULL remains the default storage profile. PERSIST results do not replace or repair historical DELETE failures.

## startup: rollback-full

### First valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.747313 [41.408750, 45.095291] | 59.247729 [56.770750, 64.419917] | 0.749556 [0.657532, 0.784048] |
| cpp-typed-slot-interpreter | 44.607104 [41.216875, 46.986417] | 59.945604 [57.021542, 60.850375] | 0.744078 [0.716371, 0.786153] |
| cpp-tiered-jit | 44.334167 [41.089000, 45.157833] | 59.324541 [56.949042, 65.127625] | 0.751203 [0.630900, 0.768548] |
| cpp-trace-jit | 43.288937 [41.974083, 45.761833] | 59.468395 [57.533292, 60.827667] | 0.739236 [0.700330, 0.752319] |
| cpp-whole-program-aot | 49.564229 [48.001959, 54.566083] | 59.815126 [58.075583, 64.767542] | 0.843417 [0.744690, 0.893827] |

### All representative paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 50.693354 [48.688125, 51.565250] | 68.250584 [65.783625, 73.216917] | 0.748577 [0.664985, 0.775371] |
| cpp-typed-slot-interpreter | 50.690125 [47.243959, 56.821792] | 68.867042 [65.813125, 69.875875] | 0.735520 [0.717850, 0.825878] |
| cpp-tiered-jit | 51.016625 [47.870208, 54.327209] | 68.034604 [65.612500, 73.835291] | 0.758357 [0.648338, 0.782762] |
| cpp-trace-jit | 50.222625 [48.411250, 52.714625] | 68.153833 [66.243959, 69.985083] | 0.738477 [0.726126, 0.761904] |
| cpp-whole-program-aot | 55.292209 [54.079042, 64.691041] | 68.839250 [66.842000, 73.612917] | 0.820456 [0.740477, 0.921948] |

### CPU through first valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 38.984166 [38.643708, 39.427291] | 65.293083 [64.092875, 66.216833] | 0.596588 [0.587652, 0.609784] |
| cpp-typed-slot-interpreter | 37.946854 [37.481375, 39.050833] | 65.326958 [63.830333, 68.047916] | 0.586360 [0.563453, 0.592335] |
| cpp-tiered-jit | 43.612020 [39.996750, 44.414500] | 65.689437 [64.409416, 67.083666] | 0.667120 [0.597126, 0.685034] |
| cpp-trace-jit | 38.480041 [38.240208, 40.135125] | 65.648208 [64.479833, 67.053416] | 0.592120 [0.577830, 0.598555] |
| cpp-whole-program-aot | 45.378603 [44.964833, 46.558166] | 65.736937 [64.879416, 68.249000] | 0.693977 [0.667937, 0.702860] |

### CPU through all paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 42.580749 [42.231500, 43.101208] | 74.012083 [72.232291, 75.233916] | 0.576944 [0.565718, 0.592066] |
| cpp-typed-slot-interpreter | 40.662042 [40.112250, 41.749666] | 73.662770 [72.475708, 77.493041] | 0.554954 [0.530288, 0.562834] |
| cpp-tiered-jit | 53.013645 [47.752083, 53.629333] | 73.873896 [72.620333, 75.851250] | 0.718280 [0.639417, 0.733080] |
| cpp-trace-jit | 41.476083 [41.037083, 43.055875] | 73.996333 [72.565625, 75.643041] | 0.563658 [0.547782, 0.569318] |
| cpp-whole-program-aot | 47.828958 [47.504625, 49.135958] | 74.299958 [72.921666, 76.726416] | 0.649048 [0.626218, 0.655909] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 45.570312 [45.265625, 45.687500] | 89.500000 [84.531250, 89.812500] | 0.509422 [0.505056, 0.538632] |
| cpp-typed-slot-interpreter | 44.695312 [44.562500, 45.078125] | 89.578125 [89.406250, 89.890625] | 0.499520 [0.495741, 0.502788] |
| cpp-tiered-jit | 65.367188 [64.296875, 65.750000] | 89.625000 [89.359375, 89.765625] | 0.729515 [0.717024, 0.732463] |
| cpp-trace-jit | 44.937500 [44.781250, 45.234375] | 89.492188 [84.875000, 89.875000] | 0.502921 [0.500000, 0.528579] |
| cpp-whole-program-aot | 51.312500 [51.218750, 51.468750] | 89.726562 [84.875000, 89.906250] | 0.572275 [0.569889, 0.605854] |

## startup: rollback-persist-full

### First valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 43.829125 [41.556167, 45.450542] | 58.988208 [57.175750, 65.113250] | 0.737910 [0.651152, 0.783048] |
| cpp-typed-slot-interpreter | 44.710791 [42.157333, 45.649084] | 58.703250 [56.967792, 60.204875] | 0.760991 [0.706383, 0.784094] |
| cpp-tiered-jit | 43.737188 [41.316083, 44.871042] | 59.150729 [56.907459, 60.487292] | 0.736912 [0.689605, 0.764942] |
| cpp-trace-jit | 44.943541 [40.939000, 50.770458] | 58.785333 [56.767333, 65.659875] | 0.769916 [0.662049, 0.794519] |
| cpp-whole-program-aot | 50.725896 [47.547917, 52.339584] | 59.686292 [58.707917, 64.864375] | 0.837571 [0.790664, 0.878073] |

### All representative paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 50.457334 [48.524625, 52.679042] | 67.944937 [65.798042, 73.879959] | 0.746831 [0.658880, 0.775706] |
| cpp-typed-slot-interpreter | 51.105001 [48.369291, 53.087042] | 67.552083 [65.780750, 69.564375] | 0.757841 [0.710504, 0.785118] |
| cpp-tiered-jit | 50.713605 [47.822958, 52.022959] | 68.029188 [65.471584, 70.285417] | 0.743440 [0.714175, 0.768047] |
| cpp-trace-jit | 51.230958 [50.173125, 56.883000] | 67.378187 [65.316958, 74.648500] | 0.763603 [0.672125, 0.781837] |
| cpp-whole-program-aot | 57.063501 [55.072208, 58.317292] | 68.613937 [67.340292, 74.230209] | 0.829802 [0.785627, 0.850960] |

### CPU through first valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 39.210333 [38.470083, 39.511833] | 65.587083 [64.499208, 67.575166] | 0.598775 [0.579896, 0.606330] |
| cpp-typed-slot-interpreter | 38.007499 [37.632625, 40.003000] | 65.984000 [64.795333, 66.634000] | 0.577373 [0.571514, 0.606005] |
| cpp-tiered-jit | 43.855229 [42.684458, 44.762958] | 65.616146 [64.987500, 66.469208] | 0.667965 [0.653230, 0.682789] |
| cpp-trace-jit | 38.597229 [38.087333, 44.653333] | 65.889687 [64.833833, 67.361625] | 0.586473 [0.568982, 0.665099] |
| cpp-whole-program-aot | 45.297187 [44.801375, 45.667375] | 65.880354 [64.853958, 66.819708] | 0.682872 [0.675458, 0.701354] |

### CPU through all paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 42.797749 [42.016333, 43.174125] | 73.953603 [72.976708, 76.451791] | 0.579970 [0.560112, 0.588524] |
| cpp-typed-slot-interpreter | 40.745896 [40.402833, 43.165000] | 74.284625 [73.344958, 75.131250] | 0.549342 [0.544057, 0.574528] |
| cpp-tiered-jit | 53.303375 [52.199750, 56.561791] | 74.230728 [73.282083, 74.547041] | 0.721252 [0.704980, 0.771433] |
| cpp-trace-jit | 41.443313 [40.914833, 47.489250] | 74.634812 [73.108666, 75.903791] | 0.556191 [0.547305, 0.629147] |
| cpp-whole-program-aot | 47.804103 [47.450000, 48.266083] | 74.153812 [73.250791, 76.138458] | 0.643408 [0.629503, 0.652755] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 45.515625 [45.218750, 45.593750] | 89.554688 [84.984375, 89.781250] | 0.508149 [0.504880, 0.536496] |
| cpp-typed-slot-interpreter | 44.843750 [44.593750, 45.109375] | 89.570312 [85.109375, 89.828125] | 0.501571 [0.497473, 0.524509] |
| cpp-tiered-jit | 65.375000 [64.468750, 65.812500] | 89.562500 [89.343750, 89.781250] | 0.728984 [0.720321, 0.734370] |
| cpp-trace-jit | 45.015625 [44.828125, 45.187500] | 89.664062 [89.609375, 89.828125] | 0.501742 [0.500087, 0.503833] |
| cpp-whole-program-aot | 51.312500 [51.218750, 51.625000] | 89.460938 [84.890625, 89.765625] | 0.573912 [0.570583, 0.608135] |

## startup: wal-full-local

### First valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 44.110500 [42.496625, 45.454333] | 59.640563 [58.338291, 60.722541] | 0.742010 [0.712589, 0.765564] |
| cpp-typed-slot-interpreter | 44.831772 [41.327834, 45.469000] | 58.974646 [57.407708, 60.836041] | 0.761437 [0.682409, 0.780970] |
| cpp-tiered-jit | 44.320499 [44.084917, 45.706042] | 59.384292 [57.082417, 60.580375] | 0.748739 [0.731900, 0.796370] |
| cpp-trace-jit | 44.685167 [41.822959, 46.591250] | 58.837125 [58.009000, 68.417958] | 0.746903 [0.654945, 0.784021] |
| cpp-whole-program-aot | 50.742083 [48.025042, 52.072875] | 59.895105 [57.287541, 77.137292] | 0.835837 [0.661747, 0.902423] |

### All representative paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 50.727104 [48.922000, 51.821958] | 68.403917 [67.236166, 69.225375] | 0.743558 [0.721339, 0.758418] |
| cpp-typed-slot-interpreter | 51.000167 [48.165125, 53.542000] | 67.834146 [65.932708, 69.708250] | 0.754094 [0.690953, 0.787523] |
| cpp-tiered-jit | 51.022125 [50.224458, 54.572667] | 68.300105 [65.681333, 69.389917] | 0.749293 [0.731943, 0.791122] |
| cpp-trace-jit | 50.753542 [48.126917, 55.235209] | 67.610146 [66.517500, 78.660166] | 0.746067 [0.702201, 0.778232] |
| cpp-whole-program-aot | 57.206604 [54.180833, 58.426291] | 68.718521 [65.624375, 87.338875] | 0.820139 [0.654920, 0.871829] |

### CPU through first valid health response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 39.174124 [38.116166, 39.521458] | 64.998333 [64.291500, 66.226041] | 0.600473 [0.575546, 0.614597] |
| cpp-typed-slot-interpreter | 38.077646 [36.996125, 38.537000] | 65.776729 [64.207750, 67.843208] | 0.581003 [0.550478, 0.593902] |
| cpp-tiered-jit | 44.232166 [43.187666, 44.664125] | 65.675729 [64.622166, 67.446291] | 0.673075 [0.642022, 0.684338] |
| cpp-trace-jit | 38.929916 [38.316208, 39.568791] | 65.897728 [64.830291, 73.333166] | 0.590877 [0.522495, 0.607860] |
| cpp-whole-program-aot | 45.244771 [44.913166, 46.489375] | 66.543000 [65.374916, 89.999833] | 0.683039 [0.516550, 0.689791] |

### CPU through all paths ready (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 42.630104 [41.837708, 43.081833] | 73.728437 [72.580916, 74.478583] | 0.579260 [0.567328, 0.588095] |
| cpp-typed-slot-interpreter | 40.964292 [39.801916, 41.349208] | 74.223791 [72.245375, 76.560083] | 0.553224 [0.530626, 0.565725] |
| cpp-tiered-jit | 53.066333 [52.630041, 54.673083] | 74.250854 [73.328000, 76.141250] | 0.715190 [0.696652, 0.726976] |
| cpp-trace-jit | 41.763271 [41.339416, 42.274083] | 74.389958 [73.543458, 83.365750] | 0.561058 [0.498954, 0.574154] |
| cpp-whole-program-aot | 47.673000 [47.235041, 48.936250] | 74.942250 [73.982791, 99.313750] | 0.636707 [0.492744, 0.649534] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 45.546875 [45.296875, 45.750000] | 89.734375 [85.750000, 89.859375] | 0.507974 [0.505404, 0.532799] |
| cpp-typed-slot-interpreter | 44.789062 [44.562500, 45.015625] | 89.617188 [84.843750, 89.937500] | 0.499521 [0.497558, 0.530571] |
| cpp-tiered-jit | 65.531250 [64.531250, 65.734375] | 89.687500 [85.875000, 89.765625] | 0.731325 [0.720391, 0.760189] |
| cpp-trace-jit | 45.046875 [44.750000, 45.312500] | 89.593750 [89.359375, 89.734375] | 0.502620 [0.499738, 0.505590] |
| cpp-whole-program-aot | 51.375000 [51.250000, 51.500000] | 89.671875 [85.078125, 89.906250] | 0.572600 [0.571255, 0.604224] |

## sustained-read: rollback-full

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 18656.370308 [18361.181073, 18765.806160] | 16370.724072 [16315.067335, 16691.540637] | 1.137659 [1.116381, 1.150213] |
| cpp-typed-slot-interpreter | 18800.491233 [18659.594266, 18857.493115] | 16410.887300 [16336.520710, 16446.667082] | 1.145651 [1.138425, 1.153776] |
| cpp-tiered-jit | 19756.029306 [19362.004731, 22492.505248] | 16359.537266 [16164.274650, 17905.521851] | 1.204391 [1.180260, 1.256177] |
| cpp-trace-jit | 19414.656638 [18340.167583, 20615.029062] | 17063.677585 [16217.350425, 18042.787118] | 1.136191 [1.122643, 1.158749] |
| cpp-whole-program-aot | 19920.441274 [18683.500968, 21186.749277] | 16214.170987 [16012.564436, 17668.299216] | 1.184107 [1.164725, 1.304258] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 1.740604 [1.729750, 1.758167] | 1.722687 [1.659333, 1.727916] | 1.010297 [1.001061, 1.048664] |
| cpp-typed-slot-interpreter | 1.723500 [1.718292, 1.732166] | 1.720562 [1.715041, 1.725250] | 1.003174 [0.997364, 1.008180] |
| cpp-tiered-jit | 1.642917 [1.422125, 1.654916] | 1.715313 [1.558042, 1.733125] | 0.957709 [0.912764, 0.982414] |
| cpp-trace-jit | 1.657125 [1.563625, 1.749708] | 1.641042 [1.551042, 1.731292] | 1.011674 [0.995781, 1.020397] |
| cpp-whole-program-aot | 1.620417 [1.517334, 1.724125] | 1.690729 [1.577917, 1.748500] | 0.970588 [0.921449, 0.986059] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.073532 [0.072495, 0.074633] | 0.062887 [0.061768, 0.063139] | 1.169898 [1.161113, 1.191488] |
| cpp-typed-slot-interpreter | 0.073142 [0.072945, 0.073643] | 0.062809 [0.062627, 0.063069] | 1.165761 [1.159442, 1.170942] |
| cpp-tiered-jit | 0.072388 [0.064084, 0.072978] | 0.062748 [0.057730, 0.063442] | 1.150254 [1.110066, 1.171783] |
| cpp-trace-jit | 0.070178 [0.065870, 0.074493] | 0.060396 [0.057157, 0.063354] | 1.161742 [1.133448, 1.184451] |
| cpp-whole-program-aot | 0.068645 [0.064379, 0.072926] | 0.062934 [0.058431, 0.064239] | 1.120118 [1.034889, 1.135225] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 46.085938 [45.843750, 46.421875] | 109.734375 [109.390625, 122.500000] | 0.419156 [0.375128, 0.423368] |
| cpp-typed-slot-interpreter | 45.539062 [45.250000, 45.609375] | 110.132812 [109.453125, 122.484375] | 0.413078 [0.369690, 0.416417] |
| cpp-tiered-jit | 80.539062 [79.453125, 81.203125] | 109.945312 [109.250000, 122.062500] | 0.729285 [0.659498, 0.739471] |
| cpp-trace-jit | 45.703125 [45.343750, 45.828125] | 109.812500 [109.703125, 122.296875] | 0.414836 [0.371790, 0.417284] |
| cpp-whole-program-aot | 51.992188 [51.953125, 52.203125] | 109.867188 [109.468750, 110.390625] | 0.473479 [0.470971, 0.475363] |

## sustained-read: rollback-persist-full

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 18733.513733 [18554.118997, 18865.377382] | 16361.459724 [16299.944055, 16425.890302] | 1.147043 [1.133141, 1.155606] |
| cpp-typed-slot-interpreter | 18773.384814 [18491.176261, 18822.654467] | 16379.887477 [14032.769099, 16434.531007] | 1.144476 [1.138397, 1.317859] |
| cpp-tiered-jit | 21086.097365 [19743.949359, 22385.542547] | 17829.975540 [16203.934346, 18015.318877] | 1.230981 [1.121403, 1.248761] |
| cpp-trace-jit | 20571.327827 [17812.717642, 20614.117022] | 17870.956235 [17729.334234, 18046.272110] | 1.148508 [1.003529, 1.159666] |
| cpp-whole-program-aot | 20820.770177 [18760.169577, 21190.633254] | 16949.958480 [15679.988253, 17537.925641] | 1.208686 [1.146542, 1.337692] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 1.732521 [1.724375, 1.745959] | 1.724959 [1.717916, 1.732167] | 1.002931 [0.995694, 1.016324] |
| cpp-typed-slot-interpreter | 1.724355 [1.719833, 1.738042] | 1.718979 [1.717084, 2.188459] | 1.002450 [0.794185, 1.008070] |
| cpp-tiered-jit | 1.524230 [1.430125, 1.641917] | 1.563395 [1.551375, 1.737958] | 0.932202 [0.917761, 1.034687] |
| cpp-trace-jit | 1.567709 [1.564250, 1.774792] | 1.561187 [1.551333, 1.574542] | 1.005190 [0.995740, 1.130411] |
| cpp-whole-program-aot | 1.529375 [1.517208, 1.723375] | 1.623667 [1.581875, 1.759167] | 0.953540 [0.866472, 0.982639] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.073268 [0.072813, 0.073966] | 0.062920 [0.062739, 0.063178] | 1.162122 [1.156284, 1.174514] |
| cpp-typed-slot-interpreter | 0.073168 [0.072828, 0.073915] | 0.062873 [0.062724, 0.070162] | 1.164076 [1.053492, 1.167692] |
| cpp-tiered-jit | 0.067114 [0.064401, 0.072210] | 0.057998 [0.057383, 0.063600] | 1.129801 [1.114537, 1.198298] |
| cpp-trace-jit | 0.066024 [0.065860, 0.073970] | 0.057818 [0.057276, 0.058277] | 1.143838 [1.133726, 1.272583] |
| cpp-whole-program-aot | 0.065219 [0.064474, 0.072765] | 0.060527 [0.058808, 0.064720] | 1.094348 [1.004295, 1.131125] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 46.312500 [45.828125, 46.625000] | 109.992188 [109.609375, 122.437500] | 0.419279 [0.374298, 0.424829] |
| cpp-typed-slot-interpreter | 45.507812 [45.281250, 45.734375] | 109.921875 [109.515625, 121.843750] | 0.413121 [0.373733, 0.417606] |
| cpp-tiered-jit | 80.664062 [79.671875, 81.093750] | 109.914062 [109.421875, 110.390625] | 0.732966 [0.725548, 0.738370] |
| cpp-trace-jit | 45.734375 [45.359375, 45.984375] | 109.820312 [109.390625, 121.562500] | 0.415654 [0.376221, 0.419052] |
| cpp-whole-program-aot | 52.015625 [51.765625, 52.281250] | 109.742188 [108.281250, 121.765625] | 0.474707 [0.426793, 0.480664] |

## sustained-read: wal-full-local

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 19219.473833 [18953.645819, 19277.464307] | 17253.730220 [17158.887017, 17345.050252] | 1.113345 [1.099429, 1.121080] |
| cpp-typed-slot-interpreter | 20219.833862 [18558.330505, 21509.509281] | 18431.252877 [17228.202891, 18945.189101] | 1.120161 [1.067941, 1.137339] |
| cpp-tiered-jit | 23047.681626 [19839.305894, 23146.277148] | 19008.018537 [17226.517004, 19082.122606] | 1.210215 [1.151672, 1.224161] |
| cpp-trace-jit | 18752.254653 [16176.666453, 18865.335614] | 17124.616505 [16649.012161, 17354.912793] | 1.093172 [0.944072, 1.098857] |
| cpp-whole-program-aot | 19892.843894 [18138.874397, 21764.157078] | 17740.711660 [14916.336135, 18827.380655] | 1.141531 [1.004019, 1.357519] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 1.677750 [1.674666, 1.693333] | 1.631749 [1.623042, 1.640167] | 1.030323 [1.022138, 1.037767] |
| cpp-typed-slot-interpreter | 1.579354 [1.490250, 1.683875] | 1.507250 [1.469291, 1.631250] | 1.019267 [1.012027, 1.079833] |
| cpp-tiered-jit | 1.382062 [1.378291, 1.596666] | 1.466667 [1.461167, 1.632125] | 0.943961 [0.935833, 0.978274] |
| cpp-trace-jit | 1.708334 [1.699417, 1.884875] | 1.640000 [1.620417, 1.670708] | 1.042873 [1.036911, 1.149928] |
| cpp-whole-program-aot | 1.559042 [1.477541, 1.726083] | 1.541813 [1.478167, 1.971959] | 1.008104 [0.794698, 1.138389] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.068883 [0.068731, 0.069623] | 0.059799 [0.059511, 0.060163] | 1.152930 [1.143965, 1.160854] |
| cpp-typed-slot-interpreter | 0.065066 [0.061286, 0.069917] | 0.056173 [0.054611, 0.059872] | 1.137632 [1.118185, 1.190426] |
| cpp-tiered-jit | 0.060963 [0.060727, 0.068282] | 0.054470 [0.054223, 0.059940] | 1.122539 [1.108589, 1.151448] |
| cpp-trace-jit | 0.070306 [0.069940, 0.075655] | 0.060249 [0.059360, 0.061665] | 1.169471 [1.163885, 1.256037] |
| cpp-whole-program-aot | 0.064890 [0.060660, 0.070487] | 0.057404 [0.054827, 0.065798] | 1.116807 [0.974896, 1.212034] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 46.367188 [46.265625, 46.421875] | 109.851562 [109.406250, 110.203125] | 0.422108 [0.420060, 0.424307] |
| cpp-typed-slot-interpreter | 45.500000 [45.343750, 45.687500] | 109.859375 [109.390625, 122.375000] | 0.413463 [0.372574, 0.417357] |
| cpp-tiered-jit | 80.617188 [79.437500, 80.984375] | 110.046875 [109.484375, 110.843750] | 0.730535 [0.717572, 0.739546] |
| cpp-trace-jit | 45.664062 [45.406250, 45.875000] | 110.062500 [109.765625, 122.296875] | 0.414462 [0.371534, 0.417045] |
| cpp-whole-program-aot | 52.085938 [51.968750, 52.265625] | 110.265625 [109.359375, 122.593750] | 0.472478 [0.423910, 0.476354] |

## persisted-write: rollback-full

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 3574.394519 [3377.822730, 3720.380423] | 2827.174439 [2542.476170, 2945.075447] | 1.263233 [1.181184, 1.347238] |
| cpp-typed-slot-interpreter | 3484.147376 [2849.517345, 3937.514209] | 2727.104368 [2289.423894, 2985.798089] | 1.278986 [1.063567, 1.342054] |
| cpp-tiered-jit | 3856.334842 [3518.692998, 3911.607195] | 2939.933826 [2727.070707, 2994.899125] | 1.319823 [1.290283, 1.365679] |
| cpp-trace-jit | 3840.702159 [2441.831131, 3897.672014] | 2999.629476 [1957.904866, 3042.835941] | 1.278813 [1.135219, 1.954023] |
| cpp-whole-program-aot | 2498.819924 [2163.195039, 3921.780224] | 1759.635897 [1481.248112, 2885.899956] | 1.360121 [1.015826, 2.467958] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 5.389792 [4.981041, 6.627583] | 9.677395 [9.382209, 11.000583] | 0.545678 [0.521507, 0.675477] |
| cpp-typed-slot-interpreter | 5.473771 [4.551250, 11.779750] | 10.135855 [9.197750, 12.619917] | 0.535612 [0.486060, 1.152758] |
| cpp-tiered-jit | 4.760500 [4.659834, 5.544208] | 9.489187 [9.268000, 10.156500] | 0.508353 [0.482314, 0.545878] |
| cpp-trace-jit | 4.794604 [4.694291, 7.138000] | 9.267167 [9.041875, 11.690125] | 0.517210 [0.409273, 0.642626] |
| cpp-whole-program-aot | 5.896854 [4.561541, 21.940583] | 12.556167 [9.400916, 31.699166] | 0.491716 [0.153983, 2.333877] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.342276 [0.332627, 0.352816] | 0.327359 [0.317200, 0.360259] | 1.046519 [0.975673, 1.078986] |
| cpp-typed-slot-interpreter | 0.353537 [0.322875, 0.398149] | 0.342037 [0.313343, 0.398759] | 1.038161 [0.951467, 1.149725] |
| cpp-tiered-jit | 0.350420 [0.348216, 0.379380] | 0.317955 [0.313052, 0.345151] | 1.099294 [1.052525, 1.120078] |
| cpp-trace-jit | 0.331264 [0.327822, 0.345404] | 0.310091 [0.305737, 0.313674] | 1.069409 [1.049195, 1.109043] |
| cpp-whole-program-aot | 0.328059 [0.323108, 0.334415] | 0.315179 [0.311579, 0.321048] | 1.041662 [1.014295, 1.068434] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 45.898438 [45.625000, 46.031250] | 95.156250 [94.890625, 95.687500] | 0.481740 [0.479099, 0.484141] |
| cpp-typed-slot-interpreter | 45.039062 [44.843750, 45.234375] | 95.328125 [94.906250, 95.609375] | 0.472521 [0.469261, 0.475963] |
| cpp-tiered-jit | 93.359375 [92.109375, 93.609375] | 95.257812 [94.921875, 95.343750] | 0.980485 [0.968457, 0.985350] |
| cpp-trace-jit | 45.242188 [44.984375, 45.406250] | 95.195312 [95.046875, 95.531250] | 0.475752 [0.471609, 0.476417] |
| cpp-whole-program-aot | 51.546875 [51.453125, 52.015625] | 95.070312 [89.640625, 95.343750] | 0.543296 [0.539925, 0.574691] |

## persisted-write: rollback-persist-full

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 4084.506607 [3783.489081, 4135.919979] | 3171.042548 [2932.071992, 3232.461281] | 1.285608 [1.203425, 1.388531] |
| cpp-typed-slot-interpreter | 3725.020761 [3267.077723, 3926.565117] | 2998.201933 [2677.994972, 3045.306857] | 1.241964 [1.087792, 1.367312] |
| cpp-tiered-jit | 4060.146124 [3837.397079, 4109.713107] | 3208.608014 [3165.125341, 3229.850841] | 1.265539 [1.203272, 1.281025] |
| cpp-trace-jit | 3948.867191 [3595.283330, 4039.345515] | 3179.160825 [3095.683874, 3214.543968] | 1.245455 [1.127300, 1.284528] |
| cpp-whole-program-aot | 4019.116167 [3856.544452, 4105.044813] | 3198.256954 [2873.329519, 3253.622783] | 1.256522 [1.210448, 1.386867] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 4.229520 [4.181250, 4.811833] | 8.891438 [8.790458, 9.443208] | 0.479306 [0.461435, 0.540026] |
| cpp-typed-slot-interpreter | 4.774938 [4.472000, 9.698833] | 9.430979 [9.267291, 10.339750] | 0.504000 [0.459150, 1.029309] |
| cpp-tiered-jit | 4.317624 [4.227834, 5.085708] | 8.977916 [8.958916, 8.986500] | 0.481187 [0.471468, 0.565928] |
| cpp-trace-jit | 4.408791 [4.228208, 4.904500] | 9.011375 [8.966834, 9.056291] | 0.489741 [0.471280, 0.546091] |
| cpp-whole-program-aot | 4.254271 [4.139334, 4.677333] | 8.944084 [8.873583, 9.376958] | 0.476916 [0.459006, 0.518427] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.306261 [0.304848, 0.320070] | 0.290877 [0.284510, 0.306380] | 1.060386 [1.016732, 1.092242] |
| cpp-typed-slot-interpreter | 0.330960 [0.326912, 0.358555] | 0.309545 [0.304841, 0.337452] | 1.071553 [0.980898, 1.159692] |
| cpp-tiered-jit | 0.330411 [0.328865, 0.342772] | 0.288418 [0.286263, 0.290214] | 1.150531 [1.138771, 1.182452] |
| cpp-trace-jit | 0.318815 [0.315772, 0.332139] | 0.289293 [0.286096, 0.294020] | 1.103057 [1.085671, 1.144331] |
| cpp-whole-program-aot | 0.305458 [0.302509, 0.314146] | 0.286540 [0.281344, 0.311166] | 1.073908 [0.989849, 1.088425] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 45.789062 [45.718750, 46.078125] | 95.226562 [95.000000, 95.375000] | 0.481068 [0.479836, 0.483388] |
| cpp-typed-slot-interpreter | 44.960938 [44.625000, 45.140625] | 95.210938 [94.781250, 95.515625] | 0.472497 [0.469814, 0.474610] |
| cpp-tiered-jit | 92.617188 [91.312500, 94.000000] | 95.304688 [94.921875, 95.578125] | 0.970844 [0.957876, 0.990288] |
| cpp-trace-jit | 45.265625 [45.062500, 45.593750] | 95.023438 [94.921875, 95.453125] | 0.476370 [0.474108, 0.478533] |
| cpp-whole-program-aot | 51.742188 [51.484375, 51.812500] | 95.164062 [94.812500, 95.562500] | 0.543551 [0.541530, 0.544678] |

## persisted-write: wal-full-local

### Validated throughput (requests/s)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 7157.036754 [6121.261579, 7244.863743] | 6658.647151 [5884.496314, 6714.201161] | 1.069107 [1.040235, 1.091289] |
| cpp-typed-slot-interpreter | 6121.831202 [4915.563522, 6607.700468] | 6068.458616 [3717.838835, 6244.436270] | 1.064305 [0.938987, 1.440340] |
| cpp-tiered-jit | 7606.462741 [6287.881373, 7753.084419] | 6590.999258 [6463.055639, 6634.729291] | 1.159630 [0.948042, 1.198336] |
| cpp-trace-jit | 5318.763105 [3436.705028, 6648.572024] | 5677.424165 [2573.335036, 6545.496792] | 0.960494 [0.576302, 2.287931] |
| cpp-whole-program-aot | 7102.766353 [6107.651945, 7185.290342] | 6554.137567 [3769.217651, 6658.291827] | 1.087577 [0.933427, 1.636850] |

### Load p95 latency (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 2.387875 [2.356583, 3.535916] | 4.165125 [4.134041, 4.675125] | 0.575415 [0.559758, 0.756325] |
| cpp-typed-slot-interpreter | 3.306770 [2.690166, 5.287417] | 4.483396 [4.345416, 7.134542] | 0.645640 [0.574589, 0.828776] |
| cpp-tiered-jit | 2.532042 [2.391250, 3.055041] | 4.224354 [4.218792, 4.276334] | 0.597179 [0.559182, 0.723993] |
| cpp-trace-jit | 3.872354 [2.580916, 23.250667] | 4.352562 [4.205625, 31.804083] | 0.780719 [0.104858, 5.459611] |
| cpp-whole-program-aot | 2.444479 [2.385875, 3.623084] | 4.231521 [4.163917, 16.519458] | 0.575698 [0.196125, 0.856842] |

### CPU per validated load response (ms)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 0.161604 [0.160428, 0.180007] | 0.148609 [0.147293, 0.165672] | 1.086571 [1.070389, 1.098828] |
| cpp-typed-slot-interpreter | 0.182927 [0.173408, 0.216058] | 0.163821 [0.159869, 0.241554] | 1.076912 [0.849659, 1.147941] |
| cpp-tiered-jit | 0.187636 [0.186339, 0.207375] | 0.151760 [0.150310, 0.154068] | 1.243042 [1.213042, 1.372441] |
| cpp-trace-jit | 0.178869 [0.172708, 0.190944] | 0.153364 [0.151567, 0.165023] | 1.163520 [1.087704, 1.185750] |
| cpp-whole-program-aot | 0.162970 [0.161155, 0.178360] | 0.151043 [0.148640, 0.171495] | 1.076693 [1.017900, 1.182856] |

### Observed peak RSS through load (MiB)

| Strategy | VJ | Node | Paired VJ / Node |
|---|---:|---:|---:|
| cpp-native-baseline | 45.796875 [45.593750, 46.078125] | 100.148438 [95.656250, 101.296875] | 0.458811 [0.454659, 0.478602] |
| cpp-typed-slot-interpreter | 45.101562 [44.812500, 45.359375] | 100.085938 [95.312500, 101.171875] | 0.450308 [0.446984, 0.475246] |
| cpp-tiered-jit | 93.640625 [91.953125, 94.546875] | 100.109375 [95.156250, 100.734375] | 0.940908 [0.929890, 0.984893] |
| cpp-trace-jit | 45.281250 [45.078125, 45.609375] | 100.093750 [95.406250, 100.484375] | 0.452961 [0.449587, 0.478054] |
| cpp-whole-program-aot | 51.671875 [51.031250, 52.031250] | 100.117188 [95.156250, 100.515625] | 0.516250 [0.507932, 0.544992] |

## Individual core gate failures

The initial gate requires each retained startup time/CPU/RSS ratio to be at most 2. For both sustained-read and persisted-write cohorts, each p95 latency, CPU per validated response, and peak-RSS ratio must be at most 2, and throughput must be at least 0.5 of Node. Every failing pair is retained below; passing medians do not cancel a failed pair.

| Cohort | Profile | Strategy | Round | Metric | VJ | Node | VJ / Node |
|---|---|---|---:|---|---:|---:|---:|
| persisted-write | wal-full-local | cpp-trace-jit | 2 | latencyP95Ms | 23.250667 | 4.258667 | 5.459611 |
| persisted-write | wal-full-local | cpp-trace-jit | 7 | latencyP95Ms | 16.809458 | 4.283708 | 3.924044 |
| persisted-write | wal-full-local | cpp-trace-jit | 9 | latencyP95Ms | 10.356208 | 4.205625 | 2.462466 |
| persisted-write | rollback-full | cpp-whole-program-aot | 2 | latencyP95Ms | 21.940583 | 9.400916 | 2.333877 |

## Reproduction and provenance

The retained evidence directory is `docs/plan/evidence/cpp-persist-five-policy-comparison-2026-10-04/`. `acquisition/commands.json` records exact commands, environments, producer identity, report hashes, terminal outcomes, and process-group cleanup. The manifests bind C++ products and sources, Node and workload dependencies, the resource observer, Rust/Cargo inputs, and the actual internal APFS database location.

`replay_profile_comparison.py` requires the complete terminal matrix before writing `strict-replayed-results.json`. `publish_replayed_comparison.py` consumes that complete replay and rechecks each report hash. `archive_final_databases.py` preserves final cohort state after successful replay; publication verifies all archive identities and hashes. The detailed JSON retains all ten metrics for every cohort; tables show the core startup or sustained metrics appropriate to each workload phase.

Independent replay result SHA-256: `49d4ed3adde514ea5100ffb3b914fda48280a05c4b4677505ba97e2df131e99f`.

Do not rerun acquisition into this evidence directory. A new generation requires a new directory, a fresh identity snapshot, and independent replay.
