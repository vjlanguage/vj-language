# C++ Continuation Dispatch Lowering: Five-Policy Results

Status: native ARM64 macOS ReleaseFast, explicit equivalent read/edit contracts only. The language-wide goal remains active. Rust/Cargo inputs are unchanged.

## Implemented component

The direct MC emitter selects bounded relative jump tables for dense continuation block, resume and phi-predecessor choices (at least eight cases, width at most four times the case count). Small or sparse maps retain comparison trees. Full-width unsigned bounds checks reject invalid keys before access. Signed table differences are checked through resolved function spans after object assembly and before publication. Canonical values, cursor publication, callbacks, roots, flags and the nine-argument ABI remain.

See the [dispatch ownership and bounds decision](vj-cpp-continuation-dispatch-decision-2026-10-03.md). This is a general compiler mechanism with no workload selector or prepared runtime path.

## Controlled ordinary application diagnostics

Twenty alternating old/new instrumented processes retain 455 checked functions and 19,469 checked instructions. All 20,000 responses are validated and all twenty children exit normally. Independent replay authenticates both generations and all unchanged categories. These runs are excluded from Node scores.

| Generated category/count | Old | New |
| --- | ---: | ---: |
| native_instructions | 354,105 | 325,560 |
| object_bytes | 1,499,008 | 1,430,864 |
| dispatch_tables | 0 | 476 |
| dispatch_table_bytes | 0 | 45,956 |
| semantic_control | 68,747 | 68,747 |
| frame_base_reload | 1,709 | 1,709 |
| frame_value_access | 35,486 | 35,486 |
| initialized_flags | 28,276 | 28,276 |
| cursor_publication | 95,650 | 95,650 |
| resume_dispatch | 73,417 | 44,872 |
| host_callback | 33,240 | 33,240 |
| phi_transfer | 3,020 | 3,020 |
| prologue_epilogue | 14,560 | 14,560 |
| census | 0 | 0 |

Native-emission medians: 14.837187 → 14.299646 ms. Matched new/old median: 0.965030; 95% percentile-bootstrap interval [0.949719, 0.992075] (10,000 resamples, Python Random seed 20260927; order-statistic endpoints). Raw paired ratios, ranges and replay are retained. Static counts are not request CPU shares; diagnostic instrumentation is enabled in both lanes. These observations do not assign the same percentage to ordinary startup or throughput.

## Qualification and acquisition

One frozen set of 7,400 product inputs produces five independently flagged ReleaseFast products: baseline, typed interpreter, tiered JIT, trace JIT and whole-program AOT. Build flags are `scripts/maintenance/vj_build.sh -Dcpp-solution=<policy> -Doptimize=ReleaseFast`. Debug 62/62 and 155/155 ordinary-source gates pass. Dense/nonzero/sparse identities, holes, invalid/high-bit keys, parallel phi copies and resume positions exercise the direct MC catalog. Physical caller sentinels and callback/invocation/suspension fixtures are included. The initial preflight was rejected before any build. A later Debug run failed because getAssemblerPtr is a parsing-mode query; the correction accesses the live object-streamer assembler owner. All failures and exact source generations remain retained.

Formal acquisition uses ordinary `vj run`, complete static checking before effects, no source-cache reuse, no startup/tier/client diagnostics and no experiment selectors. Cold source does not mean OS caches were purged. Node 24.14.1 and Express 5.2.1 use their pinned normal application path. Every response's status/body/required headers and lifecycle are checked.

Ten alternating matched VJ/Node pairs per policy are retained for each workload. Bootstrap confidence intervals use 10,000 samples and seed 20260927. Paired-ratio medians are not quotients of marginal medians. No pair or failure is dropped.

## Public reads

19 explicit populated paths; concurrency 16; 120,000 requests per process.

12,000,000 validated responses; 100 normal exits; 90 independently reproduced intervals. Individual gates: 300/300 pass; 0 fail. Absolute values below are medians [observed min–max]; paired ratios show median [95% confidence interval]. Absolute confidence intervals, quartiles and raw pairs remain in the verifier JSON.

### cpp-native-baseline

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 43.918563 [41.383500–66.389167] | 61.905833 [60.126958–95.787833] | 0.699852 [0.656465–0.777354] | Pass |
| All workload paths ready (ms) | 49.678271 [46.933500–71.115208] | 69.739063 [67.634500–103.205417] | 0.707708 [0.669505–0.748259] | Pass |
| Valid responses/s | 19773.529873 [18431.015517–20576.821903] | 15895.218304 [14007.440567–16169.111480] | 1.257416 [1.218180–1.297424] | Pass |
| p95 (ms) | 1.566730 [1.537334–1.646166] | 1.742958 [1.722083–2.078250] | 0.897228 [0.879296–0.904303] | Pass |
| Load CPU/valid response (ms) | 0.066917 [0.065167–0.070333] | 0.064333 [0.063583–0.069750] | 1.036625 [1.010336–1.050980] | Pass |
| End RSS (bytes) | 72409088.000000 [70762496.000000–74055680.000000] | 114442240.000000 [100761600.000000–115654656.000000] | 0.631883 [0.622827–0.636170] | Pass |

### cpp-typed-slot-interpreter

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 42.252500 [41.104459–71.788625] | 66.623187 [60.127875–116.926583] | 0.655136 [0.610960–0.717772] | Pass |
| All workload paths ready (ms) | 47.045271 [45.715084–76.887625] | 74.233771 [67.954916–125.137125] | 0.655335 [0.607345–0.727529] | Pass |
| Valid responses/s | 18602.125120 [17907.950337–19065.401947] | 16031.956487 [15931.307124–16156.113472] | 1.161894 [1.135220–1.171809] | Pass |
| p95 (ms) | 1.697375 [1.680000–1.714250] | 1.732792 [1.710250–1.741917] | 0.981820 [0.975685–0.987161] | Pass |
| Load CPU/valid response (ms) | 0.069167 [0.067750–0.070833] | 0.063833 [0.063250–0.064250] | 1.081200 [1.076315–1.096480] | Pass |
| End RSS (bytes) | 45768704.000000 [45662208.000000–45924352.000000] | 114507776.000000 [109854720.000000–116310016.000000] | 0.400029 [0.397500–0.401492] | Pass |

### cpp-tiered-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 43.703709 [40.148333–78.063208] | 62.310333 [60.276750–67.339208] | 0.681242 [0.660608–0.733280] | Pass |
| All workload paths ready (ms) | 48.966229 [45.140500–86.309500] | 70.402500 [68.337416–75.920208] | 0.671086 [0.658668–0.726436] | Pass |
| Valid responses/s | 20247.171769 [19306.397430–20427.338648] | 16192.169954 [15798.129743–16293.004800] | 1.254007 [1.236247–1.259218] | Pass |
| p95 (ms) | 1.545854 [1.540875–1.578416] | 1.721813 [1.712625–1.752125] | 0.899762 [0.895617–0.900858] | Pass |
| Load CPU/valid response (ms) | 0.068083 [0.067583–0.070167] | 0.063333 [0.063000–0.064750] | 1.074000 [1.071146–1.080581] | Pass |
| End RSS (bytes) | 84377600.000000 [83673088.000000–84885504.000000] | 114614272.000000 [114409472.000000–115015680.000000] | 0.734770 [0.732560–0.738153] | Pass |

### cpp-trace-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 45.589771 [43.952833–46.168709] | 65.822249 [61.218208–67.544625] | 0.693761 [0.674539–0.706085] | Pass |
| All workload paths ready (ms) | 50.533687 [48.505333–53.771666] | 73.982875 [69.344625–75.905209] | 0.689430 [0.668094–0.706709] | Pass |
| Valid responses/s | 18501.260923 [18298.612425–18597.190302] | 16207.425714 [15901.421345–16277.846932] | 1.140368 [1.136707–1.151327] | Pass |
| p95 (ms) | 1.722146 [1.715125–1.729041] | 1.720750 [1.713666–1.744416] | 1.002093 [0.994222–1.003702] | Pass |
| Load CPU/valid response (ms) | 0.069708 [0.069333–0.070083] | 0.063375 [0.063083–0.064250] | 1.100726 [1.091864–1.104222] | Pass |
| End RSS (bytes) | 45916160.000000 [45858816.000000–46039040.000000] | 114483200.000000 [109674496.000000–115081216.000000] | 0.401088 [0.400429–0.409227] | Pass |

### cpp-whole-program-aot

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 75.372708 [70.504250–88.727042] | 63.905792 [60.120167–67.498000] | 1.146934 [1.112311–1.221340] | Pass |
| All workload paths ready (ms) | 80.192375 [75.409625–95.818500] | 72.163708 [68.054750–75.766084] | 1.084807 [1.056788–1.150900] | Pass |
| Valid responses/s | 19050.004970 [18902.664615–19271.013042] | 16203.219326 [16049.977668–16393.515220] | 1.178190 [1.163965–1.190299] | Pass |
| p95 (ms) | 1.666126 [1.656666–1.673833] | 1.720792 [1.706458–1.729416] | 0.967557 [0.962712–0.975494] | Pass |
| Load CPU/valid response (ms) | 0.067708 [0.067083–0.068250] | 0.063292 [0.062667–0.063667] | 1.069875 [1.061673–1.082447] | Pass |
| End RSS (bytes) | 86056960.000000 [85049344.000000–87031808.000000] | 114761728.000000 [114458624.000000–125681664.000000] | 0.748146 [0.743261–0.753591] | Pass |

## Persisted category edits

Authenticated PATCH; concurrency 16; 10,000 requests per process. Unicode, quotes, backslashes, newlines and explicit/derived slugs are covered; final database commit and public-read persistence are checked.

1,000,000 validated responses; 100 normal exits; 90 independently reproduced intervals. Individual gates: 300/300 pass; 0 fail. Absolute values below are medians [observed min–max]; paired ratios show median [95% confidence interval]. Absolute confidence intervals, quartiles and raw pairs remain in the verifier JSON.

### cpp-native-baseline

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 41.536958 [40.718334–47.843125] | 62.380062 [60.365167–67.536167] | 0.672943 [0.634345–0.723503] | Pass |
| All workload paths ready (ms) | 98.362334 [96.850166–107.569833] | 137.146312 [135.137917–147.055375] | 0.725080 [0.700040–0.753364] | Pass |
| Valid responses/s | 3829.599723 [3430.481079–3974.031295] | 3113.781344 [2940.499110–3228.313862] | 1.223808 [1.196872–1.259051] | Pass |
| p95 (ms) | 4.816083 [4.630042–6.407083] | 8.799083 [8.596791–9.222000] | 0.551747 [0.528578–0.579268] | Pass |
| Load CPU/valid response (ms) | 0.328000 [0.320000–0.349000] | 0.297000 [0.289000–0.314000] | 1.107926 [1.084175–1.125833] | Pass |
| End RSS (bytes) | 75579392.000000 [74743808.000000–76021760.000000] | 99336192.000000 [98811904.000000–99942400.000000] | 0.761786 [0.756642–0.763261] | Pass |

### cpp-typed-slot-interpreter

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 41.763208 [40.163791–54.163708] | 63.638875 [60.300834–68.805417] | 0.670462 [0.632781–0.709400] | Pass |
| All workload paths ready (ms) | 97.444063 [95.615541–119.763375] | 141.625333 [135.096667–150.417416] | 0.706999 [0.675952–0.753927] | Pass |
| Valid responses/s | 3724.706980 [3058.054216–3867.896945] | 3043.863071 [2828.471983–3193.120317] | 1.181299 [1.124092–1.274581] | Pass |
| p95 (ms) | 4.828604 [4.694125–7.856416] | 9.098896 [8.708666–9.689166] | 0.546557 [0.510150–0.615182] | Pass |
| Load CPU/valid response (ms) | 0.340000 [0.332000–0.389000] | 0.303000 [0.294000–0.320000] | 1.131229 [1.072555–1.171617] | Pass |
| End RSS (bytes) | 45211648.000000 [45105152.000000–45596672.000000] | 99631104.000000 [99090432.000000–99975168.000000] | 0.454973 [0.453388–0.456089] | Pass |

### cpp-tiered-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 41.382896 [40.080542–52.780542] | 61.618313 [60.653750–68.352958] | 0.656320 [0.624568–0.708898] | Pass |
| All workload paths ready (ms) | 99.120396 [96.752417–117.082834] | 141.102479 [135.510541–147.344583] | 0.703731 [0.685071–0.748280] | Pass |
| Valid responses/s | 3854.304269 [3689.544054–3946.984109] | 3122.251340 [3042.858240–3219.324920] | 1.236599 [1.214205–1.260366] | Pass |
| p95 (ms) | 4.761812 [4.561167–5.082834] | 8.808479 [8.718958–9.132209] | 0.538596 [0.522917–0.559877] | Pass |
| Load CPU/valid response (ms) | 0.351500 [0.346000–0.362000] | 0.294000 [0.288000–0.304000] | 1.188358 [1.177632–1.199979] | Pass |
| End RSS (bytes) | 97165312.000000 [95305728.000000–97878016.000000] | 99590144.000000 [99139584.000000–100024320.000000] | 0.975361 [0.972227–0.979552] | Pass |

### cpp-trace-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 41.199292 [40.065334–50.460583] | 61.423125 [60.785375–66.872958] | 0.667091 [0.650884–0.703132] | Pass |
| All workload paths ready (ms) | 97.080708 [95.002459–124.525292] | 136.476459 [134.928958–144.009834] | 0.710179 [0.699977–0.727275] | Pass |
| Valid responses/s | 3726.584369 [3580.209622–3789.761886] | 3195.535528 [3151.824324–3223.909285] | 1.162414 [1.135268–1.176363] | Pass |
| p95 (ms) | 4.838417 [4.736584–5.172416] | 8.695542 [8.616542–8.878375] | 0.550389 [0.547033–0.578515] | Pass |
| Load CPU/valid response (ms) | 0.337500 [0.335000–0.348000] | 0.292000 [0.289000–0.293000] | 1.158066 [1.151203–1.177761] | Pass |
| End RSS (bytes) | 45465600.000000 [45236224.000000–45629440.000000] | 99442688.000000 [99188736.000000–99876864.000000] | 0.457059 [0.456178–0.457877] | Pass |

### cpp-whole-program-aot

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First valid response (ms) | 75.953855 [70.067666–82.976500] | 61.510376 [60.299208–82.050792] | 1.184310 [1.132423–1.250473] | Pass |
| All workload paths ready (ms) | 131.833812 [125.041791–149.519958] | 137.173792 [134.904125–159.242542] | 0.943770 [0.925905–1.022028] | Pass |
| Valid responses/s | 3727.174945 [3347.882113–3859.890356] | 3102.439984 [2787.799821–3207.568536] | 1.224481 [1.180191–1.263003] | Pass |
| p95 (ms) | 4.870521 [4.678334–6.640333] | 8.832959 [8.656834–9.973833] | 0.543467 [0.532598–0.611027] | Pass |
| Load CPU/valid response (ms) | 0.331000 [0.326000–0.349000] | 0.295500 [0.290000–0.321000] | 1.108328 [1.071146–1.140893] | Pass |
| End RSS (bytes) | 85688320.000000 [85114880.000000–86228992.000000] | 99483648.000000 [98975744.000000–99975168.000000] | 0.860972 [0.855126–0.867274] | Pass |

## Limits and remaining work

Full application differential parity, valid warm artifacts, startup CPU, peak RSS, other workloads/platforms and sanitizer/profile parity remain unqualified. End RSS is not peak memory. ARM64 native execution and ARM64/x86 metadata checks do not prove x86 execution or independently qualify unwind correctness. Callback rejection fixtures currently observe returned failure but do not independently count invocations. Different policy cohorts do not establish a randomized head-to-head ranking.

The preceding five-policy Node cohort is separately sealed, so differences in its marginal medians are not causal improvement measurements. This generation's controlled study isolates the four-file compiler/test delta, and its diagnostics remain separately instrumented. Whole-process scheduler-drive trace durations include serving/shutdown and must not be called startup latency. Parent phase durations overlap.

Current tool versions were observed after builds and before formal acquisition; this does not authenticate every SDK/static archive per build. Debug deployment-target/library-version warnings are retained and do not establish older-macOS compatibility.

The emitted-instruction count excludes immutable jump-table data; 45,956 table bytes are included in the complete object size. The signed table-range guard runs after object assembly; native-emission attribution does not include this guard, while catalog total and formal startup include its cost. No greater-than-2GB negative fixture or independent x86 execution/unwind proof is admitted.

Next decisions must use the remaining measured costs and root/position/recovery contracts. Cursor publication remains a large generated category; its static count is not proof of request CPU dominance. Separately attribute parser, semantic body/signature work and executable lowering before another architectural change. Preserve the existing score generation until any further source change completes the same gates.

[Raw records, exact commands and qualified archived products](../plan/evidence/cpp-continuation-dispatch-2026-10-03/README.md) (unavailable).
