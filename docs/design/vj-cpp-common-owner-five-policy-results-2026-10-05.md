# Five C++ products after common execution-owner integration

Status: terminal acquisition and independent replay for the fixed scenarios below. Strict provider provenance is incomplete: provider byte identities were first captured after launch, so these observations do not qualify final default-product acceptance. Full product cutover and whole-language acceptance remain incomplete.

## Scope and identity

The five ReleaseFast macOS ARM64 products were selected with `-Dcpp-solution=<strategy>`. Ordinary source execution and explicit checked artifacts share the execution owner. Rust source was unchanged. Node 26.10.0, V8 14.6.202.34-node.34, Express 5.2.1, and SQLite 3.53.4 were used; the Node and VJ SQLite source IDs match. Both applications use rollback FULL durability.

There are ten alternating VJ/Node pairs per cohort at concurrency sixteen. Cold-source and explicit-artifact startup each use 1,000 requests per process. Sustained reads use 120,000 requests per process across GET /health, GET /api/posts, and GET /api/metadata. Authenticated persisted category edits use 10,000 requests per process and validate stored values before and after shutdown. Startup-cohort throughput is excluded from sustained conclusions.

Source caching, adjacent artifacts, prepared snapshots, and startup/tier/client diagnostic traces are disabled. Database fixture provisioning precedes the application timer; application initialization remains measured. Cold source means a new process with empty language caches, not a cold filesystem. Explicit artifacts do not establish automatic artifact selection for `vj run app.vj`; their filesystem page-cache state is uncontrolled.

## Paired median comparison

Ratios are VJ/Node, calculated within each pair before taking the median. Higher throughput is better; lower time, CPU, and RSS are better. Node control performance varies across cohorts, so these ratios are not a matched causal comparison between VJ strategies.

| Build strategy | Source first health | Artifact first health | Read throughput | Read p95 | Read CPU/response | Write throughput | Write CPU/response | Read peak RSS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| cpp-typed-slot-interpreter | 0.728 | 0.983 | 0.895 | 0.956 | 1.480 | 1.130 | 1.176 | 0.340 |
| cpp-native-baseline | 0.728 | 0.973 | 0.932 | 0.911 | 1.442 | 1.159 | 1.147 | 0.344 |
| cpp-tiered-jit | 0.758 | 0.953 | 1.021 | 0.866 | 1.402 | 1.156 | 1.196 | 0.607 |
| cpp-trace-jit | 0.734 | 0.897 | 0.872 | 1.029 | 1.463 | 1.162 | 1.156 | 0.382 |
| cpp-whole-program-aot | 0.776 | 0.993 | 0.928 | 1.034 | 1.398 | 1.168 | 1.135 | 0.428 |

The acquisition contains 400 application processes and 13,200,000 validated load responses.

## Per-metric absolute values and gates

Each absolute cell is median [minimum, maximum] over ten runs. Ratios include the paired median and deterministic 95% bootstrap interval (10,000 resamples, seed 20260927). Independent replay recomputes medians, ranges, individual paired ratios, health responses, and raw resource conversions; it does not independently recompute bootstrap intervals or every load response. A passing median cannot cancel an individual failure.

### typed / coldSource

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 43.394896 [40.979750, 45.357667] | 59.847145 [58.037333, 68.159250] | 0.727800 [0.712543, 0.754545] | Yes |
| timeToAllPathsReadyMs | 46.135959 [45.057583, 48.152958] | 63.456041 [61.560167, 71.703000] | 0.728261 [0.715478, 0.756635] | Yes |
| cpuThroughFirstValidHealthMs | 39.852438 [38.223375, 41.233708] | 67.234645 [64.529958, 68.371375] | 0.595852 [0.587085, 0.607131] | Yes |
| cpuThroughAllPathsReadyMs | 40.377541 [38.822625, 41.818541] | 69.061146 [66.520500, 70.127208] | 0.588532 [0.579718, 0.599275] | Yes |
| peakRssBytesThroughLoad | 45498368.000000 [45383680.000000, 45629440.000000] | 102522880.000000 [101548032.000000, 103055360.000000] | 0.443247 [0.442284, 0.446247] | Yes |

### typed / validArtifact

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 58.382084 [56.336708, 59.760125] | 58.967520 [57.340791, 62.133083] | 0.982918 [0.952801, 1.017443] | Yes |
| timeToAllPathsReadyMs | 60.999459 [58.985042, 63.418125] | 62.678583 [60.854791, 65.536125] | 0.969882 [0.945520, 1.002083] | Yes |
| cpuThroughFirstValidHealthMs | 52.217687 [51.685666, 55.819000] | 66.029521 [64.787458, 67.988416] | 0.790458 [0.781726, 0.818685] | Yes |
| cpuThroughAllPathsReadyMs | 52.773125 [52.211208, 56.393666] | 67.760583 [66.546000, 70.035875] | 0.777889 [0.770026, 0.805294] | Yes |
| peakRssBytesThroughLoad | 28147712.000000 [28016640.000000, 28295168.000000] | 102694912.000000 [101220352.000000, 104169472.000000] | 0.274112 [0.272454, 0.276186] | Yes |

### typed / sustainedRead

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 17084.801974 [16881.709954, 17161.862987] | 19105.975181 [19004.139284, 19148.853284] | 0.894580 [0.888823, 0.897944] | Yes |
| latencyP95Ms | 1.437542 [1.432041, 1.453958] | 1.503626 [1.493083, 1.512875] | 0.956050 [0.950984, 0.963076] | Yes |
| cpuMsPerValidatedResponse | 0.080130 [0.079678, 0.081811] | 0.054120 [0.053981, 0.054414] | 1.479548 [1.473485, 1.490405] | Yes |
| peakRssBytesThroughLoad | 46137344.000000 [46071808.000000, 46678016.000000] | 135806976.000000 [130891776.000000, 139886592.000000] | 0.340036 [0.336601, 0.343090] | Yes |

### typed / persistedWrite

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 3194.045874 [3105.303561, 3320.357973] | 2805.670733 [2733.746892, 2939.531450] | 1.129682 [1.117861, 1.153769] | Yes |
| latencyP95Ms | 5.960479 [5.638041, 6.158667] | 9.440355 [9.288541, 9.896417] | 0.629708 [0.605536, 0.642298] | Yes |
| cpuMsPerValidatedResponse | 0.390305 [0.375610, 0.399104] | 0.334064 [0.312112, 0.343344] | 1.176344 [1.153064, 1.195476] | Yes |
| peakRssBytesThroughLoad | 45957120.000000 [45760512.000000, 46284800.000000] | 106094592.000000 [105971712.000000, 106643456.000000] | 0.432798 [0.431751, 0.434484] | Yes |

### native / coldSource

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 43.584520 [43.058666, 49.466875] | 59.918854 [59.205708, 63.248709] | 0.728332 [0.721976, 0.753737] | Yes |
| timeToAllPathsReadyMs | 46.578562 [45.819375, 53.421250] | 63.476062 [63.013750, 66.770542] | 0.732330 [0.725899, 0.755980] | Yes |
| cpuThroughFirstValidHealthMs | 42.332937 [41.976958, 42.890208] | 68.207978 [67.545291, 69.031208] | 0.621336 [0.618018, 0.628081] | Yes |
| cpuThroughAllPathsReadyMs | 43.048187 [42.710833, 43.668708] | 69.946249 [69.331750, 70.846583] | 0.615870 [0.612766, 0.622333] | Yes |
| peakRssBytesThroughLoad | 46399488.000000 [46120960.000000, 46661632.000000] | 102916096.000000 [101351424.000000, 103530496.000000] | 0.450768 [0.449177, 0.454619] | Yes |

### native / validArtifact

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 59.784667 [57.434250, 62.429583] | 59.990354 [58.782584, 65.090542] | 0.973012 [0.953775, 1.032563] | Yes |
| timeToAllPathsReadyMs | 62.633542 [60.151958, 66.160916] | 63.584354 [62.301292, 68.657667] | 0.961490 [0.943654, 1.014503] | Yes |
| cpuThroughFirstValidHealthMs | 55.677666 [55.254083, 56.113958] | 68.004354 [66.042916, 69.258583] | 0.818561 [0.810326, 0.829447] | Yes |
| cpuThroughAllPathsReadyMs | 56.415562 [55.971000, 56.862125] | 69.757271 [67.792208, 71.149375] | 0.808434 [0.801139, 0.819121] | Yes |
| peakRssBytesThroughLoad | 28958720.000000 [28819456.000000, 29179904.000000] | 102850560.000000 [101171200.000000, 103268352.000000] | 0.281429 [0.280819, 0.284550] | Yes |

### native / sustainedRead

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 17759.619760 [17573.149086, 17856.620046] | 19098.175191 [19002.970991, 19155.046171] | 0.931941 [0.928782, 0.932418] | Yes |
| latencyP95Ms | 1.373646 [1.367583, 1.385667] | 1.507583 [1.502542, 1.511500] | 0.911057 [0.909949, 0.912922] | Yes |
| cpuMsPerValidatedResponse | 0.077959 [0.077729, 0.078528] | 0.054064 [0.053915, 0.054504] | 1.441828 [1.439432, 1.444864] | Yes |
| peakRssBytesThroughLoad | 47161344.000000 [47038464.000000, 47284224.000000] | 137060352.000000 [124911616.000000, 138805248.000000] | 0.344413 [0.341556, 0.355586] | Yes |

### native / persistedWrite

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 3290.761855 [3127.163362, 3548.329685] | 2854.842829 [2731.171754, 3058.104287] | 1.158712 [1.143227, 1.163918] | Yes |
| latencyP95Ms | 5.688437 [5.243292, 6.321125] | 9.347229 [9.064666, 9.659833] | 0.601101 [0.577848, 0.652144] | Yes |
| cpuMsPerValidatedResponse | 0.371519 [0.352767, 0.390950] | 0.325569 [0.304362, 0.342828] | 1.147495 [1.126076, 1.158498] | Yes |
| peakRssBytesThroughLoad | 47054848.000000 [46743552.000000, 47267840.000000] | 106045440.000000 [105889792.000000, 110592000.000000] | 0.443553 [0.439870, 0.444616] | Yes |

### tiered / coldSource

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 48.599146 [43.119333, 49.572167] | 60.210396 [58.602875, 65.980833] | 0.758437 [0.739954, 0.807322] | Yes |
| timeToAllPathsReadyMs | 51.415771 [45.860541, 53.525166] | 64.006979 [62.264084, 69.517750] | 0.760814 [0.743230, 0.803928] | Yes |
| cpuThroughFirstValidHealthMs | 46.515791 [44.446625, 48.229541] | 68.104292 [66.861166, 69.814291] | 0.683762 [0.661397, 0.694340] | Yes |
| cpuThroughAllPathsReadyMs | 49.338188 [45.649791, 50.932666] | 69.903291 [68.736375, 71.439500] | 0.706455 [0.684548, 0.716675] | Yes |
| peakRssBytesThroughLoad | 68386816.000000 [67977216.000000, 69140480.000000] | 102899712.000000 [101318656.000000, 104366080.000000] | 0.665227 [0.660623, 0.670142] | Yes |

### tiered / validArtifact

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 58.071917 [57.332583, 63.166125] | 60.404896 [58.962667, 109.326000] | 0.952715 [0.854839, 1.016720] | Yes |
| timeToAllPathsReadyMs | 60.916479 [60.066417, 66.954542] | 64.019770 [62.592833, 113.565209] | 0.945188 [0.850856, 1.023634] | Yes |
| cpuThroughFirstValidHealthMs | 59.542291 [58.594291, 63.548666] | 68.794916 [66.993375, 84.285500] | 0.873841 [0.823435, 0.905038] | Yes |
| cpuThroughAllPathsReadyMs | 62.629646 [61.699666, 66.712916] | 70.620063 [68.797791, 86.171291] | 0.896052 [0.848250, 0.919259] | Yes |
| peakRssBytesThroughLoad | 51240960.000000 [50921472.000000, 51675136.000000] | 102744064.000000 [101498880.000000, 103809024.000000] | 0.497694 [0.495960, 0.501287] | Yes |

### tiered / sustainedRead

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 18465.910976 [14659.060115, 19328.960505] | 18195.466548 [17716.709809, 18952.410635] | 1.021143 [0.905041, 1.030484] | Yes |
| latencyP95Ms | 1.336313 [1.278250, 2.467083] | 1.536146 [1.504708, 1.549959] | 0.865795 [0.854504, 1.028482] | Yes |
| cpuMsPerValidatedResponse | 0.078589 [0.076810, 0.088808] | 0.055963 [0.054403, 0.056858] | 1.401943 [1.390298, 1.470868] | Yes |
| peakRssBytesThroughLoad | 82231296.000000 [81985536.000000, 83591168.000000] | 136855552.000000 [119914496.000000, 139329536.000000] | 0.607324 [0.598933, 0.630683] | Yes |

### tiered / persistedWrite

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 3210.193298 [2579.014531, 3263.729053] | 2725.909124 [2437.381338, 2810.633563] | 1.155560 [1.102027, 1.190117] | Yes |
| latencyP95Ms | 5.976000 [5.867083, 11.117500] | 9.975604 [9.852250, 11.198250] | 0.602409 [0.589143, 0.668861] | Yes |
| cpuMsPerValidatedResponse | 0.397990 [0.390112, 0.454010] | 0.336964 [0.327709, 0.370760] | 1.195554 [1.166088, 1.224182] | Yes |
| peakRssBytesThroughLoad | 96010240.000000 [95617024.000000, 97746944.000000] | 106283008.000000 [106004480.000000, 106758144.000000] | 0.902435 [0.899585, 0.917277] | Yes |

### trace / coldSource

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 51.486542 [46.347125, 75.706542] | 69.320312 [66.925750, 82.497709] | 0.733670 [0.685910, 0.807108] | Yes |
| timeToAllPathsReadyMs | 54.430042 [49.315666, 80.563375] | 73.467604 [70.644416, 86.351375] | 0.736350 [0.692830, 0.804723] | Yes |
| cpuThroughFirstValidHealthMs | 44.777999 [43.778916, 46.996791] | 75.830354 [70.672875, 88.768041] | 0.597729 [0.558974, 0.616316] | Yes |
| cpuThroughAllPathsReadyMs | 45.402708 [44.333375, 47.720291] | 77.969812 [72.546916, 90.790291] | 0.591173 [0.551737, 0.608440] | Yes |
| peakRssBytesThroughLoad | 47742976.000000 [47595520.000000, 48054272.000000] | 102449152.000000 [100532224.000000, 103972864.000000] | 0.466816 [0.463590, 0.470330] | Yes |

### trace / validArtifact

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 63.986312 [58.351542, 143.955500] | 71.097062 [67.101083, 76.258292] | 0.897105 [0.856299, 0.975007] | Yes |
| timeToAllPathsReadyMs | 67.684167 [61.144125, 149.014625] | 75.813229 [71.121583, 84.043958] | 0.893272 [0.849632, 0.955200] | Yes |
| cpuThroughFirstValidHealthMs | 58.058541 [56.617083, 84.113250] | 76.967646 [72.184250, 85.573750] | 0.770907 [0.728146, 0.803933] | Yes |
| cpuThroughAllPathsReadyMs | 58.769708 [57.177875, 85.093333] | 78.947208 [74.059416, 88.504291] | 0.759229 [0.716251, 0.792231] | Yes |
| peakRssBytesThroughLoad | 30507008.000000 [30228480.000000, 30621696.000000] | 102793216.000000 [101613568.000000, 103628800.000000] | 0.295738 [0.294788, 0.298291] | Yes |

### trace / sustainedRead

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 16874.339696 [15739.775428, 18253.223895] | 19323.071579 [18234.290228, 20937.291741] | 0.872261 [0.855745, 0.895221] | Yes |
| latencyP95Ms | 1.519813 [1.355959, 1.767084] | 1.419166 [1.337458, 1.536166] | 1.029062 [0.995471, 1.114291] | Yes |
| cpuMsPerValidatedResponse | 0.076745 [0.071889, 0.082033] | 0.052723 [0.049604, 0.056069] | 1.462678 [1.420670, 1.473814] | Yes |
| peakRssBytesThroughLoad | 48488448.000000 [47939584.000000, 48644096.000000] | 126353408.000000 [119635968.000000, 138493952.000000] | 0.382315 [0.363703, 0.401962] | Yes |

### trace / persistedWrite

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 3261.901246 [2897.796563, 3417.051426] | 2783.996311 [2683.884532, 2902.091417] | 1.162239 [1.113597, 1.198856] | Yes |
| latencyP95Ms | 5.745021 [5.377375, 7.189792] | 9.801395 [9.427083, 10.271833] | 0.587190 [0.561340, 0.651969] | Yes |
| cpuMsPerValidatedResponse | 0.380927 [0.371554, 0.417394] | 0.333613 [0.321890, 0.342909] | 1.156134 [1.138969, 1.193925] | Yes |
| peakRssBytesThroughLoad | 48635904.000000 [48463872.000000, 48857088.000000] | 106135552.000000 [106020864.000000, 106479616.000000] | 0.458420 [0.456775, 0.459405] | Yes |

### aot / coldSource

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 52.075646 [51.128959, 63.865083] | 67.255375 [61.951875, 69.999334] | 0.775769 [0.763742, 0.861873] | Yes |
| timeToAllPathsReadyMs | 54.986312 [53.911250, 68.357208] | 71.072062 [65.820500, 73.899417] | 0.776085 [0.759571, 0.855339] | Yes |
| cpuThroughFirstValidHealthMs | 50.105083 [48.157833, 56.197666] | 72.801104 [71.231666, 76.621291] | 0.685488 [0.668780, 0.702129] | Yes |
| cpuThroughAllPathsReadyMs | 50.615417 [48.628291, 56.869958] | 74.770895 [73.203958, 78.542791] | 0.674962 [0.658350, 0.690905] | Yes |
| peakRssBytesThroughLoad | 53583872.000000 [53493760.000000, 53886976.000000] | 102760448.000000 [101285888.000000, 103825408.000000] | 0.522862 [0.519206, 0.525308] | Yes |

### aot / validArtifact

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| timeToReadyMs | 69.486750 [63.095417, 71.663333] | 68.116584 [65.814916, 154.224500] | 0.992927 [0.942750, 1.031340] | Yes |
| timeToAllPathsReadyMs | 72.508396 [65.894583, 74.998708] | 71.954396 [69.478541, 160.289250] | 0.977410 [0.921707, 1.017054] | Yes |
| cpuThroughFirstValidHealthMs | 63.097083 [61.338833, 65.801291] | 75.477791 [70.655000, 144.711375] | 0.832948 [0.812562, 0.875804] | Yes |
| cpuThroughAllPathsReadyMs | 63.638208 [61.842958, 66.361541] | 77.534500 [72.533875, 147.171791] | 0.817893 [0.790921, 0.860781] | Yes |
| peakRssBytesThroughLoad | 34111488.000000 [33832960.000000, 34373632.000000] | 102121472.000000 [101515264.000000, 103514112.000000] | 0.334458 [0.331744, 0.335942] | Yes |

### aot / sustainedRead

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 17985.804794 [17054.552628, 19257.420878] | 19975.460818 [17832.625099, 20748.002670] | 0.927597 [0.873994, 0.964332] | Yes |
| latencyP95Ms | 1.453542 [1.304750, 1.622792] | 1.371958 [1.334291, 1.574917] | 1.033914 [0.967272, 1.094897] | Yes |
| cpuMsPerValidatedResponse | 0.072047 [0.068930, 0.078968] | 0.051308 [0.049856, 0.056383] | 1.397917 [1.349588, 1.434044] | Yes |
| peakRssBytesThroughLoad | 54255616.000000 [54067200.000000, 54427648.000000] | 126771200.000000 [110444544.000000, 139313152.000000] | 0.427893 [0.394702, 0.447460] | Yes |

### aot / persistedWrite

| Metric | VJ median [min, max] | Node median [min, max] | Paired median [95% CI] | All individual pairs meet floor |
|---|---:|---:|---:|---|
| throughputRequestsPerSecond | 3403.438073 [2318.371574, 3515.631059] | 2897.104156 [2486.546179, 2999.310046] | 1.167968 [1.032545, 1.218494] | Yes |
| latencyP95Ms | 5.555584 [5.195167, 19.121333] | 9.490479 [9.205417, 10.113583] | 0.583680 [0.564121, 0.711180] | No |
| cpuMsPerValidatedResponse | 0.362308 [0.350096, 0.422200] | 0.320250 [0.311709, 0.346458] | 1.135400 [1.121002, 1.182457] | Yes |
| peakRssBytesThroughLoad | 53977088.000000 [53510144.000000, 54542336.000000] | 106061824.000000 [106020864.000000, 106840064.000000] | 0.508298 [0.506977, 0.510430] | Yes |

## Remaining gap and decision boundary

Failed published metric gates: 1. AOT persisted-write round 4 has VJ p95 19.121333 ms versus Node 9.469542 ms (2.019246 times). Details are retained in `metric-gates.json`; scope is only the fixed measured scenarios.

CPU per validated read remains above Node for all five products. The mechanism responsible for that remaining cost has not been established by CPU profiling. Throughput and low memory do not remove that CPU gap. No matched old-owner A/B acquisition isolates the effect of the ownership refactor.

The evidence supports continuing C++ work; the conditional Rust fallback is not activated. The default build still selects legacy. Default-owner, REPL/debug, broader semantic and artifact mapping, package/release, and representative API parity gates remain open. No universal backend winner or full performance-goal completion is declared.

## Provenance and reproduction

Raw reports, per-cohort commands and deliberate environments, source/Rust pins, Node/observer/product identities, installed dependency closure, artifacts, and final cohort databases are retained in `docs/plan/evidence/cpp-sync-host-five-policy-20261005T065717Z/`. See its README for acquisition order and limitations. Installed Express and bcryptjs match their lockfile versions. Final database/sidecar byte copies are checked before independent SQLite integrity checks on separate copies; these are twenty final cohort states, not all four hundred process states.

Fresh acquisitions require a new evidence directory and generated-product directory, unchanged pinned inputs, dependency pinning, setup, and the guarded compare driver. Do not rerun the driver over populated cohort directories. Scored measurement must run separately from builds. Provider dependency identity capture timing and concurrent partial replay are disclosed in the acquisition README.
