# C++ demand-loaded native compiler: measured results (2026-10-03)

## Decision and evidence boundary

The compiler owner is implemented and passes the measured semantic/lifecycle gates. Moving LLVM loading out of initial process startup improves health readiness by 17–21% in ten alternating predecessor/new pairs for each of the three changed strategies. This change does not establish a sustained execution speedup. The performance goal remains open: individual short-load and extended-load rounds fail the initial gates, first compilation absorbs additional cost, and public reads consume 60–72% more CPU than Node.

The historical approximately 75 ms generic-IR construction stage had already been removed before this component. Those older startup ratios are not current scores. Full static checking of uncalled bodies remains mandatory. This component moves compiler ownership; it does not skip semantic checks or business logic.

The process owns values, globals, host services, scheduling and execution. A versioned, demand-loaded provider owns LLVM emission, compiler sessions, stable stubs and code resources. Strong provider/session handles preserve callable code and continuation lifetimes. Runtime safepoints install replacements; a busy compiler session defers installation without blocking that safepoint. Canonical immutable layout binding is synchronized. The shared loader also serves the trace provider. There is no alternate benchmark selector or direct LLVM fallback.

See [ownership contract and mature implementation references](vj-cpp-native-codegen-owner-2026-10-03.md).

## Environment and reproduction

Apple M4, 24 GiB RAM, macOS 27.0.1, Node v24.14.1 / Express 5.2.1, Zig 0.16.0, LLVM 18.1.8. Guarded ReleaseFast products use the five existing C++ flags and ordinary source compilation through `vj run app.vj`. Application artifacts are disabled; the OS filesystem cache is not flushed. These are cold-source launches, not physical cold-disk measurements. Effective-artifact hot startup remains unmeasured here.

VJ and Node perform the same application operations, datasets, response contracts and lifecycle. Authenticated category edits verify persistence; public reads verify the populated response contract. Concurrency is 16. Valid responses require body/header equivalence, normal exit and no forced shutdown. Writes are not substituted for reads. End RSS is not peak RSS. Load CPU excludes startup/setup/warmup/shutdown; diagnostic compilation events can span those phases.

Evidence contains 7,347 frozen non-Rust source/build/fixture/benchmark inputs, 15 product binaries and 104 installed resources. The predecessor delta is 13 additions and 11 changes, including the preceding pure aggregate-admission separation. All 11 predecessor files match their old frozen hashes; no workload/stdlib change is part of this delta. External dependency identities were recorded after acquisition rather than independently frozen beforehand. Rust and Cargo are excluded from the manifest and were not edited by this work.

Reproduction scripts and exact arguments are retained in:

- [Main archive](../plan/evidence/cpp-native-codegen-owner-2026-10-03/comparison-commands.json): `build_five.py`, `qualify_sources.py`, `qualify_components.py`, `compare_native_before_after.py`, `compare_five.py`, `compare_public_read.py`, summaries and immutable input manifests.
- [Extended Node archive](../plan/evidence/cpp-native-codegen-extended-2026-10-03/summary.json): three alternating pairs of 100,000 requests per process for each strategy.
- [Diagnostic startup archive](../plan/evidence/cpp-native-startup-tail-2026-10-03/summary.json): instrumented replay, separate from comparative scores.

Rebuilding the same sources requires the disclosed external toolchains/packages; retained output hashes identify the measured products. No identical-binary rebuild claim is made.

## Predecessor/new controls

Ten alternating pairs per strategy, 10,000 writes per process: 600,000 comparative responses. Ratios are paired after/before medians, with 10,000-resample bootstrap 95% intervals. Absolute medians and observed ranges are shown independently; their quotient need not equal the paired ratio.

| Strategy | Metric | Before median [range] | After median [range] | Paired ratio [95% interval] |
| --- | --- | --- | --- | --- |
| cpp-native-baseline | Health ready (ms) | 61.9762 [60.3210, 67.2787] | 48.8600 [48.4841, 49.8962] | 0.7938 [0.7835, 0.8016] |
| cpp-native-baseline | All paths ready (ms) | 120.8639 [118.6518, 129.1916] | 107.6467 [106.2839, 109.0123] | 0.8934 [0.8866, 0.9008] |
| cpp-native-baseline | Throughput (responses/s) | 3832.8148 [3516.0332, 3862.7765] | 3839.0417 [3741.7621, 3927.4955] | 1.0055 [0.9938, 1.0179] |
| cpp-native-baseline | p95 (ms) | 4.8087 [4.6511, 5.6878] | 4.7941 [4.5974, 5.1169] | 0.9898 [0.9690, 1.0125] |
| cpp-native-baseline | CPU/response (ms) | 0.3440 [0.3400, 0.3610] | 0.3465 [0.3380, 0.3500] | 1.0015 [0.9885, 1.0145] |
| cpp-native-baseline | End RSS (MiB) | 83.906 [82.969, 85.578] | 85.320 [84.766, 85.609] | 1.0142 [0.9998, 1.0211] |
| cpp-tiered-jit | Health ready (ms) | 62.1989 [61.0183, 69.1912] | 50.6429 [48.3734, 52.4465] | 0.8110 [0.7872, 0.8258] |
| cpp-tiered-jit | All paths ready (ms) | 121.0697 [119.7096, 137.8211] | 110.1330 [107.2432, 115.0672] | 0.9073 [0.8939, 0.9134] |
| cpp-tiered-jit | Throughput (responses/s) | 3811.0062 [3637.5282, 3853.5203] | 3760.1173 [3447.3947, 3890.5359] | 0.9979 [0.9852, 1.0198] |
| cpp-tiered-jit | p95 (ms) | 4.8369 [4.7331, 5.1690] | 4.8406 [4.6499, 5.8833] | 0.9908 [0.9742, 1.0286] |
| cpp-tiered-jit | CPU/response (ms) | 0.3720 [0.3680, 0.3810] | 0.3740 [0.3660, 0.3870] | 0.9960 [0.9893, 1.0095] |
| cpp-tiered-jit | End RSS (MiB) | 104.492 [102.562, 105.312] | 105.922 [105.031, 107.062] | 1.0154 [1.0076, 1.0240] |
| cpp-whole-program-aot | Health ready (ms) | 61.9695 [56.9759, 63.1995] | 51.4510 [50.4381, 53.0455] | 0.8305 [0.8251, 0.8415] |
| cpp-whole-program-aot | All paths ready (ms) | 121.9130 [116.6080, 123.1447] | 112.4408 [110.2004, 120.7925] | 0.9249 [0.9154, 0.9546] |
| cpp-whole-program-aot | Throughput (responses/s) | 3856.3090 [3834.5056, 3905.1964] | 3822.5046 [3687.7212, 3858.3444] | 0.9890 [0.9734, 0.9950] |
| cpp-whole-program-aot | p95 (ms) | 4.7153 [4.6383, 4.8540] | 4.7708 [4.7038, 4.9811] | 1.0137 [1.0021, 1.0210] |
| cpp-whole-program-aot | CPU/response (ms) | 0.3365 [0.3340, 0.3400] | 0.3410 [0.3380, 0.3440] | 1.0164 [1.0059, 1.0179] |
| cpp-whole-program-aot | End RSS (MiB) | 85.000 [84.375, 86.234] | 86.523 [85.891, 87.625] | 1.0191 [1.0130, 1.0252] |

Native and tiered throughput/CPU intervals cross one. AOT short-control throughput falls approximately 1.1%, CPU rises approximately 1.6%, and p95 rises approximately 1.4%; these intervals exclude one. A separate three-pair 100,000-request AOT control retains approximately 3.9% lower throughput and 2.3% higher paired CPU medians, with wide variation. This regression is not resolved. The [full extended AOT control](../plan/evidence/cpp-native-codegen-owner-2026-10-03/cpp-whole-program-aot-extended-before-after-summary.json) contains all absolute values and ratios.

## Fresh Node comparisons

All ratios below are VJ/Node. Lower is better except throughput. The initial gate is at most 2 for time/resources and at least 0.5 for throughput. A favorable median does not erase an individual failure. The six counted metrics are health readiness, all-path readiness, throughput, p95, CPU/response and end RSS.

### Short authenticated writes: ten pairs, 1,000,000 responses

| Strategy | Metric | VJ median [range] | Node median [range] | Paired ratio [interval or range] |
| --- | --- | --- | --- | --- |
| cpp-native-baseline | Health ready (ms) | 49.1462 [46.0223, 52.2480] | 60.8571 [59.4007, 114.1092] | 0.7970 [0.7603, 0.8439] |
| cpp-native-baseline | All paths ready (ms) | 106.1570 [102.5100, 110.4112] | 135.0029 [133.4410, 189.6700] | 0.7802 [0.7612, 0.7999] |
| cpp-native-baseline | Throughput (responses/s) | 3899.8659 [3791.1425, 3949.2207] | 3305.4433 [3237.8484, 3339.4209] | 1.1820 [1.1669, 1.1880] |
| cpp-native-baseline | p95 (ms) | 4.7737 [4.6673, 5.0744] | 8.4175 [8.3607, 8.4688] | 0.5670 [0.5638, 0.5739] |
| cpp-native-baseline | CPU/response (ms) | 0.3370 [0.3350, 0.3440] | 0.2800 [0.2750, 0.2820] | 1.2072 [1.2000, 1.2242] |
| cpp-native-baseline | End RSS (MiB) | 84.930 [84.750, 85.594] | 94.938 [94.516, 95.312] | 0.8963 [0.8932, 0.8985] |
| cpp-typed-slot-interpreter | Health ready (ms) | 46.6034 [45.9408, 51.2347] | 60.4062 [60.0328, 60.9505] | 0.7704 [0.7610, 0.7849] |
| cpp-typed-slot-interpreter | All paths ready (ms) | 102.3136 [101.7023, 109.3152] | 134.7276 [134.1294, 135.4810] | 0.7606 [0.7556, 0.7679] |
| cpp-typed-slot-interpreter | Throughput (responses/s) | 3754.3305 [3603.2411, 3779.3852] | 3287.9768 [3103.1792, 3343.1043] | 1.1448 [1.1245, 1.1532] |
| cpp-typed-slot-interpreter | p95 (ms) | 4.8807 [4.8395, 5.0464] | 8.5376 [8.4573, 8.6712] | 0.5711 [0.5662, 0.5837] |
| cpp-typed-slot-interpreter | CPU/response (ms) | 0.3570 [0.3540, 0.3600] | 0.2835 [0.2790, 0.2880] | 1.2548 [1.2478, 1.2695] |
| cpp-typed-slot-interpreter | End RSS (MiB) | 44.719 [44.625, 44.969] | 94.883 [94.516, 95.453] | 0.4714 [0.4705, 0.4727] |
| cpp-tiered-jit | Health ready (ms) | 47.1886 [46.0604, 50.0998] | 60.8214 [59.7450, 64.2247] | 0.7754 [0.7595, 0.7890] |
| cpp-tiered-jit | All paths ready (ms) | 103.5018 [102.0338, 115.9014] | 135.6039 [133.8456, 151.7688] | 0.7618 [0.7492, 0.7671] |
| cpp-tiered-jit | Throughput (responses/s) | 3755.9435 [1661.7492, 3838.6745] | 3254.7134 [2059.3264, 3287.1194] | 1.1620 [0.9772, 1.1744] |
| cpp-tiered-jit | p95 (ms) | 4.9507 [4.8305, 37.1574] | 8.5922 [8.5062, 18.0963] | 0.5766 [0.5699, 1.3178] |
| cpp-tiered-jit | CPU/response (ms) | 0.3720 [0.3690, 0.3760] | 0.2850 [0.2810, 0.2880] | 1.3024 [1.2970, 1.3135] |
| cpp-tiered-jit | End RSS (MiB) | 105.719 [104.984, 106.156] | 94.820 [94.516, 95.391] | 1.1130 [1.1088, 1.1178] |
| cpp-trace-jit | Health ready (ms) | 51.2871 [45.7599, 52.3951] | 60.3864 [58.0780, 64.7966] | 0.8520 [0.8015, 0.8648] |
| cpp-trace-jit | All paths ready (ms) | 106.7836 [100.8157, 110.2195] | 134.0246 [131.5394, 138.2476] | 0.7947 [0.7839, 0.8113] |
| cpp-trace-jit | Throughput (responses/s) | 3738.0452 [3284.8166, 3824.4636] | 3317.0308 [3067.6104, 3364.0905] | 1.1278 [1.0966, 1.1580] |
| cpp-trace-jit | p95 (ms) | 4.9480 [4.7483, 5.0938] | 8.4421 [8.3422, 8.8522] | 0.5885 [0.5808, 0.5945] |
| cpp-trace-jit | CPU/response (ms) | 0.3590 [0.3520, 0.3610] | 0.2785 [0.2750, 0.2880] | 1.2896 [1.2867, 1.2950] |
| cpp-trace-jit | End RSS (MiB) | 45.062 [44.906, 45.172] | 94.836 [94.719, 95.125] | 0.4748 [0.4739, 0.4756] |
| cpp-whole-program-aot | Health ready (ms) | 51.6000 [49.4126, 52.5428] | 60.5015 [57.7998, 67.6131] | 0.8581 [0.8164, 0.8713] |
| cpp-whole-program-aot | All paths ready (ms) | 109.1005 [107.8162, 112.6832] | 134.3434 [131.6994, 145.6582] | 0.8123 [0.7965, 0.8187] |
| cpp-whole-program-aot | Throughput (responses/s) | 3854.9408 [877.0014, 3925.4629] | 3319.1262 [3214.9049, 3355.0949] | 1.1610 [1.1461, 1.1807] |
| cpp-whole-program-aot | p95 (ms) | 4.7435 [4.6151, 64.0649] | 8.4784 [8.4434, 8.7136] | 0.5594 [0.5477, 0.5639] |
| cpp-whole-program-aot | CPU/response (ms) | 0.3350 [0.3330, 0.3600] | 0.2800 [0.2770, 0.2850] | 1.2021 [1.1845, 1.2083] |
| cpp-whole-program-aot | End RSS (MiB) | 85.672 [85.281, 87.172] | 94.758 [94.484, 95.156] | 0.9041 [0.8999, 0.9073] |

Brackets on absolute values are observed ranges; brackets on paired ratios are bootstrap 95% intervals.

### Extended authenticated writes: three pairs, 3,000,000 responses

| Strategy | Metric | VJ median [range] | Node median [range] | Paired ratio [interval or range] |
| --- | --- | --- | --- | --- |
| cpp-native-baseline | Health ready (ms) | 55.9236 [54.4945, 58.8228] | 69.1150 [68.1343, 134.4485] | 0.7998 [0.4159, 0.8511] |
| cpp-native-baseline | All paths ready (ms) | 114.9703 [112.1187, 120.7729] | 147.9743 [145.2682, 218.4817] | 0.7914 [0.5132, 0.8162] |
| cpp-native-baseline | Throughput (responses/s) | 3482.6171 [3474.6940, 3531.0753] | 3084.1437 [2976.7118, 3234.0757] | 1.1449 [1.0744, 1.1700] |
| cpp-native-baseline | p95 (ms) | 5.3203 [5.2359, 5.4750] | 9.0531 [8.4658, 9.1984] | 0.5784 [0.5784, 0.6467] |
| cpp-native-baseline | CPU/response (ms) | 0.3592 [0.3545, 0.3597] | 0.2925 [0.2791, 0.3029] | 1.2120 [1.1875, 1.2870] |
| cpp-native-baseline | End RSS (MiB) | 85.109 [84.500, 86.250] | 111.391 [110.750, 111.625] | 0.7641 [0.7630, 0.7727] |
| cpp-typed-slot-interpreter | Health ready (ms) | 54.9617 [52.8194, 58.6473] | 68.4681 [66.3439, 76.3514] | 0.7961 [0.7681, 0.8027] |
| cpp-typed-slot-interpreter | All paths ready (ms) | 117.4148 [113.3926, 121.5297] | 150.3296 [144.6714, 159.0033] | 0.7810 [0.7643, 0.7838] |
| cpp-typed-slot-interpreter | Throughput (responses/s) | 3395.0693 [3382.1986, 3403.7166] | 3073.6155 [3058.7747, 3074.1921] | 1.1057 [1.1046, 1.1072] |
| cpp-typed-slot-interpreter | p95 (ms) | 5.4246 [5.3668, 5.4371] | 9.1153 [9.0745, 9.1225] | 0.5965 [0.5883, 0.5978] |
| cpp-typed-slot-interpreter | CPU/response (ms) | 0.3822 [0.3804, 0.3827] | 0.2922 [0.2921, 0.2932] | 1.3053 [1.3018, 1.3085] |
| cpp-typed-slot-interpreter | End RSS (MiB) | 45.109 [45.047, 45.203] | 111.422 [111.344, 112.016] | 0.4043 [0.4027, 0.4060] |
| cpp-tiered-jit | Health ready (ms) | 52.4592 [52.0192, 58.4888] | 66.8744 [66.7793, 68.6455] | 0.7844 [0.7790, 0.8520] |
| cpp-tiered-jit | All paths ready (ms) | 115.1981 [112.9911, 123.5092] | 145.9541 [144.6000, 148.5255] | 0.7967 [0.7742, 0.8316] |
| cpp-tiered-jit | Throughput (responses/s) | 2227.2168 [2072.1266, 2400.9835] | 1997.1546 [1861.8899, 2014.5024] | 1.1129 [1.1056, 1.2022] |
| cpp-tiered-jit | p95 (ms) | 8.6649 [7.9987, 9.4021] | 11.4445 [11.1427, 11.9363] | 0.7571 [0.7178, 0.7877] |
| cpp-tiered-jit | CPU/response (ms) | 0.3566 [0.3561, 0.3594] | 0.2924 [0.2908, 0.2933] | 1.2263 [1.2141, 1.2291] |
| cpp-tiered-jit | End RSS (MiB) | 106.703 [106.266, 106.969] | 110.766 [106.000, 111.750] | 0.9594 [0.9572, 1.0066] |
| cpp-trace-jit | Health ready (ms) | 76.3013 [57.3501, 213.3083] | 69.7097 [67.2734, 296.8981] | 0.8525 [0.2570, 3.0600] |
| cpp-trace-jit | All paths ready (ms) | 136.5110 [121.0260, 272.0106] | 149.0710 [145.2713, 381.7747] | 0.8331 [0.3576, 1.8247] |
| cpp-trace-jit | Throughput (responses/s) | 1958.5188 [1882.7554, 2015.0513] | 1860.4989 [1775.8611, 1900.1947] | 1.0604 [1.0120, 1.1029] |
| cpp-trace-jit | p95 (ms) | 10.0465 [8.3910, 10.7703] | 12.0585 [11.8369, 12.6998] | 0.8487 [0.6607, 0.8932] |
| cpp-trace-jit | CPU/response (ms) | 0.3949 [0.3916, 0.3958] | 0.2992 [0.2957, 0.2993] | 1.3229 [1.3194, 1.3243] |
| cpp-trace-jit | End RSS (MiB) | 45.391 [45.359, 45.406] | 111.359 [110.609, 111.609] | 0.4076 [0.4064, 0.4105] |
| cpp-whole-program-aot | Health ready (ms) | 58.8585 [54.2773, 251.3765] | 68.8623 [66.3982, 93.1080] | 0.8547 [0.5829, 3.7859] |
| cpp-whole-program-aot | All paths ready (ms) | 171.5933 [113.0792, 349.7920] | 147.2432 [145.5732, 171.2528] | 1.1654 [0.6603, 2.4029] |
| cpp-whole-program-aot | Throughput (responses/s) | 2136.6422 [1819.0379, 2725.1495] | 1801.8397 [1752.6195, 1810.4583] | 1.1858 [1.0379, 1.5052] |
| cpp-whole-program-aot | p95 (ms) | 12.5319 [5.8728, 23.5960] | 12.5640 [12.4649, 12.7641] | 0.9974 [0.4711, 1.8486] |
| cpp-whole-program-aot | CPU/response (ms) | 0.3644 [0.3561, 0.3730] | 0.2974 [0.2752, 0.3048] | 1.2238 [1.1974, 1.3241] |
| cpp-whole-program-aot | End RSS (MiB) | 53.734 [40.062, 84.109] | 111.547 [111.234, 111.547] | 0.4817 [0.3592, 0.7561] |

Ten-pair intervals are bootstrap 95% intervals. Three-pair brackets are observed ratio ranges, not confidence intervals; that sample has low confidence and is not a soak test.

### Public reads: ten pairs, 1,000,000 responses

| Strategy | Metric | VJ median [range] | Node median [range] | Paired ratio [interval or range] |
| --- | --- | --- | --- | --- |
| cpp-native-baseline | Health ready (ms) | 51.8771 [46.1770, 54.8022] | 60.8174 [59.4906, 95.7262] | 0.8147 [0.7480, 0.8693] |
| cpp-native-baseline | All paths ready (ms) | 52.7407 [47.0923, 56.7215] | 62.7180 [61.3711, 97.9346] | 0.8048 [0.7380, 0.8551] |
| cpp-native-baseline | Throughput (responses/s) | 14579.8193 [14431.3819, 15441.7022] | 17814.6627 [17732.7379, 17937.3149] | 0.8183 [0.8143, 0.8223] |
| cpp-native-baseline | p95 (ms) | 1.6325 [1.5870, 1.6421] | 1.5672 [1.5502, 1.5787] | 1.0413 [1.0373, 1.0456] |
| cpp-native-baseline | CPU/response (ms) | 0.1055 [0.1030, 0.1060] | 0.0645 [0.0640, 0.0650] | 1.6357 [1.6154, 1.6562] |
| cpp-native-baseline | End RSS (MiB) | 79.336 [79.000, 80.953] | 93.875 [93.672, 94.438] | 0.8460 [0.8426, 0.8557] |
| cpp-typed-slot-interpreter | Health ready (ms) | 51.6759 [49.5580, 64.8937] | 60.8873 [60.1700, 66.9516] | 0.8513 [0.7898, 0.8586] |
| cpp-typed-slot-interpreter | All paths ready (ms) | 52.5875 [50.4489, 65.7471] | 62.9103 [62.2248, 68.9011] | 0.8391 [0.7791, 0.8465] |
| cpp-typed-slot-interpreter | Throughput (responses/s) | 13403.1928 [13108.0389, 14239.0636] | 17719.9347 [16668.1367, 18021.6711] | 0.7561 [0.7520, 0.7811] |
| cpp-typed-slot-interpreter | p95 (ms) | 1.8291 [1.7325, 1.8775] | 1.5766 [1.5561, 1.8304] | 1.1586 [1.1329, 1.1683] |
| cpp-typed-slot-interpreter | CPU/response (ms) | 0.1040 [0.1000, 0.1060] | 0.0650 [0.0640, 0.0670] | 1.6000 [1.5615, 1.6154] |
| cpp-typed-slot-interpreter | End RSS (MiB) | 44.430 [44.172, 44.547] | 93.695 [92.500, 94.250] | 0.4740 [0.4714, 0.4759] |
| cpp-tiered-jit | Health ready (ms) | 51.9580 [50.8934, 63.7700] | 60.9421 [60.2354, 67.0377] | 0.8486 [0.7962, 0.8663] |
| cpp-tiered-jit | All paths ready (ms) | 52.8158 [51.7376, 65.5874] | 62.8532 [62.1970, 69.0246] | 0.8347 [0.7841, 0.8543] |
| cpp-tiered-jit | Throughput (responses/s) | 14730.6567 [13281.1759, 14799.2664] | 17763.6436 [17678.7753, 19017.7868] | 0.8289 [0.8027, 0.8303] |
| cpp-tiered-jit | p95 (ms) | 1.6314 [1.6094, 1.6402] | 1.5701 [1.4236, 1.5788] | 1.0400 [1.0377, 1.0414] |
| cpp-tiered-jit | CPU/response (ms) | 0.1110 [0.1110, 0.1130] | 0.0650 [0.0620, 0.0650] | 1.7231 [1.7077, 1.7344] |
| cpp-tiered-jit | End RSS (MiB) | 88.758 [88.516, 90.953] | 93.883 [93.359, 94.578] | 0.9463 [0.9417, 0.9492] |
| cpp-trace-jit | Health ready (ms) | 50.1419 [45.8036, 56.1630] | 60.8874 [59.5720, 67.1649] | 0.8250 [0.7661, 0.8515] |
| cpp-trace-jit | All paths ready (ms) | 51.0020 [46.6515, 57.7610] | 62.8771 [61.5960, 69.1606] | 0.8134 [0.7548, 0.8409] |
| cpp-trace-jit | Throughput (responses/s) | 13137.0131 [13051.4269, 13459.2748] | 17837.8810 [17705.0507, 17927.3490] | 0.7367 [0.7337, 0.7386] |
| cpp-trace-jit | p95 (ms) | 1.8587 [1.8323, 1.8730] | 1.5633 [1.5481, 1.5766] | 1.1888 [1.1836, 1.1936] |
| cpp-trace-jit | CPU/response (ms) | 0.1050 [0.1040, 0.1060] | 0.0640 [0.0640, 0.0650] | 1.6406 [1.6154, 1.6406] |
| cpp-trace-jit | End RSS (MiB) | 44.570 [44.375, 45.109] | 93.812 [93.594, 94.359] | 0.4751 [0.4732, 0.4774] |
| cpp-whole-program-aot | Health ready (ms) | 51.1885 [46.5534, 57.7661] | 60.7477 [59.2052, 61.3385] | 0.8388 [0.7951, 0.8549] |
| cpp-whole-program-aot | All paths ready (ms) | 52.1357 [47.5202, 59.5441] | 62.7128 [61.1973, 63.4853] | 0.8273 [0.7847, 0.8435] |
| cpp-whole-program-aot | Throughput (responses/s) | 14832.6809 [14670.6799, 15674.3497] | 17808.8959 [17742.3496, 18037.2456] | 0.8326 [0.8296, 0.8359] |
| cpp-whole-program-aot | p95 (ms) | 1.5996 [1.5343, 1.6141] | 1.5659 [1.5449, 1.5757] | 1.0207 [1.0171, 1.0267] |
| cpp-whole-program-aot | CPU/response (ms) | 0.1030 [0.1010, 0.1050] | 0.0645 [0.0640, 0.0650] | 1.6000 [1.5846, 1.6124] |
| cpp-whole-program-aot | End RSS (MiB) | 80.727 [80.453, 81.062] | 93.781 [92.531, 94.234] | 0.8605 [0.8586, 0.8624] |

Brackets on absolute values are observed ranges; brackets on paired ratios are bootstrap 95% intervals.

## Retained gate failures

| Comparison | Strategy / round | Metric | VJ/Node ratio | Result |
| --- | --- | --- | --- | --- |
| Short write | Tiered / 5 | p95 | 2.0533 | Fail |
| Short write | Tiered / 8 | p95 | 2.9226 | Fail |
| Short write | AOT / 2 | Throughput | 0.2614 | Fail |
| Short write | AOT / 2 | p95 | 7.5590 | Fail |
| Extended write | Trace / 2 | Health ready: 213.308 ms | 3.0600 | Fail |
| Extended write | AOT / 2 | Health ready: 251.377 ms | 3.7859 | Fail |
| Extended write | AOT / 2 | All paths ready: 349.792 ms | 2.4029 | Fail |

Short write: 30/30 median/interval gates pass, but only 296/300 individual metric checks pass. Extended write: 87/90 individual metric checks pass; all-path readiness is included in that count. Public read: 30/30 median/interval and 300/300 individual metric checks pass. Stable acceptance is not established for the full workload suite.

## Compilation and slow-start diagnostics

The three-pair worker replay qualifies 180,000 diagnostic responses. No recorded compile job fails and actual native publication is observed. First-job thread CPU rises from approximately 2–4 ms to 12–14 ms; first-job wall medians rise to approximately 13–16 ms. Compiler loading is paid on first use. Total worker CPU medians rise from 127.0 to 134.8 ms (native), 377.3 to 387.2 ms (tiered), and 118.7 to 123.9 ms (AOT). Job counts vary across rounds. These events span setup/warmup/shutdown and cannot be subtracted from the formal load CPU budget. Continuation compilation is outside that worker attribution. See [all job values](../plan/evidence/cpp-native-codegen-owner-2026-10-03/compiler-job-diagnostic-summary.json).

The uninstrumented slow launches contain repeated quick connection refusals until the listener becomes available. This does not support one long blocked polling call, but does not locate the server-side delay. Two fresh instrumented Node pairs per trace/AOT strategy qualify 800,000 diagnostic responses without reproducing the 213/251 ms tail: trace readiness is 56.487/76.065 ms and AOT 54.331/78.863 ms. Compiler/API trace logging perturbs timing, and trace origins differ. Do not transfer a fast replay phase explanation to the unresolved slow rounds.

## Correctness and dependency checks

- Five guarded ReleaseFast builds and 85/85 ordinary-source acceptance checks pass, including invalid uncalled bodies and prevention of user-visible effects before validation.
- Native, trace and AOT CMake suites each pass 44/44; focused ASan/UBSan native loader, native execution and strategy gates pass 3/3.
- Actual installed Zig-built native providers pass scalar/program/continuation and lifetime probes for all three strategies. Assertions are enabled explicitly; continuation status and exact same-build ABI size are checked. Missing/wrong-ABI paths are checked by the CMake loader suite.
- Direct dependency inspection of all 15 executables finds no LLVM linkage; four installed providers link LLVM. This is a direct dependency observation, not a recursively audited dependency closure.
- The native provider has one VJ query export plus toolchain allocation/metadata symbols; it does not import the mutable runtime owners inspected. The boundary is same-build internal C++, not a stable external ABI.

## Remaining work and priority

| Confirmed gap | Root-cause evidence | Next required acceptance |
| --- | --- | --- |
| Intermittent pre-listener delay | Reproduced 213/251 ms; exact delayed phase unknown | Capture the actual slow process with low-perturbation phase/process evidence, then repeat uninstrumented equivalent pairs |
| Public-read CPU and throughput | CPU 1.60–1.72x Node; throughput 0.74–0.83x Node | Attribute request CPU across dispatch, values, JSON, DB and I/O before selecting the next redesign |
| AOT small sustained regression | Short paired intervals exclude one; extended control retains loss with variation | Identify compiler-policy/request execution cost and recover the regression in predecessor/new controls |
| First-use compilation cost | Measured transfer into first compiler job | Measure first effective request and promotion behavior, preserving ordinary scheduling and semantics |
| Broader language/performance acceptance | Hot artifacts, peak memory, broad parity and non-macOS platforms unmeasured | Publish equivalent platform/workload gates separately |

No completion percentage is estimated. The goal remains active. Existing worktree changes are retained; no commit or push is claimed.
