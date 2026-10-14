# C++ Product Builtin Ownership: Measured Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented and verified for the representative public-read workload. Startup and end-of-load RSS improve in a controlled comparison. Sustained CPU improvement is not established. The full language goal remains incomplete. Rust, Cargo, and Rust FFI were not changed.

## Root cause and implementation

The C++ frontend previously installed private legacy VM function declarations into every module despite owning host capabilities through typed intrinsic contracts. This repeatedly constructed symbols and function types and retained them in module semantic state. The selected product now keeps existing language types and all 44 public builtin signatures, while private VM registrations compile only for legacy. Legacy retains all 291 function registrations exactly once. Typed intrinsic publication, nominal dependency readiness, and private ownership checks are unchanged. This is an ownership boundary change, not a cache or shared mutable pointer shortcut.

The first draft omitted public declarations and failed the existing assertion source fixture; it was replaced before final product builds and benchmarks. Final accepted code retains all public declarations. No benchmark input, output, business logic, error handling, concurrency, or request set was reduced.

[Design decision and Go source reference](vj-cpp-product-builtin-environment-decision-2026-10-02.md). Session-wide immutable declaration ownership and direct checked-CFG production remain unimplemented.

## Correctness

Debug and ReleaseFast each pass 44 IR product tests, 32 lifecycle/lambda tests, 11 lambda type tests, 65 semantic tests, 47 module tests, and 37 module edge tests. All five retained variants pass the original 55 ordinary-command fixtures and ten additional ownership checks. The new rejection has an undefined private VM call in an uncalled body: it fails before the entry filesystem side effect. The runner removes the marker before each negative check and verifies absence afterward. A source-defined function using the exact former private spelling runs normally with payload 42; spelling alone grants no compiler host identity. The product HTTP test verifies private declarations absent and public assert/int retained.

Legacy-only responseCore and the broader W15 suite are not claimed passed. These scoped checks do not establish full language coverage.

## Controlled before/after comparison

Ten alternating pairs use the retained previous typed-slot binary and the new typed-slot binary. Each ordinary cold-source process validates 10,000 measured responses across the same 19 public-read paths at concurrency 16: 200,000 measured responses in total.

| Metric | Before median | After median | Paired after/before | Ratio 95% interval |
| --- | ---: | ---: | ---: | --- |
| timeToReadyMs | 80.1875 | 74.3081 | 0.9265 | 0.8818–0.9357 |
| timeToAllPathsReadyMs | 87.7661 | 81.7062 | 0.9287 | 0.8918–0.9394 |
| throughputRequestsPerSecond | 10050.6464 | 10097.7527 | 1.0044 | 1.0026–1.0094 |
| latencyP95Ms | 3.1603 | 3.1487 | 0.9951 | 0.9920–0.9998 |
| cpuMsPerValidatedResponse | 0.1280 | 0.1280 | 1.0000 | 0.9922–1.0000 |
| End RSS (MiB) | 84.2109 | 67.5469 | 0.8023 | 0.7999–0.8032 |

Readiness decreases by 7.35% in the paired sample; end RSS decreases by 19.77%. Both intervals exclude 1. Throughput and p95 move by less than one percent; these are small sampled changes, not evidence that request execution architecture was fixed. CPU per response remains unchanged at the median and does not prove a stable improvement. Readiness uses response polling, so its resolution is limited by polling and scheduling.

[Complete observations, spread, and before/after compiler hashes](../plan/evidence/cpp-product-builtin-owner-controlled-comparison-2026-10-02.json).

## Diagnostic attribution

| Round | Modules | Builtin setup rounded sum (ms) | Semantic analysis (ms) |
| --- | ---: | ---: | ---: |
| 1 | 51 | 0.280 | 23.001 |
| 2 | 51 | 0.276 | 22.818 |
| 3 | 51 | 0.266 | 22.916 |

The previous retained ownership diagnostic totaled 7.051–7.160 ms of builtin installation for 51 modules. Current sums are 0.266–0.280 ms for the same 51 modules. Per-module three-decimal rounding contributes up to approximately 0.026 ms sum uncertainty. Each diagnostic validates all 19 path contracts. Intervals are nested and cannot be added; instrumentation perturbs timing. Diagnostic subtraction is not an end-to-end performance claim. No body checking or host publication is deferred to request execution.

[Diagnostic summary](../plan/evidence/cpp-product-builtin-owner-profile-summary-2026-10-02.json). Complete stderr and phase traces are retained beside it.

## Five-strategy Node comparison

Ten equivalent cold-source pairs per flag validate one million measured responses. Each metric is assessed separately. Lower time/resource ratios are better; higher throughput ratios are better. All absolute round observations and spreads are retained.

### cpp-native-baseline

| Metric | VJ median | Node median | Paired VJ/Node | Ratio 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 81.0659 | 60.4766 | 1.3239 | 1.2951–1.3625 | Pass |
| All paths ready (ms) | 86.8491 | 67.4419 | 1.2704 | 1.2388–1.3018 | Pass |
| Throughput (requests/s) | 10168.2057 | 15433.9892 | 0.6593 | 0.6545–0.6643 | Pass |
| p95 (ms) | 3.0740 | 1.7759 | 1.7297 | 1.7210–1.7368 | Pass |
| CPU per valid response (ms) | 0.1510 | 0.0740 | 2.0405 | 2.0270–2.0685 | Fail |
| End RSS (MiB) | 106.9844 | 92.7109 | 1.1521 | 1.1495–1.2013 | Pass |

[Complete results](../plan/evidence/cpp-product-builtin-owner-five-native-2026-10-02.json).

### cpp-typed-slot-interpreter

| Metric | VJ median | Node median | Paired VJ/Node | Ratio 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 69.8153 | 60.1925 | 1.1596 | 1.1445–1.2020 | Pass |
| All paths ready (ms) | 74.7418 | 67.1093 | 1.1120 | 1.0973–1.1637 | Pass |
| Throughput (requests/s) | 10234.3975 | 15397.5317 | 0.6643 | 0.6621–0.6691 | Pass |
| p95 (ms) | 3.1117 | 1.7805 | 1.7475 | 1.7369–1.7564 | Pass |
| CPU per valid response (ms) | 0.1260 | 0.0740 | 1.7047 | 1.6892–1.7211 | Pass |
| End RSS (MiB) | 67.3984 | 93.0703 | 0.7251 | 0.7214–0.7458 | Pass |

[Complete results](../plan/evidence/cpp-product-builtin-owner-five-typed-slot-interpreter-2026-10-02.json).

### cpp-tiered-jit

| Metric | VJ median | Node median | Paired VJ/Node | Ratio 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 80.9956 | 60.2330 | 1.3383 | 1.3240–1.3824 | Pass |
| All paths ready (ms) | 86.7509 | 67.2642 | 1.2835 | 1.2750–1.3359 | Pass |
| Throughput (requests/s) | 9826.8078 | 15461.9906 | 0.6321 | 0.6224–0.6419 | Pass |
| p95 (ms) | 3.2022 | 1.7688 | 1.8089 | 1.7630–1.8905 | Pass |
| CPU per valid response (ms) | 0.2330 | 0.0740 | 3.1892 | 3.1295–3.2055 | Fail |
| End RSS (MiB) | 118.6094 | 92.8125 | 1.2856 | 1.2726–1.3089 | Pass |

[Complete results](../plan/evidence/cpp-product-builtin-owner-five-tiered-2026-10-02.json).

### cpp-trace-jit

| Metric | VJ median | Node median | Paired VJ/Node | Ratio 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 84.1021 | 59.8222 | 1.3870 | 1.3688–1.4315 | Pass |
| All paths ready (ms) | 93.5586 | 66.7956 | 1.3830 | 1.3737–1.4369 | Pass |
| Throughput (requests/s) | 5890.5921 | 15422.5860 | 0.3812 | 0.3785–0.3861 | Fail |
| p95 (ms) | 5.3224 | 1.7789 | 2.9959 | 2.9598–3.0202 | Fail |
| CPU per valid response (ms) | 0.2010 | 0.0740 | 2.7230 | 2.7162–2.7534 | Fail |
| End RSS (MiB) | 84.6484 | 92.6094 | 0.9155 | 0.9084–0.9594 | Pass |

[Complete results](../plan/evidence/cpp-product-builtin-owner-five-trace-2026-10-02.json).

### cpp-whole-program-aot

| Metric | VJ median | Node median | Paired VJ/Node | Ratio 95% interval | Gate |
| --- | ---: | ---: | ---: | --- | --- |
| Application ready (ms) | 83.1685 | 60.2724 | 1.3798 | 1.3379–1.4105 | Pass |
| All paths ready (ms) | 89.5152 | 67.3106 | 1.3301 | 1.2984–1.3727 | Pass |
| Throughput (requests/s) | 9125.4802 | 15356.7937 | 0.5928 | 0.5901–0.5954 | Pass |
| p95 (ms) | 3.3724 | 1.7847 | 1.8881 | 1.8815–1.9094 | Pass |
| CPU per valid response (ms) | 0.2475 | 0.0740 | 3.3378 | 3.3223–3.3716 | Fail |
| End RSS (MiB) | 125.1641 | 92.7500 | 1.3479 | 1.3454–1.3971 | Pass |

[Complete results](../plan/evidence/cpp-product-builtin-owner-five-whole-program-aot-2026-10-02.json).

## Remaining work and reproduction

Typed-slot meets the six sampled public-read gates. Other strategies retain CPU and/or throughput/p95 shortfalls. These results do not establish full authentication, mutation, media, HTML, source-free warm startup, peak RSS, long-duration behavior, or graceful lifecycle parity. C++ processes terminate by SIGTERM. The language goal is incomplete and C++ remains selected; this positive result does not trigger a Rust fallback.

Run the retained helpers sequentially from the repository root: run_acceptance.py, run_controlled_comparison.py, run_builtin_fixtures.py, and run_complete_profile.py under zig-out/performance/cpp-product-builtin-owner-2026-10-02. The first runs guarded builds, selected-product checks, and all five Node comparisons. The controlled helper selects the retained previous stage explicitly. Do not run other builds or loads concurrently. Exact flags, source hashes, binary identities, workloads, and limitations are in the [stage manifest](../plan/evidence/cpp-product-builtin-owner-stage-2026-10-02.json).
