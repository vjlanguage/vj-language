# C++ Native Global Code Generation: Five-Strategy Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: component implemented and validated; full goal incomplete.

## Implementation and correctness

Native-baseline and AOT now compile supported synchronous global loads and stores against the canonical ProgramInstance. Function-unit jobs retain the immutable layout, generated frames preserve the borrowed instance, and collecting host calls enumerate current globals after stores. Module initializers remain scheduler-owned. Function and Task global accesses, native captures/resumption, and tiered/trace global admission remain incomplete. No Rust or Cargo changes belong to this scope.

Review found a missing StoreGlobal operand in both safepoint liveness passes and ABI state reads before header validation; both owning implementations are corrected. Tests exercise GC before and after stores, successor-block liveness, nonzero slots, instance isolation, foreign owners/arenas, uninitialized reads and failure before later host effects. The emitted missing-state guard was reviewed in source; managed rejection tests do not directly cover that LLVM branch.

Five Debug backend/strategy components, native and checked-runtime ASan/UBSan components, seven HTTP checks, five guarded ReleaseFast products, fifteen ordinary module fixtures and five uncalled-invalid-import fixtures pass. The first incorrect raw-context test, pre-main LLVM static-link sanitizer failure, and interrupted pre-guard build tree remain rejected evidence. CMake now follows the installed LLVM shared/static distribution contract through official llvm_config; no sanitizer suppression was added. Prebuilt LLVM internals are not sanitized. Product Zig linkage is unchanged by that CMake fix.

## Equivalent ordinary-product results

Fixed nineteen-path populated-response-contract-v2 public reads, keep-alive, concurrency 16, 10,000 requests per run, ten VJ/Node pairs per flag. Every measured status, body and required header qualifies; all processes exit normally with code zero. One million responses qualify in the five-strategy comparison. Source caching is disabled; every VJ run uses ordinary source compilation. OS page cache is not evicted. This is public-read acceptance, not full application or warm-artifact acceptance.

Absolute values below are medians. Paired ratios are medians of per-pair ratios, so they need not equal the ratio of displayed medians. Intervals use 10,000 paired bootstrap samples, seed 20261002. RSS is end-of-run RSS, not peak.

| Flag | Metric | VJ median | Node median | Paired VJ/Node | 95% interval | Initial gate |
|---|---|---:|---:|---:|---|---|
| cpp-native-baseline | readyMs | 62.569167 | 61.462167 | 0.985191 | 0.917167-1.065993 | Pass |
| cpp-native-baseline | allPathsReadyMs | 67.989478 | 68.882167 | 0.953398 | 0.890262-1.028011 | Pass |
| cpp-native-baseline | throughput | 11870.133310 | 14904.902182 | 0.795720 | 0.789613-0.805066 | Pass |
| cpp-native-baseline | p95Ms | 2.680584 | 1.822479 | 1.472812 | 1.461552-1.479910 | Pass |
| cpp-native-baseline | cpuMsPerResponse | 0.131000 | 0.076000 | 1.725478 | 1.710526-1.746667 | Pass |
| cpp-native-baseline | endRssBytes | 89874432.000000 | 95207424.000000 | 0.945162 | 0.921322-0.965706 | Pass |
| cpp-typed-slot-interpreter | readyMs | 50.864312 | 61.554001 | 0.813065 | 0.776653-0.840999 | Pass |
| cpp-typed-slot-interpreter | allPathsReadyMs | 55.942229 | 69.167146 | 0.812786 | 0.768151-0.824319 | Pass |
| cpp-typed-slot-interpreter | throughput | 10691.284302 | 15206.435691 | 0.705306 | 0.696498-0.753988 | Pass |
| cpp-typed-slot-interpreter | p95Ms | 2.986875 | 1.804730 | 1.654770 | 1.559495-1.674963 | Pass |
| cpp-typed-slot-interpreter | cpuMsPerResponse | 0.122000 | 0.075000 | 1.630901 | 1.565926-1.641892 | Pass |
| cpp-typed-slot-interpreter | endRssBytes | 53567488.000000 | 97509376.000000 | 0.551348 | 0.548338-0.576550 | Pass |
| cpp-tiered-jit | readyMs | 64.506563 | 67.389041 | 0.968703 | 0.940224-1.053408 | Pass |
| cpp-tiered-jit | allPathsReadyMs | 69.819522 | 75.436542 | 0.965760 | 0.911707-1.021159 | Pass |
| cpp-tiered-jit | throughput | 11365.002387 | 14290.513755 | 0.794194 | 0.650607-0.853690 | Pass |
| cpp-tiered-jit | p95Ms | 2.740625 | 1.886479 | 1.476592 | 1.325917-1.955852 | Pass |
| cpp-tiered-jit | cpuMsPerResponse | 0.145500 | 0.079000 | 1.864552 | 1.789952-2.088608 | Fail |
| cpp-tiered-jit | endRssBytes | 103407616.000000 | 95666176.000000 | 1.080259 | 1.059252-1.111970 | Pass |
| cpp-trace-jit | readyMs | 63.574729 | 61.575709 | 0.970576 | 0.917516-1.058920 | Pass |
| cpp-trace-jit | allPathsReadyMs | 68.445188 | 70.068062 | 0.953381 | 0.891154-1.015778 | Pass |
| cpp-trace-jit | throughput | 10341.337669 | 14801.568860 | 0.696338 | 0.691040-0.720859 | Pass |
| cpp-trace-jit | p95Ms | 3.076062 | 1.833104 | 1.688301 | 1.624573-1.704190 | Pass |
| cpp-trace-jit | cpuMsPerResponse | 0.126500 | 0.077000 | 1.642456 | 1.604025-1.671053 | Pass |
| cpp-trace-jit | endRssBytes | 70270976.000000 | 93446144.000000 | 0.752083 | 0.718881-0.754491 | Pass |
| cpp-whole-program-aot | readyMs | 63.062251 | 60.676854 | 1.033541 | 0.960054-1.052974 | Pass |
| cpp-whole-program-aot | allPathsReadyMs | 68.347500 | 67.810917 | 1.002262 | 0.952779-1.017140 | Pass |
| cpp-whole-program-aot | throughput | 12044.452104 | 15136.580442 | 0.796444 | 0.783891-0.803484 | Pass |
| cpp-whole-program-aot | p95Ms | 2.638625 | 1.797416 | 1.462749 | 1.459745-1.474504 | Pass |
| cpp-whole-program-aot | cpuMsPerResponse | 0.126000 | 0.075000 | 1.680000 | 1.666667-1.693333 | Pass |
| cpp-whole-program-aot | endRssBytes | 89341952.000000 | 93519872.000000 | 0.955326 | 0.917542-0.962284 | Pass |

Tiered CPU/response is not stably within the initial twofold gate: median 1.864552x, interval 1.789952-2.088608x. The other twenty-nine sampled gates pass. Keep this failed gate; a passing median does not override its interval.

## Direct AOT revision control

Ten alternating groups compare the retained authenticated-state-entry product with this candidate, each with a Node companion: 400,000 further uninstrumented responses qualify. Historical helper filename controlled_typed.py explicitly selects cpp-whole-program-aot and verifies both retained binary sets.

| Metric | Baseline median | Candidate median | Candidate/baseline | 95% interval |
|---|---:|---:|---:|---|
| timeToReadyMs | 62.584250 | 63.249479 | 1.013615 | 0.999030-1.019860 |
| timeToAllPathsReadyMs | 70.897270 | 71.710604 | 1.014760 | 0.998802-1.019059 |
| throughputRequestsPerSecond | 11750.533403 | 11858.878831 | 1.012808 | 1.006244-1.021296 |
| cpuMsPerValidatedResponse | 0.126000 | 0.127000 | 1.000000 | 0.996094-1.008000 |
| rssBytes | 89014272.000000 | 89448448.000000 | 1.004690 | 1.003217-1.007111 |
| latencyMs.p95 | 2.701146 | 2.676312 | 0.989501 | 0.987685-0.991165 |

Throughput improves 1.2808% and p95 decreases 1.0499%; their intervals exclude no change. CPU/response has no established improvement. Startup intervals include no change. End RSS increases 0.4690% with an interval excluding no change. These are whole-component effects, not isolated helper costs or proof that global access explains the remaining Node CPU gap.

## Current running-only CPU diagnostic

After uninstrumented acceptance, one current AOT run qualifies 300,000 responses and exits normally. Time Profiler attaches after process observation and a one-second delay, with a twelve-second running-only window, 1 ms sampling and no waiting-thread samples. This adds diagnostic evidence, not another performance score. The exported table contains no process-environment table.

| Exclusive owning category | Sampled weight share |
|---|---:|
| database | 33.1150% |
| checked_execution_scheduler | 31.1737% |
| host_value_runtime | 16.0046% |
| http_transport_dispatch | 9.9946% |
| collector | 9.3155% |
| compiler | 0.3967% |

There are 16,639 samples. Owner categories are heuristic, mutually exclusive nearest named subsystem assignments, with collector/compiler ancestry precedence. Incomplete native symbols, profiler perturbation and one window limit attribution. The window request count is unknown: these shares cannot be converted to per-request CPU or fractions of the Node gap. Do not compare them as causal changes against a previous revision's profile.

Checked execution/scheduler, host/value runtime and GC still account for substantial sampled work. Source confirms that stepping reads rich checked CFG instruction objects; complete native async and captures remain excluded. The next investigation compares compact execution records and complete native continuations against this boundary. Record density is a candidate mechanism, not a proven largest cause or a speedup estimate. Preserve full static checking, phi/suspension roots, callable lifetime and host diagnostics while replacing execution data ownership.

## Reproduction, identity and remaining gates

Run the archived accept_serial.py serially from this repository using the recorded source identities. Retained local products live under zig-out/performance/cpp-native-global-codegen-2026-10-02/. Runtime profiling is separate, through runtime-profile/run_serial.py. All 7,275 source inputs and fifteen retained binaries verify after both performance and diagnostic runs. Before/after snapshots and component.diff cover the ten edited C++/CMake files. The archive excludes binaries, CMake build trees and raw trace bundles.

Full writes/media, valid warm artifacts, peak memory, long steady-state load, platform coverage, complete native async/captures and the failed tiered CPU interval remain open. No completion percentage or full-goal success is assigned.

- [Metrics and intervals](../plan/evidence/cpp-native-global-codegen-2026-10-02/summary.json)
- [Retained AOT control](../plan/evidence/cpp-native-global-codegen-2026-10-02/controlled-summary.json)
- [Runtime CPU table](../plan/evidence/cpp-native-global-codegen-2026-10-02/runtime-profile/cpu-summary.json)
- [Source review and limitations](../plan/evidence/cpp-native-global-codegen-2026-10-02/source-review.json)
- [Final identities](../plan/evidence/cpp-native-global-codegen-2026-10-02/final-identities.json)
- [Acceptance commands](../plan/evidence/cpp-native-global-codegen-2026-10-02/acceptance-commands.json)
