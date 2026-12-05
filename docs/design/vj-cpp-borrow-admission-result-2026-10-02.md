# C++ aggregate borrow admission result

## Implemented scope

One C++ CFG verifier now validates the existing mutable borrowed Record/Array projections independently of AST heuristics. The verifier permits bounded receiver reads/copies/length in the same block and rejects escaping or expired mutable borrows. Typed materialization, native program admission and standalone trace admission use it. Tiered cold materialization and native promotion therefore enforce it, and AOT uses native admission. Scalar-only native function APIs already reject aggregate instructions. No ABI layout, value representation, copying, mutation, collector or Rust code changed.

This is a correctness prerequisite within ownership-reset step 1. It does not complete explicit Copy/Move/Place ownership, remove wrapper entries or establish a runtime performance improvement. AST borrow heuristics remain until the replacement owner covers all producers and consumers. [Contract written before implementation](vj-cpp-borrow-admission-contract-2026-10-02.md).

## Verification

- Five component configurations: borrow admission and existing aggregate primitive checks pass, 10/10 executions.
- Native ASan/UBSan versions of the same two components pass, 2/2. Generated machine code is not sanitizer-instrumented.
- Five ReleaseFast products: 60/60 ordinary-source checks pass, including invalid uncalled-body checks before effects.
- Verifier fixtures cover nested record/array borrows, scalar extraction, dead borrow before a barrier, explicit owned copy crossing a barrier, append/mutation, call/store/closure/resume barriers, use before definition, escapes, phi/CFG edges and nullable mutable results.
- Public ABI checks require borrow-specific diagnostics: typed/native rejection, direct trace/AOT rejection, and tiered rejection at both cold execution materialization and native promotion. The tiered cold-view constructor intentionally defers admission; owner creation is not acceptance.
- Read-only C++ reviewer approves final implementation and corrected tests. Static analyzers are unavailable; review is distinct from executed checks.

Two initial fixture mistakes were corrected: the valid ABI parameter required local_count=1; tiered cold owner creation was incorrectly expected to be body admission. The append fixture now uses a valid Void result. The initial component failure report is retained separately. Earlier failed test revisions were not performance candidates. Helper tests assume preceding ordinary CFG type/identity validation; malformed instruction shapes cannot establish full ABI acceptance.

## Ordinary application comparison

Fixed populated-response-contract-v2, ordinary VJBlog source execution, cache disabled, 19 public-read paths, keep-alive, c16 and 10,000 measured requests per process. Exact expected status (including expected 404), body and required headers qualify every counted response. Ten alternating VJ/Node pairs per flag qualify 1,000,000 measured responses. All children exit gracefully; diagnostics are disabled. Provisioning is excluded from readiness, and OS page cache is not purged. Node v24.14.1, macOS ARM64. All five products retain binary and adjacent runtime-resource identities.

Warm artifact startup, first-valid-request distributions, peak memory, broader mutation/error/lifecycle semantics, other platforms and sustained acceptance remain open. This short fixed read contract cannot establish full application parity or full-goal completion. AOT is the existing strategy name, not a pure AOT execution claim.

| Flag | Metric | VJ median | Node median | Paired VJ/Node median | 95% interval | Observed ratio range |
|---|---|---:|---:|---:|---:|---:|
| cpp-native-baseline | readyMs | 57.202042 | 60.185583 | 0.957012 | 0.940728–0.967865 | 0.579677–0.974847 |
| cpp-native-baseline | allPathsReadyMs | 62.103292 | 67.169062 | 0.929195 | 0.915406–0.935579 | 0.607091–0.951790 |
| cpp-native-baseline | throughput | 12867.486679 | 15201.092627 | 0.846551 | 0.840389–0.850360 | 0.745298–0.855405 |
| cpp-native-baseline | p95Ms | 2.357375 | 1.802709 | 1.306692 | 1.303413–1.312399 | 1.298693–1.498549 |
| cpp-native-baseline | cpuMsPerResponse | 0.121000 | 0.075000 | 1.613333 | 1.600000–1.641892 | 1.592105–1.773333 |
| cpp-native-baseline | endRssBytes | 83828736.000000 | 97050624.000000 | 0.870114 | 0.861193–0.890940 | 0.859233–0.906903 |
| cpp-typed-slot-interpreter | readyMs | 45.398396 | 60.627187 | 0.746017 | 0.733860–0.798540 | 0.726004–0.851403 |
| cpp-typed-slot-interpreter | allPathsReadyMs | 50.052979 | 67.673249 | 0.735164 | 0.727548–0.802841 | 0.722530–0.827102 |
| cpp-typed-slot-interpreter | throughput | 11893.488618 | 15201.243684 | 0.782509 | 0.779790–0.786533 | 0.769609–0.792962 |
| cpp-typed-slot-interpreter | p95Ms | 2.682291 | 1.799979 | 1.489943 | 1.483062–1.496236 | 1.467141–1.518867 |
| cpp-typed-slot-interpreter | cpuMsPerResponse | 0.112000 | 0.075000 | 1.493333 | 1.480000–1.493333 | 1.460526–1.527027 |
| cpp-typed-slot-interpreter | endRssBytes | 46891008.000000 | 97370112.000000 | 0.483258 | 0.479128–0.500177 | 0.475952–0.507779 |
| cpp-tiered-jit | readyMs | 57.720854 | 60.860563 | 0.942327 | 0.931877–0.970736 | 0.867123–1.001651 |
| cpp-tiered-jit | allPathsReadyMs | 62.788896 | 67.929125 | 0.921109 | 0.909881–0.943060 | 0.849287–1.003220 |
| cpp-tiered-jit | throughput | 12849.244356 | 15290.932652 | 0.843372 | 0.838369–0.846072 | 0.816241–0.850548 |
| cpp-tiered-jit | p95Ms | 2.364271 | 1.790895 | 1.318172 | 1.313383–1.321173 | 1.307529–1.356750 |
| cpp-tiered-jit | cpuMsPerResponse | 0.128000 | 0.075000 | 1.706667 | 1.700000–1.722973 | 1.680000–1.770270 |
| cpp-tiered-jit | endRssBytes | 94494720.000000 | 97501184.000000 | 0.974241 | 0.961204–0.991308 | 0.956857–1.017719 |
| cpp-trace-jit | readyMs | 57.380938 | 59.977604 | 0.957664 | 0.933056–0.973739 | 0.855816–0.994055 |
| cpp-trace-jit | allPathsReadyMs | 61.994478 | 66.842125 | 0.929056 | 0.908573–0.954843 | 0.825687–0.961307 |
| cpp-trace-jit | throughput | 11593.546394 | 15269.784269 | 0.758140 | 0.756051–0.767012 | 0.753677–0.772481 |
| cpp-trace-jit | p95Ms | 2.754938 | 1.788708 | 1.545064 | 1.536322–1.547536 | 1.516524–1.548543 |
| cpp-trace-jit | cpuMsPerResponse | 0.114000 | 0.075000 | 1.520000 | 1.520000–1.540541 | 1.500000–1.546667 |
| cpp-trace-jit | endRssBytes | 63520768.000000 | 97353728.000000 | 0.652435 | 0.650428–0.685359 | 0.647403–0.688199 |
| cpp-whole-program-aot | readyMs | 57.856083 | 59.911229 | 0.962462 | 0.925504–1.004727 | 0.880846–1.038953 |
| cpp-whole-program-aot | allPathsReadyMs | 62.913625 | 66.950291 | 0.938235 | 0.907095–0.983937 | 0.864338–1.036125 |
| cpp-whole-program-aot | throughput | 13017.865527 | 15323.434606 | 0.847687 | 0.845096–0.854119 | 0.838317–0.856547 |
| cpp-whole-program-aot | p95Ms | 2.324458 | 1.782062 | 1.304747 | 1.296071–1.308824 | 1.289008–1.321989 |
| cpp-whole-program-aot | cpuMsPerResponse | 0.117000 | 0.074000 | 1.581081 | 1.570541–1.594595 | 1.560000–1.608108 |
| cpp-whole-program-aot | endRssBytes | 86016000.000000 | 97067008.000000 | 0.884462 | 0.881916–0.915010 | 0.877687–0.934675 |

Units: readiness/all-path readiness/p95 in ms; throughput in valid responses/s; CPU in ms/valid response; RSS in bytes sampled at load end. All 30 sampled median/interval gates satisfy the initial twofold threshold for this contract. Intervals are 95% percentile bootstrap intervals of paired median ratios using 10,000 resamples, seed 20261002; they are not guarantees for future runs.

## Controlled previous/current native comparison

Ten alternating old/new native pairs with fresh Node controls qualify 400,000 further measured responses. Baseline is cpp-value-flow-owner-2026-10-02. Both revisions have value-flow diagnostics disabled.

| Metric | Previous median | Current median | Paired current/previous | 95% interval |
|---|---:|---:|---:|---:|
| timeToReadyMs | 61.398646 | 61.429292 | 1.000731 | 0.964212–1.021221 |
| timeToAllPathsReadyMs | 69.209874 | 69.396583 | 1.001966 | 0.969174–1.019920 |
| throughputRequestsPerSecond | 12647.882090 | 12631.695007 | 1.000779 | 0.992426–1.009587 |
| cpuMsPerValidatedResponse | 0.122000 | 0.122000 | 1.004098 | 0.995968–1.008264 |
| rssBytes | 84000768.000000 | 83615744.000000 | 0.997071 | 0.992598–1.002162 |
| latencyMs.p95 | 2.386042 | 2.390958 | 1.000795 | 0.992809–1.006017 |

Every interval includes one. Startup, throughput, CPU, latency and memory effects are inconclusive in this experiment. No speedup or zero-overhead claim is supported. Old/current native results isolate this admission delta; independent five-flag scores do not establish causal per-flag improvements. Primitive work and wrapper semantics remain unchanged.

## Source and reproduction

Frozen input count: 7,315. Owned delta: four existing files (CMakeLists.txt, typed_slot_interpreter.cpp, native_program.cpp, trace_jit.cpp) and two new files (aggregate_borrow_admission.hpp, aggregate_borrow_admission_test.cpp). No Rust/Cargo input delta. Post-measurement verification checks both retained bundles: 15 binaries and 100 resources each. Before/after snapshots preserve prior dirty-tree input rather than pretending a clean-HEAD baseline.

Serial reproduction scripts and exact commands are archived: verify_and_build.py, build_five.py, qualify_sources.py, measure.py, compare_five.py, summarize_five.py, controlled_native.py. Guarded product builds use scripts/maintenance/vj_build.sh -Dcpp-solution=<flag> -Doptimize=ReleaseFast. Measurements use node scripts/benchmarks/run_vjblog_api_baseline.mjs with the recorded source lane, cache setting, fixed paths, c16 and request count. Reproduction needs retained previous/current products and their resource bundles; an arbitrary rebuild cannot stand in for the measured revision.

[Raw reports, source snapshots, scripts and checksum manifest](../plan/evidence/cpp-borrow-admission-2026-10-02/SHA256SUMS.json) (unavailable).

## Next ownership boundary

Implement complete checked Places and Copy/Move/Borrow transfer with one immutable checked-program verification owner across tiers, then migrate frame/global/cell/closure/task/host/collector ownership before activating shared mutable backing identities. Root snapshots are borrowed reachability views, not additional ownership counts. A mutable projection currently requires a local receiver in the producer; general nested/global/cell writeback requires replacement, not another syntax exception. Qualify a real mutation-heavy application alongside the fixed read contract before scoring representation changes. Startup checking attribution remains separate; no historical generic IR cost is restored by this admission work. The overall goal remains active.
