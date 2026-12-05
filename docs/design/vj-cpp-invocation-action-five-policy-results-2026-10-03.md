# C++ Shared Invocation Owner: Five-Policy Results

Date: 2026-10-03. Status: fixed public-read and persisted category-edit comparisons completed. The overall goal remains active. No Rust/Cargo changes. These current-versus-Node results do not establish a causal gain from the invocation ownership refactoring.

## Contract and evidence limits

The ordinary source path is `vj run vjblog/api.vj`. Each of five independently flagged ReleaseFast products has ten alternating VJ/Node pairs per workload at concurrency 16. Public read uses 19 routes and 120,000 measured requests per child; authenticated persisted category edits use 10,000. Body, header, persistence and graceful-lifecycle checks qualify 13,000,000 responses and 200 normal child exits. Raw reports record Node v24.14.1. The comparator imports Express; its package manifest was observed as 5.2.1 after acquisition. The manifest and hash are retained, but dependency contents were not frozen beforehand, so unchanged Express contents during measurement are not independently established.

Complete application differential parity is not established. Raw acquisition metadata explicitly describes the sampled-route results as diagnostic only. The numeric gates below apply to these fixed workload contracts; they do not qualify the whole application or language. Full application AOT, valid-artifact hot startup, default-product coverage and broader application/platform acceptance remain incomplete.

Source artifact reuse is disabled; OS caches are not purged. Cold source startup includes compilation, complete static checking and first sampled-route demand. CPU is reported process CPU per validated response, not exclusive request CPU. End RSS is not peak memory. Ten pairs at one closed-loop concurrency do not establish maximum capacity or long-term stability. Policy names are not executed native coverage: asynchronous trace-policy work uses the common checked owner, and the AOT flag does not establish complete application object entries.

Paired-median bootstrap intervals use 10,000 draws and seed 20261002. All 60 intervals are independently reproduced. Outliers remain. Ratios are medians of paired ratios, not ratios of independent medians. Policies use separate Node cohorts; cross-policy ranking and predecessor/current causal gains are not established.

Verification: 7,389 source identities, 109 resource identities and 15 retained binary hashes match. Individual metric gates: 598/600; paired-median and interval gates: 60/60. Failures, if any, are retained in final-verification.json.

Correctness: assertion-active native/tiered/trace/AOT Debug each 60/60, typed-slot 58/58; five ReleaseFast builds, fifteen route checks, frontend and 155 ordinary-source gates passed. Successful nested relocation is tested at depths 64, 65 and 129. Allocation failure is not injected.

Environment: Apple M4, ten logical CPUs, 24 GiB, macOS 27.0.1 build 26A434, ARM64. Dynamic load and frequency were not characterized. See retained environment.json and raw reports.

## Individual failures

- cpp-tiered-jit, category-edit, round 4, throughput: VJ/Node 0.438454. Retained; not explained or discarded.
- cpp-tiered-jit, category-edit, round 4, p95Ms: VJ/Node 5.317944. Retained; not explained or discarded.

The failed tiered VJ round records 1,366 responses/s and p95 46.47 ms, while its other nine rounds record 3,437–3,817 responses/s and p95 4.73–7.09 ms. CPU per response remains 0.363 ms, within the ten-round 0.352–0.382 ms range. Stalls warrant attribution, but their cause is not established; no samples are discarded or substituted. These failures prevent an all-round stability claim. Central/interval passes do not cancel individual failures.

## Public read

| Policy | First valid VJ/Node | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 0.665597 | 0.673789 | 1.257012 | 0.899512 | 1.041306 | 0.736646 |
| cpp-typed-slot-interpreter | 0.676424 | 0.669339 | 1.156699 | 0.985741 | 1.090363 | 0.396425 |
| cpp-tiered-jit | 0.678406 | 0.676126 | 1.249276 | 0.901288 | 1.079707 | 0.839987 |
| cpp-trace-jit | 0.678822 | 0.670781 | 1.130422 | 1.004768 | 1.110367 | 0.397128 |
| cpp-whole-program-aot | 0.673085 | 0.680467 | 1.276896 | 0.883940 | 1.022404 | 0.755925 |

### cpp-native-baseline

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] | Gate |
|---|---|---|---|---|
| First valid response, ms | 41.336542 (39.267917–46.234166) | 61.416270 (60.525375–66.819000) | 0.665597 [0.628709, 0.686747] | pass |
| All sampled paths ready, ms | 46.903750 (45.375667–51.295041) | 69.681208 (68.004834–74.443000) | 0.673789 [0.636757, 0.691255] | pass |
| Throughput, valid responses/s | 20637.706056 (20184.695993–20724.841100) | 16397.831930 (15967.893622–16543.880057) | 1.257012 [1.245752, 1.268086] | pass |
| p95, ms | 1.539729 (1.533583–1.556750) | 1.711167 (1.679167–1.732875) | 0.899512 [0.892765, 0.907208] | pass |
| Process CPU per valid response, ms | 0.065250 (0.064833–0.065917) | 0.062667 (0.062083–0.063750) | 1.041306 [1.033625, 1.052058] | pass |
| End RSS, bytes | 84369408.000000 (83066880.000000–85688320.000000) | 114515968.000000 (114180096.000000–114786304.000000) | 0.736646 [0.732199, 0.742092] | pass |

### cpp-typed-slot-interpreter

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] | Gate |
|---|---|---|---|---|
| First valid response, ms | 41.393270 (40.205459–71.472792) | 61.895874 (60.252042–67.450042) | 0.676424 [0.645768, 0.691652] | pass |
| All sampled paths ready, ms | 46.385750 (45.037209–76.551458) | 70.041145 (68.268083–76.087792) | 0.669339 [0.647470, 0.692067] | pass |
| Throughput, valid responses/s | 19133.895429 (19058.695780–20247.771699) | 16537.940545 (16440.348431–16685.947917) | 1.156699 [1.152288, 1.164410] | pass |
| p95, ms | 1.676521 (1.630041–1.682833) | 1.703209 (1.670750–1.714875) | 0.985741 [0.980876, 0.988642] | pass |
| Process CPU per valid response, ms | 0.067833 (0.063917–0.068083) | 0.062208 (0.061667–0.062667) | 1.090363 [1.081595, 1.093772] | pass |
| End RSS, bytes | 45531136.000000 (45301760.000000–45662208.000000) | 114606080.000000 (114081792.000000–114950144.000000) | 0.396425 [0.396335, 0.398366] | pass |

### cpp-tiered-jit

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] | Gate |
|---|---|---|---|---|
| First valid response, ms | 41.401730 (39.658666–45.375334) | 61.025417 (59.771667–113.735792) | 0.678406 [0.643511, 0.692793] | pass |
| All sampled paths ready, ms | 46.800416 (45.034541–52.515792) | 69.202125 (67.776375–122.098333) | 0.676126 [0.647856, 0.688288] | pass |
| Throughput, valid responses/s | 20625.959445 (20254.656879–20786.044181) | 16521.459757 (16091.833951–16601.627676) | 1.249276 [1.245126, 1.261997] | pass |
| p95, ms | 1.535292 (1.527458–1.538250) | 1.702542 (1.668875–1.736167) | 0.901288 [0.896250, 0.904004] | pass |
| Process CPU per valid response, ms | 0.067250 (0.066917–0.067500) | 0.062250 (0.061417–0.063583) | 1.079707 [1.074818, 1.085791] | pass |
| End RSS, bytes | 96296960.000000 (95387648.000000–96763904.000000) | 114556928.000000 (114163712.000000–126124032.000000) | 0.839987 [0.836854, 0.842121] | pass |

### cpp-trace-jit

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] | Gate |
|---|---|---|---|---|
| First valid response, ms | 41.541730 (41.192167–51.531959) | 61.820604 (60.593541–66.905000) | 0.678822 [0.636626, 0.752965] | pass |
| All sampled paths ready, ms | 46.469938 (46.148750–59.297584) | 69.825146 (67.955250–75.553833) | 0.670781 [0.629445, 0.728633] | pass |
| Throughput, valid responses/s | 18685.616063 (18210.249853–18792.059713) | 16485.958143 (16285.526723–16555.302652) | 1.130422 [1.124837, 1.136991] | pass |
| p95, ms | 1.714854 (1.709084–1.726291) | 1.707334 (1.701000–1.717250) | 1.004768 [1.002604, 1.006520] | pass |
| Process CPU per valid response, ms | 0.069208 (0.068500–0.070417) | 0.062375 (0.062167–0.062917) | 1.110367 [1.105278, 1.116194] | pass |
| End RSS, bytes | 45408256.000000 (45203456.000000–45826048.000000) | 114466816.000000 (113885184.000000–116310016.000000) | 0.397128 [0.394933, 0.398855] | pass |

### cpp-whole-program-aot

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] | Gate |
|---|---|---|---|---|
| First valid response, ms | 41.749396 (40.777500–47.412167) | 61.553541 (60.069750–95.938417) | 0.673085 [0.595604, 0.699015] | pass |
| All sampled paths ready, ms | 47.827500 (46.812916–55.804083) | 69.788833 (68.259042–104.127834) | 0.680467 [0.604737, 0.708503] | pass |
| Throughput, valid responses/s | 21375.619769 (19678.365050–21480.145034) | 16698.484709 (16409.928117–16784.461730) | 1.276896 [1.238004, 1.283660] | pass |
| p95, ms | 1.491979 (1.486333–1.538541) | 1.690479 (1.684417–1.704958) | 0.883940 [0.880854, 0.893684] | pass |
| Process CPU per valid response, ms | 0.062833 (0.062583–0.065750) | 0.061583 (0.061333–0.062500) | 1.022404 [1.017591, 1.038179] | pass |
| End RSS, bytes | 86237184.000000 (85835776.000000–87293952.000000) | 114507776.000000 (109903872.000000–125960192.000000) | 0.755925 [0.749002, 0.761100] | pass |
## Persisted mutation

| Policy | First valid VJ/Node | All paths | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 0.669592 | 0.721295 | 1.205010 | 0.569754 | 1.117354 | 0.883983 |
| cpp-typed-slot-interpreter | 0.678971 | 0.718685 | 1.165287 | 0.568042 | 1.147966 | 0.453690 |
| cpp-tiered-jit | 0.677375 | 0.723776 | 1.193678 | 0.550113 | 1.198333 | 1.102135 |
| cpp-trace-jit | 0.669466 | 0.714200 | 1.156103 | 0.586157 | 1.172471 | 0.454598 |
| cpp-whole-program-aot | 0.670227 | 0.729746 | 1.197294 | 0.556746 | 1.099655 | 0.888734 |

### cpp-native-baseline

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] | Gate |
|---|---|---|---|---|
| First valid response, ms | 41.033729 (39.785125–43.799125) | 61.218438 (58.395958–66.720292) | 0.669592 [0.657618, 0.686060] | pass |
| All sampled paths ready, ms | 96.988167 (95.676709–102.765542) | 135.220730 (132.320542–141.032542) | 0.721295 [0.709946, 0.727446] | pass |
| Throughput, valid responses/s | 3766.708176 (3699.950938–3906.237730) | 3124.450317 (3103.002661–3182.287135) | 1.205010 [1.196192, 1.220359] | pass |
| p95, ms | 4.978791 (4.641833–5.189916) | 8.811312 (8.574542–8.979125) | 0.569754 [0.558458, 0.573388] | pass |
| Process CPU per valid response, ms | 0.332000 (0.325000–0.339000) | 0.297500 (0.293000–0.302000) | 1.117354 [1.099338, 1.124174] | pass |
| End RSS, bytes | 87842816.000000 (86507520.000000–88473600.000000) | 99287040.000000 (98418688.000000–99581952.000000) | 0.883983 [0.877996, 0.889067] | pass |

### cpp-typed-slot-interpreter

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] | Gate |
|---|---|---|---|---|
| First valid response, ms | 41.158896 (39.764875–44.015291) | 60.789458 (59.069333–65.431667) | 0.678971 [0.666971, 0.689499] | pass |
| All sampled paths ready, ms | 96.353126 (94.930125–101.496333) | 134.433063 (133.157292–139.638792) | 0.718685 [0.710262, 0.721986] | pass |
| Throughput, valid responses/s | 3626.824348 (3543.752864–3729.911919) | 3099.616149 (2979.860834–3152.124731) | 1.165287 [1.141017, 1.206062] | pass |
| p95, ms | 5.064979 (4.983208–5.391958) | 8.872500 (8.824167–9.266542) | 0.568042 [0.556280, 0.579874] | pass |
| Process CPU per valid response, ms | 0.346000 (0.338000–0.352000) | 0.299500 (0.295000–0.310000) | 1.147966 [1.126706, 1.171717] | pass |
| End RSS, bytes | 45047808.000000 (44908544.000000–45465600.000000) | 99409920.000000 (98910208.000000–99762176.000000) | 0.453690 [0.451496, 0.456931] | pass |

### cpp-tiered-jit

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] | Gate |
|---|---|---|---|---|
| First valid response, ms | 41.320667 (40.336917–46.037334) | 61.634250 (60.314834–72.671000) | 0.677375 [0.648581, 0.681573] | pass |
| All sampled paths ready, ms | 97.666479 (96.087334–106.628625) | 135.747167 (133.892959–147.421916) | 0.723776 [0.708518, 0.727849] | pass |
| Throughput, valid responses/s | 3717.299252 (1366.054629–3817.146287) | 3105.113285 (3006.751924–3142.948405) | 1.193678 [1.135271, 1.229800] | pass |
| p95, ms | 4.918188 (4.729792–46.471292) | 8.926334 (8.738583–9.228625) | 0.550113 [0.528277, 0.682284] | pass |
| Process CPU per valid response, ms | 0.359500 (0.352000–0.382000) | 0.300000 (0.296000–0.305000) | 1.198333 [1.174342, 1.210000] | pass |
| End RSS, bytes | 109690880.000000 (107708416.000000–110247936.000000) | 99409920.000000 (99024896.000000–99794944.000000) | 1.102135 [1.091496, 1.107713] | pass |

### cpp-trace-jit

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] | Gate |
|---|---|---|---|---|
| First valid response, ms | 41.474562 (40.262042–47.079042) | 61.558521 (60.160917–101.184875) | 0.669466 [0.632443, 0.702267] | pass |
| All sampled paths ready, ms | 97.026145 (96.151583–103.884792) | 135.677541 (134.533709–179.331542) | 0.714200 [0.693277, 0.728462] | pass |
| Throughput, valid responses/s | 3553.021422 (3389.970465–3653.480692) | 3076.065492 (3025.167732–3123.015584) | 1.156103 [1.119790, 1.176616] | pass |
| p95, ms | 5.182583 (4.988208–5.507042) | 8.922604 (8.722125–9.110208) | 0.586157 [0.566238, 0.613907] | pass |
| Process CPU per valid response, ms | 0.352000 (0.346000–0.356000) | 0.300000 (0.295000–0.307000) | 1.172471 [1.164805, 1.178107] | pass |
| End RSS, bytes | 45252608.000000 (45088768.000000–45531136.000000) | 99287040.000000 (99139584.000000–99975168.000000) | 0.454598 [0.454193, 0.457115] | pass |

### cpp-whole-program-aot

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] | Gate |
|---|---|---|---|---|
| First valid response, ms | 41.258438 (40.367708–45.437000) | 61.225251 (60.448958–91.247583) | 0.670227 [0.610965, 0.683328] | pass |
| All sampled paths ready, ms | 99.196167 (97.951083–106.700292) | 135.480334 (134.729417–169.642666) | 0.729746 [0.696845, 0.738677] | pass |
| Throughput, valid responses/s | 3717.286747 (2820.177316–3846.162167) | 3088.907729 (3002.409434–3146.299670) | 1.197294 [1.053750, 1.231729] | pass |
| p95, ms | 5.014188 (4.825333–14.959667) | 8.903333 (8.802916–9.162708) | 0.556746 [0.547123, 0.588631] | pass |
| Process CPU per valid response, ms | 0.328500 (0.321000–0.343000) | 0.300000 (0.294000–0.306000) | 1.099655 [1.089701, 1.129252] | pass |
| End RSS, bytes | 88211456.000000 (85868544.000000–89161728.000000) | 99336192.000000 (98648064.000000–99827712.000000) | 0.888734 [0.883309, 0.894077] | pass |

## Remaining startup owner

Five-policy lightweight tracing places dependency preparation at 16.946–17.203 ms, checked-program lowering at 5.030–5.267 ms (function-body child about 2.2 ms), and typed-program setup at 1.657–1.791 ms. Separately instrumented full-stream runs attribute median 4.167 ms to dependency parsing and 10.288 ms to semantic analysis. Nested scopes and observer overhead prevent addition or treating them as removable cost.

Next startup work targets canonical compilation-session ownership of modules, semantic types and checked body facts. Repeated representation transfer is source-confirmed; redundant checking under identical context is not yet established. Preserve complete uncalled-body checking before effects. Full AOT object coverage is a separate correctness/coverage requirement and must not replace investigation of the largest measured source phase.

[Raw reports, commands, verifier and hashes](../plan/evidence/cpp-invocation-action-owner-2026-10-03/README.md) (unavailable).
[Ownership design](vj-cpp-invocation-action-owner-2026-10-03.md).
