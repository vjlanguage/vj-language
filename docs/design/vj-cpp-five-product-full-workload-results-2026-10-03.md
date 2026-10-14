# Current C++ five-product fixed-workload qualification (2026-10-03)

## Decision and scope

The current host-type-publication generation passes the initial 2x bounds in all four fixed acquisitions: 15,000,000 validated measured responses, 400 measured child processes, 1,200/1,200 individual metric ratios and 120/120 central/interval gates. This is scoped VJBlog route evidence. Complete application/language parity, effective-artifact startup, peak memory, additional workloads/platforms and long-duration behavior remain unverified. The overall goal remains active.

Earlier approximately 44 ms semantic admission, 75 ms generic IR and 3.28–3.60x startup are historical generation evidence. The current selected C++ ordinary-source path returns before legacy generic IR. Instrumented dependency admission is approximately 20 ms and direct checked lowering approximately 5.5 ms. Nested diagnostics are not comparative performance scores. These new measurements do not attribute a speedup to host publication: the retained original-checkpoint control was flat.

## Coverage correction

Recent short public-read sweeps used only health, posts and metadata. The original reference covered nineteen public paths. A three-path result cannot establish the nineteen-path contract. This acquisition restores all nineteen original paths with the unchanged populated-response-contract-v2 dataset and independent body/status/header oracles, including expected 404 responses. It additionally retains authenticated-category-edit-v1 category edits with persistence validation. It does not reduce work to obtain passing results.

The nineteen paths are `/health`, `/api/posts`, `/api/metadata`, `/api/posts?limit=1&page=2`, `/api/posts?limit=1&page=99`, `/api/posts/fixture-one`, `/api/posts/fixture-absent`, `/api/posts/fixture-hidden`, `/api/pages/fixture-page`, `/api/pages/fixture-absent`, `/api/archive`, `/api/archive/2020`, `/api/archive/2020/02`, `/api/archive/2020/03`, `/api/archive/2099`, `/api/feed`, `/api/search?q=Quoted`, `/api/categories`, `/api/tags`.

## Product and measurement contract

Five frozen ReleaseFast C++ products run ordinary `vj run vjblog/api.vj`; full static checking remains before application effects. Source artifact reuse, startup/tier traces and client diagnostics are disabled. Cold source means a fresh child without VJ source-artifact reuse; OS page caches are not purged. VJ and Node child processes run serially, alternating order each pair. Node is v24.14.1 with synchronous DatabaseSync on the same isolated provisioned fixture. Provisioning/migration is excluded from both startup measurements. The first valid health response includes ordinary process launch and source preparation; all-path readiness follows validated warmup of every workload path. Readiness polling has finite resolution and is not an exact listener-bind measurement.

The host is macOS 27.0.1 (26A434), ARM64, Apple M4, 24 GiB. Build commands, exact target and executable SHA-256 are in builds.json. Frozen inputs include 7,363 source/build/workload files and 124 product files, including all fifteen command binaries and runtime resources. Their identities were rechecked after all acquisitions. Source snapshots exclude Rust; no Rust/Cargo edits were made. Results identify this dirty-worktree snapshot by hashes rather than implying a clean committed revision.

CPU is measured child-process CPU per validated response; latency and throughput are closed-loop client observations at concurrency 16. End RSS is not peak RSS. Every timed response subsequently passes its independent body oracle; headers and exact statuses are checked. All measured children terminate normally without forced shutdown. Longer reads use 120,000 requests per child, twelve times the short acquisition, not multi-hour stability proof. Client/load-generator saturation at higher rates remains unqualified.

Lower ratios are better except throughput, where higher is better. Gates require each cost ratio at most 2 and throughput at least 0.5; central paired medians and bootstrap interval endpoints must also satisfy them. Tables disclose absolute medians, complete min–max ranges and paired ratio intervals. Bootstrap resamples ten pairs 10,000 times with seed 20261002; acquisition-driver intervals use their separately recorded seed.

## Backend implementation limits

`cpp-native-baseline`, `cpp-typed-slot-interpreter`, `cpp-tiered-jit`, `cpp-trace-jit` and `cpp-whole-program-aot` are selected build policies. The repository build default remains legacy; these results do not qualify that default product. The AOT policy currently submits eligible reachable synchronous subsets to a background relocatable compiler. It does not produce a verified full-application warm AOT artifact. Native, tiered and AOT async continuations can compile to LLVM machine code after hot-entry promotion; typed-slot and trace async execution retain their interpreter path. Flag names alone do not establish complete backend coverage.

Node's health path normally reuses four prepared SQLite statements; its general query helpers prepare per call. Current C++ SQLite query owners prepare/finalize per query, and filesystem/database work uses asynchronous host workers. These ordinary mechanism differences are disclosed, but their contribution to the CPU gap is unmeasured. They do not establish a database root cause or justify a benchmark-only prepared route.

## Three-path short reads

Ten alternating VJ/Node pairs per flag, 10,000 measured requests per child, concurrency 16, 3 workload path(s). Responses use the fixed profile-specific independent oracle.

### `cpp-native-baseline`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 41.240167 (38.801000–49.273291) | 60.450250 (59.013958–115.814208) | 0.651179 [0.643892, 0.733820] |
| All-path readiness, ms | 42.110021 (39.609209–51.119291) | 62.353292 (60.923125–118.551666) | 0.645162 [0.637105, 0.724246] |
| Throughput, requests/s | 17079.876542 (13446.035764–17198.563309) | 17685.285653 (17595.663970–17815.624784) | 0.965081 [0.958953, 0.968122] |
| p95, ms | 1.404063 (1.395375–1.832542) | 1.566083 (1.546916–1.577042) | 0.896343 [0.892319, 0.905008] |
| CPU/valid response, ms | 0.093000 (0.091000–0.103000) | 0.065000 (0.064000–0.066000) | 1.423077 [1.407692, 1.441947] |
| End RSS, bytes | 81125376.000000 (80560128.000000–82558976.000000) | 98377728.000000 (97288192.000000–99139584.000000) | 0.824544 [0.820373, 0.830593] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-native-baseline.public-read.json).

### `cpp-typed-slot-interpreter`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 43.593229 (38.652125–44.976167) | 59.952229 (58.292208–61.274083) | 0.727791 [0.657021, 0.741240] |
| All-path readiness, ms | 44.361438 (39.519166–45.888459) | 61.874667 (60.151583–63.220458) | 0.718216 [0.649256, 0.734263] |
| Throughput, requests/s | 16626.499306 (16488.970528–17660.987629) | 17715.483384 (17579.532746–17898.070054) | 0.938980 [0.933490, 0.946567] |
| p95, ms | 1.478584 (1.432834–1.487583) | 1.562458 (1.541417–1.575833) | 0.943625 [0.936991, 0.951029] |
| CPU/valid response, ms | 0.084000 (0.084000–0.086000) | 0.065000 (0.064000–0.065000) | 1.292308 [1.292308, 1.315385] |
| End RSS, bytes | 44867584.000000 (44580864.000000–45219840.000000) | 98467840.000000 (97288192.000000–98992128.000000) | 0.455262 [0.454047, 0.459057] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-typed-slot-interpreter.public-read.json).

### `cpp-tiered-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 44.110438 (39.032042–45.477625) | 59.899646 (58.904958–62.982666) | 0.733316 [0.700405, 0.746755] |
| All-path readiness, ms | 44.999251 (39.870792–46.324625) | 61.885771 (60.745000–64.883791) | 0.727299 [0.694350, 0.738603] |
| Throughput, requests/s | 16896.956363 (16679.254862–17045.041736) | 17684.877348 (17380.816672–17800.027813) | 0.955840 [0.948344, 0.965199] |
| p95, ms | 1.426063 (1.415750–1.438875) | 1.567562 (1.552208–1.582083) | 0.908935 [0.904556, 0.917805] |
| CPU/valid response, ms | 0.098000 (0.097000–0.102000) | 0.065000 (0.065000–0.066000) | 1.500000 [1.484848, 1.507692] |
| End RSS, bytes | 91095040.000000 (89489408.000000–93569024.000000) | 98418688.000000 (96731136.000000–98582528.000000) | 0.926828 [0.924459, 0.944414] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-tiered-jit.public-read.json).

### `cpp-trace-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 43.944021 (41.893042–45.587583) | 59.496604 (57.036792–60.764875) | 0.742530 [0.719389, 0.761666] |
| All-path readiness, ms | 44.860167 (42.774417–46.424458) | 61.474688 (59.256458–62.775958) | 0.732603 [0.717473, 0.747196] |
| Throughput, requests/s | 16319.969436 (16276.022911–16866.843319) | 17742.718184 (17572.885740–17779.102661) | 0.920272 [0.917751, 0.928132] |
| p95, ms | 1.504230 (1.477875–1.507250) | 1.565125 (1.555167–1.573959) | 0.959803 [0.954640, 0.963852] |
| CPU/valid response, ms | 0.085000 (0.085000–0.087000) | 0.065000 (0.065000–0.065000) | 1.307692 [1.307692, 1.323077] |
| End RSS, bytes | 45277184.000000 (44908544.000000–45629440.000000) | 98353152.000000 (97337344.000000–98746368.000000) | 0.460187 [0.458529, 0.463151] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-trace-jit.public-read.json).

### `cpp-whole-program-aot`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 45.268270 (43.001875–45.799542) | 60.026250 (56.521500–61.240250) | 0.746324 [0.734398, 0.758376] |
| All-path readiness, ms | 46.278000 (44.155083–46.793834) | 61.897312 (58.312166–63.147417) | 0.739014 [0.732277, 0.751271] |
| Throughput, requests/s | 17286.362128 (17153.158840–17425.665730) | 17719.745178 (17591.765050–17809.941202) | 0.976529 [0.972758, 0.980274] |
| p95, ms | 1.386458 (1.369459–1.403084) | 1.567584 (1.557000–1.575500) | 0.884127 [0.881133, 0.889686] |
| CPU/valid response, ms | 0.090000 (0.090000–0.093000) | 0.065000 (0.065000–0.066000) | 1.384615 [1.384615, 1.400000] |
| End RSS, bytes | 82845696.000000 (82624512.000000–83410944.000000) | 98426880.000000 (97255424.000000–99123200.000000) | 0.842613 [0.840858, 0.846243] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-whole-program-aot.public-read.json).

## Authenticated category edits

Ten alternating VJ/Node pairs per flag, 10,000 measured requests per child, concurrency 16, 1 workload path(s). Responses use the fixed profile-specific independent oracle.

### `cpp-native-baseline`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 44.464958 (42.902292–46.068209) | 61.563187 (59.215875–64.405625) | 0.728061 [0.696875, 0.741078] |
| All-path readiness, ms | 99.355625 (98.085125–113.266625) | 134.136104 (131.756792–139.756167) | 0.741264 [0.726034, 0.750184] |
| Throughput, requests/s | 3729.152970 (3684.816574–3786.736550) | 3289.754224 (3235.322649–3316.825035) | 1.136047 [1.125851, 1.144726] |
| p95, ms | 5.032188 (4.938125–5.181208) | 8.400125 (8.299917–8.532375) | 0.596246 [0.589896, 0.605434] |
| CPU/valid response, ms | 0.336500 (0.334000–0.341000) | 0.281000 (0.277000–0.284000) | 1.200377 [1.187279, 1.205776] |
| End RSS, bytes | 87646208.000000 (86917120.000000–88588288.000000) | 99573760.000000 (99172352.000000–100253696.000000) | 0.882672 [0.877176, 0.884998] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-native-baseline.json).

### `cpp-typed-slot-interpreter`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 44.442563 (39.108584–45.731208) | 60.778042 (59.667458–62.276959) | 0.733210 [0.675149, 0.745159] |
| All-path readiness, ms | 98.815958 (92.608417–100.540541) | 133.748791 (132.206750–135.500250) | 0.740773 [0.713402, 0.746893] |
| Throughput, requests/s | 3662.024491 (3569.274630–3743.033571) | 3262.480899 (3168.780247–3292.665305) | 1.125243 [1.108197, 1.138953] |
| p95, ms | 5.035042 (4.875167–5.148208) | 8.547792 (8.426959–8.727542) | 0.585727 [0.576868, 0.596139] |
| CPU/valid response, ms | 0.344500 (0.341000–0.350000) | 0.283000 (0.280000–0.292000) | 1.215690 [1.212014, 1.224382] |
| End RSS, bytes | 45375488.000000 (45318144.000000–45694976.000000) | 99352576.000000 (98942976.000000–99729408.000000) | 0.456969 [0.455159, 0.459433] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-typed-slot-interpreter.json).

### `cpp-tiered-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 44.750333 (39.218417–45.976625) | 60.564749 (59.034875–66.253958) | 0.735319 [0.689476, 0.757629] |
| All-path readiness, ms | 100.272896 (95.106500–101.369334) | 134.369541 (132.641500–139.891792) | 0.744254 [0.730720, 0.750492] |
| Throughput, requests/s | 3709.384621 (3647.046166–3756.761231) | 3213.310156 (3028.834581–3283.478905) | 1.154402 [1.136530, 1.167497] |
| p95, ms | 4.938708 (4.845167–5.149916) | 8.652708 (8.500167–8.885709) | 0.575072 [0.559048, 0.581375] |
| CPU/valid response, ms | 0.363000 (0.361000–0.368000) | 0.288500 (0.284000–0.293000) | 1.261625 [1.244828, 1.278169] |
| End RSS, bytes | 109379584.000000 (108052480.000000–110493696.000000) | 99344384.000000 (98959360.000000–99811328.000000) | 1.100293 [1.093278, 1.106149] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-tiered-jit.json).

### `cpp-trace-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 44.616000 (42.484458–45.892959) | 59.841021 (57.949125–67.486000) | 0.744103 [0.715938, 0.767114] |
| All-path readiness, ms | 99.993000 (99.086708–111.375917) | 133.727417 (132.056041–143.816417) | 0.746727 [0.736833, 0.771878] |
| Throughput, requests/s | 3595.921825 (3479.146993–3641.096731) | 3220.145719 (3093.655350–3267.330757) | 1.113473 [1.096269, 1.138476] |
| p95, ms | 5.058730 (4.994666–5.248292) | 8.668854 (8.528125–8.925666) | 0.583084 [0.577199, 0.587534] |
| CPU/valid response, ms | 0.349500 (0.347000–0.353000) | 0.286000 (0.283000–0.296000) | 1.221053 [1.215278, 1.228081] |
| End RSS, bytes | 45727744.000000 (45694976.000000–45940736.000000) | 99459072.000000 (99008512.000000–99631104.000000) | 0.460285 [0.459448, 0.460967] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-trace-jit.json).

### `cpp-whole-program-aot`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 45.641709 (41.706167–45.913542) | 60.510458 (58.569542–66.335875) | 0.750014 [0.740564, 0.765295] |
| All-path readiness, ms | 103.162500 (101.751917–105.259750) | 134.428000 (132.454708–140.645833) | 0.764761 [0.757077, 0.772420] |
| Throughput, requests/s | 3731.296487 (3670.437139–3778.954051) | 3173.781262 (3054.054591–3232.121208) | 1.167655 [1.158742, 1.189079] |
| p95, ms | 4.946770 (4.854666–5.000709) | 8.755187 (8.589292–8.930417) | 0.562778 [0.557910, 0.567132] |
| CPU/valid response, ms | 0.332500 (0.329000–0.334000) | 0.290000 (0.286000–0.295000) | 1.148278 [1.128814, 1.150777] |
| End RSS, bytes | 88924160.000000 (88571904.000000–90521600.000000) | 99524608.000000 (99205120.000000–99926016.000000) | 0.893210 [0.891009, 0.900247] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-whole-program-aot.json).

## Original nineteen-path short reads

Ten alternating VJ/Node pairs per flag, 10,000 measured requests per child, concurrency 16, 19 workload path(s). Responses use the fixed profile-specific independent oracle.

### `cpp-native-baseline`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 44.771562 (42.259333–47.015167) | 60.913917 (59.020167–68.082416) | 0.727608 [0.693853, 0.747271] |
| All-path readiness, ms | 50.047458 (46.961041–51.829042) | 68.044271 (66.061875–75.549791) | 0.722524 [0.692969, 0.748417] |
| Throughput, requests/s | 16145.688563 (15454.046636–16255.255206) | 15251.097446 (15101.388837–15417.212899) | 1.055853 [1.048701, 1.062061] |
| p95, ms | 1.872313 (1.862042–1.947291) | 1.794583 (1.773042–1.805541) | 1.043774 [1.040390, 1.052746] |
| CPU/valid response, ms | 0.104000 (0.102000–0.105000) | 0.075000 (0.074000–0.076000) | 1.386667 [1.373333, 1.400000] |
| End RSS, bytes | 84115456.000000 (83771392.000000–85098496.000000) | 97419264.000000 (92585984.000000–97910784.000000) | 0.862966 [0.857358, 0.911500] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-native-baseline.extended-public-read.json).

### `cpp-typed-slot-interpreter`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 45.141188 (43.276958–45.632166) | 60.629520 (57.983042–62.175292) | 0.744909 [0.726881, 0.748074] |
| All-path readiness, ms | 49.441709 (47.500458–52.021500) | 67.754625 (65.189209–69.290292) | 0.728642 [0.714583, 0.736548] |
| Throughput, requests/s | 16356.132157 (15762.833467–16411.955416) | 15327.254345 (15205.489825–15438.255389) | 1.065843 [1.059923, 1.072980] |
| p95, ms | 1.999167 (1.993541–2.050708) | 1.787375 (1.774083–1.802417) | 1.121261 [1.113779, 1.125659] |
| CPU/valid response, ms | 0.088000 (0.087000–0.090000) | 0.075000 (0.074000–0.076000) | 1.173333 [1.173333, 1.189189] |
| End RSS, bytes | 45367296.000000 (45121536.000000–45924352.000000) | 97312768.000000 (93159424.000000–97828864.000000) | 0.466481 [0.465233, 0.483854] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-typed-slot-interpreter.extended-public-read.json).

### `cpp-tiered-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 45.274646 (44.090500–45.739709) | 60.340999 (59.036833–65.911583) | 0.751709 [0.718285, 0.759563] |
| All-path readiness, ms | 49.908792 (48.744125–51.904291) | 67.342458 (66.097875–73.617625) | 0.741495 [0.713871, 0.749841] |
| Throughput, requests/s | 15943.607448 (15321.369549–16018.136811) | 15324.066408 (15193.105310–15413.881983) | 1.039669 [1.036401, 1.041494] |
| p95, ms | 1.905521 (1.895208–1.969500) | 1.785188 (1.772708–1.803375) | 1.067978 [1.066962, 1.071091] |
| CPU/valid response, ms | 0.109000 (0.108000–0.111000) | 0.074000 (0.073000–0.075000) | 1.472973 [1.453333, 1.480000] |
| End RSS, bytes | 93765632.000000 (93044736.000000–94863360.000000) | 97427456.000000 (92979200.000000–98729984.000000) | 0.958588 [0.956223, 0.999301] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-tiered-jit.extended-public-read.json).

### `cpp-trace-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 44.341688 (43.018250–45.668750) | 60.573020 (59.202209–64.699209) | 0.728511 [0.702424, 0.743698] |
| All-path readiness, ms | 49.205812 (47.436209–52.199709) | 68.011000 (65.989209–71.754042) | 0.718557 [0.695679, 0.738743] |
| Throughput, requests/s | 16050.963878 (15726.671506–16110.460846) | 15341.893612 (15159.048739–15504.212495) | 1.042940 [1.038212, 1.046803] |
| p95, ms | 2.038187 (2.031708–2.065167) | 1.781770 (1.772000–1.808833) | 1.143887 [1.141678, 1.147536] |
| CPU/valid response, ms | 0.089000 (0.089000–0.090000) | 0.074000 (0.073000–0.076000) | 1.202703 [1.200000, 1.210940] |
| End RSS, bytes | 45809664.000000 (45760512.000000–46186496.000000) | 97501184.000000 (92995584.000000–98271232.000000) | 0.471012 [0.467973, 0.473998] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-trace-jit.extended-public-read.json).

### `cpp-whole-program-aot`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 43.925584 (43.197916–45.588583) | 60.565896 (58.484959–65.604500) | 0.730440 [0.693144, 0.743488] |
| All-path readiness, ms | 48.972646 (48.443125–51.617875) | 67.658604 (65.427500–73.246500) | 0.724592 [0.704715, 0.742627] |
| Throughput, requests/s | 16397.198677 (15858.747204–16564.347313) | 15344.010429 (15088.915197–15680.486061) | 1.068105 [1.057101, 1.075796] |
| p95, ms | 1.855750 (1.845708–1.906084) | 1.785688 (1.716459–1.806417) | 1.039650 [1.034457, 1.049332] |
| CPU/valid response, ms | 0.100000 (0.099000–0.102000) | 0.074500 (0.073000–0.075000) | 1.351351 [1.333333, 1.360515] |
| End RSS, bytes | 85737472.000000 (85426176.000000–86327296.000000) | 97533952.000000 (92913664.000000–98238464.000000) | 0.879910 [0.876701, 0.916171] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-whole-program-aot.extended-public-read.json).

## Original nineteen-path longer reads

Ten alternating VJ/Node pairs per flag, 120,000 measured requests per child, concurrency 16, 19 workload path(s). Responses use the fixed profile-specific independent oracle.

### `cpp-native-baseline`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 44.408771 (39.044042–51.107167) | 61.440792 (59.247833–119.991208) | 0.719739 [0.640127, 0.732087] |
| All-path readiness, ms | 50.117521 (44.189292–56.692208) | 69.353875 (68.062875–127.926292) | 0.726785 [0.649897, 0.740925] |
| Throughput, requests/s | 17543.885021 (17224.460277–17636.120971) | 16741.201167 (16661.520781–16782.719463) | 1.049454 [1.047210, 1.051174] |
| p95, ms | 1.849646 (1.841625–1.855292) | 1.687895 (1.670583–1.695959) | 1.093995 [1.091739, 1.099922] |
| CPU/valid response, ms | 0.083958 (0.082833–0.084917) | 0.061583 (0.061333–0.061750) | 1.362838 [1.359995, 1.364865] |
| End RSS, bytes | 84287488.000000 (83951616.000000–85524480.000000) | 114491392.000000 (114032640.000000–115277824.000000) | 0.737300 [0.732892, 0.741899] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-native-baseline.longer-extended-public-read.json).

### `cpp-typed-slot-interpreter`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 45.805124 (39.127916–49.432292) | 60.390396 (57.870875–62.391750) | 0.754089 [0.706115, 0.766523] |
| All-path readiness, ms | 50.648791 (44.177833–56.464667) | 68.337333 (65.933792–70.444333) | 0.738209 [0.697427, 0.748310] |
| Throughput, requests/s | 16500.303384 (16323.956722–16529.011662) | 16716.847199 (16627.784977–16737.176575) | 0.985905 [0.984170, 0.988875] |
| p95, ms | 1.987167 (1.982542–1.999792) | 1.688146 (1.685625–1.694208) | 1.177300 [1.176376, 1.179860] |
| CPU/valid response, ms | 0.086875 (0.086667–0.087417) | 0.061583 (0.061500–0.061917) | 1.410014 [1.408384, 1.415145] |
| End RSS, bytes | 45907968.000000 (45514752.000000–46055424.000000) | 114597888.000000 (113885184.000000–114933760.000000) | 0.400586 [0.398040, 0.401560] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-typed-slot-interpreter.longer-extended-public-read.json).

### `cpp-tiered-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 45.635980 (44.342625–47.143667) | 61.020771 (58.693542–61.869708) | 0.740772 [0.730177, 0.761957] |
| All-path readiness, ms | 51.294459 (50.072167–55.072667) | 69.211896 (66.741709–70.184916) | 0.734312 [0.725636, 0.758778] |
| Throughput, requests/s | 17472.729961 (17320.805741–17511.897663) | 16704.090147 (16659.188253–16806.854606) | 1.044000 [1.039715, 1.047002] |
| p95, ms | 1.858271 (1.856167–1.865542) | 1.690167 (1.679708–1.694292) | 1.100781 [1.098000, 1.104120] |
| CPU/valid response, ms | 0.086292 (0.086000–0.086667) | 0.061583 (0.061333–0.061833) | 1.401084 [1.399191, 1.404613] |
| End RSS, bytes | 96296960.000000 (95715328.000000–97681408.000000) | 114548736.000000 (110788608.000000–126074880.000000) | 0.842230 [0.835683, 0.849409] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-tiered-jit.longer-extended-public-read.json).

### `cpp-trace-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 45.093521 (44.340833–45.842291) | 61.569208 (59.381709–62.328750) | 0.740036 [0.718145, 0.750129] |
| All-path readiness, ms | 50.584209 (49.229167–52.166458) | 69.595958 (67.614209–70.268708) | 0.729749 [0.709790, 0.741232] |
| Throughput, requests/s | 16124.961430 (16086.814640–16172.915421) | 16696.182198 (16613.318111–16731.828132) | 0.967075 [0.963270, 0.968085] |
| p95, ms | 2.029542 (2.025750–2.036292) | 1.690271 (1.684958–1.699542) | 1.199371 [1.198076, 1.203862] |
| CPU/valid response, ms | 0.088542 (0.088167–0.088750) | 0.061708 (0.061583–0.062000) | 1.433199 [1.431174, 1.437166] |
| End RSS, bytes | 46202880.000000 (45989888.000000–46366720.000000) | 114671616.000000 (114245632.000000–126189568.000000) | 0.402517 [0.399682, 0.404113] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-trace-jit.longer-extended-public-read.json).

### `cpp-whole-program-aot`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node median [bootstrap 95%] |
|---|---|---|---|
| First valid health response, ms | 45.744646 (44.573875–49.836167) | 60.810708 (59.497375–62.999917) | 0.749323 [0.741903, 0.763222] |
| All-path readiness, ms | 51.827375 (50.518542–57.591667) | 68.888292 (67.225709–71.428542) | 0.750329 [0.741849, 0.761978] |
| Throughput, requests/s | 17745.331284 (17563.727332–17817.972153) | 16703.709155 (16598.644499–16797.834327) | 1.063298 [1.059341, 1.065212] |
| p95, ms | 1.831479 (1.823708–1.843500) | 1.688771 (1.682458–1.701042) | 1.083485 [1.081185, 1.085289] |
| CPU/valid response, ms | 0.082792 (0.082333–0.083250) | 0.061667 (0.061250–0.062083) | 1.340740 [1.338275, 1.345063] |
| End RSS, bytes | 85909504.000000 (85295104.000000–86441984.000000) | 114622464.000000 (114245632.000000–125861888.000000) | 0.749786 [0.744199, 0.751504] |

[Raw report](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/cpp-whole-program-aot.longer-extended-public-read.json).

## Remaining root-cause work

In longer nineteen-path reads, CPU per response remains 1.34–1.43x Node despite throughput near parity. Next acquire thread-resolved CPU stacks for the same ordinary full-path workload before changing runtime/value/host ownership. Separate compiler work, main-thread dispatch/value costs and host-worker SQLite/filesystem costs. The retained checked-function census identifies executed functions, not CPU share. Record literals and record-field indexes are already materialized; do not assume repeated string lookup or literal allocation without evidence.

Startup still spends approximately 20 ms in fully checked dependency admission and approximately 5.5 ms in checked lowering in separate instrumented diagnostics. Complete checking is a selected semantic requirement; removing it to match JavaScript startup is not allowed. Session-owned canonical declarations/types and checked-code materialization remain candidate architecture work until ownership invariants and exclusive measured costs establish their benefit.

The old trace-JIT category-edit p95 failure (2.085459x) remains retained and unexplained; it did not recur in this acquisition. Passing new rounds does not identify or repair its cause. The intermediate host-attribution predecessor's throughput discrepancy also remains unexplained. No commits, push or overall goal completion are claimed.

## Reproduction and retained evidence

After matching the frozen sources, build each flag with `scripts/maintenance/vj_build.sh -Dcpp-solution=<flag> -Doptimize=ReleaseFast`. Preserve its matching runtime resources. The retained comparison scripts require their frozen product hashes and fresh output paths; do not overwrite historical results. Each comparison-commands.json records the exact Node driver invocation and environment. Run acquisitions serially; disable inherited NODE_OPTIONS and VJ overrides. A rebuilt binary with a different hash is a new generation requiring independent qualification.

[Qualification with ranges and individual gate counts](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/current-five-workload-qualification.json), [builds](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/builds.json), [source identities](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/source-identities.json), [product identities](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/product-identities.json), [restored contract](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/extended-workload-contract.json), [longer acquisition commands](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/longer-extended-public-read-comparison-commands.json). Raw reports, scripts, build logs and checksums are retained alongside these records.

## First runtime thread-stack acquisition

A separate instrumented ordinary-source native/Node pair completed 400,000 valid nineteen-path responses and normal shutdown. Client diagnostics disable comparative scoring; external sample acquisitions cover five seconds per child. These records are excluded from the fifteen-million-response performance totals above. The corrected acquisition removes inherited NODE_OPTIONS, NODE_COMPILE_CACHE and NODE_DISABLE_COMPILE_CACHE and records their effective null values before spawning. A preceding 400,000-response diagnostic did not record those variables; its complete files remain under preliminary-inherited-node-environment and do not qualify default Node stack attribution. The corrected acquisition script received read-only review approval.

The VJ sample contains seven threads, each with 2,918 wall-stack observations; Node contains eight with 3,509 each. These are wall-stack samples including blocked threads, not process CPU percentages. The large VJ `read` count includes 2,918 blocked shutdown-monitor observations; it is not evidence of excessive active filesystem work. Another 64 main-thread observations follow `call_crypto_uuid -> randombytes_sysrandom_buf -> read`. Value allocation/type admission, root tracing/sweeping, program stepping, compiled continuations and SQLite parsing/execution are present in active request stacks. Node also contains SQLite parsing/execution stacks. Presence alone does not quantify their contribution to the CPU gap.

Generated VJ machine-code frames include unknown symbols, so function-level native attribution is incomplete. Mature V8 profiling explicitly records code/symbol data for resolving generated functions; see [V8 sample profiler](https://v8.dev/docs/profile) and [V8 perf integration](https://v8.dev/docs/linux-perf). Their Linux tooling is not directly a macOS implementation choice. The next profiling boundary must retain code-address-to-checked-function ownership and distinguish active CPU from blocked thread samples. No new runtime redesign is selected from these aggregate counts.

[Diagnostic acquisition and process identities](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/runtime-thread-diagnostic/acquisition.json), [sample interpretation](../plan/evidence/cpp-host-type-publication-owner-2026-10-03/runtime-thread-diagnostic/summary.json) and raw VJ/Node sample files are preserved. No comparative speedup or single largest runtime root cause is claimed from this diagnostic pair.
