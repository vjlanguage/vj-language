# C++ Activation-Owned GC Metadata: Results

Status: implemented and measured on macOS ARM64. C++ only; operation ABI 2 is unchanged. Full semantic checking and checked CFG construction remain eager. The complete checked-function catalog proposal is not implemented.

## Decision and retained comparison

The first lazy candidate retained repeated mutable-state checks in call admission and root visitors. Its 20-pair public-read acquisition showed throughput 0.8708x, CPU/response 1.0581x and p95 1.1217x versus its eager reference. That candidate was rejected as a performance improvement; its code, results and formal acquisitions are retained separately. The measurements do not isolate the causal contribution of each check or the changed function layout.

The selected owner builds RootMetadata privately, publishes unique_ptr<const RootMetadata> once, and gives the sole activation constructor a descriptor containing canonical function identity and immutable maps. GC consumes the frame descriptor without checking mutable preparation state. A native success does not require typed-frame maps. Failed preparation publishes neither maps nor a frame; the owning program outlives every borrower.

Twenty alternating eager/current ordinary typed-slot public-read pairs use the same VJ application source, dataset, build mode and 10,000 valid responses per child, with tracing, census and application source reuse disabled. Readiness polling and CPU counter granularity limit precision. The retained source generations and binary/resource identities are authenticated.

| Metric | Eager median | Current median | Current/eager paired median | Bootstrap 95% interval |
|---|---:|---:|---:|---|
| timeToReadyMs | 44.2045 | 43.206 | 0.9705 | [0.8938, 0.9960] |
| timeToAllPathsReadyMs | 45.9438 | 45.0803 | 0.9729 | [0.8997, 1.0001] |
| cpuMsPerValidatedResponse | 0.084 | 0.085 | 1.0000 | [1.0000, 1.0119] |
| throughputRequestsPerSecond | 18076.2 | 18018 | 0.9958 | [0.9920, 1.0004] |
| rssBytes | 4.68828e+07 | 4.53427e+07 | 0.9659 | [0.9641, 0.9703] |
| p95Ms | 1.40594 | 1.40869 | 1.0030 | [0.9952, 1.0080] |

First-valid readiness improves within this acquisition; the interval for all sampled paths ready includes 1. Sustained throughput, CPU and p95 show no improvement claim. End RSS improves; peak memory is unmeasured. This comparison supports removing the rejected candidate's large regression and retaining a small startup/memory benefit.

## Correctness and demand

- Native Debug: 51/51 tests; typed-slot Debug: 56/56. Assertion admission checks cover 59 and 57 test translation units respectively.
- First, repeat and unused-function census checks pass. The scalar failure fixture checks 25 successive metadata allocation stages, no frame publication on failure and allocation-free sticky retries. This fixture does not establish every complex root-map failure shape.
- Five products pass 100 ordinary-source gates, including uncalled errors before effects, and 130 retained/current HTTP contract responses.
- Three diagnostic real-read runs contain 30,000 valid responses. Each of 455 checked functions remains available; 88 root descriptors are ready at listener binding and 135 at shutdown. The 320 functions not entered in these sampled runs remain retained and checked.
- Instrumented root construction is 0.187–0.223 ms by bind and 0.398–0.457 ms by shutdown. Eager construction was 2.155–2.344 ms. The current clock scope includes private metadata allocation. These samples are separate from scores, and synchronous census output perturbs observed timing.

## Fresh five-product Node comparison

The ordinary source path is used for both fixed profiles: public-read and authenticated category-edit. Each strategy has ten alternating Node/source pairs at concurrency 16 and 10,000 responses per child. All 2,000,000 responses satisfy status/body/header and lifecycle checks; category-edit also validates persistence. No source-cache, prepared-image, tracing or census shortcut is enabled.

Node version: `v24.14.1`. Build commands, environment, complete input hashes, installed-resource hashes and binaries are recorded in the linked evidence. Cold source means no application artifact reuse; OS file-cache eviction is not claimed.

All 600 individual ratio checks and 60 median/interval checks pass the initial 2x gate. This is acceptance for two short fixed workflows, not full application differential parity or completion of the language goal.

| Profile | Strategy | Ready | Throughput | CPU/response | p95 | End RSS |
|---|---|---:|---:|---:|---:|---:|
| public-read | cpp-native-baseline | 0.7476x | 0.9646x | 1.4154x | 0.8959x | 0.8317x |
| public-read | cpp-typed-slot-interpreter | 0.7355x | 0.9410x | 1.2923x | 0.9391x | 0.4582x |
| public-read | cpp-tiered-jit | 0.7339x | 0.9590x | 1.4923x | 0.9099x | 0.9402x |
| public-read | cpp-trace-jit | 0.7312x | 0.9227x | 1.3231x | 0.9607x | 0.4654x |
| public-read | cpp-whole-program-aot | 0.7404x | 0.9793x | 1.3923x | 0.8835x | 0.8437x |
| category-edit | cpp-native-baseline | 0.7402x | 1.1445x | 1.2032x | 0.5987x | 0.8804x |
| category-edit | cpp-typed-slot-interpreter | 0.7277x | 1.1396x | 1.2118x | 0.5747x | 0.4596x |
| category-edit | cpp-tiered-jit | 0.7411x | 1.1541x | 1.2711x | 0.5616x | 1.1048x |
| category-edit | cpp-trace-jit | 0.7557x | 1.1272x | 1.2164x | 0.5644x | 0.4638x |
| category-edit | cpp-whole-program-aot | 0.7483x | 1.1640x | 1.1566x | 0.5603x | 0.8947x |

Ratios are VJ/Node; larger throughput is better and smaller other metrics are better. New Node acquisitions are not controlled predecessor/current comparisons.

## Absolute values, ranges and intervals

| Profile | Strategy | Metric | VJ median [min, max] | Node median [min, max] | Paired ratio [95% interval] |
|---|---|---|---|---|---|
| public-read | cpp-native-baseline | readyMs | 44.9957 [44.0793, 45.319] | 59.699 [58.5446, 91.4065] | 0.7476 [0.7390, 0.7616] |
| public-read | cpp-native-baseline | allPathsReadyMs | 45.9802 [44.9718, 46.3263] | 61.6533 [60.442, 93.696] | 0.7392 [0.7302, 0.7527] |
| public-read | cpp-native-baseline | throughput | 17109.2 [16649.6, 17195.8] | 17721.5 [17620.1, 17839.4] | 0.9646 [0.9599, 0.9688] |
| public-read | cpp-native-baseline | p95Ms | 1.40237 [1.39667, 1.46679] | 1.56523 [1.54721, 1.57371] | 0.8959 [0.8933, 0.9022] |
| public-read | cpp-native-baseline | cpuMsPerResponse | 0.092 [0.091, 0.094] | 0.065 [0.065, 0.065] | 1.4154 [1.4154, 1.4308] |
| public-read | cpp-native-baseline | endRssBytes | 8.18545e+07 [8.1068e+07, 8.2985e+07] | 9.84269e+07 [9.79927e+07, 9.86972e+07] | 0.8317 [0.8267, 0.8370] |
| public-read | cpp-typed-slot-interpreter | readyMs | 44.0758 [42.6302, 45.111] | 59.8933 [58.9886, 65.3782] | 0.7355 [0.7048, 0.7465] |
| public-read | cpp-typed-slot-interpreter | allPathsReadyMs | 44.8218 [43.5135, 45.978] | 61.8588 [60.7398, 67.2402] | 0.7261 [0.7001, 0.7364] |
| public-read | cpp-typed-slot-interpreter | throughput | 16645.7 [16204.2, 17700] | 17728 [17614.9, 17801.7] | 0.9410 [0.9357, 0.9445] |
| public-read | cpp-typed-slot-interpreter | p95Ms | 1.47621 [1.41175, 1.49475] | 1.56542 [1.55142, 1.57629] | 0.9391 [0.9367, 0.9456] |
| public-read | cpp-typed-slot-interpreter | cpuMsPerResponse | 0.084 [0.084, 0.086] | 0.065 [0.065, 0.065] | 1.2923 [1.2923, 1.3000] |
| public-read | cpp-typed-slot-interpreter | endRssBytes | 4.51133e+07 [4.48594e+07, 4.55475e+07] | 9.85825e+07 [9.71244e+07, 9.90085e+07] | 0.4582 [0.4568, 0.4596] |
| public-read | cpp-tiered-jit | readyMs | 45.0159 [43.2807, 45.3931] | 61.3238 [58.5048, 64.2067] | 0.7339 [0.7180, 0.7568] |
| public-read | cpp-tiered-jit | allPathsReadyMs | 45.9349 [44.9032, 46.2674] | 63.2433 [60.4083, 66.1376] | 0.7253 [0.7105, 0.7492] |
| public-read | cpp-tiered-jit | throughput | 16975.6 [16789.8, 17288.2] | 17733.5 [17620.8, 17878] | 0.9590 [0.9501, 0.9627] |
| public-read | cpp-tiered-jit | p95Ms | 1.42333 [1.39625, 1.4365] | 1.56604 [1.55462, 1.57333] | 0.9099 [0.9021, 0.9143] |
| public-read | cpp-tiered-jit | cpuMsPerResponse | 0.097 [0.097, 0.099] | 0.065 [0.064, 0.065] | 1.4923 [1.4923, 1.5156] |
| public-read | cpp-tiered-jit | endRssBytes | 9.24959e+07 [9.16193e+07, 9.32905e+07] | 9.81893e+07 [9.79436e+07, 9.8517e+07] | 0.9402 [0.9380, 0.9461] |
| public-read | cpp-trace-jit | readyMs | 44.0827 [41.6714, 45.2918] | 60.6605 [58.9365, 64.4031] | 0.7312 [0.7002, 0.7415] |
| public-read | cpp-trace-jit | allPathsReadyMs | 44.9067 [43.4391, 46.1312] | 62.5175 [61.1765, 66.3009] | 0.7216 [0.6933, 0.7317] |
| public-read | cpp-trace-jit | throughput | 16316.6 [16236.2, 16976.5] | 17713.5 [17663.8, 17964.8] | 0.9227 [0.9172, 0.9240] |
| public-read | cpp-trace-jit | p95Ms | 1.50419 [1.47921, 1.51208] | 1.56565 [1.54517, 1.57713] | 0.9607 [0.9555, 0.9651] |
| public-read | cpp-trace-jit | cpuMsPerResponse | 0.086 [0.085, 0.087] | 0.065 [0.064, 0.065] | 1.3231 [1.3077, 1.3308] |
| public-read | cpp-trace-jit | endRssBytes | 4.5826e+07 [4.55311e+07, 4.60063e+07] | 9.83777e+07 [9.67639e+07, 9.87955e+07] | 0.4654 [0.4639, 0.4665] |
| public-read | cpp-whole-program-aot | readyMs | 44.118 [42.0253, 45.525] | 60.4387 [57.6449, 61.1595] | 0.7404 [0.7206, 0.7494] |
| public-read | cpp-whole-program-aot | allPathsReadyMs | 45.058 [44.051, 46.4302] | 62.3804 [59.6138, 63.0951] | 0.7320 [0.7126, 0.7417] |
| public-read | cpp-whole-program-aot | throughput | 17367.7 [17239, 17469.6] | 17744.9 [17649.3, 17850.9] | 0.9793 [0.9707, 0.9832] |
| public-read | cpp-whole-program-aot | p95Ms | 1.38227 [1.36058, 1.41067] | 1.5655 [1.55996, 1.57387] | 0.8835 [0.8734, 0.8873] |
| public-read | cpp-whole-program-aot | cpuMsPerResponse | 0.09 [0.09, 0.092] | 0.065 [0.064, 0.065] | 1.3923 [1.3846, 1.4108] |
| public-read | cpp-whole-program-aot | endRssBytes | 8.30013e+07 [8.25754e+07, 8.34929e+07] | 9.83368e+07 [9.81074e+07, 9.88447e+07] | 0.8437 [0.8414, 0.8459] |
| category-edit | cpp-native-baseline | readyMs | 44.9324 [44.2597, 45.9675] | 60.7912 [58.3711, 71.5387] | 0.7402 [0.7292, 0.7584] |
| category-edit | cpp-native-baseline | allPathsReadyMs | 100.412 [98.8804, 101.58] | 134.129 [131.366, 155.571] | 0.7488 [0.7182, 0.7537] |
| category-edit | cpp-native-baseline | throughput | 3760.3 [3489.47, 3877.47] | 3304.62 [3015.93, 3336.1] | 1.1445 [1.1180, 1.1650] |
| category-edit | cpp-native-baseline | p95Ms | 5.03546 [4.78783, 5.46483] | 8.3626 [8.24429, 9.28008] | 0.5987 [0.5793, 0.6087] |
| category-edit | cpp-native-baseline | cpuMsPerResponse | 0.3355 [0.33, 0.352] | 0.278 [0.273, 0.308] | 1.2032 [1.1816, 1.2285] |
| category-edit | cpp-native-baseline | endRssBytes | 8.74496e+07 [8.68024e+07, 8.86866e+07] | 9.93116e+07 [9.873e+07, 9.99424e+07] | 0.8804 [0.8781, 0.8851] |
| category-edit | cpp-typed-slot-interpreter | readyMs | 44.8316 [41.6597, 45.7642] | 60.7288 [58.6532, 73.9708] | 0.7277 [0.6908, 0.7561] |
| category-edit | cpp-typed-slot-interpreter | allPathsReadyMs | 99.3778 [97.2044, 103.414] | 134.503 [131.888, 147.994] | 0.7397 [0.7318, 0.7479] |
| category-edit | cpp-typed-slot-interpreter | throughput | 3764.1 [3687.1, 3792.31] | 3313.13 [3161.23, 3363.88] | 1.1396 [1.1290, 1.1520] |
| category-edit | cpp-typed-slot-interpreter | p95Ms | 4.85271 [4.7875, 4.98983] | 8.42256 [8.26446, 8.90725] | 0.5747 [0.5653, 0.5815] |
| category-edit | cpp-typed-slot-interpreter | cpuMsPerResponse | 0.3405 [0.337, 0.344] | 0.2805 [0.277, 0.294] | 1.2118 [1.1986, 1.2175] |
| category-edit | cpp-typed-slot-interpreter | endRssBytes | 4.57359e+07 [4.54984e+07, 4.60063e+07] | 9.94181e+07 [9.86481e+07, 1.00024e+08] | 0.4596 [0.4586, 0.4618] |
| category-edit | cpp-tiered-jit | readyMs | 45.0321 [43.3189, 45.7593] | 61.1916 [58.5268, 66.7737] | 0.7411 [0.6806, 0.7538] |
| category-edit | cpp-tiered-jit | allPathsReadyMs | 100.599 [98.3342, 106.556] | 134.615 [132.749, 139.993] | 0.7497 [0.7303, 0.7592] |
| category-edit | cpp-tiered-jit | throughput | 3840.79 [3544.34, 3902.18] | 3330.06 [3249.8, 3381.56] | 1.1541 [1.1248, 1.1620] |
| category-edit | cpp-tiered-jit | p95Ms | 4.7079 [4.49988, 6.12638] | 8.37702 [8.32742, 8.49079] | 0.5616 [0.5484, 0.5868] |
| category-edit | cpp-tiered-jit | cpuMsPerResponse | 0.3535 [0.342, 0.368] | 0.277 [0.272, 0.28] | 1.2711 [1.2623, 1.2866] |
| category-edit | cpp-tiered-jit | endRssBytes | 1.10043e+08 [1.0856e+08, 1.10674e+08] | 9.95246e+07 [9.91068e+07, 9.97949e+07] | 1.1048 [1.1033, 1.1092] |
| category-edit | cpp-trace-jit | readyMs | 45.4144 [43.4973, 53.6482] | 60.2314 [57.785, 67.3985] | 0.7557 [0.7346, 0.7738] |
| category-edit | cpp-trace-jit | allPathsReadyMs | 99.6781 [97.3753, 111.443] | 133.711 [130.694, 141.485] | 0.7447 [0.7402, 0.7680] |
| category-edit | cpp-trace-jit | throughput | 3748.96 [3638.42, 3812.78] | 3319.81 [3239.52, 3381.43] | 1.1272 [1.1005, 1.1461] |
| category-edit | cpp-trace-jit | p95Ms | 4.773 [4.53892, 4.92033] | 8.42719 [8.36717, 8.61742] | 0.5644 [0.5454, 0.5785] |
| category-edit | cpp-trace-jit | cpuMsPerResponse | 0.3355 [0.329, 0.341] | 0.278 [0.271, 0.281] | 1.2164 [1.2052, 1.2211] |
| category-edit | cpp-trace-jit | endRssBytes | 4.61046e+07 [4.60718e+07, 4.63012e+07] | 9.94181e+07 [9.91232e+07, 9.98277e+07] | 0.4638 [0.4634, 0.4643] |
| category-edit | cpp-whole-program-aot | readyMs | 45.7448 [43.1667, 49.7993] | 61.0869 [59.9487, 73.5045] | 0.7483 [0.7219, 0.7559] |
| category-edit | cpp-whole-program-aot | allPathsReadyMs | 103.613 [100.661, 113.948] | 135.12 [134.271, 148.011] | 0.7658 [0.7520, 0.7926] |
| category-edit | cpp-whole-program-aot | throughput | 3854.02 [3688.51, 3894.17] | 3309.17 [3247.74, 3334.52] | 1.1640 [1.1552, 1.1799] |
| category-edit | cpp-whole-program-aot | p95Ms | 4.74625 [4.68575, 4.89321] | 8.47323 [8.38996, 8.622] | 0.5603 [0.5524, 0.5680] |
| category-edit | cpp-whole-program-aot | cpuMsPerResponse | 0.324 [0.321, 0.33] | 0.28 [0.278, 0.284] | 1.1566 [1.1439, 1.1664] |
| category-edit | cpp-whole-program-aot | endRssBytes | 8.89242e+07 [8.69335e+07, 8.99318e+07] | 9.94591e+07 [9.88774e+07, 1.00106e+08] | 0.8947 [0.8911, 0.8967] |

## Remaining work

Source profiles previously assigned approximately 20 ms to complete semantic admission and 6 ms to checked CFG construction. Their nested instrumented scopes are diagnostic evidence, not additive performance scores for this generation. All bodies are still lowered and copied eagerly. Measure the canonical checked-function catalog and per-module checking costs before changing those owners; do not infer that another implementation language removes the work.

Effective-artifact hot startup, full application differential parity, peak RSS, additional applications/platforms and long-duration stability remain unknown. The overall goal remains active.

[Current evidence](../plan/evidence/cpp-root-metadata-activation-owner-2026-10-03/final-qualification.json) (unavailable). [Retained comparison](../plan/evidence/cpp-root-metadata-activation-owner-2026-10-03/retained-comparison/summary.json) (unavailable). [Rejected candidate](../plan/evidence/cpp-root-map-demand-2026-10-03/retained-comparison/summary.json) (unavailable). [Ownership design](vj-cpp-checked-function-materialization-2026-10-03.md).
