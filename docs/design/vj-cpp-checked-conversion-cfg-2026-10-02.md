# Direct Checked Conversion Lowering

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented and qualified across five C++ products; measured results below are limited to the fixed public-read workload.

## Architectural boundary

The semantic checker owns admissibility and records accepted adjustments. Direct CFG generation consumes the ordered records rather than rediscovering source coercion rules or rebuilding generic IR. This follows the separation described in the [Rust compiler coercion guide](https://rustc-dev-guide.rust-lang.org/hir-typeck/coercions.html): accepted adjustments are retained during checking and become explicit operations during lowering. VJ does not adopt Rust language semantics or change the Rust implementation in this stage.

Each expression has a raw checked input type and a final adjusted type. Child consumers use the final type; the node's raw implementation uses its input type. Narrowing requires the retained canonical storage binding. Assignment storage conversion is distinct from the original RHS value returned by the expression. Unsupported representation conversions fail during CFG production before application effects.

Conversion records and canonical types remain compilation-session owned. The existing 64-record defensive bound rejects excessive chains. No new execution selector, cache, or benchmark path is introduced. Runtime ownership, COW copies, roots and suspension rules remain in their existing owners.

## Correctness repairs

Grouping observes its already-adjusted child. Constant homogeneous-array indexing uses the declared element type rather than rechecking an initializer outside its original expected-type context. Rechecking previously discarded the nullable element adjustment and could recover an obsolete initializer type.

All expressions are evaluated before contextual adjustment, including null-valued assignments. A null literal emits canonical absence; optional injection forwards that evaluated value. Optional runtime identity zero is reserved for the argument-free `None` operation. Other zero-identity operations and invalid nonzero layout identities remain rejected. Absence is represented as the existing nullable handle slot containing canonical `VJ_VALUE_NULL`, with no allocation.

Review caught an initial implementation that skipped evaluation of every null-typed expression. That implementation was corrected before the current acceptance run. The source fixture checks both assignment side effects and expression results.

## Verified so far

- Guarded Debug semantic target: 175/175 checks passed.
- ASan/UBSan CMake nullable-handle and checked-scalar-lowering targets built and executed successfully.
- Ordinary typed-slot `vj run` passes scalar and conversion-boundary fixtures, including local/global/field/array absence assignment, grouping, arguments, returns, aliases and async return/resume.
- Missing entry and an invalid uncalled body reject; no unexpected main marker executes.
- Focused read-only C++ review found the null-evaluation blocker resolved and no further blocker in the reviewed scope. No full static-analysis suite is claimed.

Evidence is staged in `zig-out/performance/cpp-checked-conversion-cfg-2026-10-02`. Full-language adjustment coverage, arbitrary named-entry selection, compound assignment, branch joins and broader flow invalidation remain outside these claims. Previous retained performance results do not establish current-source performance. Cache removal, conversion records and lowering changes must be measured together against retained products using the unchanged application workload.

## Frozen candidate and measured scope

The candidate freezes 7,280 input hashes and 15 retained binary hashes. Five ReleaseFast products pass 20 ordinary-source checks. The same populated-response-contract-v2 dataset and 19 public-read paths run at concurrency 16, keep-alive enabled, with 10,000 measured requests per process. Every measured response passes status, body and header validation; each process exits gracefully. Source compilation is explicit, caches are disabled, and no trace/profile/census is enabled in scored runs. This is cold source compilation, not a claim that operating-system filesystem caches were flushed.

Ten alternating retained typed-slot old/new pairs qualify 400,000 responses including Node controls. Five separate ten-pair VJ/Node sweeps qualify 1,000,000 responses. Ratios below are medians of paired ratios; they need not equal the ratio of independent absolute medians. Intervals are seeded 10,000-sample bootstrap intervals for the paired median. These small samples do not establish arbitrary workloads or long-run behavior.

### Retained typed-slot comparison

| Metric | Previous median | Candidate median | Candidate / previous | 95% interval |
|---|---:|---:|---:|---:|
| timeToReadyMs | 49.101188 | 48.643501 | 0.9909 | 0.9661–1.0146 |
| timeToAllPathsReadyMs | 57.110251 | 56.474834 | 0.9860 | 0.9661–1.0172 |
| throughputRequestsPerSecond | 10858.249415 | 10885.499428 | 0.9984 | 0.9838–1.0118 |
| cpuMsPerValidatedResponse | 0.121000 | 0.120000 | 1.0000 | 0.9877–1.0083 |
| rssBytes | 53084160.000000 | 51101696.000000 | 0.9635 | 0.9595–0.9659 |
| latencyMs.p95 | 2.925625 | 2.925562 | 1.0037 | 0.9909–1.0081 |

Startup, throughput, CPU and p95 intervals cross 1.0: no improvement or regression is established for those metrics. End RSS decreases by approximately 3.65% in the paired median. Retain this change for the corrected source contract; do not describe it as a startup breakthrough.

### Current candidate versus Node

| Backend | Metric | VJ median [min, max] | Node median [min, max] | Paired ratio | 95% interval |
|---|---|---:|---:|---:|---:|
| cpp-typed-slot-interpreter | readyMs | 50.7372 [49.0615, 52.2675] | 60.9981 [58.3295, 66.9161] | 0.8409 | 0.7845–0.8567 |
| cpp-typed-slot-interpreter | allPathsReadyMs | 55.5149 [54.2815, 57.0590] | 68.2131 [65.3388, 73.7315] | 0.8232 | 0.7749–0.8329 |
| cpp-typed-slot-interpreter | throughput | 11022.3691 [10874.0227, 11115.9553] | 15026.9949 [14641.3393, 15097.4370] | 0.7371 | 0.7296–0.7421 |
| cpp-typed-slot-interpreter | p95Ms | 2.8911 [2.8616, 2.9193] | 1.8055 [1.7879, 1.8611] | 1.6013 | 1.5790–1.6105 |
| cpp-typed-slot-interpreter | cpuMsPerResponse | 0.1195 [0.1190, 0.1210] | 0.0755 [0.0740, 0.0770] | 1.5828 | 1.5649–1.6000 |
| cpp-typed-slot-interpreter | endRssBytes | 51077120.0000 [50790400.0000, 51265536.0000] | 95387648.0000 [92258304.0000, 98172928.0000] | 0.5349 | 0.5227–0.5481 |
| cpp-native-baseline | readyMs | 61.6624 [58.1945, 63.7406] | 64.4786 [60.9946, 66.9930] | 0.9686 | 0.8902–0.9887 |
| cpp-native-baseline | allPathsReadyMs | 66.9857 [63.1387, 69.2155] | 71.5471 [68.4727, 74.9430] | 0.9402 | 0.8787–0.9579 |
| cpp-native-baseline | throughput | 12246.4803 [11593.7414, 12375.2568] | 15003.9642 [14798.7171, 15099.5893] | 0.8179 | 0.8151–0.8212 |
| cpp-native-baseline | p95Ms | 2.5837 [2.5754, 2.6300] | 1.8115 [1.7930, 1.8329] | 1.4250 | 1.4219–1.4326 |
| cpp-native-baseline | cpuMsPerResponse | 0.1280 [0.1270, 0.1330] | 0.0750 [0.0750, 0.0760] | 1.7020 | 1.6888–1.7200 |
| cpp-native-baseline | endRssBytes | 87023616.0000 [86523904.0000, 87687168.0000] | 97107968.0000 [92635136.0000, 97714176.0000] | 0.8976 | 0.8920–0.9344 |
| cpp-tiered-jit | readyMs | 62.3198 [57.0676, 63.3134] | 62.7069 [58.9930, 66.8117] | 0.9841 | 0.9236–1.0234 |
| cpp-tiered-jit | allPathsReadyMs | 67.8276 [61.9216, 68.9280] | 70.0553 [66.1521, 74.2512] | 0.9597 | 0.9005–1.0002 |
| cpp-tiered-jit | throughput | 12436.5302 [12232.6784, 12486.8446] | 15023.9684 [14927.9623, 15148.4682] | 0.8252 | 0.8183–0.8323 |
| cpp-tiered-jit | p95Ms | 2.5584 [2.5461, 2.5898] | 1.8157 [1.7962, 1.8290] | 1.4110 | 1.4055–1.4219 |
| cpp-tiered-jit | cpuMsPerResponse | 0.1360 [0.1350, 0.1370] | 0.0750 [0.0740, 0.0760] | 1.8133 | 1.8000–1.8267 |
| cpp-tiered-jit | endRssBytes | 99344384.0000 [99090432.0000, 99827712.0000] | 95248384.0000 [92667904.0000, 97878016.0000] | 1.0446 | 1.0168–1.0716 |
| cpp-trace-jit | readyMs | 59.9048 [57.1941, 64.5593] | 64.7791 [59.3768, 68.2243] | 0.9374 | 0.8942–1.0101 |
| cpp-trace-jit | allPathsReadyMs | 66.1281 [62.1360, 69.4396] | 71.8490 [66.6606, 76.4124] | 0.9141 | 0.8863–0.9748 |
| cpp-trace-jit | throughput | 10805.1531 [10643.8118, 10869.7090] | 15000.8962 [14625.2811, 15114.9701] | 0.7198 | 0.7171–0.7231 |
| cpp-trace-jit | p95Ms | 2.9490 [2.9340, 2.9855] | 1.8135 [1.8061, 1.8548] | 1.6231 | 1.6219–1.6283 |
| cpp-trace-jit | cpuMsPerResponse | 0.1220 [0.1210, 0.1230] | 0.0750 [0.0750, 0.0780] | 1.6133 | 1.6053–1.6267 |
| cpp-trace-jit | endRssBytes | 67567616.0000 [67371008.0000, 68124672.0000] | 94470144.0000 [92618752.0000, 98156544.0000] | 0.7143 | 0.6921–0.7249 |
| cpp-whole-program-aot | readyMs | 61.6638 [58.0076, 65.3013] | 62.8935 [58.6412, 66.7091] | 0.9777 | 0.9055–1.0592 |
| cpp-whole-program-aot | allPathsReadyMs | 67.6661 [63.0614, 70.4978] | 70.2036 [65.7218, 74.4333] | 0.9466 | 0.8981–1.0210 |
| cpp-whole-program-aot | throughput | 12452.3873 [12273.6546, 12627.2803] | 15012.1596 [14735.1332, 15143.4482] | 0.8315 | 0.8237–0.8359 |
| cpp-whole-program-aot | p95Ms | 2.5520 [2.5267, 2.5768] | 1.8101 [1.7955, 1.8458] | 1.4058 | 1.3965–1.4151 |
| cpp-whole-program-aot | cpuMsPerResponse | 0.1230 [0.1220, 0.1240] | 0.0750 [0.0750, 0.0770] | 1.6333 | 1.6104–1.6467 |
| cpp-whole-program-aot | endRssBytes | 86179840.0000 [85753856.0000, 86507520.0000] | 95551488.0000 [92323840.0000, 98009088.0000] | 0.9026 | 0.8813–0.9301 |

All 30 sampled median-and-interval gates pass. This does not close the full goal: valid-artifact warm startup, peak memory, long-running behavior, broader writes/media/auth flows, platform parity and complete language/lifecycle coverage remain open. End RSS is not peak RSS. The older 3.28–3.60x startup figures describe a superseded pipeline, not these products.

## Remaining startup cost: current evidence

Three separate startup-trace runs qualify 60,000 responses including Node. Median traced durations are 18.050 ms for the semantic phase (17.902–18.414), including 17.446 ms for dependency preparation (17.312–17.820); 6.141 ms for direct checked-program lowering (6.098–6.253); and 4.048 ms for typed-program setup (3.966–4.079). Do not add the nested dependency duration to semantic duration. Listener-ready occurs at median trace-relative 30.415 ms. This clock starts inside the child and differs from parent-observed health readiness. Their difference includes process launch/loading, readiness detection and clock-boundary differences; it is not all compiler work. The `startup.end` event occurs after scheduler execution here and must not be used as application-ready latency.

Three additional frontend-profile runs qualify 60,000 responses, with logging overhead. The dependency graph contains 51 modules and 168 edges. Profiled median graph parse/load/edge work is 8.874 ms, and semantic publication is 9.297 ms. Load (5.534 ms), edge scanning (2.450 ms) and resolution (2.145 ms) are nested components, not additive independent totals. Identity comparison is approximately 0.003 ms and is not a meaningful target. Promotion time is zero in these samples. Benchmark output retains only the final 20,000 stderr characters, so these records support aggregate profile totals, not a complete per-module census.

The largest current measured frontend boundary is graph admission, not generic IR generation. The source owner in `run_prepare_source_interfaces_before_entry` parses the graph and then requests dependency-ordered semantic admission; graph ordering already uses Kahn's algorithm. Next distinguish required full checking from repeated lookup/binding/traversal inside admission and audit the separate 6.1 ms lowering plus 4.0 ms typed-program construction. A new rewrite requires evidence that it removes work inside those owners. These phase measurements identify investigation targets, not a proven single root cause or promised gain. Runtime cost attribution remains separately open.

## Reproduction and retained evidence

Run staged `build_five.py`, `qualify_sources.py`, `controlled_typed.py`, `compare_five.py`, `summarize_five.py`, `startup_diagnostic.py` and `frontend_diagnostic.py` serially. The controls require retained prior binaries from `cpp-owned-temporary-transfer-2026-10-02`. Product binaries remain under the ignored performance stage; raw results, scripts, source snapshots and identity manifests are archived under `docs/plan/evidence/cpp-checked-conversion-cfg-2026-10-02`. No Rust files changed and no commit or push was performed.
