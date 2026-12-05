# C++ LLVM Registration Owner: ABI 2 Results

Status: final operation-ABI-2 source and five products qualified for the two fixed short workloads; the whole-language goal remains active.

The registry owner and operation-ABI-2 boundary are implemented and source-reviewed. This checkpoint qualifies 2,000,000 uninstrumented comparative responses in ten alternating Node/source pairs for each of five strategies and two workloads. A separate 100-pair AOT reproduction qualifies 2,000,000 diagnostic responses. No failure, forced shutdown or response-contract mismatch occurred in these finite runs. They do not prove long-duration stability.

The five products passed 65 CLI probes, 100 source gates, 130 predecessor/current HTTP contract responses and 50,000 compiler-only installation responses. The assertion-active Debug native suite passed 50/50, with assertions enabled in all 58 test translation units. The optimized first-use probe passed 100 fresh processes with 16 concurrent compiler creations each. Source review approved the registry owner.

## Measurement contract

Ordinary `vj run vjblog/api.vj`; no application artifact reuse or source cache. OS filesystem caches were not flushed. Apple M4, 24 GiB RAM, macOS 27.0.1; Node v24.14.1; LLVM 18.1.8; guarded ReleaseFast products. Each measured child performs 10,000 requests at concurrency 16. Public reads use GET /health, GET /api/posts and GET /api/metadata; authenticated category edits validate the write contract and persistence. Bodies, headers and graceful child exit qualify each recorded result. Bootstrap intervals use 10,000 seeded resamples of ten paired ratios. CPU excludes setup, warmup and shutdown. End RSS is not peak RSS.

## Absolute results and paired ratios

### Public reads

| Strategy / metric | VJ median [min, max] | Node median [min, max] | Paired VJ/Node median [95% interval] |
|---|---:|---:|---:|
| cpp-native-baseline / readyMs | 45.1724 [42.9340, 48.7084] | 61.0720 [58.7538, 66.2947] | 0.7396 [0.6996, 0.7671] |
| cpp-native-baseline / allPathsReadyMs | 45.9983 [43.6797, 50.4895] | 63.2234 [60.7294, 68.1403] | 0.7286 [0.6918, 0.7556] |
| cpp-native-baseline / throughput | 17326.5158 [16226.7932, 17804.3247] | 17736.3138 [17682.7741, 17862.0762] | 0.9785 [0.9688, 0.9812] |
| cpp-native-baseline / p95Ms | 1.3819 [1.3428, 1.5046] | 1.5693 [1.5553, 1.5826] | 0.8791 [0.8721, 0.8915] |
| cpp-native-baseline / cpuMsPerResponse | 0.0910 [0.0900, 0.0920] | 0.0650 [0.0650, 0.0650] | 1.4000 [1.3846, 1.4000] |
| cpp-native-baseline / endRssBytes | 83533824.0000 [82771968.0000, 83869696.0000] | 98402304.0000 [96944128.0000, 98762752.0000] | 0.8494 [0.8467, 0.8524] |
| cpp-typed-slot-interpreter / readyMs | 44.0876 [43.7352, 50.0386] | 60.0675 [57.9206, 63.8446] | 0.7427 [0.7219, 0.7680] |
| cpp-typed-slot-interpreter / allPathsReadyMs | 44.8856 [44.5655, 51.7073] | 62.0055 [59.9637, 65.6335] | 0.7322 [0.7125, 0.7553] |
| cpp-typed-slot-interpreter / throughput | 16868.0821 [16701.2417, 18142.8797] | 17725.1755 [17623.8847, 17801.6320] | 0.9519 [0.9488, 0.9571] |
| cpp-typed-slot-interpreter / p95Ms | 1.4606 [1.4130, 1.4722] | 1.5706 [1.5519, 1.5786] | 0.9306 [0.9252, 0.9347] |
| cpp-typed-slot-interpreter / cpuMsPerResponse | 0.0830 [0.0830, 0.0840] | 0.0650 [0.0650, 0.0650] | 1.2769 [1.2769, 1.2923] |
| cpp-typed-slot-interpreter / endRssBytes | 47087616.0000 [46612480.0000, 47333376.0000] | 98312192.0000 [97878016.0000, 98893824.0000] | 0.4783 [0.4763, 0.4799] |
| cpp-tiered-jit / readyMs | 45.0368 [44.0149, 48.4639] | 59.2730 [58.5326, 64.7790] | 0.7593 [0.7386, 0.7709] |
| cpp-tiered-jit / allPathsReadyMs | 45.7806 [44.7936, 50.2622] | 61.1856 [60.5583, 66.7596] | 0.7479 [0.7280, 0.7594] |
| cpp-tiered-jit / throughput | 17091.9453 [16543.0499, 17758.2608] | 17762.7171 [17630.3333, 17874.2551] | 0.9632 [0.9609, 0.9712] |
| cpp-tiered-jit / p95Ms | 1.4020 [1.3694, 1.4861] | 1.5679 [1.5561, 1.5758] | 0.8945 [0.8896, 0.8973] |
| cpp-tiered-jit / cpuMsPerResponse | 0.0960 [0.0960, 0.0980] | 0.0650 [0.0640, 0.0650] | 1.4769 [1.4769, 1.4846] |
| cpp-tiered-jit / endRssBytes | 93691904.0000 [92225536.0000, 95092736.0000] | 98222080.0000 [97353728.0000, 98910208.0000] | 0.9510 [0.9410, 0.9681] |
| cpp-trace-jit / readyMs | 44.4802 [43.2195, 49.3833] | 60.4693 [57.6386, 67.2318] | 0.7335 [0.7106, 0.7566] |
| cpp-trace-jit / allPathsReadyMs | 45.2645 [44.0225, 51.1265] | 62.4838 [59.6158, 69.3714] | 0.7225 [0.7048, 0.7507] |
| cpp-trace-jit / throughput | 16530.3646 [16386.6126, 17206.3806] | 17742.5923 [17636.6467, 17981.8478] | 0.9280 [0.9252, 0.9339] |
| cpp-trace-jit / p95Ms | 1.4935 [1.4603, 1.5021] | 1.5638 [1.5222, 1.5748] | 0.9544 [0.9488, 0.9580] |
| cpp-trace-jit / cpuMsPerResponse | 0.0850 [0.0850, 0.0860] | 0.0650 [0.0640, 0.0650] | 1.3154 [1.3077, 1.3256] |
| cpp-trace-jit / endRssBytes | 47374336.0000 [47202304.0000, 47579136.0000] | 98336768.0000 [96370688.0000, 98811904.0000] | 0.4823 [0.4813, 0.4830] |
| cpp-whole-program-aot / readyMs | 44.7488 [43.4003, 52.1645] | 60.3556 [58.5591, 63.6313] | 0.7464 [0.7230, 0.7854] |
| cpp-whole-program-aot / allPathsReadyMs | 45.6037 [44.2525, 54.0223] | 62.3898 [60.6321, 65.5649] | 0.7360 [0.7156, 0.7738] |
| cpp-whole-program-aot / throughput | 17471.9903 [17380.7109, 17898.0954] | 17752.3414 [17675.5060, 17865.7061] | 0.9855 [0.9811, 0.9924] |
| cpp-whole-program-aot / p95Ms | 1.3630 [1.3290, 1.3754] | 1.5642 [1.5515, 1.5753] | 0.8720 [0.8639, 0.8755] |
| cpp-whole-program-aot / cpuMsPerResponse | 0.0900 [0.0890, 0.0900] | 0.0650 [0.0640, 0.0650] | 1.3846 [1.3769, 1.3954] |
| cpp-whole-program-aot / endRssBytes | 84705280.0000 [84197376.0000, 85032960.0000] | 98222080.0000 [96829440.0000, 98729984.0000] | 0.8624 [0.8595, 0.8652] |

### Authenticated category edits

| Strategy / metric | VJ median [min, max] | Node median [min, max] | Paired VJ/Node median [95% interval] |
|---|---:|---:|---:|
| cpp-native-baseline / readyMs | 45.4571 [42.8646, 49.6640] | 61.1414 [59.2307, 62.0048] | 0.7410 [0.7295, 0.7575] |
| cpp-native-baseline / allPathsReadyMs | 100.9385 [99.6442, 108.0236] | 134.9744 [133.5379, 139.6937] | 0.7460 [0.7425, 0.7550] |
| cpp-native-baseline / throughput | 3574.3110 [3470.7700, 3684.8495] | 3075.7282 [3047.0758, 3147.9049] | 1.1440 [1.1343, 1.1751] |
| cpp-native-baseline / p95Ms | 5.2651 [5.0927, 5.5347] | 8.7912 [8.6362, 8.9960] | 0.5980 [0.5899, 0.6113] |
| cpp-native-baseline / cpuMsPerResponse | 0.3485 [0.3410, 0.3550] | 0.3015 [0.2940, 0.3050] | 1.1697 [1.1377, 1.1797] |
| cpp-native-baseline / endRssBytes | 89808896.0000 [88850432.0000, 90947584.0000] | 99450880.0000 [98713600.0000, 99745792.0000] | 0.9035 [0.8953, 0.9080] |
| cpp-typed-slot-interpreter / readyMs | 45.5516 [42.9036, 58.2999] | 60.4567 [59.2212, 99.8964] | 0.7425 [0.7121, 0.7635] |
| cpp-typed-slot-interpreter / allPathsReadyMs | 100.1622 [96.9517, 116.7134] | 134.2100 [133.9506, 179.1591] | 0.7456 [0.7339, 0.7619] |
| cpp-typed-slot-interpreter / throughput | 3517.6700 [3129.5702, 3649.0619] | 3040.3286 [2847.5575, 3193.2065] | 1.1355 [1.1244, 1.1792] |
| cpp-typed-slot-interpreter / p95Ms | 5.3390 [5.0742, 5.6320] | 8.8323 [8.6808, 9.7292] | 0.5966 [0.5789, 0.6158] |
| cpp-typed-slot-interpreter / cpuMsPerResponse | 0.3555 [0.3480, 0.3890] | 0.3045 [0.2910, 0.3270] | 1.1804 [1.1480, 1.1894] |
| cpp-typed-slot-interpreter / endRssBytes | 47259648.0000 [47104000.0000, 47464448.0000] | 99368960.0000 [98844672.0000, 99844096.0000] | 0.4762 [0.4750, 0.4772] |
| cpp-tiered-jit / readyMs | 45.3274 [43.1409, 49.6056] | 61.3000 [58.6517, 93.4441] | 0.7364 [0.6924, 0.7557] |
| cpp-tiered-jit / allPathsReadyMs | 101.2580 [99.2228, 110.1829] | 135.2060 [132.4111, 171.3413] | 0.7494 [0.7289, 0.7594] |
| cpp-tiered-jit / throughput | 3636.5200 [3457.7031, 3721.1766] | 3121.8786 [3031.4387, 3204.6127] | 1.1650 [1.1436, 1.1768] |
| cpp-tiered-jit / p95Ms | 5.1185 [4.9540, 5.2431] | 8.8349 [8.5497, 9.0478] | 0.5785 [0.5700, 0.5883] |
| cpp-tiered-jit / cpuMsPerResponse | 0.3710 [0.3670, 0.3790] | 0.2985 [0.2920, 0.3000] | 1.2466 [1.2328, 1.2657] |
| cpp-tiered-jit / endRssBytes | 111116288.0000 [109264896.0000, 111804416.0000] | 99450880.0000 [99024896.0000, 99827712.0000] | 1.1172 [1.1036, 1.1227] |
| cpp-trace-jit / readyMs | 45.1353 [43.1560, 49.9665] | 60.5458 [58.9657, 61.9010] | 0.7425 [0.7322, 0.7723] |
| cpp-trace-jit / allPathsReadyMs | 100.5447 [97.5668, 107.6447] | 134.3507 [132.0000, 141.8528] | 0.7483 [0.7265, 0.7659] |
| cpp-trace-jit / throughput | 3597.3005 [3467.3431, 3627.3253] | 3145.0386 [3087.1087, 3215.1126] | 1.1476 [1.1243, 1.1584] |
| cpp-trace-jit / p95Ms | 5.1449 [5.0648, 5.2324] | 8.8013 [8.4877, 8.9455] | 0.5875 [0.5797, 0.5979] |
| cpp-trace-jit / cpuMsPerResponse | 0.3510 [0.3480, 0.3550] | 0.2935 [0.2880, 0.2970] | 1.1919 [1.1858, 1.2082] |
| cpp-trace-jit / endRssBytes | 47439872.0000 [47382528.0000, 47824896.0000] | 99475456.0000 [99123200.0000, 100007936.0000] | 0.4772 [0.4755, 0.4787] |
| cpp-whole-program-aot / readyMs | 44.5751 [42.9150, 48.5543] | 60.5177 [57.6575, 61.9318] | 0.7404 [0.7218, 0.7684] |
| cpp-whole-program-aot / allPathsReadyMs | 102.3970 [100.4898, 109.5091] | 134.3452 [131.4035, 135.6355] | 0.7616 [0.7560, 0.7875] |
| cpp-whole-program-aot / throughput | 3636.5419 [3394.1359, 3720.5532] | 3129.6942 [3017.3791, 3187.0275] | 1.1629 [1.1329, 1.1724] |
| cpp-whole-program-aot / p95Ms | 5.1086 [4.9362, 5.3083] | 8.8041 [8.7052, 8.8948] | 0.5804 [0.5724, 0.5885] |
| cpp-whole-program-aot / cpuMsPerResponse | 0.3395 [0.3320, 0.3500] | 0.2945 [0.2910, 0.3010] | 1.1516 [1.1275, 1.1684] |
| cpp-whole-program-aot / endRssBytes | 91021312.0000 [88244224.0000, 91504640.0000] | 99557376.0000 [99221504.0000, 99876864.0000] | 0.9139 [0.9042, 0.9171] |

## Acceptance and evidence boundaries

All 600 individual metric checks and 60 median/bootstrap interval checks pass the initial 2x gate in these two short workloads. Throughput uses the inverse floor of 0.5x. No metric compensates for another. The 2,000,000 comparative responses are separate from the 2,000,000 AOT diagnostic reproduction responses and 30,000 instrumented startup responses.

This fresh Node comparison does not establish a paired predecessor/current speedup. The earlier ABI-1 scores remain separately archived and are not carried forward. Native and trace operation tables now use ABI 2, with exact-version rejection before compiler operation calls. The target descriptor remains ABI 1.

Whole-application differential parity, effective-artifact hot startup, peak memory, broad applications/platforms and long duration remain unknown. The whole-language goal is active. No Rust/Cargo changes, commit or push occurred.

## Current startup ownership evidence

Three separately instrumented typed-slot launches qualified 30,000 real public-read responses. Each captured exactly 53 unique dependency parses and 159 module pass records. Source streams were completely captured and byte-counted; traces match the three distinct child PIDs. Profiled timings are diagnostic observations and include capture/profiling overhead. Nested intervals must not be added as disjoint cost.

| Owner | Observed range, ms | Interpretation |
|---|---:|---|
| Semantic admission | 20.388–20.938 | Includes source graph preparation; per-declaration logging perturbs cost |
| Dependency parsing, sum | 4.086–4.232 | Nested in graph discovery; unique source files, not repeated full parsing |
| Checked CFG construction | 6.056–6.256 | Direct checked-source lowering; generic IR pipeline is absent |
| Typed program setup | 3.854–4.112 | Includes execution admission and representation setup |
| Copy and validation | 1.369–1.436 | Nested preparation probe; 455 functions each run |
| Root-map analysis | 2.068–2.251 | Nested preparation probe; 455 functions each run |

The generic-IR stage from the historical 75 ms generation is absent from ordinary C++ source execution. The next design question distinguishes complete semantic checking from executable materialization. Escaped route callbacks can be reachable in the whole program while not executing during startup. Static reachability counts alone do not decide whether their CFG/root maps belong on the startup critical path. Actual function demand must be measured before a lazy materialization owner is selected; this is not permission to skip uncalled-body diagnostics, GC roots or executable capability checks.

[Final-generation raw measurements and checksums](../plan/evidence/cpp-llvm-registration-abi-owner-2026-10-03) (unavailable). [Registration design](vj-cpp-llvm-registration-owner-2026-10-03.md). [Archived preceding ABI-1 results](vj-cpp-llvm-registration-results-2026-10-03.md).

## Executable demand follow-up

Three additional instrumented typed-slot runs validate 30,000 responses. Each complete run enters 135 of 455 prepared functions; 320 have zero entries across startup, readiness, warmup, load and graceful shutdown. This is not a startup-only census or proof that those functions may be removed. It supports investigating separate complete checking and executable materialization; no lazy implementation or speedup is claimed. [The design boundary and acceptance gates](vj-cpp-checked-function-materialization-2026-10-03.md) preserve full checking and first-request measurement.
