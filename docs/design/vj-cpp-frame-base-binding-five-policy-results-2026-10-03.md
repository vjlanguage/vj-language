# C++ Frame Base Binding: Five-Policy Results

Status: native ARM64 macOS ReleaseFast, explicit equivalent read/edit contracts only. The language-wide goal remains active. Rust/Cargo inputs are unchanged.

## Implemented component

The direct emitter binds stable value/local/cell/value-initialization/cursor array addresses to five callee-saved registers. It deletes the corresponding per-access pointer reloads. Canonical values, flags, cursor publication, callbacks and the nine-argument ABI remain. Original registers are saved/restored on the shared entry/exit path; save/restore work is included in counts.

See the [ownership, frame and ABI decision](vj-cpp-frame-base-binding-decision-2026-10-03.md). This is a general compiler mechanism with no workload selector or prepared runtime path.

## Controlled ordinary application diagnostics

Twenty alternating old/new instrumented processes retain 455 checked functions and 19,469 checked instructions. All 20,000 responses are validated and all twenty children exit normally. Independent replay authenticates both generations and all unchanged categories. These runs are excluded from Node scores.

| Generated category/count | Old | New |
| --- | ---: | ---: |
| native_instructions | 444,228 | 354,105 |
| object_bytes | 1,848,960 | 1,499,008 |
| semantic_control | 68,747 | 68,747 |
| frame_base_reload | 98,657 | 1,709 |
| frame_value_access | 35,486 | 35,486 |
| initialized_flags | 28,276 | 28,276 |
| cursor_publication | 95,650 | 95,650 |
| resume_dispatch | 73,417 | 73,417 |
| host_callback | 33,240 | 33,240 |
| phi_transfer | 3,020 | 3,020 |
| prologue_epilogue | 7,735 | 14,560 |
| census | 0 | 0 |

Native-emission medians: 16.086896 → 14.677000 ms. Matched new/old median: 0.907563; 95% percentile-bootstrap interval [0.895982, 0.918897] (10,000 resamples, Python Random seed 20260927; order-statistic endpoints). Raw paired ratios, ranges and replay are retained. Static counts are not request CPU shares; diagnostic instrumentation is enabled in both lanes. These observations do not assign the same percentage to ordinary startup or throughput.

## Qualification and acquisition

One frozen set of 7,400 product inputs produces five independently flagged ReleaseFast products: baseline, typed interpreter, tiered JIT, trace JIT and whole-program AOT. Build flags are `scripts/maintenance/vj_build.sh -Dcpp-solution=<policy> -Doptimize=ReleaseFast`. Debug 62/62 and 155/155 ordinary-source gates pass. Assembly caller sentinels inspect physical preserved registers; actual callback and invocation/suspension fixtures are included. An initial fixture illegally re-entered a returned boundary; its failure and correction remain retained.

Formal acquisition uses ordinary `vj run`, complete static checking before effects, no source-cache reuse, no startup/tier/client diagnostics and no experiment selectors. Cold source does not mean OS caches were purged. Node 24.14.1 and Express 5.2.1 use their pinned normal application path. Every response's status/body/required headers and lifecycle are checked.

Ten alternating matched VJ/Node pairs per policy are retained for each workload. Bootstrap confidence intervals use 10,000 samples and seed 20260927. Paired-ratio medians are not quotients of marginal medians. No pair or failure is dropped.

## Public reads

19 explicit populated paths; concurrency 16; 120,000 requests per process.

12,000,000 validated responses; 100 normal exits; 90 independently reproduced intervals. Individual gates: 300/300 pass; 0 fail. Absolute values below are medians [observed min–max]; paired ratios show median [95% confidence interval]. Absolute confidence intervals, quartiles and raw pairs remain in the verifier JSON.

### cpp-native-baseline

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 44.786062 [39.132042–51.877458] | 61.459584 [58.962916–117.045541] | 0.733055 [0.609149–0.760718] | Pass |
| All workload paths ready (ms) | 50.471625 [44.400042–57.637833] | 69.313251 [66.801291–125.474416] | 0.723101 [0.632067–0.745571] | Pass |
| Valid responses/s | 20675.074811 [20230.826992–20972.453184] | 16637.638777 [16602.272619–16746.433864] | 1.243886 [1.229186–1.250039] | Pass |
| p95 (ms) | 1.540271 [1.525667–1.550209] | 1.693563 [1.679333–1.697625] | 0.909081 [0.905244–0.913365] | Pass |
| Load CPU/valid response (ms) | 0.064958 [0.064000–0.065500] | 0.061917 [0.061500–0.062083] | 1.049124 [1.043011–1.053126] | Pass |
| End RSS (bytes) | 72810496.000000 [71647232.000000–73531392.000000] | 114507776.000000 [114360320.000000–116178944.000000] | 0.633621 [0.628024–0.638459] | Pass |

### cpp-typed-slot-interpreter

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 45.732917 [39.124750–49.734792] | 60.401208 [58.354750–61.403042] | 0.751952 [0.646352–0.782998] | Pass |
| All workload paths ready (ms) | 50.342021 [43.875375–57.322709] | 68.335229 [66.492291–69.456833] | 0.733056 [0.639779–0.756477] | Pass |
| Valid responses/s | 19057.700899 [18849.824669–19166.639954] | 16650.396758 [16512.630862–16742.721934] | 1.144282 [1.137433–1.149831] | Pass |
| p95 (ms) | 1.684521 [1.677375–1.693583] | 1.694812 [1.685666–1.704667] | 0.995155 [0.988421–0.998051] | Pass |
| Load CPU/valid response (ms) | 0.068167 [0.067750–0.068667] | 0.061833 [0.061500–0.062417] | 1.101284 [1.096641–1.106684] | Pass |
| End RSS (bytes) | 45645824.000000 [45334528.000000–45924352.000000] | 114630656.000000 [114081792.000000–125698048.000000] | 0.397775 [0.395462–0.399584] | Pass |

### cpp-tiered-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 44.846146 [39.153459–46.047458] | 61.330354 [58.119625–65.603125] | 0.719696 [0.670402–0.759110] | Pass |
| All workload paths ready (ms) | 50.263188 [44.453459–51.609042] | 69.231105 [66.091291–74.265125] | 0.716131 [0.679778–0.750153] | Pass |
| Valid responses/s | 20667.273398 [20178.016488–20782.289390] | 16652.121608 [16513.159931–16865.322992] | 1.238425 [1.230668–1.248171] | Pass |
| p95 (ms) | 1.534792 [1.528500–1.551750] | 1.691167 [1.629500–1.704458] | 0.910547 [0.902265–0.914941] | Pass |
| Load CPU/valid response (ms) | 0.067125 [0.066833–0.068167] | 0.061792 [0.060833–0.062250] | 1.087162 [1.079814–1.096422] | Pass |
| End RSS (bytes) | 84099072.000000 [83345408.000000–85278720.000000] | 114622464.000000 [114327552.000000–126058496.000000] | 0.734569 [0.728091–0.738140] | Pass |

### cpp-trace-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 44.620063 [43.110583–46.045500] | 61.445479 [60.195875–66.460542] | 0.721849 [0.692695–0.732962] | Pass |
| All workload paths ready (ms) | 49.397917 [48.455375–51.285541] | 69.576687 [68.207834–74.398250] | 0.712764 [0.682645–0.719808] | Pass |
| Valid responses/s | 18705.934708 [18551.221129–18843.176688] | 16633.248766 [16537.319277–16689.998956] | 1.122702 [1.120446–1.127380] | Pass |
| p95 (ms) | 1.712521 [1.710042–1.723375] | 1.691187 [1.688083–1.699583] | 1.013298 [1.010653–1.015439] | Pass |
| Load CPU/valid response (ms) | 0.069125 [0.068500–0.069583] | 0.061875 [0.061667–0.062083] | 1.119272 [1.115001–1.121131] | Pass |
| End RSS (bytes) | 45809664.000000 [45645824.000000–46137344.000000] | 114786304.000000 [110346240.000000–115310592.000000] | 0.399758 [0.398233–0.401345] | Pass |

### cpp-whole-program-aot

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 73.679521 [69.988916–86.680709] | 60.842250 [58.166167–65.073917] | 1.235279 [1.153638–1.282126] | Pass |
| All workload paths ready (ms) | 78.585001 [75.259500–93.769375] | 68.776813 [66.439500–73.207042] | 1.154950 [1.095886–1.193679] | Pass |
| Valid responses/s | 19413.775068 [18093.595796–19532.609478] | 16649.335125 [16571.379987–16714.549207] | 1.165338 [1.148448–1.169366] | Pass |
| p95 (ms) | 1.655813 [1.646833–1.674625] | 1.694542 [1.685875–1.699542] | 0.978397 [0.975632–0.982847] | Pass |
| Load CPU/valid response (ms) | 0.066958 [0.066417–0.068333] | 0.061792 [0.061583–0.062083] | 1.083727 [1.082212–1.092016] | Pass |
| End RSS (bytes) | 86745088.000000 [85999616.000000–86867968.000000] | 114630656.000000 [114491392.000000–126320640.000000] | 0.755984 [0.720981–0.757597] | Pass |

## Persisted category edits

Authenticated PATCH; concurrency 16; 10,000 requests per process. Unicode, quotes, backslashes, newlines and explicit/derived slugs are covered; final database commit and public-read persistence are checked.

1,000,000 validated responses; 100 normal exits; 90 independently reproduced intervals. Individual gates: 300/300 pass; 0 fail. Absolute values below are medians [observed min–max]; paired ratios show median [95% confidence interval]. Absolute confidence intervals, quartiles and raw pairs remain in the verifier JSON.

### cpp-native-baseline

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 41.624646 [40.422667–47.170166] | 61.825916 [60.009250–68.802083] | 0.671393 [0.659689–0.683934] | Pass |
| All workload paths ready (ms) | 97.254417 [95.666000–106.700583] | 136.812042 [132.422375–189.442541] | 0.714731 [0.703753–0.726859] | Pass |
| Valid responses/s | 3775.205335 [3447.816896–4027.241672] | 3112.975538 [2931.769336–3229.074675] | 1.220000 [1.193522–1.247181] | Pass |
| p95 (ms) | 4.925104 [4.549917–7.680625] | 8.905062 [8.633375–9.339041] | 0.556361 [0.528773–0.575604] | Pass |
| Load CPU/valid response (ms) | 0.333000 [0.318000–0.354000] | 0.300500 [0.287000–0.314000] | 1.107929 [1.092357–1.114302] | Pass |
| End RSS (bytes) | 75513856.000000 [74891264.000000–76152832.000000] | 99434496.000000 [99205120.000000–99713024.000000] | 0.759924 [0.755295–0.762022] | Pass |

### cpp-typed-slot-interpreter

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 41.208062 [40.084583–52.421167] | 61.344687 [60.008750–66.760166] | 0.667749 [0.650853–0.686754] | Pass |
| All workload paths ready (ms) | 95.961208 [94.950791–113.874208] | 135.465417 [133.766292–140.795541] | 0.708545 [0.696421–0.716403] | Pass |
| Valid responses/s | 3828.470051 [3775.695615–3920.250091] | 3251.454079 [3132.228066–3271.447364] | 1.187043 [1.157651–1.212662] | Pass |
| p95 (ms) | 4.764334 [4.636333–4.879625] | 8.575417 [8.428167–8.786583] | 0.554553 [0.545114–0.573507] | Pass |
| Load CPU/valid response (ms) | 0.331500 [0.326000–0.336000] | 0.286500 [0.282000–0.292000] | 1.155862 [1.133562–1.169580] | Pass |
| End RSS (bytes) | 45162496.000000 [44941312.000000–45416448.000000] | 99270656.000000 [98713600.000000–100106240.000000] | 0.454635 [0.453200–0.456324] | Pass |

### cpp-tiered-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 41.339938 [40.808125–45.194083] | 61.497979 [60.140708–67.044666] | 0.674666 [0.643868–0.683813] | Pass |
| All workload paths ready (ms) | 97.576437 [96.843250–105.250542] | 135.807208 [133.705958–143.993750] | 0.719126 [0.692309–0.747690] | Pass |
| Valid responses/s | 3952.844954 [3783.312898–3981.075361] | 3243.665714 [3124.286174–3259.346485] | 1.221805 [1.200067–1.236647] | Pass |
| p95 (ms) | 4.639062 [4.555375–4.910875] | 8.610917 [8.488291–8.713666] | 0.542953 [0.534081–0.549007] | Pass |
| Load CPU/valid response (ms) | 0.346000 [0.344000–0.355000] | 0.288000 [0.286000–0.289000] | 1.203125 [1.195838–1.208333] | Pass |
| End RSS (bytes) | 97009664.000000 [94765056.000000–97615872.000000] | 99573760.000000 [98697216.000000–100073472.000000] | 0.975763 [0.973436–0.978442] | Pass |

### cpp-trace-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 41.797313 [40.107083–50.731834] | 62.175188 [59.612000–107.265208] | 0.671453 [0.645289–0.688485] | Pass |
| All workload paths ready (ms) | 98.933500 [95.720583–109.038167] | 140.700853 [135.751833–184.156042] | 0.705332 [0.685672–0.715557] | Pass |
| Valid responses/s | 3714.954461 [3578.860512–3817.562505] | 3153.648726 [2039.405634–3220.113776] | 1.191533 [1.161635–1.214853] | Pass |
| p95 (ms) | 4.913375 [4.784083–5.138167] | 8.781416 [8.639708–21.316416] | 0.557457 [0.538841–0.562153] | Pass |
| Load CPU/valid response (ms) | 0.340000 [0.334000–0.354000] | 0.295000 [0.289000–0.323000] | 1.146715 [1.134228–1.164986] | Pass |
| End RSS (bytes) | 45432832.000000 [45334528.000000–45678592.000000] | 99426304.000000 [98795520.000000–99745792.000000] | 0.457126 [0.456538–0.458855] | Pass |

### cpp-whole-program-aot

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 75.050958 [69.961042–93.342500] | 60.672917 [59.295083–78.297250] | 1.209828 [1.151378–1.264238] | Pass |
| All workload paths ready (ms) | 129.887583 [125.265583–150.085083] | 135.511771 [132.807917–153.089125] | 0.960235 [0.926237–0.989198] | Pass |
| Valid responses/s | 3856.516042 [3447.721899–3938.297124] | 3231.608345 [3059.039852–3272.879477] | 1.186067 [1.155123–1.216866] | Pass |
| p95 (ms) | 4.798916 [4.668708–5.721208] | 8.583500 [8.509667–8.839500] | 0.553751 [0.547482–0.581003] | Pass |
| Load CPU/valid response (ms) | 0.324000 [0.321000–0.342000] | 0.287000 [0.282000–0.290000] | 1.135890 [1.120209–1.142857] | Pass |
| End RSS (bytes) | 86417408.000000 [85835776.000000–86802432.000000] | 99500032.000000 [99221504.000000–99844096.000000] | 0.867892 [0.862693–0.872200] | Pass |

## Limits and remaining work

Full application differential parity, valid warm artifacts, startup CPU, peak RSS, other workloads/platforms and sanitizer/profile parity remain unqualified. End RSS is not peak memory. ARM64 native execution and ARM64/x86 metadata checks do not prove x86 execution or independently qualify unwind correctness. Callback rejection fixtures currently observe returned failure but do not independently count invocations. Different policy cohorts do not establish a randomized head-to-head ranking.

The preceding five-policy Node cohort is separately sealed, so differences in its marginal medians are not causal improvement measurements. This generation's controlled study isolates the bounded production-source delta with explicit test-only input changes, and its diagnostics remain separately instrumented. Whole-process scheduler-drive trace durations include serving/shutdown and must not be called startup latency. Parent phase durations overlap.

Current tool versions were observed after builds and before formal acquisition; this does not authenticate every SDK/static archive per build. Debug deployment-target/library-version warnings are retained and do not establish older-macOS compatibility.

The initial controlled guard checked category conservation but did not pin every unchanged category. Its exact launched source is retained; the strengthened producer and independent replay require the complete old/new maps, and `controlled-review-resolution.json` discloses the correction. No failed acquisition is relabelled as a score.

Next decisions must use the remaining measured costs and root/position/recovery contracts. Cursor publication and resume dispatch remain large generated categories; their static counts are not proof of request CPU dominance. Preserve the existing score generation until any further source change completes the same gates.

[Raw records, exact commands and qualified archived products](../plan/evidence/cpp-frame-base-binding-2026-10-03/README.md) (unavailable).

## Retained product bundle

Independent replay verifies all 124 exact product members, modes and hashes in `built-products.tar.gz` (116,125,445 bytes; SHA-256 `b358f85199f8ed182d298f187b3bbaaea5451cf1dda7273ca5ea2847555953f1`). The archive is retained with the raw acquisition data outside disposable build caches.
