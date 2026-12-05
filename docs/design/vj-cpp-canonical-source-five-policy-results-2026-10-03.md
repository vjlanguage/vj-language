# Five C++ Policy Results: Checked Graph and Export Ownership

Status: the implementation, ordinary-source correctness gates and fresh five-policy read/persisted-mutation qualification pass on the fixed workloads. No startup or sustained performance improvement is established by the retained native control. The overall language goal remains active. Rust/Cargo are untouched.

## Implemented owner and causal outcome

Complete semantic checking publishes source-ordered canonical import/re-export edges and the checked export surface. An immutable admitted graph consumes this evidence, validates completeness, program identity, module readiness and cycles, and supplies dependency-first executable lowering. Execution no longer discovers its graph from namespaces, caches or export symbol tables. The source loader's path-keyed preparation graph is still present; this component is not a complete compilation-session replacement.

Root and imported export surfaces have the same semantic owner. Loader publication transfers the checked table. Root registration requires the actual checked analyzer, rejects mismatched owners before mutation, and preserves a finalized table on repeat registration. Export construction rejects missing names, conflicts and allocation failures; contiguous local and final export arrays use comparison sorting. Checked graph tables are retired after owned executable lowering. Inference-placeholder `Unknown` is no longer recorded as a contextual conversion target for inferred lambda bodies.

Twenty alternating retained SQL-owner/current native pairs validate 4,800,000 responses through ordinary source startup and all nineteen public routes. Startup and throughput intervals contain one. CPU per response increases approximately 0.57%, p95 increases approximately 0.28%, and end RSS decreases approximately 1.15%. Their small changes are preserved; their runtime causes are not established. End RSS is not peak memory. This component is a correctness and ownership change, not a demonstrated performance breakthrough. Fresh Node results qualify the current products independently and cannot attribute their ratios to this change.

## Correctness and product identity

Five ReleaseFast products and fifteen route smoke checks pass. The assertion-active C++ frontend command passes. All 155 ordinary-source gates (31 fixtures per policy) pass: shared and source-ordered initialization, type-only named/star/namespace re-exports, root exports, missing/conflicting local and forwarded exports, invalid uncalled bodies and invalid contextual lambdas. Graph tests reject missing/forged edges and unavailable owners; root registration tests cover repeated transfer and invalid owner identity. Export tests inject symbol and contiguous-array allocation failures. Hash-key/link allocation faults, SQLite C allocator faults and additional platforms are not qualified by those tests. Historical module/integration/benchmark caller migration was reviewed, but those separate suites were not executed.

The completed products come from `zig-out/performance/cpp-checked-source-owner-2026-10-03`. Retention provenance admits one later historical module-test caller update and proves production, driver, workloads and installed resources remained identical. Current qualification uses 7,389 source/build/workload hashes, 124 product hashes and 109 installed resource hashes. Read-only C++ review approved the final owning-boundary fixes. No commit or push is implied.

## Measurement contract and scope

Ordinary `vj run vjblog/api.vj` completes all transitive static checking before effects. Source reuse and diagnostic observation are disabled. A cold source child does not imply purged OS page caches. Both products provision/migrate isolated fixtures before measured launch. First valid response includes process launch and normal source preparation. All-path readiness includes validated warmup and polling resolution. Valid response counts require expected statuses, bodies and headers; mutations also require persisted writes. There is no benchmark-only prepared route or retained response result.

Reference: Node v24.14.1, Express 5.2.1 and synchronous DatabaseSync. Host: macOS 27.0.1 (26A434), ARM64 Apple M4, 24 GiB. Build command: `scripts/maintenance/vj_build.sh -Dcpp-solution=<policy> -Doptimize=ReleaseFast`. Node's ordinary statement retention and VJ's bounded connection-owned compiled SQL remain unchanged from the retained predecessor; each request executes against current data.

Each policy receives ten alternating VJ/Node pairs per workload, concurrency sixteen. Reads use 120,000 requests per child, all nineteen original public routes including expected 404s, populated-response-contract-v2. Category edits use 10,000 requests per child, authenticated-category-edit-v1. These closed-loop intervals are not maximum-capacity or multi-hour stability measurements. Tables report absolute medians and complete min–max ranges, paired ratio medians and 10,000-sample bootstrap 95% intervals (seed 20261002). Paired ratio medians need not equal quotients of absolute medians. Lower is better except throughput.

Selected C++ policies are qualified independently. The repository's default legacy product, full application/language parity, effective-artifact hot startup, complete application AOT, peak memory, other applications/platforms and concurrency scaling remain open. An advantage in one metric cannot offset another metric's failure.

## Nineteen-route reads


### `cpp-native-baseline`


| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 42.226479 (38.852375–45.996333) | 61.592395 (59.598625–118.707167) | 0.685188 [0.631268, 0.733706] |
| All sampled routes ready, ms | 49.092396 (44.121792–51.517292) | 68.844499 (67.407541–126.699625) | 0.686619 [0.642078, 0.734416] |
| Throughput, responses/s | 20490.998241 (20268.241306–20816.577225) | 16707.591957 (16600.008124–16793.300397) | 1.227221 [1.221357, 1.231611] |
| p95, ms | 1.549708 (1.543834–1.563792) | 1.690104 (1.680292–1.694584) | 0.917560 [0.914654, 0.921806] |
| CPU per valid response, ms | 0.065708 (0.064667–0.066250) | 0.061667 (0.061417–0.062000) | 1.064778 [1.060862, 1.068386] |
| End RSS, bytes | 84910080.000000 (83656704.000000–86310912.000000) | 114515968.000000 (114065408.000000–114835456.000000) | 0.741419 [0.735189, 0.747744] |

[Raw report](../plan/evidence/cpp-canonical-source-owner-2026-10-03/cpp-native-baseline.longer-extended-public-read.json) (unavailable).


### `cpp-typed-slot-interpreter`


| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 44.397063 (39.231500–45.781875) | 61.356938 (59.815333–65.589000) | 0.724709 [0.674777, 0.745961] |
| All sampled routes ready, ms | 49.729855 (44.526291–51.804083) | 69.691167 (68.054542–73.389584) | 0.715303 [0.669834, 0.733950] |
| Throughput, responses/s | 18732.965771 (18682.546034–18807.603920) | 16716.460733 (16667.601036–16814.049988) | 1.121469 [1.116172, 1.123231] |
| p95, ms | 1.710833 (1.703375–1.713500) | 1.688438 (1.678584–1.693708) | 1.012346 [1.011046, 1.016410] |
| CPU per valid response, ms | 0.069000 (0.068750–0.069250) | 0.061583 (0.061250–0.061833) | 1.119513 [1.117727, 1.121951] |
| End RSS, bytes | 45498368.000000 (45367296.000000–45711360.000000) | 114556928.000000 (114163712.000000–116097024.000000) | 0.397298 [0.394473, 0.398594] |

[Raw report](../plan/evidence/cpp-canonical-source-owner-2026-10-03/cpp-typed-slot-interpreter.longer-extended-public-read.json) (unavailable).


### `cpp-tiered-jit`


| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 44.769146 (38.995625–48.539667) | 61.449146 (59.264375–62.245375) | 0.733936 [0.645321, 0.752871] |
| All sampled routes ready, ms | 50.514938 (44.148917–55.485958) | 69.269501 (67.339541–70.556417) | 0.735124 [0.650181, 0.744941] |
| Throughput, responses/s | 20486.827753 (20292.548084–20657.675698) | 16686.063503 (16653.383086–16778.056555) | 1.226077 [1.221395, 1.232842] |
| p95, ms | 1.547542 (1.534583–1.563083) | 1.691000 (1.682667–1.694875) | 0.916017 [0.912379, 0.920270] |
| CPU per valid response, ms | 0.067583 (0.067167–0.068083) | 0.061625 (0.061333–0.061917) | 1.097167 [1.093784, 1.099185] |
| End RSS, bytes | 96804864.000000 (96403456.000000–97271808.000000) | 114753536.000000 (114262016.000000–125681664.000000) | 0.842403 [0.806846, 0.847577] |

[Raw report](../plan/evidence/cpp-canonical-source-owner-2026-10-03/cpp-tiered-jit.longer-extended-public-read.json) (unavailable).


### `cpp-trace-jit`


| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 44.517916 (39.349750–45.861916) | 60.696479 (58.478625–65.723500) | 0.710984 [0.676911, 0.747490] |
| All sampled routes ready, ms | 49.640855 (44.210708–51.040916) | 68.831229 (66.584917–73.695250) | 0.714234 [0.667606, 0.734558] |
| Throughput, responses/s | 18296.343628 (18113.971637–18364.499036) | 16741.911748 (16656.742794–16781.949239) | 1.093414 [1.089474, 1.096957] |
| p95, ms | 1.746125 (1.742209–1.752500) | 1.684084 (1.680542–1.695708) | 1.035750 [1.035215, 1.038058] |
| CPU per valid response, ms | 0.070458 (0.070000–0.070667) | 0.061500 (0.061250–0.061833) | 1.144208 [1.139956, 1.149051] |
| End RSS, bytes | 45899776.000000 (45531136.000000–46120960.000000) | 114491392.000000 (114294784.000000–125976576.000000) | 0.398613 [0.397988, 0.401116] |

[Raw report](../plan/evidence/cpp-canonical-source-owner-2026-10-03/cpp-trace-jit.longer-extended-public-read.json) (unavailable).


### `cpp-whole-program-aot`


| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 45.183000 (43.169292–45.923417) | 60.792354 (58.224500–64.527167) | 0.729860 [0.721094, 0.766750] |
| All sampled routes ready, ms | 51.315021 (50.290375–51.942084) | 68.955770 (66.341334–72.580334) | 0.731046 [0.721210, 0.765595] |
| Throughput, responses/s | 20716.538446 (20573.970045–20856.762491) | 16704.775759 (16639.983662–16738.813959) | 1.239001 [1.234697, 1.245831] |
| p95, ms | 1.536334 (1.525875–1.543375) | 1.689479 (1.679209–1.696375) | 0.910034 [0.905016, 0.913948] |
| CPU per valid response, ms | 0.064833 (0.064333–0.065250) | 0.061667 (0.061500–0.061917) | 1.052063 [1.045760, 1.055256] |
| End RSS, bytes | 86097920.000000 (85377024.000000–86507520.000000) | 114556928.000000 (114278400.000000–115228672.000000) | 0.752201 [0.746765, 0.753826] |

[Raw report](../plan/evidence/cpp-canonical-source-owner-2026-10-03/cpp-whole-program-aot.longer-extended-public-read.json) (unavailable).


## Retained native causal control


| Metric | Retained median (min–max) | Current median (min–max) | Paired current/retained [95%] |
| --- | --- | --- | --- |
| timeToReadyMs | 43.618834 (41.708917–50.859042) | 43.255062 (41.828667–60.289042) | 0.999267 [0.973849, 1.023542] |
| timeToAllPathsReadyMs | 51.715250 (49.554375–58.203583) | 51.386792 (49.102333–67.526583) | 1.004296 [0.976370, 1.016200] |
| cpuMsPerValidatedResponse | 0.065833 (0.063917–0.066333) | 0.066250 (0.065167–0.066833) | 1.005706 [1.002520, 1.010759] |
| throughputRequestsPerSecond | 20334.729850 (20218.364231–20895.121011) | 20263.353826 (20054.341279–20591.399582) | 0.997633 [0.992263, 1.000126] |
| rssBytes | 85319680.000000 (84230144.000000–86425600.000000) | 84254720.000000 (83443712.000000–85426176.000000) | 0.988536 [0.982990, 0.992601] |
| p95Ms | 1.555624 (1.519625–1.567000) | 1.562145 (1.539208–1.582375) | 1.002827 [1.001394, 1.008301] |

[Raw native control summary](../plan/evidence/cpp-canonical-source-owner-2026-10-03/retained-comparison/summary.json) (unavailable).


## Authenticated category edits


### `cpp-native-baseline`


| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 43.747270 (39.199667–45.862208) | 60.996792 (59.056833–64.350791) | 0.713003 [0.663762, 0.734707] |
| All sampled routes ready, ms | 99.912438 (94.834375–102.224958) | 135.014375 (133.386583–140.709709) | 0.728506 [0.711753, 0.741397] |
| Throughput, responses/s | 3977.186711 (3903.968047–4058.591586) | 3275.093932 (3144.809969–3320.881687) | 1.219499 [1.209312, 1.231156] |
| p95, ms | 4.671334 (4.472333–4.765750) | 8.508833 (8.281209–8.735375) | 0.548893 [0.541846, 0.555789] |
| CPU per valid response, ms | 0.319000 (0.314000–0.321000) | 0.280500 (0.277000–0.287000) | 1.133218 [1.121096, 1.146429] |
| End RSS, bytes | 87343104.000000 (86130688.000000–88621056.000000) | 99450880.000000 (98877440.000000–100040704.000000) | 0.877944 [0.874095, 0.888981] |

[Raw report](../plan/evidence/cpp-canonical-source-owner-2026-10-03/cpp-native-baseline.json) (unavailable).


### `cpp-typed-slot-interpreter`


| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 43.218542 (39.001833–44.648625) | 60.669520 (59.547500–61.694209) | 0.708969 [0.646356, 0.735124] |
| All sampled routes ready, ms | 98.783729 (93.780042–100.890208) | 134.530146 (133.099042–136.201084) | 0.734171 [0.700082, 0.739899] |
| Throughput, responses/s | 3822.221524 (3782.378698–3875.266600) | 3275.455247 (3177.097701–3296.734906) | 1.172114 [1.159403, 1.180267] |
| p95, ms | 4.744542 (4.669458–4.839417) | 8.537541 (8.390791–8.849292) | 0.553955 [0.549507, 0.564041] |
| CPU per valid response, ms | 0.329000 (0.326000–0.332000) | 0.281500 (0.279000–0.283000) | 1.175225 [1.161638, 1.180353] |
| End RSS, bytes | 45105152.000000 (45039616.000000–45334528.000000) | 99540992.000000 (98959360.000000–99794944.000000) | 0.454216 [0.452624, 0.454666] |

[Raw report](../plan/evidence/cpp-canonical-source-owner-2026-10-03/cpp-typed-slot-interpreter.json) (unavailable).


### `cpp-tiered-jit`


| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 44.895542 (42.025500–45.910042) | 60.916895 (59.090208–66.598625) | 0.737961 [0.698627, 0.753371] |
| All sampled routes ready, ms | 101.251208 (100.140250–104.097208) | 137.011354 (133.273958–143.961875) | 0.739909 [0.723089, 0.756632] |
| Throughput, responses/s | 3922.574739 (3795.010304–3971.179495) | 3242.761340 (3119.894950–3286.837592) | 1.201364 [1.187242, 1.230360] |
| p95, ms | 4.681104 (4.546167–4.847541) | 8.553125 (8.434292–9.012375) | 0.547694 [0.528809, 0.557146] |
| CPU per valid response, ms | 0.348500 (0.346000–0.356000) | 0.283000 (0.278000–0.287000) | 1.232397 [1.224561, 1.244604] |
| End RSS, bytes | 109477888.000000 (107839488.000000–110641152.000000) | 99540992.000000 (99188736.000000–99942400.000000) | 1.097967 [1.085869, 1.106485] |

[Raw report](../plan/evidence/cpp-canonical-source-owner-2026-10-03/cpp-tiered-jit.json) (unavailable).


### `cpp-trace-jit`


| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 44.830812 (40.890625–45.942209) | 60.769500 (59.798084–66.946334) | 0.725192 [0.666267, 0.756679] |
| All sampled routes ready, ms | 101.121437 (99.360917–101.862667) | 136.184124 (133.815792–142.313375) | 0.738632 [0.719699, 0.751341] |
| Throughput, responses/s | 3731.348554 (3694.701689–3773.337859) | 3218.098269 (3057.802170–3250.787178) | 1.165198 [1.150722, 1.179601] |
| p95, ms | 4.933125 (4.746584–5.035792) | 8.688062 (8.499917–9.022875) | 0.564492 [0.558770, 0.578244] |
| CPU per valid response, ms | 0.338500 (0.337000–0.340000) | 0.286500 (0.283000–0.291000) | 1.181820 [1.169550, 1.186298] |
| End RSS, bytes | 45441024.000000 (45301760.000000–45727744.000000) | 99524608.000000 (98992128.000000–100007936.000000) | 0.457053 [0.456400, 0.458011] |

[Raw report](../plan/evidence/cpp-canonical-source-owner-2026-10-03/cpp-trace-jit.json) (unavailable).


### `cpp-whole-program-aot`


| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 45.718021 (44.168125–57.239875) | 61.467979 (58.589125–67.929000) | 0.742004 [0.727069, 0.765517] |
| All sampled routes ready, ms | 103.953979 (102.304375–119.731250) | 137.774479 (133.487375–145.087750) | 0.757557 [0.749845, 0.772580] |
| Throughput, responses/s | 3884.387345 (3239.795226–3976.198476) | 3190.641045 (2278.559760–3210.160715) | 1.221557 [1.193670, 1.238256] |
| p95, ms | 4.762520 (4.563375–9.744083) | 8.726250 (8.555250–16.503250) | 0.546490 [0.526369, 0.565923] |
| CPU per valid response, ms | 0.317000 (0.313000–0.326000) | 0.288000 (0.283000–0.292000) | 1.102612 [1.090278, 1.114983] |
| End RSS, bytes | 88489984.000000 (88113152.000000–89980928.000000) | 99508224.000000 (98746368.000000–99745792.000000) | 0.890273 [0.887994, 0.891447] |

[Raw report](../plan/evidence/cpp-canonical-source-owner-2026-10-03/cpp-whole-program-aot.json) (unavailable).


## Acceptance and next root investigation

The two formal Node acquisitions validate 13,000,000 responses and 200 normal
graceful child exits. All 600/600 individual checks and 60/60 paired median/interval
gates pass. This is fixed-workload qualification, not overall goal completion.
Read CPU remains 1.052–1.144x Node; mutation CPU remains 1.103–1.232x.
Mutation tiered end RSS remains 1.098x Node. These costs are listed independently.

Historical 44/75 ms semantic/generic-IR numbers and 3x startup ratios do not
describe the current selected products. The generic-IR route was removed before
this component. Current graph/export control establishes no startup gain;
it must not be used to claim that further canonicalization alone will remove
the remaining frontend cost.

The retained full-stream diagnostics exclude type-context creation as a large
child (0.008–0.009 ms across 53 modules). Source investigation finds listener
and workflow-rule walks preceding timed type checking, but does not establish
their cost or duplicate complete type checking. Measure current exclusive
resolver/validation/node-visit costs before choosing a unified compilation
session or fused rule traversal. Continue to require complete checking before
side effects. See the [ownership design and mature mechanisms](vj-cpp-checked-function-materialization-2026-10-03.md).

## Reproduction and archive

[Evidence archive](../plan/evidence/cpp-canonical-source-owner-2026-10-03/README.md) (unavailable)
retains commands, logs, raw results, build/source/product/resource identities,
review disposition, historical diagnostic streams and source snapshots.
Retained binaries remain under the named frozen local stages, not in the
source archive. Verify their identities before reproducing. Every script uses
an unused output stage and refuses conflicting source identities; never
replace existing results with a rerun. No source caching, diagnostic observer,
prepared test lane or workload reduction is included in formal scores.

