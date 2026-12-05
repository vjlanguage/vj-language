# Five C++ Policy Results: Connection-Owned Compiled SQL

Status: scoped-qualified on macOS ARM64. All five selected ReleaseFast C++ policies pass the initial 2x metric gates on the fixed nineteen-route read and authenticated category-edit workloads. The overall language goal remains active. No Rust/Cargo code was changed.

## Product and evidence contract

Products run ordinary `vj run vjblog/api.vj`, retain complete static checking before effects, and disable source artifact reuse and all diagnostic observation. Cold source means a fresh child without VJ source-artifact reuse; OS page caches are not purged. Fixture provisioning and migration are excluded from both startup measurements. First valid response includes process launch and normal source preparation; all-path readiness includes validated warmup. Polling resolution remains part of these measurements.

The reference is Node v24.14.1 with Express 5.2.1 and synchronous DatabaseSync, on the same isolated fixed fixtures and independent response oracles. Node normally retains four prepared read statements; its general query helpers prepare per operation. VJ now retains bounded connection-owned compiled SQL through its ordinary query API. Both execute each request against current data. No request/response retention, SQL-specific preload or prepared benchmark route is used.

Host: macOS 27.0.1 (26A434), ARM64, Apple M4, 24 GiB. Five builds use `scripts/maintenance/vj_build.sh -Dcpp-solution=<policy> -Doptimize=ReleaseFast`. Exact commands, build info, target, source hashes and product hashes are retained. This dirty worktree is identified by 7,366 source/build/workload hashes, 124 product hashes and 109 resource hashes; no new commit or push is implied.

The repository build default remains legacy. These results qualify the selected products, not that default. The AOT policy compiles eligible subsets and hot continuations; complete application AOT and valid-artifact hot startup are unqualified. Full language/application parity, peak memory, additional workloads/platforms, concurrency scaling and multi-hour stability remain open. End RSS is not peak RSS. Closed-loop throughput at concurrency sixteen is not a maximum-capacity measurement.

## Correctness and causal control

Five ReleaseFast builds, fifteen route smoke checks and one hundred ordinary-source gates pass. Three assertion-active Debug components pass: SQLite connection, worker queue and database task service. They pass again with schema-2 observation enabled, recording 26 complete connection lifecycles. Additional regression cases cover parameter isolation, constraint-error recovery, schema replacement, detached rows, eviction pressure, oversized SQL and allocation-free C++ close/destruction. Read-only C++ review reports no blocking findings. A later correctness-only supplement, using unchanged production SQL sources, passes five assertion-active Debug database CTests, four successive C++ admission allocation failures, exact 64-entry LRU and charge-derived 2 MiB retention boundaries, oversized retirement, and binding-error recovery. SQLite C allocator fault injection and additional platforms remain unqualified. [Qualification commands and raw counters](../plan/evidence/cpp-sqlite-statement-owner-qualification-2026-10-03/README.md) (unavailable). These tests do not establish additional performance gains.

Three separate instrumented nineteen-route acquisitions validate 120,000 responses. Each executes 56,874 queries/resets and twenty explicit prepare/finalize calls. SQLite automatic recompile work remains in step and is not counted as an explicit preparation. Instrumentation density changes, so those CPU intervals do not score performance.

Twenty alternating retained/current native pairs validate 4,800,000 responses. The only frozen source changes are sqlite_connection.cpp, sqlite_cost_profile.hpp and sqlite_connection_test.cpp. CPU per response improves from 0.084250 to 0.065667 ms; paired ratio 0.779368 [0.777338, 0.780863]. Throughput improves from 17,413.366 to 20,408.996 responses/s; ratio 1.172317 [1.170869, 1.176487]. p95 improves from 1.855396 to 1.553271 ms; ratio 0.836931 [0.834741, 0.838695]. Startup and end-RSS intervals contain one, so neither is an established improvement. This isolates the native owner replacement; other policies receive fresh Node qualification, not independent predecessor controls.

## Five-policy measurement matrix

The two formal acquisitions validate 13,000,000 responses and 200 normally/gracefully terminated children. Each policy has ten alternating VJ/Node pairs per workload, concurrency sixteen: 120,000 requests per read child and 10,000 per mutation child. Read coverage is all nineteen original public routes, including expected 404 responses, on populated-response-contract-v2. Authenticated-category-edit-v1 additionally verifies persisted writes. Read and mutation results are separate; an advantage in one metric does not offset a failure in another. All 600 individual ratio checks and 60 paired-median/interval gates pass.

Each table reports absolute medians and complete min–max ranges plus paired VJ/Node ratio medians and bootstrap 95% intervals. Lower is better except throughput. Bootstrap resamples ten pairs 10,000 times with seed 20261002. Paired ratio medians need not equal quotients of absolute medians.

## Nineteen-route reads

### `cpp-native-baseline`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 45.656312 (43.364584–46.057625) | 61.145146 (60.102500–117.800000) | 0.749093 [0.723826, 0.755757] |
| All sampled routes ready, ms | 51.438105 (48.820750–52.206833) | 69.152271 (67.804000–125.773666) | 0.743567 [0.721124, 0.750392] |
| Throughput, responses/s | 20604.369143 (20413.880075–20714.985045) | 16713.296894 (16643.420298–16777.766942) | 1.235218 [1.227900, 1.236598] |
| p95, ms | 1.543188 (1.534875–1.552208) | 1.688687 (1.684375–1.696083) | 0.911864 [0.910154, 0.916759] |
| CPU per valid response, ms | 0.065125 (0.064833–0.065750) | 0.061542 (0.061417–0.061917) | 1.057435 [1.054770, 1.062962] |
| End RSS, bytes | 85524480.000000 (84328448.000000–86097920.000000) | 114827264.000000 (114360320.000000–126320640.000000) | 0.738280 [0.678971, 0.747297] |

[Raw report](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/cpp-native-baseline.longer-extended-public-read.json) (unavailable).

### `cpp-typed-slot-interpreter`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 44.488604 (43.303584–46.109959) | 61.387333 (59.117708–66.582625) | 0.743574 [0.704412, 0.748776] |
| All sampled routes ready, ms | 50.060604 (49.097875–51.120334) | 69.033771 (66.530917–74.570958) | 0.725977 [0.706578, 0.737713] |
| Throughput, responses/s | 18753.572119 (18610.040140–18837.732323) | 16695.075319 (16625.227804–16757.640873) | 1.122285 [1.117918, 1.127884] |
| p95, ms | 1.707604 (1.700958–1.720458) | 1.689479 (1.683792–1.699792) | 1.012175 [1.006948, 1.014649] |
| CPU per valid response, ms | 0.068958 (0.068667–0.069500) | 0.061667 (0.061250–0.061917) | 1.117886 [1.113514, 1.127027] |
| End RSS, bytes | 45703168.000000 (45367296.000000–45989888.000000) | 114696192.000000 (114327552.000000–126287872.000000) | 0.398316 [0.362087, 0.400800] |

[Raw report](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/cpp-typed-slot-interpreter.longer-extended-public-read.json) (unavailable).

### `cpp-tiered-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 44.997646 (40.716583–45.860959) | 61.617688 (58.804458–63.882041) | 0.736391 [0.703677, 0.743767] |
| All sampled routes ready, ms | 50.641250 (48.890542–51.472209) | 69.792812 (66.889625–71.593625) | 0.730456 [0.709399, 0.736944] |
| Throughput, responses/s | 20509.525857 (20332.567092–20604.428478) | 16699.961798 (16641.581216–16775.688056) | 1.227157 [1.223759, 1.231054] |
| p95, ms | 1.546083 (1.539583–1.557375) | 1.689979 (1.681833–1.697000) | 0.916954 [0.913858, 0.918571] |
| CPU per valid response, ms | 0.067583 (0.067333–0.067917) | 0.061667 (0.061417–0.061917) | 1.096620 [1.094727, 1.097973] |
| End RSS, bytes | 97476608.000000 (96567296.000000–98648064.000000) | 114540544.000000 (114016256.000000–125861888.000000) | 0.850283 [0.844483, 0.857975] |

[Raw report](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/cpp-tiered-jit.longer-extended-public-read.json) (unavailable).

### `cpp-trace-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 45.641542 (43.492875–50.661083) | 61.588229 (58.437084–98.912958) | 0.727432 [0.695586, 0.753912] |
| All sampled routes ready, ms | 50.798604 (48.523209–55.573667) | 69.759959 (66.610125–105.926333) | 0.726453 [0.688972, 0.742334] |
| Throughput, responses/s | 18341.134975 (18238.806044–18414.437871) | 16736.154066 (16619.115608–16890.695449) | 1.096404 [1.091291, 1.100344] |
| p95, ms | 1.744667 (1.737167–1.751916) | 1.685771 (1.650292–1.698833) | 1.033564 [1.030316, 1.038160] |
| CPU per valid response, ms | 0.070292 (0.069833–0.070833) | 0.061500 (0.061000–0.062000) | 1.142953 [1.137063, 1.148477] |
| End RSS, bytes | 45752320.000000 (45629440.000000–46333952.000000) | 114589696.000000 (109772800.000000–125747200.000000) | 0.400773 [0.397762, 0.405953] |

[Raw report](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/cpp-trace-jit.longer-extended-public-read.json) (unavailable).

### `cpp-whole-program-aot`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 45.750979 (44.441916–49.926584) | 60.954062 (59.111417–62.196875) | 0.756196 [0.733905, 0.773807] |
| All sampled routes ready, ms | 51.789062 (50.553750–57.716584) | 69.029937 (67.342833–69.623250) | 0.757595 [0.737608, 0.769048] |
| Throughput, responses/s | 20954.701653 (20355.120521–21024.647898) | 16712.601721 (16568.482587–16753.804388) | 1.252072 [1.249723, 1.256165] |
| p95, ms | 1.518771 (1.514791–1.535833) | 1.687833 (1.683167–1.703250) | 0.900234 [0.898265, 0.903309] |
| CPU per valid response, ms | 0.064042 (0.063750–0.065083) | 0.061583 (0.061333–0.062083) | 1.038591 [1.036490, 1.042713] |
| End RSS, bytes | 86687744.000000 (86392832.000000–86867968.000000) | 114483200.000000 (114245632.000000–126124032.000000) | 0.756780 [0.754363, 0.757647] |

[Raw report](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/cpp-whole-program-aot.longer-extended-public-read.json) (unavailable).

## Authenticated category edits

### `cpp-native-baseline`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 43.189458 (39.490417–45.758208) | 61.373833 (59.053459–61.817209) | 0.698985 [0.683174, 0.745279] |
| All sampled routes ready, ms | 98.405291 (94.446625–100.386083) | 134.016708 (131.700750–136.518083) | 0.727112 [0.716990, 0.744778] |
| Throughput, responses/s | 3955.345323 (3801.703283–3997.366869) | 3296.739230 (3250.681682–3340.315660) | 1.196641 [1.187672, 1.202315] |
| p95, ms | 4.654209 (4.543459–5.136417) | 8.423521 (8.272542–8.672209) | 0.548767 [0.542978, 0.559982] |
| CPU per valid response, ms | 0.320500 (0.319000–0.325000) | 0.280000 (0.275000–0.286000) | 1.150540 [1.134752, 1.156786] |
| End RSS, bytes | 87982080.000000 (87048192.000000–88981504.000000) | 99287040.000000 (99057664.000000–99926016.000000) | 0.884108 [0.878733, 0.891017] |

[Raw report](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/cpp-native-baseline.json) (unavailable).

### `cpp-typed-slot-interpreter`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 45.563687 (39.349750–46.214583) | 61.262729 (57.828917–62.256834) | 0.743092 [0.726246, 0.747616] |
| All sampled routes ready, ms | 99.811480 (92.671125–102.603125) | 134.952667 (131.008833–135.888625) | 0.741621 [0.736304, 0.747812] |
| Throughput, responses/s | 3834.486824 (3776.220957–3864.773818) | 3285.380266 (3228.352250–3311.826424) | 1.167786 [1.149496, 1.177453] |
| p95, ms | 4.775125 (4.669208–4.872333) | 8.514105 (8.319167–8.643667) | 0.562208 [0.556278, 0.564930] |
| CPU per valid response, ms | 0.331000 (0.329000–0.335000) | 0.282500 (0.281000–0.285000) | 1.175219 [1.164332, 1.182940] |
| End RSS, bytes | 45301760.000000 (45203456.000000–45465600.000000) | 99483648.000000 (99106816.000000–99991552.000000) | 0.455205 [0.454216, 0.456770] |

[Raw report](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/cpp-typed-slot-interpreter.json) (unavailable).

### `cpp-tiered-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 44.667209 (43.474875–45.661958) | 61.695479 (59.737584–66.221625) | 0.730837 [0.704831, 0.743174] |
| All sampled routes ready, ms | 101.058937 (99.997583–103.216417) | 135.391312 (133.404709–143.271959) | 0.744753 [0.737047, 0.750563] |
| Throughput, responses/s | 3912.019080 (3798.368785–3995.306579) | 3287.519571 (3133.894138–3309.744919) | 1.193240 [1.177257, 1.222312] |
| p95, ms | 4.643688 (4.540875–5.150958) | 8.495104 (8.390042–8.861291) | 0.546933 [0.535433, 0.557986] |
| CPU per valid response, ms | 0.345000 (0.342000–0.355000) | 0.281000 (0.278000–0.292000) | 1.225988 [1.215753, 1.237410] |
| End RSS, bytes | 110403584.000000 (108249088.000000–110837760.000000) | 99295232.000000 (98942976.000000–99827712.000000) | 1.109561 [1.108195, 1.114849] |

[Raw report](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/cpp-tiered-jit.json) (unavailable).

### `cpp-trace-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 45.083396 (42.247958–45.832875) | 60.621729 (59.037791–61.950959) | 0.739326 [0.725054, 0.753493] |
| All sampled routes ready, ms | 100.058291 (98.640709–101.636292) | 135.016021 (133.378041–137.660458) | 0.737987 [0.731273, 0.751190] |
| Throughput, responses/s | 3780.045780 (3677.063999–3839.640978) | 3276.836826 (1871.211134–3304.719465) | 1.156501 [1.142233, 1.178440] |
| p95, ms | 4.842937 (4.765583–4.952209) | 8.509104 (8.416000–21.874125) | 0.568203 [0.563367, 0.576823] |
| CPU per valid response, ms | 0.336000 (0.332000–0.342000) | 0.282000 (0.279000–0.285000) | 1.195382 [1.187624, 1.203943] |
| End RSS, bytes | 45629440.000000 (45449216.000000–46006272.000000) | 99581952.000000 (98992128.000000–99909632.000000) | 0.458166 [0.456595, 0.460627] |

[Raw report](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/cpp-trace-jit.json) (unavailable).

### `cpp-whole-program-aot`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
| --- | --- | --- | --- |
| First valid response, ms | 45.303250 (42.205417–46.070875) | 61.183562 (60.491000–67.215292) | 0.739281 [0.691476, 0.752289] |
| All sampled routes ready, ms | 102.901750 (101.629000–103.795875) | 135.996438 (134.209834–144.714334) | 0.752662 [0.737952, 0.765365] |
| Throughput, responses/s | 3943.037711 (3676.853143–4025.938721) | 3256.171002 (3181.446103–3307.408031) | 1.215029 [1.177510, 1.226241] |
| p95, ms | 4.679500 (4.415417–4.811666) | 8.556896 (8.483291–8.831875) | 0.540972 [0.533502, 0.558371] |
| CPU per valid response, ms | 0.315000 (0.309000–0.320000) | 0.282500 (0.281000–0.288000) | 1.113074 [1.106007, 1.128114] |
| End RSS, bytes | 88989696.000000 (88571904.000000–89227264.000000) | 99409920.000000 (99205120.000000–99991552.000000) | 0.894962 [0.889674, 0.896908] |

[Raw report](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/cpp-whole-program-aot.json) (unavailable).

## Interpretation and next owner

The connection-owned executable lifetime removes a measured repeated-compilation cost without changing the implementation language or application work. The native retained control establishes a real request-level improvement; fresh Node results establish the current fixed-workload ratios. These do not retroactively explain an older 2.34x result from another generation or workload.

On reads, CPU per response remains 1.039–1.143x Node. On category edits it remains 1.113–1.226x Node. The remaining CPU gap must be attributed using the current generation. Tiered category-edit end RSS is 1.110x Node; memory is not uniformly lower. Source readiness satisfies the initial fixed-workload gate, but the SQL replacement did not establish a frontend startup gain. The canonical checked compilation-session/catalog and separated executable materialization replacement remain unfinished.

[Statement ownership, phase CPU and control evidence](vj-cpp-sqlite-cost-boundary-2026-10-03.md). [Startup owner replacement](vj-cpp-checked-function-materialization-2026-10-03.md). [Commands and frozen evidence](../plan/evidence/cpp-sqlite-statement-owner-2026-10-03/README.md) (unavailable).
