# Five C++ products after physical legacy execution retirement

Status: terminal acquisition and independent replay for the fixed scenarios below. The legacy execution owners are retired. Broader language, auxiliary-tool, and formal release acceptance remain incomplete.

## Scope and identity

The five ReleaseFast macOS ARM64 products were selected with `-Dcpp-solution=<strategy>`. Ordinary source execution and explicit checked artifacts share the execution owner. Rust source was unchanged. Node 26.10.0, V8 14.6.202.34-node.34, Express 5.2.1, and SQLite 3.53.4 were used; the Node and VJ SQLite source IDs match. Both applications use rollback FULL durability.

There are ten alternating VJ/Node pairs per cohort at concurrency sixteen. Cold-source and explicit-artifact startup each use 1,000 requests per process. Sustained reads use 120,000 requests per process across GET /health, GET /api/posts, and GET /api/metadata. Authenticated persisted category edits use 10,000 requests per process and validate stored values before and after shutdown. Startup-cohort throughput is excluded from sustained conclusions.

Source caching, adjacent artifacts, prepared snapshots, and startup/tier/client diagnostic traces are disabled. Database fixture provisioning precedes the application timer; application initialization remains measured. Cold source means a new process with empty language caches, not a cold filesystem. Explicit artifacts do not establish automatic artifact selection for `vj run app.vj`; their filesystem page-cache state is uncontrolled.

## Paired median comparison

Ratios are VJ/Node, calculated within each pair before taking the median. Higher throughput is better; lower time, CPU, and RSS are better. Node control performance varies across cohorts, so these ratios are not a matched causal comparison between VJ strategies.

| Build strategy | Source first health | Artifact first health | Read throughput | Read p95 | Read CPU/response | Write throughput | Write CPU/response | Read peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| cpp-typed-slot-interpreter | 0.738 | 0.655 | 0.893 | 0.976 | 1.460 | 1.140 | 1.154 | 0.329 |
| cpp-native-baseline | 0.706 | 0.631 | 0.926 | 0.933 | 1.437 | 1.140 | 1.129 | 0.321 |
| cpp-tiered-jit | 0.763 | 0.690 | 1.023 | 0.849 | 1.402 | 1.155 | 1.190 | 0.634 |
| cpp-trace-jit | 0.765 | 0.677 | 0.868 | 0.998 | 1.487 | 1.134 | 1.163 | 0.335 |
| cpp-whole-program-aot | 0.819 | 0.787 | 0.945 | 0.906 | 1.419 | 1.163 | 1.124 | 0.380 |

The acquisition contains 400 application processes and 13,200,000 validated load responses.

## Per-metric absolute values and gates

Each absolute cell is median [minimum, maximum] over ten runs. Ratios include the paired median and deterministic 95% bootstrap interval (10,000 resamples, seed 20260927). Independent replay recomputes medians, ranges, individual paired ratios, health responses, and raw resource conversions; it does not independently recompute bootstrap intervals or every load response. A passing median cannot cancel an individual failure.

### typed / coldSource

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 51.718750 [49.862084, 58.558292] | 73.273146 [65.478292, 90.344625] | 0.737643 [0.655564, 0.763350] | Yes |
| timeToAllPathsReadyMs | 54.889083 [52.599125, 61.572000] | 78.010312 [69.244417, 94.467000] | 0.732305 [0.664324, 0.765876] | Yes |
| cpuThroughFirstValidHealthMs | 44.607416 [43.429875, 50.549916] | 78.816687 [71.737708, 85.703083] | 0.587831 [0.529503, 0.608011] | Yes |
| cpuThroughAllPathsReadyMs | 45.242750 [44.122583, 51.269916] | 81.696958 [73.627083, 88.157333] | 0.577928 [0.524417, 0.599271] | Yes |
| peakRssBytesThroughLoad | 42967040.000000 [42614784.000000, 43270144.000000] | 102973440.000000 [100794368.000000, 104513536.000000] | 0.417426 [0.413761, 0.421532] | Yes |

### typed / validArtifact

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 44.647624 [42.706417, 56.463833] | 66.137270 [64.660375, 92.698375] | 0.654663 [0.589918, 0.689091] | Yes |
| timeToAllPathsReadyMs | 48.097334 [46.357875, 59.613416] | 69.936687 [68.455209, 96.372792] | 0.666362 [0.597857, 0.697782] | Yes |
| cpuThroughFirstValidHealthMs | 38.772041 [38.065083, 42.657166] | 76.146729 [71.576083, 84.145208] | 0.521985 [0.480587, 0.533286] | Yes |
| cpuThroughAllPathsReadyMs | 39.550583 [38.663916, 43.349000] | 78.077812 [73.233625, 86.259666] | 0.518059 [0.475749, 0.527953] | Yes |
| peakRssBytesThroughLoad | 26681344.000000 [26492928.000000, 27197440.000000] | 102326272.000000 [100089856.000000, 103563264.000000] | 0.261654 [0.258659, 0.265690] | Yes |

### typed / sustainedRead

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 16597.006144 [16126.304622, 16847.500306] | 18438.814237 [18075.999637, 19093.540276] | 0.893033 [0.874940, 0.908667] | Yes |
| latencyP95Ms | 1.483042 [1.461042, 1.528125] | 1.527563 [1.497042, 1.536458] | 0.976071 [0.966140, 0.991743] | Yes |
| cpuMsPerValidatedResponse | 0.081387 [0.080671, 0.082183] | 0.055801 [0.053945, 0.056259] | 1.460440 [1.453892, 1.490947] | Yes |
| peakRssBytesThroughLoad | 43491328.000000 [43352064.000000, 43614208.000000] | 132415488.000000 [119570432.000000, 138952704.000000] | 0.328598 [0.314934, 0.335568] | Yes |

### typed / persistedWrite

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 3175.834512 [2983.967107, 3274.902298] | 2772.643373 [2712.443429, 2818.520735] | 1.139501 [1.112764, 1.172103] | Yes |
| latencyP95Ms | 6.037729 [5.795166, 6.600834] | 9.743604 [9.463417, 9.970375] | 0.615193 [0.598482, 0.643739] | Yes |
| cpuMsPerValidatedResponse | 0.388437 [0.381107, 0.399879] | 0.337490 [0.332848, 0.345004] | 1.153576 [1.141034, 1.160385] | Yes |
| peakRssBytesThroughLoad | 43327488.000000 [43057152.000000, 43417600.000000] | 106102784.000000 [105922560.000000, 106889216.000000] | 0.407438 [0.406202, 0.409266] | Yes |

### native / coldSource

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 47.481730 [45.157208, 55.863042] | 68.453958 [65.782125, 159.585709] | 0.705655 [0.652583, 0.747689] | Yes |
| timeToAllPathsReadyMs | 50.670708 [48.468208, 62.495333] | 72.527084 [69.326000, 163.882084] | 0.708896 [0.656560, 0.750498] | Yes |
| cpuThroughFirstValidHealthMs | 44.577270 [43.014083, 48.199833] | 75.864499 [71.624041, 79.452208] | 0.590324 [0.572617, 0.632958] | Yes |
| cpuThroughAllPathsReadyMs | 45.383291 [43.773041, 49.592958] | 77.835166 [73.714458, 81.478208] | 0.585222 [0.568148, 0.629814] | Yes |
| peakRssBytesThroughLoad | 43491328.000000 [43302912.000000, 43778048.000000] | 102490112.000000 [101335040.000000, 103923712.000000] | 0.425452 [0.422508, 0.428399] | Yes |

### native / validArtifact

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 42.396250 [40.855666, 47.747125] | 67.937708 [62.364375, 73.897750] | 0.631489 [0.612124, 0.678137] | Yes |
| timeToAllPathsReadyMs | 45.611979 [43.850916, 51.678166] | 71.920562 [66.117875, 78.042083] | 0.639645 [0.615433, 0.693662] | Yes |
| cpuThroughFirstValidHealthMs | 40.371437 [39.695000, 41.879208] | 76.009333 [69.556916, 79.789291] | 0.526540 [0.513701, 0.555509] | Yes |
| cpuThroughAllPathsReadyMs | 41.144583 [40.501125, 42.799625] | 78.120937 [71.441500, 81.756333] | 0.521575 [0.513211, 0.551088] | Yes |
| peakRssBytesThroughLoad | 27426816.000000 [27197440.000000, 27754496.000000] | 102432768.000000 [100237312.000000, 104022016.000000] | 0.268045 [0.264914, 0.270294] | Yes |

### native / sustainedRead

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 17465.978535 [16989.131893, 17744.582593] | 18782.762497 [18173.220896, 20571.445027] | 0.926441 [0.886226, 0.937341] | Yes |
| latencyP95Ms | 1.408438 [1.398875, 1.463959] | 1.514500 [1.358875, 1.527750] | 0.933494 [0.925149, 0.987452] | Yes |
| cpuMsPerValidatedResponse | 0.078738 [0.076188, 0.079372] | 0.054873 [0.050308, 0.055863] | 1.437282 [1.427403, 1.477122] | Yes |
| peakRssBytesThroughLoad | 44163072.000000 [43810816.000000, 44318720.000000] | 137764864.000000 [121307136.000000, 139165696.000000] | 0.320687 [0.317393, 0.346126] | Yes |

### native / persistedWrite

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 3033.423201 [2967.495207, 3099.219018] | 2670.120007 [2580.256153, 2783.104653] | 1.139807 [1.116931, 1.170891] | Yes |
| latencyP95Ms | 6.497667 [6.401458, 6.716750] | 9.835146 [9.607000, 10.541417] | 0.660448 [0.642239, 0.673898] | Yes |
| cpuMsPerValidatedResponse | 0.396189 [0.391365, 0.405469] | 0.351024 [0.332020, 0.358503] | 1.128501 [1.109108, 1.152807] | Yes |
| peakRssBytesThroughLoad | 44122112.000000 [43941888.000000, 44302336.000000] | 106110976.000000 [105938944.000000, 107036672.000000] | 0.415720 [0.413687, 0.416705] | Yes |

### tiered / coldSource

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 51.016813 [44.253958, 67.632500] | 67.332146 [63.051750, 73.113417] | 0.763073 [0.702090, 0.785940] | Yes |
| timeToAllPathsReadyMs | 54.688229 [47.153458, 71.160000] | 71.356250 [66.985958, 77.404167] | 0.770401 [0.701007, 0.796070] | Yes |
| cpuThroughFirstValidHealthMs | 49.482208 [45.706458, 61.551750] | 73.177979 [70.676000, 80.030208] | 0.677417 [0.638851, 0.711262] | Yes |
| cpuThroughAllPathsReadyMs | 52.616729 [48.827500, 64.042416] | 75.192271 [72.494583, 82.100708] | 0.709052 [0.660859, 0.744393] | Yes |
| peakRssBytesThroughLoad | 65822720.000000 [65503232.000000, 66699264.000000] | 102408192.000000 [101482496.000000, 103759872.000000] | 0.644605 [0.638833, 0.646080] | Yes |

### tiered / validArtifact

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 45.070625 [43.152125, 51.122041] | 66.255687 [63.578625, 69.981834] | 0.689588 [0.654197, 0.707996] | Yes |
| timeToAllPathsReadyMs | 48.079313 [46.401667, 54.428833] | 70.381417 [67.147917, 74.567125] | 0.696269 [0.663429, 0.711246] | Yes |
| cpuThroughFirstValidHealthMs | 45.615583 [44.823541, 47.600333] | 73.628562 [71.360250, 76.851833] | 0.619114 [0.611570, 0.636987] | Yes |
| cpuThroughAllPathsReadyMs | 49.211875 [47.944750, 50.918833] | 75.678063 [73.467250, 78.859750] | 0.647896 [0.637050, 0.660153] | Yes |
| peakRssBytesThroughLoad | 50036736.000000 [49446912.000000, 50495488.000000] | 102252544.000000 [100122624.000000, 103022592.000000] | 0.489070 [0.485852, 0.493673] | Yes |

### tiered / sustainedRead

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 19215.130190 [18092.820579, 19355.240253] | 18779.868672 [18546.142279, 19287.875431] | 1.023212 [0.998259, 1.028676] | Yes |
| latencyP95Ms | 1.287125 [1.276291, 1.414500] | 1.519334 [1.454208, 1.527708] | 0.848609 [0.842542, 0.881371] | Yes |
| cpuMsPerValidatedResponse | 0.077147 [0.076734, 0.078843] | 0.054965 [0.053502, 0.055569] | 1.401856 [1.397091, 1.417955] | Yes |
| peakRssBytesThroughLoad | 79233024.000000 [78217216.000000, 80461824.000000] | 124936192.000000 [118669312.000000, 139411456.000000] | 0.634160 [0.598301, 0.661332] | Yes |

### tiered / persistedWrite

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 3108.353205 [2833.554895, 3199.666467] | 2660.853840 [2623.978817, 2777.924487] | 1.155027 [1.122131, 1.182405] | Yes |
| latencyP95Ms | 6.368042 [6.237208, 7.096500] | 9.966146 [9.627500, 10.174667] | 0.640829 [0.635372, 0.652051] | Yes |
| cpuMsPerValidatedResponse | 0.415675 [0.407049, 0.434363] | 0.351414 [0.333285, 0.356067] | 1.189868 [1.169286, 1.218969] | Yes |
| peakRssBytesThroughLoad | 93036544.000000 [92127232.000000, 94208000.000000] | 106127360.000000 [106037248.000000, 106233856.000000] | 0.876273 [0.874498, 0.882154] | Yes |

### trace / coldSource

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 51.304437 [49.048958, 59.092708] | 68.150937 [61.662708, 73.910125] | 0.765064 [0.724835, 0.790516] | Yes |
| timeToAllPathsReadyMs | 54.539917 [51.961958, 66.464167] | 72.355437 [65.429375, 78.629166] | 0.763980 [0.724167, 0.792628] | Yes |
| cpuThroughFirstValidHealthMs | 44.667646 [42.957083, 49.487625] | 74.975708 [70.527375, 80.640250] | 0.606264 [0.576446, 0.627480] | Yes |
| cpuThroughAllPathsReadyMs | 45.295875 [43.699958, 50.294083] | 76.997771 [72.466958, 82.982666] | 0.598183 [0.569543, 0.620597] | Yes |
| peakRssBytesThroughLoad | 45195264.000000 [44875776.000000, 45662208.000000] | 102219776.000000 [100450304.000000, 103120896.000000] | 0.442067 [0.439294, 0.444703] | Yes |

### trace / validArtifact

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 45.482208 [43.546459, 47.639792] | 66.637229 [65.162708, 73.881250] | 0.677456 [0.658896, 0.705355] | Yes |
| timeToAllPathsReadyMs | 48.619730 [46.541375, 50.894250] | 70.580979 [69.137125, 77.661292] | 0.679443 [0.662696, 0.714771] | Yes |
| cpuThroughFirstValidHealthMs | 39.889604 [38.063708, 41.973291] | 74.812917 [71.217541, 80.826125] | 0.528398 [0.510891, 0.554303] | Yes |
| cpuThroughAllPathsReadyMs | 40.582645 [38.645000, 42.864666] | 76.787374 [73.184208, 82.746750] | 0.523103 [0.506197, 0.548015] | Yes |
| peakRssBytesThroughLoad | 29138944.000000 [28770304.000000, 29392896.000000] | 102539264.000000 [101122048.000000, 103628800.000000] | 0.285439 [0.281982, 0.286651] | Yes |

### trace / sustainedRead

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 16236.855796 [16059.156580, 16452.380974] | 18701.290765 [18326.708279, 18914.418507] | 0.868257 [0.863496, 0.879033] | Yes |
| latencyP95Ms | 1.517146 [1.496000, 1.543667] | 1.521854 [1.511917, 1.534000] | 0.997619 [0.990996, 1.004196] | Yes |
| cpuMsPerValidatedResponse | 0.081995 [0.081063, 0.082863] | 0.055135 [0.054475, 0.055816] | 1.487116 [1.476107, 1.497563] | Yes |
| peakRssBytesThroughLoad | 45752320.000000 [45613056.000000, 46153728.000000] | 136634368.000000 [120881152.000000, 139755520.000000] | 0.334918 [0.329053, 0.360992] | Yes |

### trace / persistedWrite

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 3033.438699 [2589.829029, 3156.354020] | 2681.477634 [2464.408221, 2713.053031] | 1.133971 [1.120023, 1.165055] | Yes |
| latencyP95Ms | 6.544896 [6.045709, 9.724041] | 9.846770 [9.530750, 11.325750] | 0.663907 [0.620763, 0.682555] | Yes |
| cpuMsPerValidatedResponse | 0.404809 [0.393180, 0.457656] | 0.348981 [0.345592, 0.371876] | 1.163154 [1.123346, 1.169144] | Yes |
| peakRssBytesThroughLoad | 45760512.000000 [45449216.000000, 46170112.000000] | 106233856.000000 [106020864.000000, 107626496.000000] | 0.429354 [0.427822, 0.431732] | Yes |

### aot / coldSource

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 54.855667 [51.101792, 62.579000] | 67.360312 [64.959166, 72.928958] | 0.819488 [0.788503, 0.858082] | Yes |
| timeToAllPathsReadyMs | 57.884125 [53.811583, 69.532541] | 71.248042 [68.671166, 76.837083] | 0.804155 [0.787012, 0.854859] | Yes |
| cpuThroughFirstValidHealthMs | 50.822041 [48.228750, 54.364500] | 74.176833 [71.057875, 77.274041] | 0.688435 [0.678725, 0.697109] | Yes |
| cpuThroughAllPathsReadyMs | 51.353521 [48.704583, 55.586875] | 76.178374 [72.948916, 79.288000] | 0.673535 [0.667653, 0.685072] | Yes |
| peakRssBytesThroughLoad | 50954240.000000 [50642944.000000, 51281920.000000] | 102547456.000000 [100745216.000000, 103956480.000000] | 0.496234 [0.492071, 0.501371] | Yes |

### aot / validArtifact

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 52.191604 [51.127042, 67.394167] | 66.861708 [60.603459, 68.205292] | 0.786988 [0.776230, 0.819568] | Yes |
| timeToAllPathsReadyMs | 55.453417 [54.095250, 70.583625] | 71.143979 [64.288625, 72.420958] | 0.783819 [0.772749, 0.821377] | Yes |
| cpuThroughFirstValidHealthMs | 46.605479 [45.073833, 46.955541] | 73.729375 [69.797791, 76.242625] | 0.631516 [0.618731, 0.640090] | Yes |
| cpuThroughAllPathsReadyMs | 47.161395 [45.586500, 47.552958] | 75.773875 [71.663458, 78.396125] | 0.622004 [0.608215, 0.631532] | Yes |
| peakRssBytesThroughLoad | 32833536.000000 [32473088.000000, 32997376.000000] | 102326272.000000 [101138432.000000, 105398272.000000] | 0.320045 [0.315856, 0.322689] | Yes |

### aot / sustainedRead

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 17787.539916 [17140.249070, 17899.698704] | 18909.031209 [18457.237451, 18988.878733] | 0.944638 [0.933345, 0.947308] | Yes |
| latencyP95Ms | 1.374687 [1.365917, 1.436458] | 1.515563 [1.510292, 1.521959] | 0.905567 [0.902945, 0.913371] | Yes |
| cpuMsPerValidatedResponse | 0.077778 [0.077456, 0.078325] | 0.054640 [0.054444, 0.055546] | 1.418728 [1.416266, 1.428795] | Yes |
| peakRssBytesThroughLoad | 51503104.000000 [51281920.000000, 51838976.000000] | 135782400.000000 [119750656.000000, 138477568.000000] | 0.380264 [0.373474, 0.396482] | Yes |

### aot / persistedWrite

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 3106.216767 [2931.137397, 3153.705330] | 2657.621446 [2568.905127, 2891.496939] | 1.163470 [1.117765, 1.189333] | Yes |
| latencyP95Ms | 6.387084 [6.103834, 6.864791] | 10.007771 [9.508667, 10.613708] | 0.640369 [0.625247, 0.664826] | Yes |
| cpuMsPerValidatedResponse | 0.390880 [0.385270, 0.408158] | 0.350266 [0.322895, 0.364003] | 1.123905 [1.097288, 1.150635] | Yes |
| peakRssBytesThroughLoad | 51224576.000000 [51019776.000000, 51527680.000000] | 106135552.000000 [105906176.000000, 107053056.000000] | 0.482700 [0.481468, 0.484439] | Yes |

## Remaining gap and decision boundary

Failed published metric gates: 0. Details are retained in `metric-gates.json`; scope is only the fixed measured scenarios.

CPU per validated read remains above Node for all five products. The mechanism responsible for that remaining cost has not been established by CPU profiling. Throughput and low memory do not remove that CPU gap. No matched old-owner A/B acquisition isolates the effect of the ownership refactor.

The evidence supports continuing C++ work; the conditional Rust fallback is not activated. The default build selects cpp-native-baseline, and the old VM/debug/server/REPL implementations were physically removed. Retired interactive/debug commands are not replacement feature parity. Broader semantic, artifact, package/release, and application parity gates remain open. No universal backend winner or full performance-goal completion is declared.

## Provenance and reproduction

Raw reports, per-cohort commands and deliberate environments, source/Rust pins, Node/observer/product identities, installed dependency closure, artifacts, and final cohort databases are retained in `docs/plan/evidence/cpp-retired-owner-five-policy-20261005T091343Z/`. See its README for acquisition order and limitations. Installed Express and bcryptjs match their lockfile versions. Final database/sidecar byte copies are checked before independent SQLite integrity checks on separate copies; these are twenty final cohort states, not all four hundred process states.

Fresh acquisitions require a new evidence directory and generated-product directory, unchanged pinned inputs, dependency pinning, setup, and the guarded compare driver. Do not rerun the driver over populated cohort directories. Scored measurement must run separately from builds. Product providers, LLVM dynamic libraries, and external zstd bytes are pinned before measurement and rechecked around every cohort. All 80,219 source/vendor inputs have an authenticated retained source archive. The earlier provider-unqualified capture is preserved separately in `vj-cpp-common-owner-five-policy-results-2026-10-05.md`; its AOT tail failure is not erased by this remeasurement.
