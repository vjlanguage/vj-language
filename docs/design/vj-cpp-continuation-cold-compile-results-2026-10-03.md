# C++ Direct Baseline Continuation Compilation: Verified Results

Status: scoped component and application results. The broader language-performance goal remains active. Rust/Cargo inputs are unchanged. Only native ARM64 macOS ReleaseFast application behavior is qualified here.

## Root mechanism and replacement

The current ordinary C++ source command already performs complete static checking and lowers directly to checked typed CFG. The historical generic-IR stage and its 44/75 ms diagnostic costs are not the current owner. This round replaces a separate request-time compiler owner.

`NativeContinuationCompiler::compile` used to construct and verify LLVM continuation IR and invoke the generic native compiler on the runtime thread at the existing hot64 admission point. Each ordinary application requested ten asynchronous function bodies. Combined observations measured 27.222–29.939 ms of serialized compilation, with individual calls up to 6.135 ms. Foreground scalar-subset preparation and publication were far too small to explain that occupancy.

The implementation deletes 263 lines, including the obsolete continuation LLVM IR builder, and delegates the single-function API to the existing checked-function direct MC/object catalog owner. It adds four lines. Demand timing, checked functions, scalar background policies, business work, entry ABI, root/cursor/phi handling and code-resource lifetimes are preserved. The direct compiler still owns object encoding, linking, executable-memory installation and entry lookup. No prepared path, benchmark selector, application-specific lowering or reduced static checking is added.

[V8 Sparkplug](https://v8.dev/blog/sparkplug) supplies the mature baseline design reference: emit native baseline code directly from an already analyzed execution representation. The design was written before implementation in [the replacement decision](vj-cpp-continuation-cold-compile-replacement-2026-10-03.md).

The shared direct emitter supports ARM64/x86-64 Mach-O and ELF. Only macOS ARM64 execution is qualified in this round. Unsupported targets return the existing compilation failure outcome; the old continuation LLVM fallback is deleted. Catalog and single-function tests now exercise the same emitter and do not constitute independent implementation parity.

## Reproduction and qualification

The [retained evidence](../plan/evidence/cpp-cold-continuation-direct-mc-2026-10-03/README.md) binds 7,414 input identities, five fresh products, exact dependency/migrator identities, commands, environments, reports and terminal process groups. The source delta against the immediately preceding compiler generation is exactly `engine/cpp/src/native_codegen_program.cpp`. Build each policy with `scripts/maintenance/vj_build.sh -Dcpp-solution=<policy> -Doptimize=ReleaseFast`.

All 175 ordinary-source gates pass. Fresh focused native-codegen, shared-scheduler and strategy-call tests pass 3/3. An initial component driver selected a nonexistent target; that failed attempt is retained. The corrected driver selects actual registered targets, executes the nonempty CTest/JUnit matrix, and passes. It is not reported as a passing original attempt.

The first extended collector completed all five read cohorts, then its first write preflight failed before application creation because it supplied explicit read paths to a write contract that owns its mutation paths. The failed collector and logs remain unchanged. A separate corrected collector omits that setting, acquires five fresh write cohorts, and preserves the original read acquisition identity. Independent replay checks both origins and does not count the rejected attempt as an application or score.

Every scored application uses ordinary source compilation without source/artifact cache reuse. OS caches are not purged. Startup is the completion of the exact first qualified health response, followed by all workload paths. Resource queries retain observation lag and can affect subsequent readiness work. CPU/response measures the load interval, not all compilation or shutdown CPU. RSS high-water through load and before shutdown is not a full-lifetime peak. Diagnostic request spans and compiler timelines are disabled in scored cohorts.

Comparator: Node v24.14.1, Express 5.2.1, LLVM 18.1.8; Apple M4, 24 GiB, macOS 27.0.1 (26A434). Exact binary and dependency hashes are retained.

## Compilation workload correspondence

Six instrumented ordinary application processes retain the exact same ten requested continuation function IDs, order, counts, promotion flags and successful outcomes as the preceding generation. These are diagnostic phase costs, not application score values. Background optional jobs can differ with timing; their job count is not frozen or used to claim an equal compiler-work budget.

| Process | Before runtime compilation (ms) | After runtime compilation (ms) | Same requested continuation workload |
| --- | ---: | ---: | --- |
| 1 | 27.327916 | 3.788374 | Ten identical function admissions/outcomes |
| 2 | 27.222249 | 4.416333 | Ten identical function admissions/outcomes |
| 3 | 28.609708 | 3.654709 | Ten identical function admissions/outcomes |
| 4 | 29.710042 | 3.546543 | Ten identical function admissions/outcomes |
| 5 | 29.259542 | 3.572542 | Ten identical function admissions/outcomes |
| 6 | 29.938706 | 3.637876 | Ten identical function admissions/outcomes |

New maximum individual compilation calls are 0.563125–0.614625 ms. The compiler observer is bounded, optional and flushed at teardown; the two exclusive files retain process/epoch identity and completed lifecycle rows.

## Causal ordinary-application controls

Ten alternating before/after pairs for each policy retain 100,000 validated responses and 100 normal exits. The same current harness, application, dataset and 19 public-read paths run on both retained product generations, with c16 and 1,000 load responses per process. Only the compiler-owner source changes. These controls establish early-read effects, not sustained or language-wide gains.

Absolute columns are marginal medians with observed ranges. Ratios are medians of the ten within-pair after/before ratios with deterministic 95% percentile-bootstrap intervals (10,000 samples, seed 20260927). They are not quotients of marginal medians. Throughput improves above one; other costs improve below one. `Unresolved` means the interval includes one.

The native and tiered p95/CPU/throughput reductions have paired intervals wholly on the improvement side. Their startup-time intervals include one; this change does not establish a startup gain. The interpreter's small first-response movement is recorded, but that policy does not use the replaced compiler and it is not assigned a mechanism-level gain. Trace/AOT runtime controls do not establish an effect. All rows remain below.

### cpp-native-baseline

| Metric | Before median [range] | After median [range] | Paired after/before [95% CI] | Classification |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 46.474041 [40.192542–59.671291] | 47.137604 [41.390000–73.212584] | 1.000706 [0.855205, 1.351249] | Unresolved |
| All workload paths ready (ms) | 57.072520 [50.383417–70.382666] | 57.621646 [51.771875–89.631417] | 0.983847 [0.876789, 1.287341] | Unresolved |
| Validated responses/s | 9511.520911 [8596.006962–11450.534732] | 11702.819310 [10752.028252–12410.380146] | 1.197695 [1.136506, 1.294425] | Improved |
| p95 latency (ms) | 6.962854 [5.973125–7.438083] | 2.759521 [2.594041–3.255083] | 0.403608 [0.379842, 0.437994] | Improved |
| Load CPU/valid response (ms) | 0.229618 [0.192878–0.246062] | 0.188127 [0.182364–0.202582] | 0.834202 [0.799503, 0.894350] | Improved |
| End RSS (bytes) | 70295552.000000 [69730304.000000–71516160.000000] | 67436544.000000 [66846720.000000–67928064.000000] | 0.959000 [0.950941, 0.965983] | Improved |
| CPU through first health qualification (ms) | 47.595333 [39.067000–51.688500] | 47.830500 [43.912500–57.457791] | 1.001926 [0.948509, 1.159281] | Unresolved |
| CPU through all paths ready (ms) | 60.168708 [51.199041–66.321333] | 60.679312 [56.973583–79.485208] | 1.017841 [0.937041, 1.124605] | Unresolved |
| RSS high-water through load (bytes) | 70221824.000000 [69730304.000000–71450624.000000] | 67387392.000000 [66043904.000000–67862528.000000] | 0.959214 [0.945309, 0.966628] | Improved |
| RSS high-water before shutdown (bytes) | 70295552.000000 [69730304.000000–71516160.000000] | 67452928.000000 [66945024.000000–67928064.000000] | 0.959000 [0.951166, 0.965983] | Improved |

### cpp-typed-slot-interpreter

| Metric | Before median [range] | After median [range] | Paired after/before [95% CI] | Classification |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 47.065812 [45.800125–49.244083] | 46.271062 [41.179583–47.343375] | 0.954706 [0.929547, 0.987898] | Improved |
| All workload paths ready (ms) | 58.758541 [55.697875–61.822625] | 56.821833 [52.283125–61.829458] | 0.970160 [0.930846, 1.008712] | Unresolved |
| Validated responses/s | 14560.382108 [14187.164163–16473.424339] | 14816.134522 [13146.888542–16269.476943] | 1.003451 [0.936664, 1.056800] | Unresolved |
| p95 latency (ms) | 2.189042 [1.895459–2.374875] | 2.169750 [1.916291–2.552584] | 0.993261 [0.926612, 1.101080] | Unresolved |
| Load CPU/valid response (ms) | 0.083669 [0.076751–0.087844] | 0.083503 [0.077799–0.091682] | 0.990917 [0.966533, 1.052075] | Unresolved |
| End RSS (bytes) | 45252608.000000 [45154304.000000–45350912.000000] | 45056000.000000 [44892160.000000–45334528.000000] | 0.995473 [0.993135, 1.001085] | Unresolved |
| CPU through first health qualification (ms) | 40.692521 [39.616291–45.577375] | 40.651353 [39.099791–41.587375] | 0.986317 [0.949953, 1.008333] | Unresolved |
| CPU through all paths ready (ms) | 44.325833 [42.866583–49.034375] | 44.215708 [42.516875–45.271500] | 0.988395 [0.951006, 1.010862] | Unresolved |
| RSS high-water through load (bytes) | 45252608.000000 [45154304.000000–45350912.000000] | 45056000.000000 [44892160.000000–45334528.000000] | 0.995473 [0.993135, 1.001085] | Unresolved |
| RSS high-water before shutdown (bytes) | 45252608.000000 [45154304.000000–45350912.000000] | 45056000.000000 [44892160.000000–45334528.000000] | 0.995473 [0.993135, 1.001085] | Unresolved |

### cpp-tiered-jit

| Metric | Before median [range] | After median [range] | Paired after/before [95% CI] | Classification |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 46.839813 [44.752417–56.689250] | 46.774354 [43.948750–49.164625] | 0.999099 [0.954513, 1.046118] | Unresolved |
| All workload paths ready (ms) | 58.295667 [55.488833–67.167500] | 57.678271 [55.900417–60.831792] | 0.993551 [0.955442, 1.029831] | Unresolved |
| Validated responses/s | 9492.762081 [8789.850016–11381.452216] | 11922.198939 [10606.956572–12701.053711] | 1.260028 [1.130022, 1.332055] | Improved |
| p95 latency (ms) | 6.868771 [6.493916–7.277000] | 2.658313 [2.437292–3.163625] | 0.384883 [0.361838, 0.412347] | Improved |
| Load CPU/valid response (ms) | 0.228044 [0.190203–0.245512] | 0.185833 [0.174671–0.204978] | 0.814661 [0.770217, 0.901466] | Improved |
| End RSS (bytes) | 70639616.000000 [69369856.000000–71106560.000000] | 67723264.000000 [66109440.000000–68141056.000000] | 0.963040 [0.951891, 0.969849] | Improved |
| CPU through first health qualification (ms) | 46.127645 [44.073625–52.191083] | 46.260146 [45.610750–49.472750] | 1.018164 [0.958660, 1.045361] | Unresolved |
| CPU through all paths ready (ms) | 59.261604 [55.712791–64.681125] | 58.235937 [57.323666–65.552208] | 0.981420 [0.960390, 1.018179] | Unresolved |
| RSS high-water through load (bytes) | 70590464.000000 [69304320.000000–71090176.000000] | 67649536.000000 [65552384.000000–68108288.000000] | 0.963073 [0.951445, 0.970253] | Improved |
| RSS high-water before shutdown (bytes) | 70639616.000000 [69402624.000000–71106560.000000] | 67723264.000000 [66781184.000000–68141056.000000] | 0.962971 [0.952356, 0.969575] | Improved |

### cpp-trace-jit

| Metric | Before median [range] | After median [range] | Paired after/before [95% CI] | Classification |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 46.919375 [43.333708–55.730167] | 46.706709 [42.596666–51.508125] | 0.968081 [0.931934, 1.041231] | Unresolved |
| All workload paths ready (ms) | 57.937833 [55.508458–67.020458] | 60.142146 [53.133916–62.385000] | 0.997558 [0.932833, 1.066662] | Unresolved |
| Validated responses/s | 15389.351752 [11678.326249–15842.075545] | 15128.921919 [13592.874224–15532.733862] | 0.987835 [0.957319, 1.004803] | Unresolved |
| p95 latency (ms) | 2.041000 [1.961334–2.857958] | 2.073666 [1.998875–2.260583] | 1.015671 [0.982854, 1.045767] | Unresolved |
| Load CPU/valid response (ms) | 0.081438 [0.080260–0.099658] | 0.082524 [0.080687–0.085879] | 1.011024 [0.999064, 1.034972] | Unresolved |
| End RSS (bytes) | 45236224.000000 [45039616.000000–45432832.000000] | 45334528.000000 [45137920.000000–45432832.000000] | 1.002175 [0.998197, 1.005803] | Unresolved |
| CPU through first health qualification (ms) | 40.297145 [39.664750–43.831208] | 40.379333 [39.846208–41.969458] | 1.006440 [0.970962, 1.014911] | Unresolved |
| CPU through all paths ready (ms) | 43.744000 [43.175625–47.496083] | 44.127938 [43.295166–45.374500] | 1.008536 [0.971641, 1.020210] | Unresolved |
| RSS high-water through load (bytes) | 45236224.000000 [45039616.000000–45432832.000000] | 45334528.000000 [45137920.000000–45432832.000000] | 1.002175 [0.998197, 1.005803] | Unresolved |
| RSS high-water before shutdown (bytes) | 45236224.000000 [45039616.000000–45432832.000000] | 45334528.000000 [45137920.000000–45432832.000000] | 1.002175 [0.998197, 1.005803] | Unresolved |

### cpp-whole-program-aot

| Metric | Before median [range] | After median [range] | Paired after/before [95% CI] | Classification |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 76.243459 [72.423958–88.545000] | 77.238000 [73.300625–78.883917] | 1.009743 [0.969409, 1.029023] | Unresolved |
| All workload paths ready (ms) | 86.356459 [82.390708–98.326667] | 86.846480 [83.035625–89.012709] | 1.005293 [0.974804, 1.024382] | Unresolved |
| Validated responses/s | 15872.250028 [14401.284595–16766.344822] | 15777.472261 [15286.682780–16700.171386] | 0.993271 [0.963241, 1.055241] | Unresolved |
| p95 latency (ms) | 1.983958 [1.852250–2.243000] | 1.980084 [1.860000–2.053792] | 0.991821 [0.945920, 1.042561] | Unresolved |
| Load CPU/valid response (ms) | 0.079063 [0.075589–0.086118] | 0.079898 [0.075676–0.081747] | 1.011097 [0.960351, 1.037015] | Unresolved |
| End RSS (bytes) | 86573056.000000 [85344256.000000–87097344.000000] | 85942272.000000 [85442560.000000–86360064.000000] | 0.992902 [0.990406, 0.999809] | Improved |
| CPU through first health qualification (ms) | 71.775125 [69.630250–76.058833] | 70.581688 [69.596541–72.076291] | 0.979754 [0.959838, 1.007454] | Unresolved |
| CPU through all paths ready (ms) | 74.805979 [72.718083–79.220166] | 73.240728 [72.485583–75.077666] | 0.979400 [0.962155, 1.002448] | Unresolved |
| RSS high-water through load (bytes) | 86573056.000000 [85344256.000000–87097344.000000] | 85942272.000000 [85442560.000000–86360064.000000] | 0.992902 [0.990406, 0.999809] | Improved |
| RSS high-water before shutdown (bytes) | 86573056.000000 [85344256.000000–87097344.000000] | 85942272.000000 [85442560.000000–86360064.000000] | 0.992902 [0.990406, 0.999809] | Improved |
## Fresh Node comparisons

The early-load matrix contains 100 exact first-health proofs, 100,000 load response bodies/headers, 100 normal exits and 150 independently reconstructed bootstrap intervals. All paired startup and other median/interval gates pass, but three individual early-load ratios fail. These failures remain acceptance gaps; a median or another metric does not cancel them.

The separate longer matrix uses 120,000 qualified public reads and 10,000 authenticated category edits per process, ten alternating VJ/Node pairs per profile/policy at c16. Category edits perform ordinary login, deterministic per-client revision updates, exact response validation, database state checks before/after graceful exit, and a public read of persisted state. The two profiles retain 13 million measured-load response bodies/headers, 200 normal exits, 200 first-health proofs and 300 independently replayed bootstrap intervals. Health probes, path qualification, login and mutation warmups are additional requests outside that load count and timing interval. Their timing windows are kept separate from the early-load cohort.

Time, CPU and memory gates require the upper paired median interval at or below two; throughput requires the lower interval at or above 0.5. Every individual ratio is also retained. Full cross-runtime application differential parity remains incomplete, as the reports explicitly state; these sampled contracts do not qualify the entire application or language. Valid-artifact startup, complete lifetime resources and other platforms/profiles remain unknown.

### Early public reads: 1,000 responses/process

#### cpp-native-baseline

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 41.852834 [40.342541–55.555167] | 61.034646 [59.361167–92.260500] | 0.678724 [0.607386, 0.747238] | Pass |
| All workload paths ready (ms) | 48.907896 [47.042541–67.217042] | 69.996042 [67.882917–100.288000] | 0.689788 [0.642822, 0.767962] | Pass |
| Validated responses/s | 14644.324288 [9448.945439–16049.453631] | 11755.043763 [10122.857682–11943.013957] | 1.274827 [0.923434, 1.353187] | Pass |
| p95 latency (ms) | 2.198354 [1.949834–3.635417] | 2.231000 [2.135000–2.714583] | 1.002092 [0.908056, 1.397768] | Pass |
| Load CPU/valid response (ms) | 0.152439 [0.142402–0.220638] | 0.105017 [0.103763–0.120266] | 1.426846 [1.367057, 1.847246] | Pass |
| End RSS (bytes) | 67067904.000000 [65142784.000000–68468736.000000] | 93208576.000000 [88948736.000000–93634560.000000] | 0.721810 [0.716371, 0.755380] | Pass |
| CPU through first health qualification (ms) | 43.999416 [42.434166–53.745541] | 67.508499 [63.613000–90.038625] | 0.646901 [0.622024, 0.725500] | Pass |
| CPU through all paths ready (ms) | 53.890395 [52.081916–68.340458] | 75.846875 [71.617125–97.718958] | 0.718522 [0.685920, 0.788802] | Pass |
| RSS high-water through load (bytes) | 66846720.000000 [65093632.000000–68452352.000000] | 93208576.000000 [88948736.000000–93634560.000000] | 0.720318 [0.710718, 0.755012] | Pass |
| RSS high-water before shutdown (bytes) | 67092480.000000 [65159168.000000–68501504.000000] | 93208576.000000 [88948736.000000–93634560.000000] | 0.722073 [0.716707, 0.755380] | Pass |

#### cpp-typed-slot-interpreter

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 41.219251 [40.240500–48.052375] | 67.943000 [60.557583–76.945083] | 0.610097 [0.561755, 0.671782] | Pass |
| All workload paths ready (ms) | 48.140292 [46.654209–56.172875] | 77.974375 [69.421000–88.512917] | 0.623712 [0.573888, 0.679580] | Pass |
| Validated responses/s | 17628.231613 [14235.103409–18063.121470] | 10748.960154 [8218.139535–11930.196373] | 1.581273 [1.522349, 1.786277] | Pass |
| p95 latency (ms) | 1.806021 [1.750167–2.186833] | 2.416125 [2.145583–3.766959] | 0.775964 [0.631844, 0.827821] | Pass |
| Load CPU/valid response (ms) | 0.073063 [0.071612–0.086421] | 0.113570 [0.103683–0.140473] | 0.658252 [0.583416, 0.684410] | Pass |
| End RSS (bytes) | 44957696.000000 [44777472.000000–45137920.000000] | 89669632.000000 [88522752.000000–93945856.000000] | 0.501250 [0.479229, 0.506900] | Pass |
| CPU through first health qualification (ms) | 37.949917 [37.075791–41.380708] | 72.150479 [65.501833–83.937083] | 0.525539 [0.477476, 0.581283] | Pass |
| CPU through all paths ready (ms) | 40.792500 [39.730500–44.627750] | 81.247166 [73.733083–94.604166] | 0.501446 [0.453516, 0.553729] | Pass |
| RSS high-water through load (bytes) | 44957696.000000 [44777472.000000–45137920.000000] | 89669632.000000 [88522752.000000–93945856.000000] | 0.501250 [0.479229, 0.506900] | Pass |
| RSS high-water before shutdown (bytes) | 44957696.000000 [44777472.000000–45137920.000000] | 89669632.000000 [88522752.000000–93945856.000000] | 0.501250 [0.479229, 0.506900] | Pass |

#### cpp-tiered-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 40.996625 [39.897792–45.366125] | 61.554771 [59.022792–66.869625] | 0.668706 [0.641782, 0.691421] | Pass |
| All workload paths ready (ms) | 47.775646 [46.863042–56.393708] | 70.606437 [67.862833–75.650542] | 0.679044 [0.653920, 0.702598] | Pass |
| Validated responses/s | 15718.777421 [7160.618033–16429.724842] | 11384.114100 [9485.345004–12286.609846] | 1.367139 [1.291604, 1.456973] | Pass |
| p95 latency (ms) | 1.969229 [1.889000–9.711708] | 2.288813 [2.118125–2.897042] | 0.867306 [0.776614, 0.962643] | Pass |
| Load CPU/valid response (ms) | 0.145110 [0.139689–0.240930] | 0.108608 [0.100800–0.120098] | 1.353752 [1.283243, 1.417457] | Pass |
| End RSS (bytes) | 67149824.000000 [65814528.000000–68403200.000000] | 93028352.000000 [88211456.000000–93650944.000000] | 0.721497 [0.716150, 0.752077] | Pass |
| CPU through first health qualification (ms) | 42.206728 [41.285583–45.040083] | 67.090041 [64.998083–76.065583] | 0.633263 [0.602638, 0.648780] | Pass |
| CPU through all paths ready (ms) | 51.913041 [50.961625–57.923666] | 75.471146 [73.085541–84.059041] | 0.686218 [0.657199, 0.705103] | Pass |
| RSS high-water through load (bytes) | 67117056.000000 [65503232.000000–68337664.000000] | 93028352.000000 [88211456.000000–93650944.000000] | 0.721322 [0.715281, 0.751523] | Pass |
| RSS high-water before shutdown (bytes) | 67198976.000000 [66109440.000000–68468736.000000] | 93028352.000000 [88211456.000000–93650944.000000] | 0.722112 [0.716246, 0.752077] | Pass |

#### cpp-trace-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 41.002688 [39.926917–41.543333] | 60.068041 [59.229542–64.927042] | 0.678170 [0.651662, 0.688916] | Pass |
| All workload paths ready (ms) | 47.860729 [46.435917–50.190875] | 68.844646 [68.202167–74.588917] | 0.688088 [0.658508, 0.699829] | Pass |
| Validated responses/s | 17334.648506 [16230.659222–17558.645877] | 11697.807675 [10865.967755–12115.949687] | 1.488466 [1.422119, 1.526815] | Pass |
| p95 latency (ms) | 1.832750 [1.796667–1.960042] | 2.212396 [2.154417–2.663667] | 0.824054 [0.770472, 0.852357] | Pass |
| Load CPU/valid response (ms) | 0.074095 [0.073091–0.077839] | 0.105168 [0.101975–0.113375] | 0.699583 [0.690579, 0.726723] | Pass |
| End RSS (bytes) | 45039616.000000 [44810240.000000–45416448.000000] | 93249536.000000 [88784896.000000–93601792.000000] | 0.485604 [0.481514, 0.506822] | Pass |
| CPU through first health qualification (ms) | 37.705895 [36.783166–39.058291] | 66.284687 [64.316166–71.576416] | 0.567573 [0.556748, 0.576428] | Pass |
| CPU through all paths ready (ms) | 40.763896 [39.739708–41.965166] | 74.364146 [72.537250–81.118250] | 0.546338 [0.537601, 0.552258] | Pass |
| RSS high-water through load (bytes) | 45039616.000000 [44810240.000000–45416448.000000] | 93249536.000000 [88784896.000000–93601792.000000] | 0.485604 [0.481514, 0.506822] | Pass |
| RSS high-water before shutdown (bytes) | 45039616.000000 [44810240.000000–45416448.000000] | 93249536.000000 [88784896.000000–93601792.000000] | 0.485604 [0.481514, 0.506822] | Pass |

#### cpp-whole-program-aot

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 69.541438 [68.366959–80.433667] | 60.964895 [59.651208–71.741250] | 1.137308 [1.126948, 1.155049] | Pass |
| All workload paths ready (ms) | 75.664604 [74.300625–91.531792] | 69.911479 [67.865250–86.766042] | 1.080541 [1.069685, 1.099093] | Pass |
| Validated responses/s | 17965.008449 [10622.368952–18327.367806] | 11662.853184 [8966.050078–12157.444991] | 1.524025 [1.482522, 1.560171] | Pass |
| p95 latency (ms) | 1.771750 [1.729875–3.487916] | 2.248771 [2.078750–3.141000] | 0.806091 [0.762886, 0.838415] | Pass |
| Load CPU/valid response (ms) | 0.072048 [0.070659–0.093129] | 0.105933 [0.101703–0.137957] | 0.678696 [0.667148, 0.695816] | Pass |
| End RSS (bytes) | 85696512.000000 [84623360.000000–86900736.000000] | 89128960.000000 [88506368.000000–93552640.000000] | 0.954156 [0.930020, 0.965198] | Pass |
| CPU through first health qualification (ms) | 67.104062 [65.488541–74.086875] | 65.428124 [63.807833–78.548333] | 1.016546 [0.988020, 1.040623] | Pass |
| CPU through all paths ready (ms) | 69.671270 [67.943250–77.941166] | 73.751958 [71.730166–92.154958] | 0.937269 [0.909522, 0.960088] | Pass |
| RSS high-water through load (bytes) | 85696512.000000 [84623360.000000–86900736.000000] | 89128960.000000 [88506368.000000–93552640.000000] | 0.954156 [0.930020, 0.965198] | Pass |
| RSS high-water before shutdown (bytes) | 85696512.000000 [84623360.000000–86900736.000000] | 89128960.000000 [88506368.000000–93552640.000000] | 0.954156 [0.930020, 0.965198] | Pass |

### Extended public reads: 120,000 responses/process

#### cpp-native-baseline

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 41.341854 [39.892208–47.722584] | 60.901417 [60.036375–67.817583] | 0.675784 [0.666314, 0.728909] | Pass |
| All workload paths ready (ms) | 48.773291 [47.337750–55.529709] | 70.832479 [69.632541–77.783375] | 0.686969 [0.674703, 0.733334] | Pass |
| Validated responses/s | 20725.373629 [20497.067991–20883.323394] | 16405.323119 [15916.016486–16477.563925] | 1.268224 [1.259131, 1.279095] | Pass |
| p95 latency (ms) | 1.536230 [1.530541–1.543208] | 1.710875 [1.702125–1.739500] | 0.898214 [0.892118, 0.899593] | Pass |
| Load CPU/valid response (ms) | 0.064888 [0.064320–0.065310] | 0.062674 [0.062275–0.064340] | 1.031554 [1.021393, 1.037907] | Pass |
| End RSS (bytes) | 68984832.000000 [68501504.000000–69632000.000000] | 114622464.000000 [114245632.000000–125976576.000000] | 0.601817 [0.599913, 0.604719] | Pass |
| CPU through first health qualification (ms) | 43.337500 [42.232125–50.160375] | 66.231687 [64.422333–67.466250] | 0.663049 [0.641133, 0.691879] | Pass |
| CPU through all paths ready (ms) | 53.529583 [52.207083–61.294166] | 73.941000 [72.079166–75.288791] | 0.733825 [0.711497, 0.759618] | Pass |
| RSS high-water through load (bytes) | 68984832.000000 [68501504.000000–69632000.000000] | 114622464.000000 [114245632.000000–125976576.000000] | 0.601817 [0.599913, 0.604719] | Pass |
| RSS high-water before shutdown (bytes) | 68984832.000000 [68501504.000000–69632000.000000] | 114622464.000000 [114245632.000000–125976576.000000] | 0.601817 [0.599913, 0.604719] | Pass |

#### cpp-typed-slot-interpreter

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 43.930625 [39.124583–71.643500] | 65.577916 [60.123167–99.564291] | 0.677019 [0.602249, 0.733003] | Pass |
| All workload paths ready (ms) | 51.438874 [46.031750–78.663042] | 75.305875 [69.748625–110.160416] | 0.692887 [0.611617, 0.732912] | Pass |
| Validated responses/s | 18972.125378 [18135.786486–19070.449478] | 16435.700383 [16117.231278–16623.295738] | 1.152217 [1.138901, 1.161044] | Pass |
| p95 latency (ms) | 1.686084 [1.679375–1.695333] | 1.704063 [1.679958–1.724625] | 0.991382 [0.982331, 0.997009] | Pass |
| Load CPU/valid response (ms) | 0.068312 [0.067841–0.069247] | 0.062496 [0.061947–0.063190] | 1.092212 [1.086400, 1.103651] | Pass |
| End RSS (bytes) | 45604864.000000 [45514752.000000–45711360.000000] | 114778112.000000 [114311168.000000–126205952.000000] | 0.396802 [0.379219, 0.398172] | Pass |
| CPU through first health qualification (ms) | 38.266729 [37.668083–43.690541] | 68.415708 [65.480875–75.190916] | 0.562664 [0.549980, 0.575253] | Pass |
| CPU through all paths ready (ms) | 40.867500 [40.222041–46.409375] | 76.237145 [73.101083–83.746958] | 0.540451 [0.528131, 0.550010] | Pass |
| RSS high-water through load (bytes) | 45604864.000000 [45514752.000000–45711360.000000] | 114778112.000000 [114311168.000000–126205952.000000] | 0.396802 [0.379219, 0.398172] | Pass |
| RSS high-water before shutdown (bytes) | 45604864.000000 [45514752.000000–45711360.000000] | 114778112.000000 [114311168.000000–126205952.000000] | 0.396802 [0.379219, 0.398172] | Pass |

#### cpp-tiered-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 45.762104 [39.173375–49.853708] | 64.771729 [59.427166–73.683042] | 0.700034 [0.674983, 0.743169] | Pass |
| All workload paths ready (ms) | 53.191938 [46.679042–61.558916] | 74.052521 [69.150541–83.551334] | 0.727876 [0.686417, 0.746168] | Pass |
| Validated responses/s | 20788.683532 [20327.957432–20880.132227] | 16481.022191 [16286.775831–16562.948581] | 1.261326 [1.239148, 1.266867] | Pass |
| p95 latency (ms) | 1.532083 [1.522167–1.548917] | 1.703229 [1.694958–1.716250] | 0.899801 [0.895919, 0.906225] | Pass |
| Load CPU/valid response (ms) | 0.066924 [0.066416–0.068006] | 0.062444 [0.062130–0.062746] | 1.072150 [1.066185, 1.082010] | Pass |
| End RSS (bytes) | 83173376.000000 [82395136.000000–83869696.000000] | 114302976.000000 [110100480.000000–125943808.000000] | 0.726939 [0.691696, 0.733381] | Pass |
| CPU through first health qualification (ms) | 44.189458 [40.460916–45.258291] | 68.342958 [66.527875–71.552583] | 0.647341 [0.630907, 0.659267] | Pass |
| CPU through all paths ready (ms) | 54.057645 [50.576375–57.093916] | 76.170146 [74.421208–79.490625] | 0.716936 [0.695043, 0.721923] | Pass |
| RSS high-water through load (bytes) | 83173376.000000 [82395136.000000–83869696.000000] | 114302976.000000 [110100480.000000–125943808.000000] | 0.726939 [0.691696, 0.733381] | Pass |
| RSS high-water before shutdown (bytes) | 83173376.000000 [82395136.000000–83869696.000000] | 114302976.000000 [110100480.000000–125943808.000000] | 0.726939 [0.691696, 0.733381] | Pass |

#### cpp-trace-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 45.520333 [42.954500–49.390000] | 60.933229 [59.366208–67.815084] | 0.748709 [0.702828, 0.769566] | Pass |
| All workload paths ready (ms) | 52.607417 [49.652916–59.294458] | 70.621250 [69.360666–77.436750] | 0.744274 [0.699755, 0.766633] | Pass |
| Validated responses/s | 18450.246183 [18200.919611–18531.092540] | 16484.014032 [16163.260876–16529.025416] | 1.122508 [1.112318, 1.127359] | Pass |
| p95 latency (ms) | 1.729770 [1.718041–1.742333] | 1.703063 [1.698292–1.723500] | 1.015640 [1.009977, 1.019883] | Pass |
| Load CPU/valid response (ms) | 0.069823 [0.069565–0.070305] | 0.062429 [0.062212–0.063148] | 1.117353 [1.113039, 1.121832] | Pass |
| End RSS (bytes) | 45793280.000000 [45596672.000000–45973504.000000] | 114638848.000000 [113999872.000000–115949568.000000] | 0.398971 [0.398361, 0.401058] | Pass |
| CPU through first health qualification (ms) | 38.858228 [38.131166–41.496416] | 66.819249 [65.411250–69.810208] | 0.583120 [0.564822, 0.601767] | Pass |
| CPU through all paths ready (ms) | 41.452416 [40.593125–44.308666] | 74.471103 [73.172416–77.689625] | 0.557695 [0.540101, 0.577847] | Pass |
| RSS high-water through load (bytes) | 45793280.000000 [45596672.000000–45973504.000000] | 114638848.000000 [113999872.000000–115949568.000000] | 0.398971 [0.398361, 0.401058] | Pass |
| RSS high-water before shutdown (bytes) | 45793280.000000 [45596672.000000–45973504.000000] | 114638848.000000 [113999872.000000–115949568.000000] | 0.398971 [0.398361, 0.401058] | Pass |

#### cpp-whole-program-aot

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 71.265583 [69.876375–85.031084] | 61.183959 [59.309458–66.161792] | 1.169402 [1.152605, 1.200564] | Pass |
| All workload paths ready (ms) | 78.081500 [76.688541–94.681375] | 70.909396 [69.052667–76.369792] | 1.106666 [1.090534, 1.132337] | Pass |
| Validated responses/s | 19306.514003 [18716.109220–19409.395939] | 16460.807381 [15943.838801–16596.461617] | 1.170671 [1.160675, 1.178854] | Pass |
| p95 latency (ms) | 1.661104 [1.654584–1.676958] | 1.703896 [1.695084–1.740000] | 0.973875 [0.967491, 0.979510] | Pass |
| Load CPU/valid response (ms) | 0.067217 [0.066785–0.068511] | 0.062498 [0.062031–0.064167] | 1.077369 [1.067695, 1.080300] | Pass |
| End RSS (bytes) | 84918272.000000 [83509248.000000–85622784.000000] | 114606080.000000 [109887488.000000–114933760.000000] | 0.740960 [0.737450, 0.744857] | Pass |
| CPU through first health qualification (ms) | 68.079854 [66.871250–74.594666] | 67.082313 [66.062000–75.177458] | 1.005046 [0.994683, 1.022096] | Pass |
| CPU through all paths ready (ms) | 70.483021 [69.163000–77.147541] | 74.899083 [73.758750–84.250916] | 0.932956 [0.919845, 0.948829] | Pass |
| RSS high-water through load (bytes) | 86237184.000000 [84951040.000000–87064576.000000] | 114606080.000000 [109920256.000000–114933760.000000] | 0.752321 [0.749176, 0.756000] | Pass |
| RSS high-water before shutdown (bytes) | 86237184.000000 [84951040.000000–87064576.000000] | 114606080.000000 [109920256.000000–114933760.000000] | 0.752321 [0.749176, 0.756000] | Pass |

### Persisted category edits: 10,000 responses/process

#### cpp-native-baseline

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 40.705958 [39.861291–45.808000] | 61.313729 [59.190916–67.748208] | 0.672429 [0.636661, 0.679135] | Pass |
| All workload paths ready (ms) | 97.363958 [95.697791–105.013042] | 133.418250 [130.646625–143.981417] | 0.728579 [0.711947, 0.741409] | Pass |
| Validated responses/s | 3924.580044 [3469.124854–4036.780724] | 3288.307868 [2655.862029–3318.299317] | 1.196668 [1.155719, 1.212999] | Pass |
| p95 latency (ms) | 4.671312 [4.528125–6.706958] | 8.475958 [8.366542–11.240917] | 0.546667 [0.539841, 0.599853] | Pass |
| Load CPU/valid response (ms) | 0.318577 [0.315462–0.344341] | 0.281639 [0.279218–0.317617] | 1.134296 [1.121297, 1.158927] | Pass |
| End RSS (bytes) | 73457664.000000 [72122368.000000–74383360.000000] | 99762176.000000 [99401728.000000–100024320.000000] | 0.736989 [0.727911, 0.741289] | Pass |
| CPU through first health qualification (ms) | 42.565541 [41.087500–43.678458] | 65.082354 [63.637333–73.038083] | 0.651179 [0.620228, 0.668803] | Pass |
| CPU through all paths ready (ms) | 117.977604 [106.714875–119.693291] | 139.145041 [136.662750–151.793833] | 0.836626 [0.781690, 0.855571] | Pass |
| RSS high-water through load (bytes) | 73457664.000000 [72122368.000000–74383360.000000] | 99762176.000000 [99401728.000000–100024320.000000] | 0.736989 [0.727911, 0.741289] | Pass |
| RSS high-water before shutdown (bytes) | 73506816.000000 [72155136.000000–74465280.000000] | 99786752.000000 [99418112.000000–100073472.000000] | 0.737546 [0.728127, 0.741621] | Pass |

#### cpp-typed-slot-interpreter

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 41.326791 [40.046709–47.425167] | 61.068708 [58.623792–61.723417] | 0.679717 [0.674209, 0.694172] | Pass |
| All workload paths ready (ms) | 96.693312 [94.575459–121.499500] | 134.316480 [132.499750–153.334292] | 0.721177 [0.708343, 0.726310] | Pass |
| Validated responses/s | 3849.214810 [3710.762800–3890.370589] | 3282.224074 [3194.074524–3326.631050] | 1.171517 [1.140966, 1.185230] | Pass |
| p95 latency (ms) | 4.755916 [4.703625–4.893500] | 8.497563 [8.349917–8.675792] | 0.561174 [0.555825, 0.565699] | Pass |
| Load CPU/valid response (ms) | 0.328827 [0.326070–0.335575] | 0.282650 [0.279759–0.284612] | 1.161025 [1.158785, 1.175093] | Pass |
| End RSS (bytes) | 45105152.000000 [45006848.000000–45285376.000000] | 99655680.000000 [98910208.000000–99958784.000000] | 0.453096 [0.452172, 0.454605] | Pass |
| CPU through first health qualification (ms) | 37.637479 [37.156291–41.630875] | 65.105687 [63.380750–69.111291] | 0.575100 [0.571277, 0.593486] | Pass |
| CPU through all paths ready (ms) | 87.409125 [86.603166–97.066333] | 140.791478 [137.978958–145.300625] | 0.622310 [0.618353, 0.629724] | Pass |
| RSS high-water through load (bytes) | 45105152.000000 [45006848.000000–45285376.000000] | 99680256.000000 [98910208.000000–99958784.000000] | 0.453096 [0.452172, 0.454381] | Pass |
| RSS high-water before shutdown (bytes) | 45187072.000000 [45088768.000000–45383680.000000] | 99696640.000000 [98959360.000000–100024320.000000] | 0.453776 [0.452545, 0.455367] | Pass |

#### cpp-tiered-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 41.128938 [39.898417–44.980000] | 60.675708 [59.155500–61.552417] | 0.674220 [0.667141, 0.685934] | Pass |
| All workload paths ready (ms) | 97.269958 [96.351500–104.222542] | 136.114854 [135.255917–138.791459] | 0.713212 [0.710310, 0.719620] | Pass |
| Validated responses/s | 3937.246238 [3738.634551–3998.817150] | 3247.132067 [3155.369569–3284.039805] | 1.209394 [1.184436, 1.231002] | Pass |
| p95 latency (ms) | 4.734291 [4.589000–5.055417] | 8.559687 [8.488500–8.666292] | 0.551302 [0.539943, 0.556380] | Pass |
| Load CPU/valid response (ms) | 0.347062 [0.345404–0.357695] | 0.286273 [0.284015–0.291188] | 1.212567 [1.200433, 1.225113] | Pass |
| End RSS (bytes) | 95944704.000000 [94470144.000000–96337920.000000] | 99581952.000000 [98795520.000000–99909632.000000] | 0.962516 [0.957089, 0.966311] | Pass |
| CPU through first health qualification (ms) | 42.555291 [41.250875–46.613375] | 65.998271 [65.193958–67.675083] | 0.635876 [0.629169, 0.649401] | Pass |
| CPU through all paths ready (ms) | 105.771333 [104.584125–115.074333] | 143.730271 [142.619083–144.683000] | 0.735757 [0.729947, 0.740741] | Pass |
| RSS high-water through load (bytes) | 95944704.000000 [94470144.000000–96337920.000000] | 99581952.000000 [98795520.000000–99909632.000000] | 0.962516 [0.957089, 0.966311] | Pass |
| RSS high-water before shutdown (bytes) | 95944704.000000 [94470144.000000–96337920.000000] | 99631104.000000 [98828288.000000–99958784.000000] | 0.962122 [0.956752, 0.965993] | Pass |

#### cpp-trace-jit

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 41.349083 [40.714750–45.216792] | 61.016646 [60.421917–66.456458] | 0.679379 [0.624252, 0.684764] | Pass |
| All workload paths ready (ms) | 98.062938 [96.378417–104.940250] | 137.726626 [135.159958–149.091667] | 0.717975 [0.683308, 0.735768] | Pass |
| Validated responses/s | 3737.305105 [3422.744841–3811.781473] | 3195.390265 [3039.286386–3250.096819] | 1.160750 [1.128738, 1.194862] | Pass |
| p95 latency (ms) | 4.921417 [4.748958–5.551042] | 8.623104 [8.555916–9.103208] | 0.567568 [0.550992, 0.573628] | Pass |
| Load CPU/valid response (ms) | 0.337019 [0.333555–0.353723] | 0.288705 [0.285476–0.292497] | 1.171781 [1.156519, 1.192704] | Pass |
| End RSS (bytes) | 45211648.000000 [45105152.000000–45547520.000000] | 99557376.000000 [99319808.000000–99860480.000000] | 0.453806 [0.453514, 0.454725] | Pass |
| CPU through first health qualification (ms) | 38.742520 [37.847208–40.748750] | 67.575750 [65.091458–73.249208] | 0.576051 [0.553550, 0.587899] | Pass |
| CPU through all paths ready (ms) | 90.136145 [88.401208–92.263250] | 146.995999 [142.238541–154.408416] | 0.615473 [0.598276, 0.626296] | Pass |
| RSS high-water through load (bytes) | 45211648.000000 [45105152.000000–45547520.000000] | 99557376.000000 [99319808.000000–99860480.000000] | 0.453806 [0.453514, 0.454725] | Pass |
| RSS high-water before shutdown (bytes) | 45268992.000000 [45187072.000000–45613056.000000] | 99647488.000000 [99385344.000000–99926016.000000] | 0.454291 [0.453842, 0.454980] | Pass |

#### cpp-whole-program-aot

| Metric | VJ median [range] | Node median [range] | Paired VJ/Node [95% CI] | Gate |
| --- | ---: | ---: | ---: | --- |
| First qualified response (ms) | 73.859042 [70.492250–98.493209] | 63.652104 [59.734667–102.917584] | 1.164706 [1.081122, 1.209810] | Pass |
| All workload paths ready (ms) | 132.652375 [127.857791–160.419834] | 140.296084 [135.154958–182.622250] | 0.930784 [0.903385, 0.953659] | Pass |
| Validated responses/s | 3798.154397 [3597.580466–3850.994744] | 3155.922144 [3072.588600–3199.563324] | 1.195706 [1.172550, 1.219256] | Pass |
| p95 latency (ms) | 4.818499 [4.717291–5.036000] | 8.719125 [8.665959–8.775792] | 0.554072 [0.547441, 0.565436] | Pass |
| Load CPU/valid response (ms) | 0.329756 [0.324760–0.334500] | 0.292917 [0.289417–0.299499] | 1.134267 [1.114688, 1.139789] | Pass |
| End RSS (bytes) | 85024768.000000 [83640320.000000–86999040.000000] | 99672064.000000 [99237888.000000–99844096.000000] | 0.852627 [0.843434, 0.860618] | Pass |
| CPU through first health qualification (ms) | 69.977312 [68.129666–81.199083] | 67.840604 [66.461000–78.348125] | 1.034209 [1.010949, 1.038865] | Pass |
| CPU through all paths ready (ms) | 121.922687 [120.836750–134.680333] | 147.750728 [145.478041–160.775083] | 0.828085 [0.810699, 0.839116] | Pass |
| RSS high-water through load (bytes) | 86441984.000000 [85082112.000000–87031808.000000] | 99672064.000000 [99237888.000000–99844096.000000] | 0.866838 [0.857891, 0.873724] | Pass |
| RSS high-water before shutdown (bytes) | 86441984.000000 [85082112.000000–87031808.000000] | 99713024.000000 [99270656.000000–99893248.000000] | 0.866483 [0.857469, 0.873724] | Pass |

## Unresolved individual gates

| Cohort | Profile | Policy | Metric | Pair | VJ | Node | VJ/Node |
| --- | --- | --- | --- | ---: | ---: | ---: | ---: |
| Early | public-read | cpp-native-baseline | Load CPU/valid response (ms) | 9 | 0.220638 | 0.103763 | 2.126362 |
| Early | public-read | cpp-tiered-jit | p95 latency (ms) | 1 | 9.711708 | 2.450875 | 3.962547 |
| Early | public-read | cpp-tiered-jit | Load CPU/valid response (ms) | 1 | 0.240930 | 0.108010 | 2.230630 |

Extended individual gates: 1000 passed, 0 failed. Early individual gates: 497 passed, 3 failed. No rows are discarded or reclassified by the result writer.
## Remaining owner and next gate

The combined diagnostic still observes 107.995–158.134 ms of background compilation CPU per early-load process. Every response overlaps some background work. That correlation cannot discriminate slow requests or establish contention as the remaining latency cause. Scalar preparation/publication remains small. The synchronous continuation root is replaced and its reduction is confirmed; the remaining CPU/tail mechanism must be measured on the current generation rather than attributed by assumption.

The next evidence-driven investigation must separate native scalar validation/root-map work, LLVM emission/materialization, worker scheduling and client/runtime pauses, especially around retained early-load outliers. Repeated validation and liveness of already compiled functions are source-level candidates, not yet quantified bottlenecks. Do not change thresholds, cancel more compiler work, prewarm a special application, or suppress failures to improve a short score.

Keep the broader goal active until representative semantic contracts, normal artifact startup and complete resource/lifecycle boundaries are qualified. This component demonstrates a mature compiler mechanism with a measured application effect; it does not establish that all VJ bottlenecks are resolved.
