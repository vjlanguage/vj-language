# C++ route index: qualified product results (2026-10-03)

## Decision and scope

The production linear route scan is replaced by an immutable method/path index.
Handlers, middleware, parameter decoding, error responses and shutdown remain
in the ordinary VJ execution path. The replacement follows the candidate-pruning
mechanism of [Go's router](https://go.dev/src/net/http/routing_tree.go), while
retaining VJ's registration-order policy for incomparable patterns.

Across five C++ flags, ten alternating predecessor/new pairs per workload qualify
2,000,000 responses. Public-read throughput improves 16–29%, CPU/response falls
11–19%, and p95 falls 13–21%. Authenticated-write CPU falls 4–6%; its throughput
improvement is 0–2%. Startup has no consistent improvement. This implementation
delta includes the required compiler-host ownership and module-admission changes;
the measurements do not isolate the exclusive CPU cost of routing alone.

Fresh Node pairs qualify another 2,000,000 responses. All 600 individual metric
checks and all 60 median/bootstrap-interval checks meet the initial 2x gate in
these two workloads. This is scoped performance acceptance, not completion of
the language goal. Historical startup tails, hot artifacts, peak memory,
additional applications/platforms and longer soak coverage remain unresolved.

## Inputs, qualification and reproduction

Apple M4, 24 GiB RAM, macOS 27.0.1; Node v24.14.1; LLVM 18.1.8. Five guarded
ReleaseFast builds use ordinary `vj run app.vj`. Application artifacts are disabled.
The OS filesystem cache is not flushed. Results are cold-source launches with
warmable OS pages, not physical cold-disk measurements. End RSS is not peak RSS.
Load CPU excludes startup, setup, warmup and shutdown. No prepared path, application
cache, benchmark-only selector or Rust/Cargo edit is part of the replacement.

The final candidate freezes 7,356 non-Rust source/build/test/workload inputs,
15 binaries and 109 installed resources. Its declared delta is seven changes
and nine additions. All seven predecessor source snapshots match their earlier
frozen hashes. The application, datasets and canonical benchmark driver are
unchanged; the installed routing implementation is intentionally replaced.
External tool identities were recorded after acquisition, not independently
frozen beforehand. Their limitation is retained in the environment record.

Correctness gates: 100 ordinary-source checks across all flags; 130 equal
predecessor/new HTTP responses; 46/46 native CMake tests; both route component
ASan/UBSan tests; 106,398 differential/ownership matcher checks; and positive plus
duplicate-module-ID rejection probes. Private access in an uncalled body and
forged native capabilities are rejected before user effects. Two rejected
integration generations have zero qualified benchmark responses.

[Evidence archive](../plan/evidence/cpp-route-index-owner-2026-10-03/metric-qualification.json)
contains exact commands, acquisition scripts, raw reports, stream captures,
source snapshots, product/resource manifests, postchecks and SHA256SUMS.json.
Large product binaries remain in the disclosed local acquisition stage.
Rebuild with build_five.py, run qualify_sources.py and qualify_http.py, then
compare_before_after.py for each flag/profile and the two canonical Node
comparison scripts. Acquisition outputs are write-once; use a fresh stage for a
new run. Reconstruct predecessor inputs from the authenticated before-source
snapshots and earlier source generation. The archive identifies products; it
does not claim an identical-binary rebuild across external toolchain changes.

## Predecessor/new controls

Each profile has ten alternating pairs per flag at concurrency 16 and 10,000
requests per process. Ratios are paired after/before medians. Brackets around
absolute values are observed ranges; ratio brackets are 10,000-resample bootstrap
95% intervals. The ratio of absolute medians need not equal the paired median.

### public-read

| Strategy | Metric | Before median [range] | After median [range] | Paired ratio [95% interval] |
| --- | --- | --- | --- | --- |
| cpp-native-baseline | Health ready (ms) | 48.6382 [47.1361, 50.0022] | 48.6124 [47.2366, 55.4037] | 1.0035 [0.9796, 1.0267] |
| cpp-native-baseline | All paths ready (ms) | 50.5594 [48.9681, 51.8193] | 50.4104 [49.0048, 57.1374] | 0.9991 [0.9799, 1.0247] |
| cpp-native-baseline | Throughput (responses/s) | 14524.7915 [14103.4921, 14644.6199] | 17093.4377 [17005.3290, 17242.9066] | 1.1812 [1.1733, 1.1950] |
| cpp-native-baseline | p95 (ms) | 1.6397 [1.6281, 1.6891] | 1.3971 [1.3891, 1.4184] | 0.8502 [0.8485, 0.8558] |
| cpp-native-baseline | CPU/response (ms) | 0.1080 [0.1080, 0.1120] | 0.0950 [0.0950, 0.0950] | 0.8796 [0.8677, 0.8796] |
| cpp-native-baseline | End RSS (MiB) | 79.891 [79.234, 82.094] | 79.102 [78.719, 79.672] | 0.9907 [0.9784, 0.9970] |
| cpp-typed-slot-interpreter | Health ready (ms) | 47.9690 [46.9565, 55.9328] | 48.5066 [47.2536, 49.9484] | 0.9978 [0.9897, 1.0301] |
| cpp-typed-slot-interpreter | All paths ready (ms) | 49.6351 [48.6373, 57.7835] | 50.2148 [49.0750, 51.6100] | 0.9972 [0.9909, 1.0281] |
| cpp-typed-slot-interpreter | Throughput (responses/s) | 13791.6257 [12573.8939, 13840.9550] | 17773.2982 [17546.4981, 17876.4491] | 1.2906 [1.2801, 1.3030] |
| cpp-typed-slot-interpreter | p95 (ms) | 1.7841 [1.7692, 1.9735] | 1.4122 [1.4023, 1.4312] | 0.7919 [0.7827, 0.7978] |
| cpp-typed-slot-interpreter | CPU/response (ms) | 0.1040 [0.1040, 0.1110] | 0.0860 [0.0860, 0.0870] | 0.8269 [0.8269, 0.8277] |
| cpp-typed-slot-interpreter | End RSS (MiB) | 44.602 [44.484, 44.672] | 44.797 [44.578, 45.109] | 1.0040 [1.0021, 1.0095] |
| cpp-tiered-jit | Health ready (ms) | 48.5463 [47.2294, 59.1921] | 48.7589 [48.1691, 49.7789] | 1.0038 [0.9915, 1.0198] |
| cpp-tiered-jit | All paths ready (ms) | 50.3766 [49.1164, 60.9063] | 50.5203 [49.9057, 51.6617] | 1.0014 [0.9909, 1.0196] |
| cpp-tiered-jit | Throughput (responses/s) | 14665.5835 [14064.9342, 14735.8543] | 17091.5681 [16843.7825, 17235.8965] | 1.1683 [1.1616, 1.1725] |
| cpp-tiered-jit | p95 (ms) | 1.6369 [1.6287, 1.7793] | 1.4129 [1.3992, 1.4304] | 0.8612 [0.8552, 0.8682] |
| cpp-tiered-jit | CPU/response (ms) | 0.1140 [0.1140, 0.1180] | 0.1000 [0.0990, 0.1010] | 0.8734 [0.8684, 0.8777] |
| cpp-tiered-jit | End RSS (MiB) | 89.227 [88.328, 90.453] | 89.312 [88.000, 89.938] | 0.9978 [0.9898, 1.0024] |
| cpp-trace-jit | Health ready (ms) | 48.5119 [46.7475, 49.7657] | 48.7224 [47.2961, 53.8687] | 0.9976 [0.9924, 1.0611] |
| cpp-trace-jit | All paths ready (ms) | 50.2951 [48.5417, 51.5310] | 50.5199 [49.0436, 55.5619] | 0.9985 [0.9910, 1.0405] |
| cpp-trace-jit | Throughput (responses/s) | 13196.2756 [13082.3684, 13280.7644] | 17014.5021 [16653.2019, 17273.4096] | 1.2873 [1.2673, 1.3055] |
| cpp-trace-jit | p95 (ms) | 1.8684 [1.8554, 1.8953] | 1.4745 [1.4572, 1.5022] | 0.7920 [0.7833, 0.8003] |
| cpp-trace-jit | CPU/response (ms) | 0.1060 [0.1050, 0.1080] | 0.0865 [0.0860, 0.0880] | 0.8113 [0.8056, 0.8208] |
| cpp-trace-jit | End RSS (MiB) | 44.773 [44.562, 45.078] | 45.289 [45.078, 45.469] | 1.0112 [1.0091, 1.0150] |
| cpp-whole-program-aot | Health ready (ms) | 48.2502 [47.4843, 49.9264] | 48.9292 [47.1920, 58.0902] | 1.0152 [0.9769, 1.0794] |
| cpp-whole-program-aot | All paths ready (ms) | 50.1979 [49.4688, 51.9258] | 50.8521 [49.0329, 59.8978] | 1.0131 [0.9762, 1.0792] |
| cpp-whole-program-aot | Throughput (responses/s) | 15081.4646 [14806.5597, 15224.4754] | 17402.1250 [17186.6032, 17504.8270] | 1.1575 [1.1486, 1.1604] |
| cpp-whole-program-aot | p95 (ms) | 1.5866 [1.5751, 1.6141] | 1.3697 [1.3550, 1.3933] | 0.8607 [0.8554, 0.8676] |
| cpp-whole-program-aot | CPU/response (ms) | 0.1050 [0.1040, 0.1060] | 0.0930 [0.0920, 0.0940] | 0.8868 [0.8857, 0.8942] |
| cpp-whole-program-aot | End RSS (MiB) | 80.922 [80.547, 81.312] | 80.711 [80.375, 81.125] | 0.9964 [0.9943, 1.0015] |

### category-edit

| Strategy | Metric | Before median [range] | After median [range] | Paired ratio [95% interval] |
| --- | --- | --- | --- | --- |
| cpp-native-baseline | Health ready (ms) | 48.9063 [47.8800, 49.1499] | 49.3319 [47.3689, 54.2302] | 1.0131 [0.9956, 1.0639] |
| cpp-native-baseline | All paths ready (ms) | 106.7685 [105.7301, 107.9672] | 107.7288 [105.6610, 112.1241] | 1.0087 [0.9923, 1.0288] |
| cpp-native-baseline | Throughput (responses/s) | 3748.1559 [3680.7037, 3838.2026] | 3790.4880 [3714.1791, 3829.9167] | 1.0080 [1.0033, 1.0230] |
| cpp-native-baseline | p95 (ms) | 4.9221 [4.8545, 5.1418] | 4.8971 [4.7310, 5.0881] | 0.9883 [0.9744, 0.9976] |
| cpp-native-baseline | CPU/response (ms) | 0.3480 [0.3440, 0.3510] | 0.3345 [0.3320, 0.3400] | 0.9613 [0.9569, 0.9658] |
| cpp-native-baseline | End RSS (MiB) | 85.148 [84.609, 85.719] | 85.711 [84.938, 86.203] | 1.0050 [0.9977, 1.0122] |
| cpp-typed-slot-interpreter | Health ready (ms) | 48.8632 [47.3924, 55.3539] | 51.6717 [48.6153, 56.7287] | 1.0668 [0.9980, 1.1295] |
| cpp-typed-slot-interpreter | All paths ready (ms) | 106.4798 [103.7412, 117.4380] | 108.9674 [105.8292, 117.6590] | 1.0306 [0.9953, 1.0662] |
| cpp-typed-slot-interpreter | Throughput (responses/s) | 3732.1326 [3449.1169, 3800.8801] | 3759.1442 [3326.0395, 3851.9965] | 1.0022 [0.9782, 1.0179] |
| cpp-typed-slot-interpreter | p95 (ms) | 4.9459 [4.7838, 5.2978] | 4.8494 [4.7174, 5.3162] | 0.9836 [0.9750, 1.0046] |
| cpp-typed-slot-interpreter | CPU/response (ms) | 0.3605 [0.3550, 0.3810] | 0.3410 [0.3340, 0.3740] | 0.9460 [0.9405, 0.9643] |
| cpp-typed-slot-interpreter | End RSS (MiB) | 44.766 [44.594, 44.969] | 45.062 [44.719, 45.219] | 1.0059 [1.0033, 1.0089] |
| cpp-tiered-jit | Health ready (ms) | 49.0872 [47.9657, 54.1521] | 51.5405 [48.9020, 65.9792] | 1.0142 [0.9997, 1.1084] |
| cpp-tiered-jit | All paths ready (ms) | 107.7176 [107.1284, 115.0262] | 110.2577 [106.8068, 127.1732] | 1.0049 [0.9924, 1.0500] |
| cpp-tiered-jit | Throughput (responses/s) | 3785.2479 [3699.5138, 3863.8651] | 3834.4626 [3701.4848, 3872.2145] | 1.0059 [0.9907, 1.0227] |
| cpp-tiered-jit | p95 (ms) | 4.8296 [4.7008, 4.9180] | 4.7959 [4.6505, 4.8730] | 0.9953 [0.9750, 1.0089] |
| cpp-tiered-jit | CPU/response (ms) | 0.3715 [0.3680, 0.3790] | 0.3560 [0.3540, 0.3600] | 0.9568 [0.9492, 0.9677] |
| cpp-tiered-jit | End RSS (MiB) | 106.023 [105.391, 107.109] | 106.625 [104.531, 107.234] | 1.0056 [0.9921, 1.0098] |
| cpp-trace-jit | Health ready (ms) | 49.1943 [47.4878, 55.9680] | 49.1803 [48.8593, 55.6983] | 0.9999 [0.9953, 1.0158] |
| cpp-trace-jit | All paths ready (ms) | 106.8784 [106.5694, 116.5955] | 107.0593 [106.4029, 112.9783] | 1.0003 [0.9939, 1.0235] |
| cpp-trace-jit | Throughput (responses/s) | 3733.5803 [3656.3343, 3784.6415] | 3762.2087 [3672.3981, 3811.5194] | 1.0068 [1.0004, 1.0186] |
| cpp-trace-jit | p95 (ms) | 4.8746 [4.8036, 4.9893] | 4.8661 [4.7575, 4.9715] | 0.9870 [0.9770, 1.0026] |
| cpp-trace-jit | CPU/response (ms) | 0.3630 [0.3590, 0.3700] | 0.3425 [0.3400, 0.3480] | 0.9421 [0.9324, 0.9488] |
| cpp-trace-jit | End RSS (MiB) | 45.000 [44.844, 45.234] | 45.367 [45.125, 45.578] | 1.0073 [1.0057, 1.0111] |
| cpp-whole-program-aot | Health ready (ms) | 49.0656 [47.8897, 49.3874] | 49.1859 [48.7617, 55.5216] | 1.0021 [0.9997, 1.0151] |
| cpp-whole-program-aot | All paths ready (ms) | 109.9065 [108.9749, 110.4525] | 109.6540 [108.9797, 116.0368] | 0.9989 [0.9964, 1.0047] |
| cpp-whole-program-aot | Throughput (responses/s) | 3796.0819 [3168.2722, 3939.0891] | 3860.3459 [3773.3243, 3939.2270] | 1.0203 [1.0059, 1.0451] |
| cpp-whole-program-aot | p95 (ms) | 4.8671 [4.7283, 8.3848] | 4.7371 [4.5900, 4.8842] | 0.9664 [0.9369, 0.9874] |
| cpp-whole-program-aot | CPU/response (ms) | 0.3400 [0.3300, 0.3610] | 0.3260 [0.3190, 0.3330] | 0.9616 [0.9378, 0.9661] |
| cpp-whole-program-aot | End RSS (MiB) | 86.562 [86.156, 87.688] | 87.055 [86.531, 87.922] | 1.0044 [1.0025, 1.0130] |

## Fresh Node comparisons

Ten pairs per flag/profile, 10,000 requests per process at concurrency 16. Response
bodies and required headers are validated. Writes also validate persistence.
Every process exits normally without forced shutdown. Absolute brackets are
observed ranges; ratio brackets are bootstrap 95% intervals.

### public-read

| Strategy | Metric | VJ median [range] | Node median [range] | Paired ratio [95% interval] |
| --- | --- | --- | --- | --- |
| cpp-native-baseline | Health ready (ms) | 51.0189 [50.4126, 55.4664] | 60.5452 [58.9733, 122.6539] | 0.8415 [0.8267, 0.8569] |
| cpp-native-baseline | All paths ready (ms) | 51.8264 [51.1274, 57.2786] | 62.5139 [61.0474, 124.8157] | 0.8274 [0.8134, 0.8414] |
| cpp-native-baseline | Throughput (responses/s) | 17263.2534 [17127.6185, 17702.5381] | 17764.8484 [17710.4989, 17868.2334] | 0.9720 [0.9661, 0.9750] |
| cpp-native-baseline | p95 (ms) | 1.3873 [1.3548, 1.3976] | 1.5653 [1.5585, 1.5735] | 0.8861 [0.8808, 0.8902] |
| cpp-native-baseline | CPU/response (ms) | 0.0910 [0.0900, 0.0920] | 0.0650 [0.0640, 0.0650] | 1.4077 [1.4000, 1.4264] |
| cpp-native-baseline | End RSS (MiB) | 79.305 [78.703, 79.812] | 93.688 [92.281, 94.672] | 0.8470 [0.8429, 0.8538] |
| cpp-typed-slot-interpreter | Health ready (ms) | 50.7649 [48.6461, 52.1907] | 59.9724 [58.5103, 61.7080] | 0.8504 [0.8288, 0.8607] |
| cpp-typed-slot-interpreter | All paths ready (ms) | 51.5274 [50.3949, 52.9820] | 61.9849 [60.5383, 63.6725] | 0.8350 [0.8148, 0.8458] |
| cpp-typed-slot-interpreter | Throughput (responses/s) | 16804.2869 [16753.7805, 17609.9769] | 17754.8412 [17657.1182, 18075.0916] | 0.9459 [0.9418, 0.9532] |
| cpp-typed-slot-interpreter | p95 (ms) | 1.4634 [1.4419, 1.4736] | 1.5651 [1.4680, 1.5716] | 0.9351 [0.9312, 0.9372] |
| cpp-typed-slot-interpreter | CPU/response (ms) | 0.0830 [0.0820, 0.0840] | 0.0650 [0.0640, 0.0650] | 1.2769 [1.2769, 1.2969] |
| cpp-typed-slot-interpreter | End RSS (MiB) | 44.602 [44.422, 44.828] | 93.820 [93.594, 94.438] | 0.4752 [0.4748, 0.4759] |
| cpp-tiered-jit | Health ready (ms) | 51.3112 [48.6361, 52.0665] | 60.1920 [57.8276, 61.8826] | 0.8537 [0.8255, 0.8666] |
| cpp-tiered-jit | All paths ready (ms) | 52.1545 [49.4276, 52.8960] | 62.1706 [59.8488, 64.1203] | 0.8392 [0.8135, 0.8554] |
| cpp-tiered-jit | Throughput (responses/s) | 17108.9677 [17015.0715, 18019.7158] | 17768.4288 [17632.8929, 17857.0313] | 0.9658 [0.9611, 0.9708] |
| cpp-tiered-jit | p95 (ms) | 1.4052 [1.3519, 1.4135] | 1.5622 [1.5547, 1.5753] | 0.8981 [0.8904, 0.9020] |
| cpp-tiered-jit | CPU/response (ms) | 0.0965 [0.0960, 0.0970] | 0.0650 [0.0640, 0.0650] | 1.4846 [1.4769, 1.4923] |
| cpp-tiered-jit | End RSS (MiB) | 89.633 [88.672, 90.500] | 93.898 [93.328, 94.281] | 0.9590 [0.9464, 0.9607] |
| cpp-trace-jit | Health ready (ms) | 51.1304 [48.8839, 52.1030] | 60.4055 [59.4114, 65.3035] | 0.8436 [0.8131, 0.8547] |
| cpp-trace-jit | All paths ready (ms) | 51.8858 [50.2153, 52.8961] | 62.3235 [61.3770, 67.2493] | 0.8292 [0.8018, 0.8402] |
| cpp-trace-jit | Throughput (responses/s) | 16463.2373 [16352.9791, 17363.3720] | 17789.1550 [17717.7971, 17831.5617] | 0.9256 [0.9239, 0.9277] |
| cpp-trace-jit | p95 (ms) | 1.4950 [1.4527, 1.5002] | 1.5647 [1.5566, 1.5765] | 0.9541 [0.9525, 0.9565] |
| cpp-trace-jit | CPU/response (ms) | 0.0850 [0.0840, 0.0850] | 0.0650 [0.0640, 0.0650] | 1.3077 [1.2923, 1.3101] |
| cpp-trace-jit | End RSS (MiB) | 45.195 [44.859, 45.344] | 93.875 [92.156, 94.422] | 0.4817 [0.4790, 0.4847] |
| cpp-whole-program-aot | Health ready (ms) | 51.3584 [48.5983, 52.2744] | 60.4107 [59.0916, 65.0086] | 0.8536 [0.8392, 0.8650] |
| cpp-whole-program-aot | All paths ready (ms) | 52.2138 [50.4877, 53.2555] | 62.3530 [60.9602, 67.2110] | 0.8392 [0.8261, 0.8511] |
| cpp-whole-program-aot | Throughput (responses/s) | 17468.6467 [17274.4452, 17870.7494] | 17769.0652 [17736.2264, 17902.9472] | 0.9817 [0.9773, 0.9874] |
| cpp-whole-program-aot | p95 (ms) | 1.3699 [1.3359, 1.3836] | 1.5659 [1.5579, 1.5776] | 0.8740 [0.8701, 0.8762] |
| cpp-whole-program-aot | CPU/response (ms) | 0.0900 [0.0890, 0.0920] | 0.0650 [0.0640, 0.0650] | 1.3846 [1.3846, 1.4062] |
| cpp-whole-program-aot | End RSS (MiB) | 80.789 [80.219, 81.141] | 93.930 [93.312, 94.141] | 0.8599 [0.8588, 0.8619] |

### category-edit

| Strategy | Metric | VJ median [range] | Node median [range] | Paired ratio [95% interval] |
| --- | --- | --- | --- | --- |
| cpp-native-baseline | Health ready (ms) | 51.3367 [49.1134, 52.3820] | 61.2654 [58.4400, 64.6346] | 0.8434 [0.8190, 0.8612] |
| cpp-native-baseline | All paths ready (ms) | 107.9765 [105.4602, 111.8142] | 135.5230 [132.8100, 139.5932] | 0.7989 [0.7823, 0.8063] |
| cpp-native-baseline | Throughput (responses/s) | 3844.5213 [3673.6464, 3885.2188] | 3297.9310 [3246.7361, 3322.5181] | 1.1632 [1.1424, 1.1836] |
| cpp-native-baseline | p95 (ms) | 4.7698 [4.6856, 5.1780] | 8.4803 [8.3625, 8.6344] | 0.5636 [0.5564, 0.5842] |
| cpp-native-baseline | CPU/response (ms) | 0.3290 [0.3270, 0.3470] | 0.2810 [0.2790, 0.2850] | 1.1750 [1.1661, 1.1864] |
| cpp-native-baseline | End RSS (MiB) | 85.258 [84.469, 86.391] | 94.781 [94.438, 95.219] | 0.9007 [0.8920, 0.9076] |
| cpp-typed-slot-interpreter | Health ready (ms) | 52.0040 [46.7620, 57.4514] | 60.8099 [58.0258, 61.5452] | 0.8558 [0.8136, 0.8786] |
| cpp-typed-slot-interpreter | All paths ready (ms) | 107.2309 [102.1631, 113.7619] | 134.8957 [132.0761, 136.2250] | 0.7957 [0.7800, 0.8060] |
| cpp-typed-slot-interpreter | Throughput (responses/s) | 3756.0426 [3687.9212, 3802.2126] | 3311.9337 [3252.1541, 3335.8816] | 1.1364 [1.1296, 1.1464] |
| cpp-typed-slot-interpreter | p95 (ms) | 4.8398 [4.7833, 4.8920] | 8.4579 [8.3379, 8.5326] | 0.5740 [0.5700, 0.5762] |
| cpp-typed-slot-interpreter | CPU/response (ms) | 0.3375 [0.3350, 0.3410] | 0.2795 [0.2770, 0.2840] | 1.2065 [1.2014, 1.2143] |
| cpp-typed-slot-interpreter | End RSS (MiB) | 45.086 [45.031, 45.281] | 94.773 [94.516, 95.031] | 0.4754 [0.4746, 0.4767] |
| cpp-tiered-jit | Health ready (ms) | 51.1104 [49.4580, 52.3986] | 61.0340 [59.8472, 61.8265] | 0.8368 [0.8298, 0.8598] |
| cpp-tiered-jit | All paths ready (ms) | 107.4797 [106.4722, 108.3179] | 135.2142 [133.5197, 136.2006] | 0.7952 [0.7875, 0.8007] |
| cpp-tiered-jit | Throughput (responses/s) | 3821.2547 [3689.6682, 3858.6367] | 3284.0279 [3197.2492, 3348.5028] | 1.1671 [1.1386, 1.1811] |
| cpp-tiered-jit | p95 (ms) | 4.7663 [4.6945, 4.8805] | 8.5400 [8.3912, 8.6334] | 0.5592 [0.5513, 0.5677] |
| cpp-tiered-jit | CPU/response (ms) | 0.3590 [0.3570, 0.3660] | 0.2810 [0.2770, 0.2840] | 1.2758 [1.2615, 1.2903] |
| cpp-tiered-jit | End RSS (MiB) | 106.703 [104.672, 107.250] | 94.750 [94.078, 95.484] | 1.1279 [1.1169, 1.1323] |
| cpp-trace-jit | Health ready (ms) | 52.4185 [49.2462, 53.2483] | 61.8025 [60.1275, 64.3384] | 0.8486 [0.8233, 0.8624] |
| cpp-trace-jit | All paths ready (ms) | 107.2582 [105.5831, 109.2626] | 135.5346 [133.7100, 145.5623] | 0.7913 [0.7712, 0.8015] |
| cpp-trace-jit | Throughput (responses/s) | 3695.3148 [3592.3374, 3748.7247] | 3251.3722 [3209.2105, 3280.6825] | 1.1390 [1.1215, 1.1474] |
| cpp-trace-jit | p95 (ms) | 4.8933 [4.8125, 4.9600] | 8.6147 [8.4830, 8.7128] | 0.5667 [0.5607, 0.5721] |
| cpp-trace-jit | CPU/response (ms) | 0.3430 [0.3390, 0.3450] | 0.2845 [0.2810, 0.2870] | 1.2070 [1.1916, 1.2120] |
| cpp-trace-jit | End RSS (MiB) | 45.359 [45.188, 45.531] | 94.805 [93.922, 95.172] | 0.4783 [0.4771, 0.4803] |
| cpp-whole-program-aot | Health ready (ms) | 52.2665 [50.1489, 54.7738] | 59.8126 [58.8182, 67.1444] | 0.8587 [0.8433, 0.8846] |
| cpp-whole-program-aot | All paths ready (ms) | 109.5625 [107.2192, 114.5506] | 134.8041 [132.5855, 142.0554] | 0.8089 [0.8044, 0.8203] |
| cpp-whole-program-aot | Throughput (responses/s) | 3797.7984 [3606.5758, 3865.8865] | 3285.1110 [3194.1998, 3306.8686] | 1.1610 [1.1403, 1.1772] |
| cpp-whole-program-aot | p95 (ms) | 4.8230 [4.6371, 5.1085] | 8.5648 [8.3840, 8.6312] | 0.5606 [0.5522, 0.5797] |
| cpp-whole-program-aot | CPU/response (ms) | 0.3275 [0.3210, 0.3350] | 0.2815 [0.2760, 0.2860] | 1.1649 [1.1536, 1.1721] |
| cpp-whole-program-aot | End RSS (MiB) | 86.125 [85.812, 86.766] | 94.742 [94.438, 95.219] | 0.9077 [0.9059, 0.9127] |

## Current startup diagnosis and next decision

One additional instrumented current-native run qualifies 10,000 responses,
counted separately from comparative responses. Independently byte-counted
stdout/stderr capture records 53 module setups, 159 semantic passes and 53
parses of 222,339 bytes. Profiling and synchronous capture add overhead: these
intervals explain owners, not a new startup score.

| Owner | Diagnostic interval (ms) | Interpretation |
| --- | ---: | --- |
| Semantic analysis | 18.997 | Includes source-graph preparation |
| Source-interface preparation | 18.461 | Nested in semantic analysis |
| Graph discovery/load | 8.665 | Includes 5.545 load, 2.556 edge scan and 2.217 resolution observations |
| Graph checking/publication | 9.775 | Composite interval, not exclusive interface publication |
| Actual module publication, sum | 0.070 | Nested module records; not supported as the dominant startup cause |
| Declaration/type/validation pass sums | 1.523 / 2.387 / 4.252 | Nested in module analysis; not additive with graph intervals |
| Builtin registration, sum | 0.273 | Not supported as the main startup remedy |
| Checked CFG construction | 6.068 | Separate construction owner |
| Typed program setup | 3.801 | Includes 0.111 eligibility scan; eligibility alone is not the main setup cost |

The historical approximately 75 ms generic-IR pipeline is absent from the
ordinary C++ execution entry. No current 3x startup-gap claim follows from that
old generation. Current successful launch observations do not explain the
historical 213/251 ms tails, and differing external/compiler clock origins must
not be subtracted to invent an exclusive loader cost.

Keep complete static checking before effects. [V8 lazy parsing](https://v8.dev/blog/preparser)
checks skipped syntax and postpones full compilation; directly substituting that
policy would violate VJ's selected checking boundary. Deferred executable
materialization is a possible separate design, but its ownership, unsupported-
feature admission and first-use cost must be established before selection.
[Go's checker ownership](https://go.dev/src/cmd/compile/internal/types2/check.go)
is a canonical package/declaration reference; current publication/builtin costs
reject treating wholesale publication replacement as the measured primary remedy.

Next work must capture an actual slow launch and correlate spawn/exec/frontend
intervals, inspect remaining checking/CFG/admission costs before choosing a
startup rewrite, and profile the new request path to allocate the remaining
Node CPU gap. Routing improvement does not establish that the rest of the gap
has the same cause. The goal remains active. No commit or push was made.
