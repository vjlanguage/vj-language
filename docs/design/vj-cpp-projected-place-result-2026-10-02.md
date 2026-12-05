# C++ projected Place lowering result

## Implemented boundary

The direct C++ source producer now has one checked Place abstraction for root
assignment, record/array projections and append. It replaces the local-only
single-projection assignment branch and identifier-only append branch. A Place
retains canonical local/capture-cell or global storage and an ordered typed
projection path. Dynamic indices evaluate once before RHS/argument evaluation;
commit loads current canonical storage afterward, including after await, and
writes owned intermediate values back from leaf to root.

Root rebinding during RHS evaluation now selects the newly bound storage at
commit. This is an explicit semantic redesign, not an unchanged legacy receiver
snapshot rule. Assignment returns the original RHS independently of the stored
copy. No ABI layout, execution selector, collector, ValueStore representation,
Rust or Cargo input changed. The old production mutation branches are removed;
there is no permanent local-only fallback.

This is the producer prerequisite inside ownership-reset step 1. It is not full
ownership SSA, explicit Copy/Move conventions, an immutable verified program
owner, reference counting or wrapper removal. Existing COW wrappers and owned
intermediate reads remain. There was no predicted allocation reduction for this
stage. [Contract selected before implementation](vj-cpp-projected-place-lowering-2026-10-02.md).

## Correctness qualification

- Five component configurations pass three checks each: checked scalar source
  lowering, aggregate language primitives, and shared borrow admission (15
  executions). Native ASan/UBSan versions pass the same three. Generated native
  code itself is not sanitizer-instrumented.
- Five freshly built ReleaseFast ordinary products pass 65 source checks. Valid
  checks confirm actual source parsing. Existing negative checks reject missing
  main and invalid uncalled bodies before user effects.
- The new source fixture executes 96 iterations per product: nested record and
  array writes, projected append, independent aliases, assignment-result
  independence, captured shared storage, globals, once-only index/RHS order,
  await/resume and root rebinding both synchronously and during await.
- Read-only C++ review approves the delta. Review is separate from executed
  qualification. Failure/OOM atomicity, retained pre-rebind global aliases and
  genuinely pending host-operation lifetime tests remain unproven. Hot async
  source calls are not evidence of pending network/database suspension.

Small correctness fixtures are not performance workloads. These checks do not
establish full language or final ownership-representation acceptance.

## Ordinary five-strategy application measurements

Fixed populated-response-contract-v2, 19 public-read paths, c16 keep-alive and
10,000 measured requests per process. Ten alternating VJ/Node pairs per flag
qualify 1,000,000 measured responses. Status, body and required headers qualify
every counted response; all children exit gracefully. Ordinary source compilation
is selected with the source cache disabled and diagnostics off. Provisioning is
excluded from readiness, OS page cache is not purged, and RSS is sampled at load
end rather than peak. Node v24.14.1, macOS ARM64 Apple M4.

| Flag | Metric | VJ median | Node median | Paired VJ/Node | 95% interval | Observed ratio range |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | readyMs | 57.304855 | 60.228187 | 0.950161 | 0.907991–0.975171 | 0.521792–1.014393 |
| cpp-native-baseline | allPathsReadyMs | 62.162833 | 67.184896 | 0.922932 | 0.883629–0.945571 | 0.551774–0.976982 |
| cpp-native-baseline | throughput | 12863.608488 | 15225.433953 | 0.841855 | 0.834526–0.849501 | 0.815845–0.863780 |
| cpp-native-baseline | p95Ms | 2.351875 | 1.796313 | 1.312373 | 1.299823–1.320343 | 1.298715–1.336595 |
| cpp-native-baseline | cpuMsPerResponse | 0.121000 | 0.075000 | 1.626667 | 1.606667–1.641892 | 1.592105–1.666667 |
| cpp-native-baseline | endRssBytes | 83894272.000000 | 97239040.000000 | 0.863709 | 0.856372–0.877973 | 0.854170–0.918461 |
| cpp-typed-slot-interpreter | readyMs | 45.891291 | 60.632542 | 0.764681 | 0.736636–0.861055 | 0.701093–1.258237 |
| cpp-typed-slot-interpreter | allPathsReadyMs | 50.586375 | 67.639167 | 0.758773 | 0.728116–0.837052 | 0.695522–1.203457 |
| cpp-typed-slot-interpreter | throughput | 11893.844623 | 15207.480530 | 0.779851 | 0.774064–0.787509 | 0.771054–0.800097 |
| cpp-typed-slot-interpreter | p95Ms | 2.687041 | 1.797687 | 1.495731 | 1.487139–1.509331 | 1.451592–1.513118 |
| cpp-typed-slot-interpreter | cpuMsPerResponse | 0.111000 | 0.075000 | 1.483421 | 1.470263–1.503423 | 1.460526–1.527027 |
| cpp-typed-slot-interpreter | endRssBytes | 46841856.000000 | 97337344.000000 | 0.481387 | 0.477702–0.499294 | 0.476949–0.501843 |
| cpp-tiered-jit | readyMs | 57.264354 | 59.531478 | 0.963243 | 0.947754–0.994848 | 0.912303–1.049716 |
| cpp-tiered-jit | allPathsReadyMs | 62.166187 | 66.599938 | 0.940967 | 0.918836–0.968440 | 0.890819–1.054480 |
| cpp-tiered-jit | throughput | 12859.438806 | 15249.252361 | 0.841258 | 0.834605–0.845847 | 0.828884–0.848653 |
| cpp-tiered-jit | p95Ms | 2.365208 | 1.796312 | 1.323514 | 1.311839–1.330098 | 1.306127–1.338603 |
| cpp-tiered-jit | cpuMsPerResponse | 0.128000 | 0.074500 | 1.722973 | 1.706667–1.729730 | 1.684211–1.746667 |
| cpp-tiered-jit | endRssBytes | 94150656.000000 | 97247232.000000 | 0.966761 | 0.964328–0.972505 | 0.962582–1.003162 |
| cpp-trace-jit | readyMs | 57.334374 | 60.007792 | 0.960998 | 0.922587–0.987238 | 0.885153–1.023585 |
| cpp-trace-jit | allPathsReadyMs | 61.985667 | 67.007000 | 0.931892 | 0.890082–0.949325 | 0.863134–1.026855 |
| cpp-trace-jit | throughput | 11603.315665 | 15294.299606 | 0.760539 | 0.753298–0.762419 | 0.750853–0.763729 |
| cpp-trace-jit | p95Ms | 2.755604 | 1.793959 | 1.539095 | 1.530341–1.545822 | 1.523598–1.550890 |
| cpp-trace-jit | cpuMsPerResponse | 0.114000 | 0.075000 | 1.520000 | 1.520000–1.539474 | 1.506667–1.540541 |
| cpp-trace-jit | endRssBytes | 63455232.000000 | 95232000.000000 | 0.665359 | 0.651424–0.679419 | 0.647445–0.681570 |
| cpp-whole-program-aot | readyMs | 57.963646 | 60.986187 | 0.951507 | 0.926149–0.978886 | 0.897866–1.006160 |
| cpp-whole-program-aot | allPathsReadyMs | 62.957459 | 67.841333 | 0.928327 | 0.907844–0.958509 | 0.878589–1.015008 |
| cpp-whole-program-aot | throughput | 12987.441193 | 15288.196119 | 0.848249 | 0.839581–0.856333 | 0.802321–0.862950 |
| cpp-whole-program-aot | p95Ms | 2.329979 | 1.786730 | 1.305252 | 1.290104–1.316228 | 1.283226–1.326579 |
| cpp-whole-program-aot | cpuMsPerResponse | 0.118000 | 0.075000 | 1.581081 | 1.573333–1.597387 | 1.560000–1.653333 |
| cpp-whole-program-aot | endRssBytes | 85884928.000000 | 97001472.000000 | 0.887680 | 0.882192–0.919080 | 0.870860–0.929859 |

Readiness/all-path readiness/p95 units are ms; throughput is valid responses/s;
CPU is ms/valid response; RSS is bytes. Bootstrap intervals use paired median
ratios, 10,000 resamples and seed 20261002. All 30 sampled median/interval gates
meet the initial twofold threshold for this short read contract. This is not
acceptance of other workloads, future runs or the full goal. The AOT flag name
does not establish pure whole-application AOT coverage.

## Retained previous/current native comparison

Ten alternating old/new native pairs with fresh Node controls qualify another
400,000 measured responses. Previous product is cpp-borrow-admission-2026-10-02.
Both revisions retain their original adjacent resources and have diagnostics off.

| Metric | Previous median | Current median | Paired current/previous | 95% interval |
| --- | ---: | ---: | ---: | ---: |
| timeToReadyMs | 61.811937 | 60.536938 | 0.978733 | 0.946485–1.009099 |
| timeToAllPathsReadyMs | 69.868416 | 68.225188 | 0.978703 | 0.948898–1.004643 |
| throughputRequestsPerSecond | 12602.947906 | 12641.395418 | 0.999480 | 0.996131–1.009143 |
| cpuMsPerValidatedResponse | 0.122000 | 0.122000 | 1.000000 | 0.991870–1.008197 |
| rssBytes | 84041728.000000 | 84041728.000000 | 1.000000 | 0.991753–1.006072 |
| latencyMs.p95 | 2.395666 | 2.386375 | 0.997761 | 0.992863–1.002722 |

Every interval includes one. No startup, throughput, CPU, latency or memory
improvement is established. The same evidence also does not prove zero overhead.
Do not describe producer generality or a lower readiness point estimate as a
performance gain. This experiment isolates the native producer delta; the five
independent Node sweeps do not prove per-flag causal improvements.

## Identities and reproduction

Frozen source/build/workload count: 7,316. Owned implementation delta is
`checked_expression_cfg.hpp`; the source fixture is new. The before snapshot
matches the retained previous measured revision, preserving prior worktree
changes. Post-measurement verification checks all current inputs and both retained
bundles: each has 15 binaries and 100 runtime resources. No Rust/Cargo input delta.

Serial reproduction: build_five.py, qualify_sources.py, component commands in
component-checks.json, then measure.py (compare_five.py, summarize_five.py and
controlled_native.py). Guarded products use
`scripts/maintenance/vj_build.sh -Dcpp-solution=<flag> -Doptimize=ReleaseFast`.
Application commands and complete raw results are recorded in the archive.
Retain both original binary/resource bundles for the controlled comparison; a
new arbitrary rebuild is not the measured baseline.

[Raw evidence, snapshots, scripts, review and SHA-256 manifest](../plan/evidence/cpp-projected-places-2026-10-02/SHA256SUMS.json) (unavailable).

## Remaining work

Ownership-reset step 1 still needs typed owned storage, Copy/Move/Borrow effects,
all-path transfer verification and one checked-program owner across tiers. Do not
share mutable backing identities while any old in-place consumer remains.
Failure/OOM, pending host suspension, cycles and retained aliases require explicit
acceptance before changing the representation. A mutation-heavy equivalent real
application is required alongside the read workload.

Cold checking attribution remains a separate startup workstream. Warm valid
artifacts, independent first-response distributions, peak memory, long-duration
loads, broad errors/lifecycle semantics and other platforms remain open. The goal
is active; this stage completes a general producer boundary, not performance
parity or the complete ownership design.
