# C++ Startup Clock Qualification and Current Performance

Status: five C++ products qualified. The diagnostic clock owner is implemented; this change does not claim a performance improvement.

## Frozen acquisition

7,357 non-Rust source/build/test/workload files, 15 binaries and 109 installed resources were authenticated before and after acquisition. Five guarded ReleaseFast flags used ordinary `vj run vjblog/api.vj`, with source compilation and no application artifact reuse. The OS filesystem cache was not flushed. Node and VJ used the same sampled public-read and authenticated category-edit response contracts. Ten alternating pairs per strategy/profile qualified 2,000,000 measured responses. An additional 500,000 diagnostic responses and 50 launches used startup tracing and passive parent clock observations; these are separate evidence.

All 100 ordinary-source semantic gates passed, including uncalled invalid bodies. Three isolated trace modes passed optimized checks and ASan/UBSan. C++ review approved the ownership and disabled-path correction. No Rust/Cargo edits, commit or push occurred. The full native suite was not rerun for this diagnostic delta; its preceding 46/46 result remains predecessor evidence.

## Scope and limits

These two short workloads do not establish whole-application differential parity or language-wide acceptance. CPU per response excludes setup, warmup and shutdown. RSS is end-of-load, not peak memory. Effective-artifact hot startup, additional applications/platforms and long-duration behavior remain open. Historical 213/251 ms tails did not recur in the 50 diagnostic launches and remain unresolved. A fresh Node comparison validates the current generation; it is not a paired predecessor/new experiment, so no speedup or regression-neutrality claim is made for this metadata change.

Raw JSON, commands, checksums, source snapshots and qualification records are retained in [the evidence directory](../plan/evidence/cpp-startup-clock-owner-2026-10-03) (unavailable). Diagnostic ownership and interpretation are in [the clock design](vj-cpp-startup-clock-owner-2026-10-03.md).

## public-read

Ratios are paired VJ/Node medians with bootstrap 95% intervals. Bracketed absolute values are observed ranges. All memory values below are bytes.

| Strategy | Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% interval] |
|---|---|---:|---:|---:|
| cpp-native-baseline | readyMs | 50.989375 [45.763625, 52.239833] | 60.118499 [57.796667, 111.234250] | 0.836251 [0.794072, 0.868555] |
| cpp-native-baseline | allPathsReadyMs | 51.796104 [46.656500, 53.089000] | 62.114437 [59.585167, 113.345000] | 0.823978 [0.783944, 0.854502] |
| cpp-native-baseline | throughput | 17032.326780 [16886.280969, 17168.575669] | 17710.950436 [17564.769182, 17755.143269] | 0.963247 [0.958615, 0.966812] |
| cpp-native-baseline | p95Ms | 1.412813 [1.402875, 1.422458] | 1.567292 [1.547625, 1.582958] | 0.901180 [0.897393, 0.904930] |
| cpp-native-baseline | cpuMsPerResponse | 0.092500 [0.091000, 0.094000] | 0.065000 [0.065000, 0.066000] | 1.415385 [1.412238, 1.438462] |
| cpp-native-baseline | endRssBytes | 83492864.000000 [82919424.000000, 83918848.000000] | 98344960.000000 [97730560.000000, 98811904.000000] | 0.850666 [0.845351, 0.852494] |
| cpp-typed-slot-interpreter | readyMs | 51.482374 [48.765083, 52.269416] | 59.349438 [57.152125, 63.620625] | 0.863379 [0.848420, 0.878586] |
| cpp-typed-slot-interpreter | allPathsReadyMs | 52.215688 [50.431458, 53.049125] | 61.171354 [59.129166, 65.611792] | 0.848755 [0.838575, 0.866140] |
| cpp-typed-slot-interpreter | throughput | 16619.705957 [16567.589033, 17837.175572] | 17758.652502 [17614.002780, 17816.079720] | 0.937715 [0.934653, 0.943415] |
| cpp-typed-slot-interpreter | p95Ms | 1.478916 [1.402250, 1.481500] | 1.562979 [1.541417, 1.571958] | 0.945158 [0.940714, 0.948488] |
| cpp-typed-slot-interpreter | cpuMsPerResponse | 0.084000 [0.083000, 0.086000] | 0.065000 [0.065000, 0.065000] | 1.292308 [1.284615, 1.292308] |
| cpp-typed-slot-interpreter | endRssBytes | 47005696.000000 [46858240.000000, 47349760.000000] | 98312192.000000 [96583680.000000, 99303424.000000] | 0.478413 [0.476473, 0.481172] |
| cpp-tiered-jit | readyMs | 50.963250 [48.500708, 54.914083] | 60.226541 [59.323875, 61.211375] | 0.846649 [0.822951, 0.863538] |
| cpp-tiered-jit | allPathsReadyMs | 51.779291 [49.367541, 55.769916] | 62.376854 [61.262125, 63.199250] | 0.833400 [0.814397, 0.849234] |
| cpp-tiered-jit | throughput | 16840.937726 [16180.373418, 17343.897714] | 17705.995124 [17644.726097, 17761.539783] | 0.951121 [0.947681, 0.955326] |
| cpp-tiered-jit | p95Ms | 1.433813 [1.406916, 1.547500] | 1.565896 [1.558959, 1.581333] | 0.911786 [0.906962, 0.920807] |
| cpp-tiered-jit | cpuMsPerResponse | 0.098000 [0.097000, 0.100000] | 0.065000 [0.065000, 0.065000] | 1.507692 [1.500000, 1.523077] |
| cpp-tiered-jit | endRssBytes | 93634560.000000 [92848128.000000, 95043584.000000] | 98353152.000000 [97894400.000000, 99024896.000000] | 0.950541 [0.945512, 0.962060] |
| cpp-trace-jit | readyMs | 51.309333 [48.151375, 52.182292] | 59.776041 [58.618167, 61.744000] | 0.859098 [0.844665, 0.871844] |
| cpp-trace-jit | allPathsReadyMs | 52.121229 [49.768917, 53.003334] | 61.661020 [60.666708, 63.708916] | 0.844352 [0.831004, 0.856746] |
| cpp-trace-jit | throughput | 16304.199895 [16167.059607, 16720.488051] | 17658.629918 [17533.376812, 18119.524082] | 0.921927 [0.920417, 0.924925] |
| cpp-trace-jit | p95Ms | 1.507354 [1.500458, 1.519792] | 1.570959 [1.483333, 1.585333] | 0.960066 [0.956017, 0.968047] |
| cpp-trace-jit | cpuMsPerResponse | 0.085000 [0.085000, 0.087000] | 0.065000 [0.064000, 0.066000] | 1.307692 [1.307692, 1.323077] |
| cpp-trace-jit | endRssBytes | 47095808.000000 [46923776.000000, 47267840.000000] | 98271232.000000 [96813056.000000, 99057664.000000] | 0.479713 [0.477587, 0.481361] |
| cpp-whole-program-aot | readyMs | 51.404416 [48.558958, 52.243750] | 59.745834 [58.617166, 60.980541] | 0.858193 [0.833366, 0.884636] |
| cpp-whole-program-aot | allPathsReadyMs | 52.285979 [50.367916, 53.140792] | 61.714562 [60.627708, 62.922708] | 0.846222 [0.826997, 0.868861] |
| cpp-whole-program-aot | throughput | 17296.780192 [17204.069231, 17362.861957] | 17715.227950 [17630.089872, 17760.306909] | 0.976942 [0.973496, 0.980526] |
| cpp-whole-program-aot | p95Ms | 1.384521 [1.378000, 1.390292] | 1.570375 [1.561000, 1.573959] | 0.883008 [0.878620, 0.887373] |
| cpp-whole-program-aot | cpuMsPerResponse | 0.090000 [0.090000, 0.093000] | 0.065000 [0.065000, 0.065000] | 1.384615 [1.384615, 1.400000] |
| cpp-whole-program-aot | endRssBytes | 84500480.000000 [84066304.000000, 84836352.000000] | 98295808.000000 [97845248.000000, 98697216.000000] | 0.860235 [0.857475, 0.861943] |

## category-edit

Ratios are paired VJ/Node medians with bootstrap 95% intervals. Bracketed absolute values are observed ranges. All memory values below are bytes.

| Strategy | Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% interval] |
|---|---|---:|---:|---:|
| cpp-native-baseline | readyMs | 51.347167 [49.324083, 54.557667] | 60.699292 [58.304208, 62.027625] | 0.857614 [0.823243, 0.872810] |
| cpp-native-baseline | allPathsReadyMs | 105.759167 [104.431500, 111.728542] | 133.330084 [130.830041, 137.989000] | 0.795208 [0.787316, 0.805026] |
| cpp-native-baseline | throughput | 3814.045558 [3705.747125, 3900.989125] | 3334.877162 [3292.097480, 3367.756057] | 1.147097 [1.130343, 1.162988] |
| cpp-native-baseline | p95Ms | 4.799062 [4.631958, 4.945667] | 8.390583 [8.328417, 8.474458] | 0.572013 [0.560207, 0.579328] |
| cpp-native-baseline | cpuMsPerResponse | 0.330500 [0.326000, 0.335000] | 0.276000 [0.274000, 0.280000] | 1.194643 [1.181159, 1.207658] |
| cpp-native-baseline | endRssBytes | 89268224.000000 [88539136.000000, 90259456.000000] | 99418112.000000 [98992128.000000, 99991552.000000] | 0.897800 [0.894374, 0.903374] |
| cpp-typed-slot-interpreter | readyMs | 51.182063 [48.805000, 52.572625] | 60.290354 [59.602542, 61.865792] | 0.844955 [0.837190, 0.859946] |
| cpp-typed-slot-interpreter | allPathsReadyMs | 105.099708 [103.947500, 108.309750] | 132.909125 [132.481833, 137.937458] | 0.789635 [0.781498, 0.797195] |
| cpp-typed-slot-interpreter | throughput | 3736.926176 [3534.107659, 3776.664014] | 3304.013992 [3257.341679, 3367.070255] | 1.126905 [1.108208, 1.145349] |
| cpp-typed-slot-interpreter | p95Ms | 4.876375 [4.794000, 5.085416] | 8.398979 [8.236875, 8.585958] | 0.581597 [0.572841, 0.590156] |
| cpp-typed-slot-interpreter | cpuMsPerResponse | 0.341000 [0.337000, 0.344000] | 0.276500 [0.274000, 0.283000] | 1.224013 [1.216514, 1.240003] |
| cpp-typed-slot-interpreter | endRssBytes | 47308800.000000 [47185920.000000, 47644672.000000] | 99336192.000000 [99057664.000000, 99581952.000000] | 0.476226 [0.475982, 0.477902] |
| cpp-tiered-jit | readyMs | 52.199271 [49.355750, 52.514083] | 60.336375 [59.377958, 68.882583] | 0.862293 [0.842997, 0.868351] |
| cpp-tiered-jit | allPathsReadyMs | 106.739791 [105.464625, 108.322666] | 133.731646 [133.012625, 142.569667] | 0.797450 [0.791614, 0.802351] |
| cpp-tiered-jit | throughput | 3785.998305 [3746.203224, 3874.395207] | 3262.862908 [3194.790914, 3277.810009] | 1.162170 [1.150108, 1.184283] |
| cpp-tiered-jit | p95Ms | 4.908437 [4.776292, 5.009917] | 8.594312 [8.531291, 8.745000] | 0.570604 [0.560030, 0.579241] |
| cpp-tiered-jit | cpuMsPerResponse | 0.362000 [0.356000, 0.366000] | 0.284000 [0.282000, 0.291000] | 1.277382 [1.265734, 1.279930] |
| cpp-tiered-jit | endRssBytes | 110485504.000000 [109527040.000000, 112181248.000000] | 99254272.000000 [98631680.000000, 99713024.000000] | 1.111017 [1.109661, 1.119756] |
| cpp-trace-jit | readyMs | 52.372583 [48.691500, 52.845084] | 61.313250 [60.759750, 62.005417] | 0.851421 [0.836800, 0.860801] |
| cpp-trace-jit | allPathsReadyMs | 106.428416 [105.103334, 110.550625] | 134.926583 [133.881000, 135.888833] | 0.787180 [0.782539, 0.791855] |
| cpp-trace-jit | throughput | 3720.640770 [3528.681692, 3759.257288] | 3291.216866 [3167.091304, 3335.991516] | 1.132761 [1.111809, 1.161501] |
| cpp-trace-jit | p95Ms | 4.885937 [4.839750, 4.996375] | 8.495230 [8.364000, 8.831000] | 0.575523 [0.568918, 0.585242] |
| cpp-trace-jit | cpuMsPerResponse | 0.342000 [0.339000, 0.345000] | 0.279500 [0.277000, 0.289000] | 1.227189 [1.206406, 1.235199] |
| cpp-trace-jit | endRssBytes | 47489024.000000 [47382528.000000, 47677440.000000] | 99426304.000000 [98877440.000000, 99893248.000000] | 0.477595 [0.476497, 0.478541] |
| cpp-whole-program-aot | readyMs | 51.973396 [48.915667, 52.820208] | 61.542230 [59.172125, 68.336833] | 0.844923 [0.776688, 0.869622] |
| cpp-whole-program-aot | allPathsReadyMs | 110.104917 [107.151500, 124.022208] | 137.227813 [132.752916, 144.258042] | 0.805988 [0.776206, 0.818418] |
| cpp-whole-program-aot | throughput | 3739.531502 [3167.827459, 3847.600211] | 3262.759456 [3161.210264, 3284.911323] | 1.149683 [1.099529, 1.173585] |
| cpp-whole-program-aot | p95Ms | 4.851646 [4.698542, 9.106958] | 8.638417 [8.480834, 8.891875] | 0.564952 [0.553115, 0.590242] |
| cpp-whole-program-aot | cpuMsPerResponse | 0.328000 [0.325000, 0.337000] | 0.283000 [0.279000, 0.293000] | 1.164012 [1.146171, 1.174386] |
| cpp-whole-program-aot | endRssBytes | 90210304.000000 [89980928.000000, 91275264.000000] | 99393536.000000 [98959360.000000, 99958784.000000] | 0.907832 [0.905511, 0.916131] |

Current scoped checks: 600/600 individual and 60/60 median/interval checks pass. The broader goal remains active.
