# C++ immutable aggregate candidate result

## Implemented boundary and status

Published Array, Object and Record values now share immutable heap identities.
Reads and explicit copies validate and return the same handle without allocating
mutable wrappers. Setters prepare a new version and replace their caller slot
only after allocation succeeds. Checked source Place lowering consumes returned
handles from leaf to root. Source assignment and append semantics remain as
selected by the projected Place contract. Array storage is a 32-way persistent
indexed tree; records and dynamic objects copy flat containers on update.

The old detach helpers and generic-IR mutation writeback are removed. Historical
generic-IR aggregate mutations reject explicitly because they lack canonical Place
storage. Ordinary source execution uses checked source CFG directly. Record/Array
Write and Array Append require Handle results; old Void shapes reject. The native
execution-context ABI version is six. No Rust/Cargo input or new selector changed.

This is a candidate qualified for the fixed public-read workload. It is not full
ownership SSA or acceptance of mutation-heavy applications, sustained workloads,
all language semantics, or the complete goal. Flat record/object writes and
persistent node allocations can have different costs on other workloads.

[Design selected before implementation](vj-cpp-immutable-aggregate-candidate-2026-10-02.md).

## Correctness qualification

- Native CMake suite: 38/38 passed, including HTTP value boundaries, tracing,
  native capability retention and exactly-once resource disposal.
- Six component checks in each of five configurations: 30/30 passed.
- Four native ASan/UBSan components passed. Generated native code itself is not
  sanitizer-instrumented.
- Five fresh ReleaseFast products pass 65 ordinary `vj run` source checks:
  nested Place updates, aliases, assignment results, cells, globals, await,
  conversions, and rejection of uncalled invalid bodies before effects.
- Arrays at lengths 31/32/33, 1023/1024/1025 and 32767/32768/32769 preserve
  retained snapshots across writes, append and collection. Unit allocation
  failure budgets qualify four setters and array branch cloning/root growth.
  This injects ordinary C++ allocations in a test executable; it does not prove
  every failure in generated code, the scheduler or host I/O.
- Read-only C++ review approves the delta. Execution and review are separate.

Some tests initially failed because they assumed independent wrapper identity or
in-place helper updates. Those expectations were migrated to shared immutable
identity and returned versions while retaining mutation independence, stale-handle
and resource-lifetime checks. The final records report executed outcomes.

## Ordinary application measurements

Populated-response-contract-v2, 19 fixed public-read paths, c16 keep-alive,
10,000 measured requests per process, ten VJ/Node pairs per flag. Every counted
response validates status, body and required headers, and every child exits
gracefully. Total: 1,000,000 measured responses. Diagnostic instrumentation is off,
source cache is disabled, and ordinary source compilation runs. Provisioning is
excluded, OS page cache is not purged, and RSS is sampled at load end, not peak.
Node v24.14.1, macOS ARM64 Apple M4. AOT is the existing mixed strategy, not a
claim of pure whole-application AOT.

| Flag | Metric | VJ median | Node median | Paired VJ/Node | 95% interval | Observed ratio range |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | readyMs | 57.568479 | 60.781896 | 0.938824 | 0.923467–0.974360 | 0.520778–1.134137 |
| cpp-native-baseline | allPathsReadyMs | 62.547001 | 67.577250 | 0.919937 | 0.901216–0.940462 | 0.550957–1.077405 |
| cpp-native-baseline | throughput | 13741.601393 | 15208.320560 | 0.901234 | 0.891186–0.910705 | 0.878547–0.919214 |
| cpp-native-baseline | p95Ms | 2.193250 | 1.803188 | 1.219485 | 1.210239–1.234143 | 1.204756–1.239239 |
| cpp-native-baseline | cpuMsPerResponse | 0.116000 | 0.075000 | 1.546667 | 1.529912–1.566667 | 1.513158–1.594595 |
| cpp-native-baseline | endRssBytes | 83812352.000000 | 97337344.000000 | 0.865302 | 0.857213–0.884762 | 0.853789–0.908962 |
| cpp-typed-slot-interpreter | readyMs | 49.890229 | 60.206021 | 0.778825 | 0.732705–0.842648 | 0.685034–0.890401 |
| cpp-typed-slot-interpreter | allPathsReadyMs | 54.716479 | 67.172687 | 0.763981 | 0.729886–0.816170 | 0.677499–0.868218 |
| cpp-typed-slot-interpreter | throughput | 12606.537653 | 15226.655003 | 0.827071 | 0.816763–0.829793 | 0.804806–0.832806 |
| cpp-typed-slot-interpreter | p95Ms | 2.550479 | 1.798250 | 1.417281 | 1.413030–1.438687 | 1.403982–1.487267 |
| cpp-typed-slot-interpreter | cpuMsPerResponse | 0.107000 | 0.075000 | 1.433333 | 1.420000–1.455850 | 1.407895–1.465753 |
| cpp-typed-slot-interpreter | endRssBytes | 47022080.000000 | 97411072.000000 | 0.481599 | 0.481040–0.503782 | 0.479706–0.506733 |
| cpp-tiered-jit | readyMs | 57.783646 | 60.419667 | 0.951138 | 0.941132–0.985528 | 0.786522–1.193247 |
| cpp-tiered-jit | allPathsReadyMs | 62.341604 | 67.373875 | 0.925261 | 0.911857–0.959747 | 0.772511–1.142065 |
| cpp-tiered-jit | throughput | 13742.204640 | 15364.855707 | 0.896992 | 0.890601–0.901415 | 0.877134–0.904382 |
| cpp-tiered-jit | p95Ms | 2.212062 | 1.784500 | 1.239000 | 1.233777–1.244685 | 1.229921–1.271743 |
| cpp-tiered-jit | cpuMsPerResponse | 0.123000 | 0.074500 | 1.640000 | 1.635135–1.662162 | 1.626667–1.684932 |
| cpp-tiered-jit | endRssBytes | 93921280.000000 | 97206272.000000 | 0.966627 | 0.959523–1.007910 | 0.957215–1.012010 |
| cpp-trace-jit | readyMs | 57.339813 | 60.890104 | 0.939352 | 0.907592–0.970036 | 0.855028–1.005056 |
| cpp-trace-jit | allPathsReadyMs | 61.904938 | 67.784042 | 0.911862 | 0.881668–0.933700 | 0.834448–0.999856 |
| cpp-trace-jit | throughput | 12372.202162 | 15289.339807 | 0.809269 | 0.807314–0.811680 | 0.805270–0.817126 |
| cpp-trace-jit | p95Ms | 2.594125 | 1.790125 | 1.448724 | 1.442384–1.451756 | 1.437758–1.457404 |
| cpp-trace-jit | cpuMsPerResponse | 0.108500 | 0.075000 | 1.453333 | 1.440000–1.466216 | 1.440000–1.472973 |
| cpp-trace-jit | endRssBytes | 63627264.000000 | 97607680.000000 | 0.652605 | 0.650892–0.681746 | 0.648359–0.687478 |
| cpp-whole-program-aot | readyMs | 57.797667 | 60.624770 | 0.944454 | 0.873673–0.976100 | 0.861900–1.008163 |
| cpp-whole-program-aot | allPathsReadyMs | 62.897500 | 68.112813 | 0.922057 | 0.861371–0.950055 | 0.852373–1.012804 |
| cpp-whole-program-aot | throughput | 13967.730085 | 15271.208493 | 0.908408 | 0.902112–0.919121 | 0.898511–0.927562 |
| cpp-whole-program-aot | p95Ms | 2.169020 | 1.793916 | 1.212303 | 1.205550–1.217734 | 1.186161–1.223644 |
| cpp-whole-program-aot | cpuMsPerResponse | 0.112000 | 0.074000 | 1.513514 | 1.503423–1.520270 | 1.493333–1.534247 |
| cpp-whole-program-aot | endRssBytes | 86212608.000000 | 95289344.000000 | 0.906163 | 0.887858–0.929738 | 0.881333–0.932116 |

Ready/all-path readiness/p95 are milliseconds, throughput is valid responses/s,
CPU is milliseconds/valid response, and end RSS is bytes. Intervals use paired
median ratios and 10,000 bootstrap resamples with seed 20261002. All 30 sampled
median/interval gates meet the initial twofold threshold for this short contract.
These are not broader goal acceptance or warm-artifact/peak-memory measurements.

## Retained previous/candidate native comparison

Ten alternating retained projected-Place/candidate native pairs qualify another
400,000 responses, each process paired with Node. The table compares the source
processes directly, preserving the same workload and ordinary product path.

| Metric | Previous median | Candidate median | Paired candidate/previous | 95% interval | Observed ratio range |
| --- | ---: | ---: | ---: | ---: | ---: |
| timeToReadyMs | 62.794376 | 63.783583 | 1.008951 | 0.965634–1.063433 | 0.799228–1.082064 |
| timeToAllPathsReadyMs | 71.207666 | 71.738000 | 0.998221 | 0.968695–1.058819 | 0.793065–1.078032 |
| throughputRequestsPerSecond | 11808.394273 | 13049.153153 | 1.090740 | 1.065635–1.128987 | 0.754785–1.244155 |
| cpuMsPerValidatedResponse | 0.129000 | 0.120500 | 0.937282 | 0.913325–0.956000 | 0.849315–1.015504 |
| rssBytes | 84000768.000000 | 83894272.000000 | 0.999511 | 0.983505–1.005380 | 0.978311–1.012808 |
| latencyMs.p95 | 2.527916 | 2.280730 | 0.919005 | 0.872480–0.943577 | 0.749179–1.433595 |

This sample supports throughput +9.07% (ratio interval 1.06563–1.12899),
CPU/response -6.27% (0.91332–0.95600), and p95 -8.10%
(0.87248–0.94358). Startup and end-RSS intervals cross one, so no improvement is
established there. All runs, including the throughput ratio 0.75478 and p95 ratio
1.43359 outlier pair, are retained and included. Bootstrap intervals describe this
sample; they do not guarantee behavior outside it or resolve the outlier cause.

## Separate mechanism census

Five instrumented ordinary runs qualify another 50,000 responses. Every strategy
records 1,188,534 logical heap entries, versus the earlier census of 3,714,078
under the same fixed contract. Read/copy primitives allocate zero logical heap
entries in the new census. The 2,525,544-entry reduction is not a count of malloc
calls or bytes: persistent tree nodes are native allocations outside that counter.
The census includes startup and qualification, and its timing is not a benchmark
score. It verifies wrapper removal, not the fraction of all CPU explained by it.

## Startup and remaining work

The historical 44 ms semantics/75 ms generic-IR result is not the current product.
Ordinary C++ source execution returns before historical generic IR generation.
Earlier frozen current-path diagnostics attributed about 20–24 ms to complete
checking and 6–8 ms to CFG lowering; they have not been refreshed for this candidate
and must not be presented as new timing results. This representation change does
not target those frontend costs. Startup still requires exclusive operation
attribution before selecting another architectural change.

Next qualify a real equivalent application write workload and sustained/lifecycle
behavior before broader representation adoption. Retained pre-rebind global aliases
and genuinely pending host-operation lifetime acceptance remain open. Failure unit
checks and hot async fixtures do not close those application gates. Warm artifacts,
peak memory, first-response distributions, broader semantics and platforms remain
unknown. The goal remains active.

## Evidence and reproduction

Frozen identities cover 7,317 source/build/workload inputs. Postchecks verify both
retained bundles: 15 binaries and 100 resource files each. Changed inputs are the
candidate-owned C++ files; no Rust/Cargo delta occurred. Small evidence is archived
under `docs/plan/evidence/cpp-immutable-aggregates-2026-10-02/` with SHA256SUMS.json.
Large binaries remain under the local performance stage.

From the repository root, use the stage's `build_five.py`, `component_five.py`,
`qualify_sources.py`, and `measure.py` serially. Build/source/binary/resource
identity guards reject drift. `measure.py` runs the normal five-strategy comparison,
summary and retained native comparison. `profile_value_flow.py` runs separately in
a fresh diagnostic directory. The snapshot records preserve input identities,
commands, full captured logs and raw ratios. Do not reuse scores after changing
source, build configuration or the correctness/workload contract.
