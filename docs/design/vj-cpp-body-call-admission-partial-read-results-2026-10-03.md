# C++ body admission: partial five-policy read results

Date: 2026-10-03. Status: historical read-acquisition checkpoint, superseded by [completed read/write qualification](vj-cpp-body-call-admission-five-policy-results-2026-10-03.md). These results qualify completed policies only, not the full sweep or the overall goal. No old/new gain is claimed from the correctness refactoring. Rust/Cargo and workload identities are unchanged.

Each completed policy has ten alternating ordinary VJ/Node pairs at concurrency 16, 120,000 valid responses per child, and the same 19-path populated-response-contract-v2 workload. Status, bodies, headers, equivalence and graceful lifecycle pass. Fresh source processes do not reuse VJ source artifacts; OS caches are not purged. End RSS is not peak memory; closed-loop concurrency 16 is not maximum capacity.

## cpp-native-baseline

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.481500 (39.109875–46.109375) | 60.540770 (58.835709–117.304709) | 0.678152 [0.646672, 0.741334] |
| All sampled routes ready, ms | 50.336167 (44.571792–57.956833) | 68.614271 (66.721125–125.659542) | 0.677815 [0.652895, 0.739164] |
| Throughput, responses/s | 20506.477959 (19302.544251–21706.321252) | 16624.400910 (16422.797157–16777.482228) | 1.231744 [1.215424, 1.242280] |
| p95, ms | 1.552354 (1.520292–1.575083) | 1.696105 (1.680583–1.718583) | 0.914408 [0.906220, 0.922118] |
| CPU per valid response, ms | 0.065542 (0.061917–0.067833) | 0.061958 (0.061417–0.062667) | 1.060689 [1.050788, 1.071483] |
| End RSS, bytes | 85073920.000000 (84312064.000000–85852160.000000) | 114581504.000000 (114163712.000000–114933760.000000) | 0.742547 [0.737304, 0.747638] |

Every individual paired metric and paired-median/interval gate passes the initial two-times threshold. Independent medians are not divided to calculate paired ratios. All observations, including startup outliers, are retained.

## cpp-typed-slot-interpreter

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 41.271292 (39.183500–45.714708) | 60.862959 (58.895667–68.126625) | 0.681245 [0.645034, 0.734785] |
| All sampled routes ready, ms | 46.932271 (43.858000–50.901125) | 68.906062 (66.648750–76.409959) | 0.684356 [0.643412, 0.721751] |
| Throughput, responses/s | 18751.339737 (17569.942601–18836.005741) | 16671.351524 (16559.466259–16800.845335) | 1.125048 [1.112697, 1.131613] |
| p95, ms | 1.709563 (1.697000–1.721875) | 1.689854 (1.674083–1.705084) | 1.009921 [1.003176, 1.020923] |
| CPU per valid response, ms | 0.069000 (0.068583–0.070667) | 0.061708 (0.061250–0.062167) | 1.117409 [1.113293, 1.130612] |
| End RSS, bytes | 45621248.000000 (45236224.000000–45858816.000000) | 114745344.000000 (114360320.000000–126189568.000000) | 0.397871 [0.362477, 0.398827] |

Every individual paired metric and paired-median/interval gate passes the initial two-times threshold. Independent medians are not divided to calculate paired ratios. All observations, including startup outliers, are retained.

## cpp-tiered-jit

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 45.181646 (39.334084–45.932709) | 60.863563 (58.841959–65.637125) | 0.742313 [0.699537, 0.759077] |
| All sampled routes ready, ms | 50.940625 (44.468417–51.560500) | 68.781375 (66.144459–73.854500) | 0.737995 [0.710380, 0.753394] |
| Throughput, responses/s | 20469.387161 (20383.558698–20560.536918) | 16686.351453 (16414.596412–16732.221827) | 1.226381 [1.223147, 1.230733] |
| p95, ms | 1.549270 (1.544750–1.557833) | 1.690583 (1.684542–1.694625) | 0.917098 [0.914527, 0.918498] |
| CPU per valid response, ms | 0.067667 (0.067333–0.067833) | 0.061708 (0.061583–0.062083) | 1.095816 [1.093369, 1.097364] |
| End RSS, bytes | 96665600.000000 (96174080.000000–97976320.000000) | 114589696.000000 (114245632.000000–126189568.000000) | 0.844011 [0.840006, 0.848270] |

Every individual paired metric and paired-median/interval gate passes the initial two-times threshold. Independent medians are not divided to calculate paired ratios. All observations, including startup outliers, are retained.

## cpp-trace-jit

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 45.857979 (41.912750–70.621666) | 62.757271 (58.687375–91.982625) | 0.735340 [0.693436, 0.989153] |
| All sampled routes ready, ms | 50.781791 (48.476417–75.565250) | 70.834229 (66.948958–98.629208) | 0.724407 [0.700772, 0.951332] |
| Throughput, responses/s | 18330.888158 (18079.637187–18887.235191) | 16670.880071 (15653.493316–16757.011980) | 1.100005 [1.096181, 1.118578] |
| p95, ms | 1.744271 (1.705083–1.806709) | 1.690770 (1.681208–1.803541) | 1.030993 [1.018116, 1.034037] |
| CPU per valid response, ms | 0.070333 (0.068250–0.071333) | 0.061792 (0.061333–0.065667) | 1.139095 [1.118330, 1.142663] |
| End RSS, bytes | 45735936.000000 (19021824.000000–45891584.000000) | 114475008.000000 (114147328.000000–126107648.000000) | 0.399428 [0.381269, 0.400029] |

Every individual paired metric and paired-median/interval gate passes the initial two-times threshold. Independent medians are not divided to calculate paired ratios. All observations, including startup outliers, are retained.

## cpp-whole-program-aot

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 46.242063 (39.264833–76.567916) | 67.082000 (60.864459–105.977709) | 0.711097 [0.500276, 0.774826] |
| All sampled routes ready, ms | 52.520021 (45.232083–82.159458) | 75.091229 (69.126292–113.680250) | 0.713904 [0.519964, 0.770029] |
| Throughput, responses/s | 20951.293921 (20580.263828–21746.668724) | 16715.115988 (16582.146469–16935.885102) | 1.256386 [1.244710, 1.262493] |
| p95, ms | 1.519167 (1.500667–1.526250) | 1.686500 (1.639042–1.699875) | 0.900942 [0.895676, 0.903509] |
| CPU per valid response, ms | 0.064000 (0.061750–0.064583) | 0.061542 (0.060917–0.062000) | 1.036761 [1.033050, 1.041949] |
| End RSS, bytes | 86360064.000000 (85245952.000000–86884352.000000) | 114671616.000000 (110084096.000000–115752960.000000) | 0.753680 [0.746583, 0.755802] |

All individual and paired-median/interval read gates pass. These scores compare the current product with Node; they do not isolate an old/new refactoring gain.

## Remaining acquisition

All five read policies complete, validating 12,000,000 responses. All five persisted-mutation acquisitions remain pending. Intervals use 10,000 seeded paired-median bootstrap draws. Full AOT, valid-artifact hot startup, broader semantics/workloads/platforms and peak memory remain open.

[Raw reports and identities](../plan/evidence/cpp-body-call-admission-owner-2026-10-03/README.md).
