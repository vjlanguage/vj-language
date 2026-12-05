# C++ LLVM Registration Owner: Pre-ABI Qualification

Status: archived measurements for the operation-ABI-1 generation. Superseded for current-source claims by the operation-ABI-2 qualification; its acquisition is pending.

The registry owner is implemented. This checkpoint qualifies 2,000,000 uninstrumented comparative responses in ten alternating Node/source pairs for each of five strategies and two workloads. A separate 100-pair AOT reproduction qualifies 2,000,000 diagnostic responses. No failure, forced shutdown or response-contract mismatch occurred in these finite runs. They do not prove long-duration stability.

The five products passed 65 CLI probes, 100 source gates, 130 predecessor/current HTTP contract responses and 50,000 compiler-only installation responses. The assertion-active Debug native suite passed 50/50, with assertions enabled in all 58 test translation units. The optimized first-use probe passed 100 fresh processes with 16 concurrent compiler creations each. Source review approved the registry owner.

## Measurement contract

Ordinary `vj run vjblog/api.vj`; no application artifact reuse or source cache. OS filesystem caches were not flushed. Apple M4, 24 GiB RAM, macOS 27.0.1; Node v24.14.1; LLVM 18.1.8; guarded ReleaseFast products. Each measured child performs 10,000 requests at concurrency 16. Public reads use GET /health, GET /api/posts and GET /api/metadata; authenticated category edits validate the write contract and persistence. Bodies, headers and graceful child exit qualify each recorded result. Bootstrap intervals use 10,000 seeded resamples of ten paired ratios. CPU excludes setup, warmup and shutdown. End RSS is not peak RSS.

## Absolute results and paired ratios

### Public reads

| Strategy / metric | VJ median [min, max] | Node median [min, max] | Paired VJ/Node median [95% interval] |
|---|---:|---:|---:|
| cpp-native-baseline / readyMs | 44.0307 [43.4016, 48.4228] | 59.8668 [59.0807, 60.9088] | 0.7358 [0.7300, 0.7512] |
| cpp-native-baseline / allPathsReadyMs | 44.8877 [44.2953, 50.1853] | 61.8703 [60.9682, 62.7653] | 0.7272 [0.7226, 0.7397] |
| cpp-native-baseline / throughput | 17069.3753 [16985.7090, 17194.3086] | 17686.7807 [17605.5821, 17721.6801] | 0.9691 [0.9610, 0.9704] |
| cpp-native-baseline / p95Ms | 1.4052 [1.3909, 1.4120] | 1.5693 [1.5631, 1.5768] | 0.8943 [0.8904, 0.8974] |
| cpp-native-baseline / cpuMsPerResponse | 0.0920 [0.0910, 0.0940] | 0.0650 [0.0650, 0.0660] | 1.4154 [1.4000, 1.4154] |
| cpp-native-baseline / endRssBytes | 83705856.0000 [83476480.0000, 87097344.0000] | 98426880.0000 [96288768.0000, 98877440.0000] | 0.8498 [0.8484, 0.8609] |
| cpp-typed-slot-interpreter / readyMs | 44.8813 [43.8493, 46.9257] | 60.3338 [57.4744, 66.3455] | 0.7415 [0.7113, 0.7547] |
| cpp-typed-slot-interpreter / allPathsReadyMs | 45.6723 [44.6015, 48.6222] | 62.4020 [59.2233, 68.3832] | 0.7314 [0.7021, 0.7454] |
| cpp-typed-slot-interpreter / throughput | 16710.6004 [16601.4070, 18129.6570] | 17741.5851 [17628.9464, 17930.2393] | 0.9414 [0.9378, 0.9453] |
| cpp-typed-slot-interpreter / p95Ms | 1.4716 [1.3874, 1.4800] | 1.5648 [1.5559, 1.5825] | 0.9407 [0.9339, 0.9426] |
| cpp-typed-slot-interpreter / cpuMsPerResponse | 0.0840 [0.0840, 0.0840] | 0.0650 [0.0640, 0.0650] | 1.2923 [1.2923, 1.2923] |
| cpp-typed-slot-interpreter / endRssBytes | 47038464.0000 [46694400.0000, 47349760.0000] | 98287616.0000 [97566720.0000, 98664448.0000] | 0.4778 [0.4761, 0.4811] |
| cpp-tiered-jit / readyMs | 44.1936 [43.3866, 45.8785] | 60.5280 [58.6652, 65.1744] | 0.7260 [0.7172, 0.7521] |
| cpp-tiered-jit / allPathsReadyMs | 45.0399 [44.2058, 47.8185] | 62.4916 [60.6002, 67.1600] | 0.7161 [0.7071, 0.7438] |
| cpp-tiered-jit / throughput | 16887.0613 [16727.6949, 17483.5682] | 17716.8279 [17614.6091, 17827.6794] | 0.9567 [0.9478, 0.9590] |
| cpp-tiered-jit / p95Ms | 1.4200 [1.3856, 1.4370] | 1.5668 [1.5572, 1.5753] | 0.9063 [0.9015, 0.9136] |
| cpp-tiered-jit / cpuMsPerResponse | 0.0970 [0.0960, 0.0980] | 0.0650 [0.0640, 0.0650] | 1.5000 [1.4846, 1.5077] |
| cpp-tiered-jit / endRssBytes | 94363648.0000 [93175808.0000, 95354880.0000] | 98525184.0000 [97992704.0000, 99041280.0000] | 0.9607 [0.9517, 0.9643] |
| cpp-trace-jit / readyMs | 45.2643 [43.1493, 49.9256] | 60.3441 [57.9383, 66.5631] | 0.7612 [0.7381, 0.8007] |
| cpp-trace-jit / allPathsReadyMs | 46.0437 [44.0324, 51.6754] | 62.2314 [59.9403, 68.7242] | 0.7526 [0.7281, 0.7888] |
| cpp-trace-jit / throughput | 16348.2867 [16225.1104, 17188.0445] | 17732.7952 [17663.7770, 17895.2782] | 0.9218 [0.9195, 0.9256] |
| cpp-trace-jit / p95Ms | 1.5022 [1.4664, 1.5186] | 1.5680 [1.5505, 1.5789] | 0.9573 [0.9516, 0.9651] |
| cpp-trace-jit / cpuMsPerResponse | 0.0860 [0.0850, 0.0860] | 0.0650 [0.0640, 0.0650] | 1.3231 [1.3231, 1.3256] |
| cpp-trace-jit / endRssBytes | 47333376.0000 [46989312.0000, 47497216.0000] | 98369536.0000 [96649216.0000, 98910208.0000] | 0.4797 [0.4785, 0.4826] |
| cpp-whole-program-aot / readyMs | 43.9965 [43.6854, 48.6387] | 60.2681 [59.1538, 91.7961] | 0.7304 [0.7154, 0.7410] |
| cpp-whole-program-aot / allPathsReadyMs | 45.0988 [44.4905, 49.4985] | 62.1456 [61.0625, 93.9302] | 0.7218 [0.7063, 0.7353] |
| cpp-whole-program-aot / throughput | 17351.8105 [17279.1576, 17695.8604] | 17755.7219 [17689.1864, 17807.6498] | 0.9766 [0.9740, 0.9808] |
| cpp-whole-program-aot / p95Ms | 1.3805 [1.3491, 1.3867] | 1.5634 [1.5585, 1.5750] | 0.8810 [0.8763, 0.8858] |
| cpp-whole-program-aot / cpuMsPerResponse | 0.0905 [0.0900, 0.0920] | 0.0650 [0.0650, 0.0650] | 1.3923 [1.3846, 1.4000] |
| cpp-whole-program-aot / endRssBytes | 84942848.0000 [84639744.0000, 85409792.0000] | 98148352.0000 [96468992.0000, 98697216.0000] | 0.8644 [0.8602, 0.8745] |

### Authenticated category edits

| Strategy / metric | VJ median [min, max] | Node median [min, max] | Paired VJ/Node median [95% interval] |
|---|---:|---:|---:|
| cpp-native-baseline / readyMs | 45.4243 [44.2712, 49.5329] | 60.2687 [59.5409, 66.5023] | 0.7442 [0.7374, 0.7635] |
| cpp-native-baseline / allPathsReadyMs | 100.4521 [99.1482, 106.6528] | 133.9364 [132.5954, 139.7697] | 0.7487 [0.7446, 0.7548] |
| cpp-native-baseline / throughput | 3622.2266 [3528.4399, 3668.9374] | 3137.1896 [3105.5729, 3182.3608] | 1.1476 [1.1296, 1.1656] |
| cpp-native-baseline / p95Ms | 5.1952 [5.0574, 5.4061] | 8.7199 [8.4554, 8.8266] | 0.5997 [0.5851, 0.6126] |
| cpp-native-baseline / cpuMsPerResponse | 0.3470 [0.3380, 0.3510] | 0.2945 [0.2890, 0.2990] | 1.1783 [1.1614, 1.1894] |
| cpp-native-baseline / endRssBytes | 90193920.0000 [89751552.0000, 90505216.0000] | 99409920.0000 [99090432.0000, 99860480.0000] | 0.9066 [0.9047, 0.9096] |
| cpp-typed-slot-interpreter / readyMs | 44.9135 [43.0385, 49.2645] | 60.5097 [58.5400, 66.1248] | 0.7392 [0.7068, 0.7573] |
| cpp-typed-slot-interpreter / allPathsReadyMs | 99.2693 [96.9257, 106.0350] | 134.5204 [132.0238, 139.2262] | 0.7317 [0.7187, 0.7453] |
| cpp-typed-slot-interpreter / throughput | 3492.9937 [3381.0608, 3521.7989] | 3113.5950 [3029.7511, 3181.9525] | 1.1213 [1.1032, 1.1268] |
| cpp-typed-slot-interpreter / p95Ms | 5.3496 [5.2588, 5.5196] | 8.7376 [8.6046, 8.9262] | 0.6122 [0.6038, 0.6193] |
| cpp-typed-slot-interpreter / cpuMsPerResponse | 0.3580 [0.3550, 0.3650] | 0.2970 [0.2900, 0.3000] | 1.2007 [1.1970, 1.2209] |
| cpp-typed-slot-interpreter / endRssBytes | 47292416.0000 [47218688.0000, 47464448.0000] | 99557376.0000 [98844672.0000, 99794944.0000] | 0.4751 [0.4745, 0.4767] |
| cpp-tiered-jit / readyMs | 45.4114 [43.0736, 49.9361] | 60.2129 [59.3132, 61.4538] | 0.7553 [0.7346, 0.7906] |
| cpp-tiered-jit / allPathsReadyMs | 101.1675 [98.3791, 105.8639] | 134.4640 [132.5238, 137.2575] | 0.7513 [0.7411, 0.7673] |
| cpp-tiered-jit / throughput | 3532.0663 [3398.6905, 3695.7342] | 3093.6608 [2995.8781, 3148.7920] | 1.1456 [1.1209, 1.1747] |
| cpp-tiered-jit / p95Ms | 5.2110 [5.0338, 5.5794] | 8.9261 [8.7140, 9.1574] | 0.5802 [0.5763, 0.5910] |
| cpp-tiered-jit / cpuMsPerResponse | 0.3770 [0.3660, 0.3910] | 0.3005 [0.2940, 0.3090] | 1.2579 [1.2328, 1.2857] |
| cpp-tiered-jit / endRssBytes | 110993408.0000 [109232128.0000, 112672768.0000] | 99549184.0000 [99287040.0000, 99860480.0000] | 1.1147 [1.1069, 1.1216] |
| cpp-trace-jit / readyMs | 45.5241 [43.3281, 50.3718] | 61.5471 [58.6026, 67.5269] | 0.7366 [0.7042, 0.7489] |
| cpp-trace-jit / allPathsReadyMs | 100.3286 [98.4309, 109.0369] | 139.3390 [134.4782, 144.5168] | 0.7337 [0.7076, 0.7469] |
| cpp-trace-jit / throughput | 3481.6485 [3344.9254, 3586.4759] | 3064.7409 [2842.1389, 3149.6870] | 1.1300 [1.1196, 1.1556] |
| cpp-trace-jit / p95Ms | 5.3383 [5.0628, 5.4070] | 8.9241 [8.7577, 9.2279] | 0.5937 [0.5824, 0.6023] |
| cpp-trace-jit / cpuMsPerResponse | 0.3600 [0.3520, 0.3660] | 0.3015 [0.2950, 0.3080] | 1.1934 [1.1816, 1.2075] |
| cpp-trace-jit / endRssBytes | 47448064.0000 [47398912.0000, 47562752.0000] | 99434496.0000 [99090432.0000, 99762176.0000] | 0.4773 [0.4767, 0.4778] |
| cpp-whole-program-aot / readyMs | 45.4553 [44.3965, 50.5071] | 61.5588 [59.9114, 149.9292] | 0.7258 [0.6933, 0.7425] |
| cpp-whole-program-aot / allPathsReadyMs | 104.4227 [102.6379, 124.9142] | 138.0076 [134.7007, 228.2045] | 0.7491 [0.7326, 0.8023] |
| cpp-whole-program-aot / throughput | 3483.5830 [3310.1411, 3638.6970] | 3057.2656 [2962.5132, 3116.3299] | 1.1430 [1.1113, 1.1819] |
| cpp-whole-program-aot / p95Ms | 5.3316 [5.1748, 5.6209] | 9.0459 [8.8065, 9.1748] | 0.5929 [0.5789, 0.6081] |
| cpp-whole-program-aot / cpuMsPerResponse | 0.3485 [0.3410, 0.3700] | 0.3010 [0.2970, 0.3140] | 1.1569 [1.1314, 1.1806] |
| cpp-whole-program-aot / endRssBytes | 90431488.0000 [88195072.0000, 92471296.0000] | 99467264.0000 [98779136.0000, 99876864.0000] | 0.9078 [0.8996, 0.9156] |

## Evidence boundaries and next work

This fresh Node comparison does not establish a paired predecessor/current speedup. All scores belong to the frozen ABI-1 generation; changing the operation ABI requires new qualification and acquisition. The reverse mixed-generation invocation precondition was discovered in final review, so both compiler operation APIs now require ABI 2 in current source. Target descriptor ABI remains 1. Old scores are retained rather than carried forward.

The historical generic-IR startup stage is absent from ordinary C++ source execution. Remaining diagnostic owners include approximately 17.5 ms of semantic admission, 6.1 ms of checked CFG construction and 3.8 ms of typed setup in the earlier clock checkpoint. Those nested diagnostic intervals are not new performance scores. Follow the largest measured owners and retain full static checking before effects.

Whole-application differential parity, effective-artifact hot startup, peak memory, broad applications/platforms and long duration remain unknown. The whole-language goal is active. No Rust/Cargo changes, commit or push occurred.

[Raw measurements, commands, source snapshots and checksums](../plan/evidence/cpp-llvm-registration-owner-2026-10-03) (unavailable). [Registration design](vj-cpp-llvm-registration-owner-2026-10-03.md).
