# Five C++ Policy Results: Validation Cost Observer

Status: fresh five-policy nineteen-route read and persisted-mutation acquisitions are complete and pass the fixed-workload initial 2x gates. The observer is diagnostic, not a language or execution redesign. No Rust/Cargo changes or architecture performance gain are claimed.

## Product identity and measurement contract

Five independent ReleaseFast products use `scripts/maintenance/vj_build.sh -Dcpp-solution=<policy> -Doptimize=ReleaseFast`. The source snapshot has 7,389 identities, with 124 retained product/resource identities. The only frozen source delta from the canonical graph/export predecessor is `src/semantic/semantic_analyzer.cpp`. Rust/Cargo identities are unchanged. Commands, dirty-worktree source identities, installed resources and all build flags are retained; no clean commit or push is implied.

The ordinary command is `vj run vjblog/api.vj`. Complete transitive static checking remains before effects. Source artifact reuse, semantic detail, startup/tier observation and client diagnostics are disabled in formal comparisons. Cold source means a fresh child without VJ source-artifact reuse; OS page caches are not purged. Fixture provisioning/migration is excluded for both products. First valid response includes ordinary launch and source preparation; all-path readiness includes validated warmup and polling resolution.

Reference: Node v24.14.1, Express 5.2.1, synchronous DatabaseSync. Host: macOS 27.0.1 (26A434), ARM64 Apple M4, 24 GiB. The normal SQLite mechanisms are unchanged: Node retains some prepared statements, VJ retains bounded connection-owned compiled SQL; each operation executes against current data. Neither side retains responses or uses a benchmark-specific prepared route.

Reads cover all nineteen original public paths, including expected 404s, on populated-response-contract-v2. Mutations use authenticated-category-edit-v1 and require persisted writes. Each policy receives ten alternating VJ/Node pairs at concurrency sixteen, 120,000 requests per read child and 10,000 per mutation child. Every response must validate status, body and headers; each measured child must exit normally without forced shutdown.

Tables disclose absolute medians and complete min–max ranges, paired VJ/Node median ratios and bootstrap 95% intervals (10,000 samples, seed 20261002). Paired median ratios need not equal quotients of absolute medians. Lower is better except throughput. CPU is child-process CPU per valid response; end RSS is not peak RSS. These closed-loop measurements are not maximum-capacity, other-concurrency or multi-hour stability evidence.

## Correctness, attribution and retained control

Five builds, fifteen route smoke checks, 155 ordinary-source gates, assertion-active frontend and six disabled/enabled source probes pass. C++ review finds no semantic/lifetime blocker. Three separate diagnostic acquisitions validate 30,000 responses and 54 complete distinct source records each. Type checking is 2.485–2.775 ms, listener effects 1.140–1.202 ms, definite initialization 0.423–0.468 ms, and special rules 0.065–0.074 ms. These instrumented wall scopes identify work, not process CPU shares or performance improvement.

Twenty alternating disabled-observer native predecessor/current pairs validate 4,800,000 responses. Startup ratio 0.997372 [0.981426, 1.026781] and end RSS 1.000385 [0.994399, 1.004386] establish no gain. Observed CPU ratio 0.992419 [0.990484, 0.993691], throughput 1.006823 [1.004372, 1.008938] and p95 0.992426 [0.990381, 0.996254] are retained; the startup-only observer has no established mechanism explaining these small runtime changes. They are not an architectural breakthrough. Fresh Node ratios describe current products and cannot establish the observer's causal benefit.

[Observer boundary, absolute retained-control values and diagnostic evidence](vj-cpp-validation-cost-boundary-2026-10-03.md).

## Implementation coverage and remaining goal requirements

Build flags select real C++ policies, but do not establish full compiler coverage. AOT currently submits eligible reachable synchronous subsets from runtime calls to a background relocatable compiler. Eligibility rejects asynchronous functions, indirect calls, closure creation and resume-value operations; common scheduling retains their execution. Native/tiered/AOT hot continuations can separately compile. This is not complete application AOT. The selected C++ ordinary command excludes legacy artifact admission and has no compatible checked-program artifact format; hot artifact startup remains unmeasured.

Default legacy products, full application/language parity, complete application AOT, compatible hot artifacts, peak memory, additional applications/platforms, concurrency scaling and long duration remain open. Successful C++ fixed-workload results do not trigger Rust fallback. Performance and implementation coverage are independent requirements.

## Nineteen-route reads

### `cpp-native-baseline`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.518917 (39.338375–45.928875) | 61.608042 (58.082833–111.593750) | 0.723302 [0.674483, 0.750540] |
| All sampled routes ready, ms | 50.345895 (44.914208–51.789416) | 69.373209 (66.006542–119.934500) | 0.724185 [0.689419, 0.741358] |
| Throughput, responses/s | 20585.832221 (20123.291493–20822.708087) | 16675.521442 (16592.344199–16770.583235) | 1.232945 [1.229449, 1.236660] |
| p95, ms | 1.544146 (1.538875–1.556875) | 1.693021 (1.683833–1.699000) | 0.912572 [0.910862, 0.915916] |
| CPU per valid response, ms | 0.065333 (0.064333–0.066583) | 0.061750 (0.061417–0.062083) | 1.058664 [1.055182, 1.062415] |
| End RSS, bytes | 84779008.000000 (84131840.000000–85852160.000000) | 114589696.000000 (114180096.000000–115097600.000000) | 0.741367 [0.737011, 0.745413] |

[Raw report](../plan/evidence/cpp-validation-cost-owner-2026-10-03/cpp-native-baseline.longer-extended-public-read.json) (unavailable).

### `cpp-typed-slot-interpreter`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.564104 (38.951792–67.233208) | 62.144667 (59.941625–106.826000) | 0.714336 [0.629371, 0.733137] |
| All sampled routes ready, ms | 49.427250 (43.909750–71.946167) | 70.172604 (67.671666–115.238459) | 0.699004 [0.624324, 0.717273] |
| Throughput, responses/s | 18854.587307 (18762.515427–19060.097236) | 16663.590582 (16566.142680–16797.393744) | 1.131271 [1.128274, 1.135802] |
| p95, ms | 1.698500 (1.685334–1.706292) | 1.692563 (1.658459–1.701833) | 1.005449 [1.000799, 1.008114] |
| CPU per valid response, ms | 0.068667 (0.067667–0.069167) | 0.061792 (0.061417–0.062167) | 1.112529 [1.102426, 1.116373] |
| End RSS, bytes | 45170688.000000 (45023232.000000–45580288.000000) | 114532352.000000 (110264320.000000–115048448.000000) | 0.394882 [0.394219, 0.395995] |

[Raw report](../plan/evidence/cpp-validation-cost-owner-2026-10-03/cpp-typed-slot-interpreter.longer-extended-public-read.json) (unavailable).

### `cpp-tiered-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 45.092667 (39.271916–49.067125) | 61.211541 (59.196042–62.390708) | 0.734841 [0.728719, 0.757188] |
| All sampled routes ready, ms | 50.728167 (44.817541–56.268250) | 69.395146 (67.561083–70.537458) | 0.730578 [0.721481, 0.752562] |
| Throughput, responses/s | 20633.889489 (20094.126888–20775.394419) | 16706.799359 (16629.123340–16792.901278) | 1.232918 [1.227750, 1.237984] |
| p95, ms | 1.537396 (1.527417–1.550333) | 1.687875 (1.677542–1.695125) | 0.911144 [0.907887, 0.915227] |
| CPU per valid response, ms | 0.067167 (0.066833–0.067917) | 0.061583 (0.061417–0.061917) | 1.090724 [1.089191, 1.093369] |
| End RSS, bytes | 96100352.000000 (95109120.000000–97550336.000000) | 114769920.000000 (114147328.000000–125960192.000000) | 0.838277 [0.832049, 0.847503] |

[Raw report](../plan/evidence/cpp-validation-cost-owner-2026-10-03/cpp-tiered-jit.longer-extended-public-read.json) (unavailable).

### `cpp-trace-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 45.788541 (39.110084–49.719958) | 60.871625 (59.873208–61.939167) | 0.747077 [0.690034, 0.758296] |
| All sampled routes ready, ms | 50.530729 (44.018042–57.144416) | 68.810604 (67.652167–69.961625) | 0.729331 [0.682692, 0.742641] |
| Throughput, responses/s | 18383.501815 (18274.509632–18443.050722) | 16721.014237 (16643.086264–16759.606150) | 1.098880 [1.097173, 1.102345] |
| p95, ms | 1.737958 (1.734625–1.748542) | 1.687896 (1.680792–1.694333) | 1.029844 [1.028416, 1.032954] |
| CPU per valid response, ms | 0.070250 (0.069917–0.070500) | 0.061583 (0.061333–0.061833) | 1.140351 [1.138399, 1.143056] |
| End RSS, bytes | 45801472.000000 (45498368.000000–46022656.000000) | 114786304.000000 (114573312.000000–126205952.000000) | 0.396984 [0.363365, 0.399486] |

[Raw report](../plan/evidence/cpp-validation-cost-owner-2026-10-03/cpp-trace-jit.longer-extended-public-read.json) (unavailable).

### `cpp-whole-program-aot`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 45.513562 (39.266666–48.847958) | 60.844396 (58.893667–65.509750) | 0.744353 [0.713616, 0.756058] |
| All sampled routes ready, ms | 51.404042 (45.228583–56.234292) | 68.951541 (66.727917–73.645208) | 0.744793 [0.716184, 0.757997] |
| Throughput, responses/s | 20973.716182 (20713.008196–21105.648720) | 16699.050126 (16582.755240–16751.959150) | 1.256260 [1.249367, 1.259510] |
| p95, ms | 1.517729 (1.506334–1.534042) | 1.688166 (1.684792–1.698708) | 0.898449 [0.895386, 0.902539] |
| CPU per valid response, ms | 0.063917 (0.063667–0.064500) | 0.061667 (0.061333–0.062083) | 1.037186 [1.034419, 1.039888] |
| End RSS, bytes | 86212608.000000 (85966848.000000–87048192.000000) | 114900992.000000 (114311168.000000–126287872.000000) | 0.751360 [0.715589, 0.755222] |

[Raw report](../plan/evidence/cpp-validation-cost-owner-2026-10-03/cpp-whole-program-aot.longer-extended-public-read.json) (unavailable).

## Authenticated category edits

### `cpp-native-baseline`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 40.934646 (39.334375–45.558875) | 60.826396 (58.449792–66.352834) | 0.668830 [0.640658, 0.715260] |
| All sampled routes ready, ms | 97.400333 (94.898750–101.051250) | 135.112063 (132.619375–143.643042) | 0.713826 [0.704678, 0.730262] |
| Throughput, responses/s | 3873.804181 (3807.318708–3988.199384) | 3184.230335 (3158.502458–3246.457762) | 1.214627 [1.207312, 1.230344] |
| p95, ms | 4.706062 (4.525375–4.992541) | 8.704000 (8.628083–8.779000) | 0.541222 [0.529311, 0.548403] |
| CPU per valid response, ms | 0.323500 (0.319000–0.328000) | 0.290000 (0.285000–0.293000) | 1.119385 [1.106164, 1.127616] |
| End RSS, bytes | 87482368.000000 (86540288.000000–88342528.000000) | 99524608.000000 (99008512.000000–99762176.000000) | 0.879630 [0.874814, 0.884572] |

[Raw report](../plan/evidence/cpp-validation-cost-owner-2026-10-03/cpp-native-baseline.json) (unavailable).

### `cpp-typed-slot-interpreter`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.387417 (39.000417–45.684833) | 60.732917 (59.444917–62.083916) | 0.717689 [0.648846, 0.741477] |
| All sampled routes ready, ms | 99.620875 (93.104958–101.572833) | 135.097000 (133.226500–139.018166) | 0.738439 [0.697804, 0.743196] |
| Throughput, responses/s | 3781.015044 (3499.119731–3826.467773) | 3198.299911 (3011.173599–3245.145380) | 1.183946 [1.157510, 1.194230] |
| p95, ms | 4.863333 (4.749875–7.604167) | 8.739104 (8.528334–9.085542) | 0.556225 [0.546774, 0.565852] |
| CPU per valid response, ms | 0.332500 (0.330000–0.344000) | 0.288500 (0.285000–0.291000) | 1.153048 [1.143123, 1.173097] |
| End RSS, bytes | 45039616.000000 (44875776.000000–45285376.000000) | 99565568.000000 (99074048.000000–100024320.000000) | 0.452653 [0.451706, 0.454456] |

[Raw report](../plan/evidence/cpp-validation-cost-owner-2026-10-03/cpp-typed-slot-interpreter.json) (unavailable).

### `cpp-tiered-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 43.929063 (39.184291–45.895209) | 60.472562 (57.329083–67.124042) | 0.737611 [0.649430, 0.759712] |
| All sampled routes ready, ms | 100.560646 (95.013958–121.916208) | 134.760167 (130.747458–142.696750) | 0.747092 [0.727832, 0.758453] |
| Throughput, responses/s | 3897.134704 (3862.809178–4050.548278) | 3212.806640 (3165.103761–3267.386981) | 1.214409 [1.199803, 1.237176] |
| p95, ms | 4.754312 (4.475291–4.856833) | 8.649874 (8.441500–8.911542) | 0.548384 [0.536619, 0.556236] |
| CPU per valid response, ms | 0.350000 (0.342000–0.354000) | 0.287000 (0.283000–0.290000) | 1.219890 [1.207612, 1.229965] |
| End RSS, bytes | 109060096.000000 (106512384.000000–109871104.000000) | 99336192.000000 (98975744.000000–99876864.000000) | 1.098961 [1.093195, 1.101804] |

[Raw report](../plan/evidence/cpp-validation-cost-owner-2026-10-03/cpp-tiered-jit.json) (unavailable).

### `cpp-trace-jit`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.591062 (39.041042–45.713542) | 60.879417 (59.472291–61.686292) | 0.731328 [0.708369, 0.746209] |
| All sampled routes ready, ms | 99.748875 (94.780458–101.646709) | 135.041541 (133.966666–137.713709) | 0.738719 [0.733872, 0.742562] |
| Throughput, responses/s | 3735.456555 (3655.958355–3783.460630) | 3212.034025 (3177.519895–3255.688950) | 1.158408 [1.142439, 1.172309] |
| p95, ms | 4.938958 (4.866083–5.040084) | 8.696959 (8.560416–8.789542) | 0.566671 [0.562830, 0.575920] |
| CPU per valid response, ms | 0.339000 (0.337000–0.347000) | 0.287000 (0.280000–0.293000) | 1.182923 [1.165517, 1.200000] |
| End RSS, bytes | 45465600.000000 (45367296.000000–45711360.000000) | 99647488.000000 (99221504.000000–100024320.000000) | 0.456650 [0.454680, 0.458567] |

[Raw report](../plan/evidence/cpp-validation-cost-owner-2026-10-03/cpp-trace-jit.json) (unavailable).

### `cpp-whole-program-aot`

| Metric | VJ median (min–max) | Node median (min–max) | Paired VJ/Node [95%] |
|---|---|---|---|
| First valid response, ms | 44.726250 (39.126250–73.401834) | 60.647291 (58.777166–63.306000) | 0.737451 [0.730247, 0.747357] |
| All sampled routes ready, ms | 102.656188 (96.507042–131.147875) | 135.033104 (133.255375–137.782834) | 0.760214 [0.753753, 0.772870] |
| Throughput, responses/s | 3897.247656 (3714.006173–4067.262902) | 3193.920146 (2893.146028–3248.404343) | 1.217064 [1.192102, 1.253586] |
| p95, ms | 4.764208 (4.544292–5.500000) | 8.662520 (8.534959–8.769125) | 0.548431 [0.539560, 0.564961] |
| CPU per valid response, ms | 0.315500 (0.310000–0.320000) | 0.288500 (0.284000–0.292000) | 1.093270 [1.079310, 1.108003] |
| End RSS, bytes | 88481792.000000 (87867392.000000–89899008.000000) | 99475456.000000 (98942976.000000–99647488.000000) | 0.890879 [0.884577, 0.898618] |

[Raw report](../plan/evidence/cpp-validation-cost-owner-2026-10-03/cpp-whole-program-aot.json) (unavailable).

## Acceptance and design decision

The formal acquisitions validate 13,000,000 measured responses and 200 graceful
child exits. All 600 individual metric checks and 60 median/interval gates pass.
Read CPU remains 1.037–1.140x Node; mutation CPU remains 1.093–1.220x.
Tiered mutation end RSS is 1.099x Node. No metric advantage offsets another.
The smallest read CPU ratio occurs in the AOT policy; typed-slot has lower end
RSS. These fixed-workload tradeoffs do not select a universal winning backend.
C++ results are effective; the all-C++-failed condition for Rust fallback is false.

The initial fixed-workload boundary is qualified for this exact generation.
The complete language/application goal remains active. Full AOT and compatible
hot artifacts are architectural gaps, not failed measurements. No old prepared
or adjacent-artifact score can fill them. The corrected source audit confirms direct async CFG lowering already exists
in the selected C++ product. The remaining candidate is one checked-body/call-fact
owner feeding effect analysis; its benefit and migration are unverified. [Candidate and mature mechanisms](vj-cpp-checked-function-materialization-2026-10-03.md).

## Reproduction and evidence

[Complete archive](../plan/evidence/cpp-validation-cost-owner-2026-10-03/README.md) (unavailable)
contains exact build/acquisition commands, raw reports, logs, complete diagnostic
streams, review disposition and source/product/resource identities. Verify
SHA256SUMS. Binaries/resources remain in the frozen local stage, not committed
into the archive. Use a fresh unused acquisition stage for reruns; scripts reject
conflicting source identities and existing result files. Comparisons run
sequentially with no concurrent tests, builds or production/workload edits.
