# C++ Shared Body Admission: Five-Policy Results

Date: 2026-10-03. Status: all five independently flagged C++ products qualify the disclosed cold-source read and persisted-mutation metric gates. The overall goal remains active. Rust/Cargo and workload identities are unchanged. These current-versus-Node comparisons do not establish a causal performance gain from the body-admission correctness refactoring.

## Contract and qualification

Ordinary `vj run vjblog/api.vj`, Node v24.14.1 and Express 5.2.1 use fixed equivalent inputs, business behavior, output/header checks and graceful shutdown. Each policy has ten alternating pairs per workload at closed-loop concurrency 16: 120,000 measured responses per child across 19 public-read paths (populated-response-contract-v2), and 10,000 per child for persisted authenticated category edits (authenticated-category-edit-v1). The persistence oracle validates the resulting stored state. All 13,000,000 measured bodies/headers, 200 normal child exits, 600 individual paired metric gates and 60 paired-median/95% interval gates pass.

Source artifact reuse is disabled; OS caches are not purged. First valid response and all sampled routes ready are externally observed startup endpoints. CPU is the reported process CPU divided by validated responses; it is not an exclusive timed-request CPU attribution. End RSS is not peak memory. Ten pairs and concurrency 16 do not prove maximum capacity or multi-hour stability. Bootstrap intervals use 10,000 paired-median draws, seed 20261002; ratios are not quotients of independent medians. Outliers are retained.

Final assertion-active Debug typed tests pass 58/58; the assertion-active frontend, five ReleaseFast builds, fifteen route smoke checks and 155 ordinary-source gates pass. All 7,389 frozen source identities and retained product/resource hashes match after measurement. Review approved the private validation/publication transaction and preserved Task completion identity.

## Public read

| Policy | First valid VJ/Node | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 0.678152 | 0.677815 | 1.231744 | 0.914408 | 1.060689 | 0.742547 |
| cpp-typed-slot-interpreter | 0.681245 | 0.684356 | 1.125048 | 1.009921 | 1.117409 | 0.397871 |
| cpp-tiered-jit | 0.742313 | 0.737995 | 1.226381 | 0.917098 | 1.095816 | 0.844011 |
| cpp-trace-jit | 0.735340 | 0.724407 | 1.100005 | 1.030993 | 1.139095 | 0.399428 |
| cpp-whole-program-aot | 0.711097 | 0.713904 | 1.256386 | 0.900942 | 1.036761 | 0.753680 |

### cpp-native-baseline

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.481500 (39.109875–46.109375) | 60.540770 (58.835709–117.304709) | 0.678152 [0.646672, 0.741334] |
| All sampled paths ready, ms | 50.336167 (44.571792–57.956833) | 68.614271 (66.721125–125.659542) | 0.677815 [0.652895, 0.739164] |
| Throughput, valid responses/s | 20506.477959 (19302.544251–21706.321252) | 16624.400910 (16422.797157–16777.482228) | 1.231744 [1.215424, 1.242280] |
| p95, ms | 1.552354 (1.520292–1.575083) | 1.696105 (1.680583–1.718583) | 0.914408 [0.906220, 0.922118] |
| Process CPU per valid response, ms | 0.065542 (0.061917–0.067833) | 0.061958 (0.061417–0.062667) | 1.060689 [1.050788, 1.071483] |
| End RSS, bytes | 85073920.000000 (84312064.000000–85852160.000000) | 114581504.000000 (114163712.000000–114933760.000000) | 0.742547 [0.737304, 0.747638] |

### cpp-typed-slot-interpreter

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 41.271292 (39.183500–45.714708) | 60.862959 (58.895667–68.126625) | 0.681245 [0.645034, 0.734785] |
| All sampled paths ready, ms | 46.932271 (43.858000–50.901125) | 68.906062 (66.648750–76.409959) | 0.684356 [0.643412, 0.721751] |
| Throughput, valid responses/s | 18751.339737 (17569.942601–18836.005741) | 16671.351524 (16559.466259–16800.845335) | 1.125048 [1.112697, 1.131613] |
| p95, ms | 1.709563 (1.697000–1.721875) | 1.689854 (1.674083–1.705084) | 1.009921 [1.003176, 1.020923] |
| Process CPU per valid response, ms | 0.069000 (0.068583–0.070667) | 0.061708 (0.061250–0.062167) | 1.117409 [1.113293, 1.130612] |
| End RSS, bytes | 45621248.000000 (45236224.000000–45858816.000000) | 114745344.000000 (114360320.000000–126189568.000000) | 0.397871 [0.362477, 0.398827] |

### cpp-tiered-jit

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 45.181646 (39.334084–45.932709) | 60.863563 (58.841959–65.637125) | 0.742313 [0.699537, 0.759077] |
| All sampled paths ready, ms | 50.940625 (44.468417–51.560500) | 68.781375 (66.144459–73.854500) | 0.737995 [0.710380, 0.753394] |
| Throughput, valid responses/s | 20469.387161 (20383.558698–20560.536918) | 16686.351453 (16414.596412–16732.221827) | 1.226381 [1.223147, 1.230733] |
| p95, ms | 1.549270 (1.544750–1.557833) | 1.690583 (1.684542–1.694625) | 0.917098 [0.914527, 0.918498] |
| Process CPU per valid response, ms | 0.067667 (0.067333–0.067833) | 0.061708 (0.061583–0.062083) | 1.095816 [1.093369, 1.097364] |
| End RSS, bytes | 96665600.000000 (96174080.000000–97976320.000000) | 114589696.000000 (114245632.000000–126189568.000000) | 0.844011 [0.840006, 0.848270] |

### cpp-trace-jit

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 45.857979 (41.912750–70.621666) | 62.757271 (58.687375–91.982625) | 0.735340 [0.693436, 0.989153] |
| All sampled paths ready, ms | 50.781791 (48.476417–75.565250) | 70.834229 (66.948958–98.629208) | 0.724407 [0.700772, 0.951332] |
| Throughput, valid responses/s | 18330.888158 (18079.637187–18887.235191) | 16670.880071 (15653.493316–16757.011980) | 1.100005 [1.096181, 1.118578] |
| p95, ms | 1.744271 (1.705083–1.806709) | 1.690770 (1.681208–1.803541) | 1.030993 [1.018116, 1.034037] |
| Process CPU per valid response, ms | 0.070333 (0.068250–0.071333) | 0.061792 (0.061333–0.065667) | 1.139095 [1.118330, 1.142663] |
| End RSS, bytes | 45735936.000000 (19021824.000000–45891584.000000) | 114475008.000000 (114147328.000000–126107648.000000) | 0.399428 [0.381269, 0.400029] |

### cpp-whole-program-aot

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 46.242063 (39.264833–76.567916) | 67.082000 (60.864459–105.977709) | 0.711097 [0.500276, 0.774826] |
| All sampled paths ready, ms | 52.520021 (45.232083–82.159458) | 75.091229 (69.126292–113.680250) | 0.713904 [0.519964, 0.770029] |
| Throughput, valid responses/s | 20951.293921 (20580.263828–21746.668724) | 16715.115988 (16582.146469–16935.885102) | 1.256386 [1.244710, 1.262493] |
| p95, ms | 1.519167 (1.500667–1.526250) | 1.686500 (1.639042–1.699875) | 0.900942 [0.895676, 0.903509] |
| Process CPU per valid response, ms | 0.064000 (0.061750–0.064583) | 0.061542 (0.060917–0.062000) | 1.036761 [1.033050, 1.041949] |
| End RSS, bytes | 86360064.000000 (85245952.000000–86884352.000000) | 114671616.000000 (110084096.000000–115752960.000000) | 0.753680 [0.746583, 0.755802] |

## Persisted mutation

| Policy | First valid VJ/Node | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 0.711807 | 0.734925 | 1.195714 | 0.571119 | 1.137865 | 0.879463 |
| cpp-typed-slot-interpreter | 0.731335 | 0.740585 | 1.189719 | 0.543259 | 1.160697 | 0.455098 |
| cpp-tiered-jit | 0.731740 | 0.746976 | 1.210407 | 0.528864 | 1.241357 | 1.094782 |
| cpp-trace-jit | 0.726305 | 0.736811 | 1.175575 | 0.545067 | 1.177852 | 0.457691 |
| cpp-whole-program-aot | 0.649807 | 0.715212 | 1.208019 | 0.535251 | 1.103173 | 0.890394 |

### cpp-native-baseline

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.406250 (39.530625–45.725417) | 61.399167 (59.377292–91.682541) | 0.711807 [0.665753, 0.737937] |
| All sampled paths ready, ms | 100.137313 (95.640667–102.916709) | 135.490292 (133.484625–166.838000) | 0.734925 [0.716492, 0.744014] |
| Throughput, valid responses/s | 3876.500420 (3721.811120–4008.490785) | 3242.100552 (3165.423614–3291.574635) | 1.195714 [1.173830, 1.218610] |
| p95, ms | 4.845437 (4.535250–5.071417) | 8.528875 (8.433625–8.757333) | 0.571119 [0.547937, 0.576740] |
| Process CPU per valid response, ms | 0.323000 (0.319000–0.333000) | 0.284500 (0.279000–0.290000) | 1.137865 [1.128758, 1.154122] |
| End RSS, bytes | 87384064.000000 (86704128.000000–88539136.000000) | 99360768.000000 (99090432.000000–100302848.000000) | 0.879463 [0.874803, 0.884216] |

### cpp-typed-slot-interpreter

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.388729 (38.987042–46.005625) | 61.129145 (59.752167–64.011500) | 0.731335 [0.641165, 0.750293] |
| All sampled paths ready, ms | 99.465209 (93.534958–101.505875) | 135.221542 (133.441750–138.170041) | 0.740585 [0.696804, 0.745930] |
| Throughput, valid responses/s | 3980.997047 (3761.047431–4043.983103) | 3337.923548 (2981.389903–3375.215872) | 1.189719 [1.173312, 1.204892] |
| p95, ms | 4.556271 (4.480250–4.872041) | 8.409646 (8.340625–9.290542) | 0.543259 [0.535679, 0.550747] |
| Process CPU per valid response, ms | 0.321000 (0.317000–0.338000) | 0.277000 (0.273000–0.307000) | 1.160697 [1.144404, 1.178527] |
| End RSS, bytes | 45293568.000000 (45170688.000000–45465600.000000) | 99500032.000000 (99090432.000000–99926016.000000) | 0.455098 [0.454426, 0.455853] |

### cpp-tiered-jit

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.628563 (43.225334–48.918125) | 61.183375 (60.121333–66.527292) | 0.731740 [0.718319, 0.742559] |
| All sampled paths ready, ms | 100.734292 (98.437084–107.137667) | 135.219750 (134.411375–141.268125) | 0.746976 [0.731681, 0.752771] |
| Throughput, valid responses/s | 4051.474642 (3967.193624–4116.650505) | 3344.844138 (3216.234005–3379.032067) | 1.210407 [1.199016, 1.222347] |
| p95, ms | 4.465750 (4.373375–4.560584) | 8.382103 (8.310458–8.539042) | 0.528864 [0.526352, 0.539954] |
| Process CPU per valid response, ms | 0.342500 (0.338000–0.348000) | 0.276000 (0.274000–0.278000) | 1.241357 [1.231922, 1.251374] |
| End RSS, bytes | 108863488.000000 (106971136.000000–109805568.000000) | 99385344.000000 (99172352.000000–99893248.000000) | 1.094782 [1.085187, 1.099044] |

### cpp-trace-jit

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.706500 (43.611458–54.406292) | 61.404270 (59.073708–66.953583) | 0.726305 [0.695199, 0.751946] |
| All sampled paths ready, ms | 99.758479 (98.142458–112.268875) | 135.954521 (133.302167–141.407708) | 0.736811 [0.721042, 0.744181] |
| Throughput, valid responses/s | 3918.584473 (3734.774782–4040.891124) | 3324.290608 (3278.247216–3363.884129) | 1.175575 [1.149379, 1.201676] |
| p95, ms | 4.625167 (4.512166–4.790833) | 8.452458 (8.397084–8.516833) | 0.545067 [0.536829, 0.560550] |
| Process CPU per valid response, ms | 0.326000 (0.322000–0.330000) | 0.277000 (0.274000–0.280000) | 1.177852 [1.168500, 1.187050] |
| End RSS, bytes | 45490176.000000 (45301760.000000–45596672.000000) | 99491840.000000 (98697216.000000–99991552.000000) | 0.457691 [0.455719, 0.459160] |

### cpp-whole-program-aot

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 41.281833 (40.137708–50.060959) | 65.348562 (61.164125–76.254334) | 0.649807 [0.594033, 0.675675] |
| All sampled paths ready, ms | 99.345292 (98.376125–110.552959) | 139.580834 (135.514333–153.560542) | 0.715212 [0.692328, 0.732074] |
| Throughput, valid responses/s | 3997.482127 (3489.071732–4117.542948) | 3304.896638 (2763.818829–3330.435300) | 1.208019 [1.180447, 1.250540] |
| p95, ms | 4.537437 (4.348709–5.495625) | 8.483875 (8.342834–9.561292) | 0.535251 [0.517782, 0.568860] |
| Process CPU per valid response, ms | 0.311500 (0.302000–0.324000) | 0.279000 (0.277000–0.306000) | 1.103173 [1.095559, 1.132616] |
| End RSS, bytes | 88465408.000000 (86540288.000000–89587712.000000) | 99442688.000000 (99155968.000000–100040704.000000) | 0.890394 [0.886090, 0.896637] |

## Remaining architecture work

The historical 44 ms semantic / 75 ms generic-IR diagnosis is not this product: checked source directly produces CFG. Complete static checking remains required before effects. Startup priorities remain canonical checked-function ownership and demand-owned executable materialization, with first-request debt measured rather than hidden. V8 [preparsing](https://v8.dev/blog/preparser) separates upfront source preparation from executable compilation; its JavaScript checking rules cannot replace VJ complete static checking. Go [compiler stages](https://go.dev/src/cmd/compile/README) support authoritative checked facts and purpose-specific lowering, not indiscriminate elimination of every IR.

For runtime, direct/async calls still cross target validation, slot-to-ABI conversion, roots, activation creation and return decoding. The selected next investigation quantifies this whole common boundary before implementing immutable checked call plans and scheduler-owned call actions. Shared eager/lazy admission now establishes a necessary correctness prerequisite; it does not itself remove runtime cost. V8 [Sparkplug](https://v8.dev/blog/sparkplug) illustrates reuse of processed bytecode and compatible frames; copying a backend without aligning the call/frame contract is insufficient.

Full application AOT remains incomplete despite the policy name: eligible synchronous subsets are submitted at runtime, with demand compilation of hot async continuations. Compatible valid-artifact hot startup, broader language/application parity, other workloads/platforms, peak memory and sustained scaling remain unqualified. CPU/response is still above Node for every sampled policy. C++ has effective results, so the all-C++-failed condition for Rust fallback is false.

## Evidence and reproduction

[Archived commands, scripts, raw reports, identities, tests and review](../plan/evidence/cpp-body-call-admission-owner-2026-10-03/README.md). [Body admission design](vj-cpp-body-call-admission-owner-2026-10-03.md). [Existing startup materialization design](vj-cpp-checked-function-materialization-2026-10-03.md). Retained executables and installed providers remain local at `zig-out/performance/cpp-body-call-admission-owner-2026-10-03/`; retained scripts reject overwritten output and changed frozen inputs. Reacquisition requires a fresh stage with newly pinned matching identities.
