# C++ AOT Shared Symbol Ownership: Five-Strategy Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implementation retained; overall goal incomplete.

## Decision and implementation

The AOT worker now owns one compilation symbol session for its immutable checked program. Demand units emit real relocatable objects; installed function bodies are referenced rather than regenerated. Stable global function IDs, checked ABI validation, shared resources and transactional publication replace independent per-root loaders. Demand admission and object code-generation policy are unchanged. No Rust or Cargo code was modified.

The eager whole-program object experiment remains withdrawn. This implementation retains the shared ownership boundary without compiling every eligible function at startup. The [design contract](vj-cpp-aot-shared-symbol-owner-2026-10-02.md) records ownership, failure and lifetime rules.

## Workload and reproduction

Each of five frozen ReleaseFast products ran ten alternating VJ/Node pairs on the unchanged populated SQLite fixture and 19 public-read routes, including expected 404 responses. Each process served 10,000 measured requests at concurrency 16. All 1,000,000 measured responses passed status, content and relevant header checks. Startup uses the ordinary `vj run vjblog/api.vj` source path with source cache disabled; startup diagnostics are separate from performance scores. Every child exited normally without forced shutdown.

The retained previous AOT product and new product also ran ten alternating old/new pairs with contemporary Node controls, qualifying another 400,000 measured responses. Cold source means no VJ source/artifact cache; it does not imply an operating-system page-cache flush. RSS is end-of-run resident memory, not peak memory. Full application AOT and valid-artifact warm startup remain incomplete.

Reproduce serially from `zig-out/performance/cpp-aot-shared-symbol-five-2026-10-02`: `python3 component_tests.py`, `python3 build_five.py`, `python3 qualify_five.py`, `python3 uncalled_import.py`, `python3 lifecycle_five.py`, `python3 compare_five.py`, `python3 summarize_five.py`, `python3 controlled_aot.py`, `python3 profiles/refresh_startup.py`, and `python3 profiles/attribute_aot.py`. Run scripts using their full paths from the repository root. Retained binaries are under each strategy directory; build commands, environment, Node version, source identities and binary hashes are in the archived records.

## Current five-strategy comparison

Ratios are paired VJ/Node median ratios, not ratios of independent medians. Intervals are paired bootstrap 95% intervals, using 10,000 samples and seed 20261002. A sampled gate passes only when both the median and interval satisfy the 2x resource/time or 0.5x throughput boundary. These gates apply to this workload only.

| Strategy | Ready ratio | Throughput ratio | p95 ratio | CPU/response ratio | End RSS ratio | Sampled gates |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| cpp-native-baseline | 1.0354 | 0.8101 | 1.4580 | 1.6798 | 0.9224 | Pass |
| cpp-typed-slot-interpreter | 0.8569 | 0.7098 | 1.6518 | 1.6259 | 0.5685 | Pass |
| cpp-tiered-jit | 1.0325 | 0.7913 | 1.4813 | 1.8599 | 1.0578 | Pass |
| cpp-trace-jit | 1.0546 | 0.6959 | 1.6897 | 1.6515 | 0.7251 | Pass |
| cpp-whole-program-aot | 1.0488 | 0.7742 | 1.4931 | 2.5329 | 1.0844 | CPU fails |

### cpp-native-baseline

| Metric | VJ absolute median | Node absolute median | Paired ratio [95% interval] | Observed paired ratio range | Gate |
| --- | ---: | ---: | --- | --- | --- |
| Ready ms | 63.087146 | 60.992292 | 1.0354 [0.9972, 1.0629] | 0.6228–1.0677 | Pass |
| All paths ready ms | 68.802272 | 68.189562 | 1.0051 [0.9638, 1.0250] | 0.6589–1.0338 | Pass |
| Requests/s | 11602.887801 | 14191.505838 | 0.8101 [0.7870, 0.8192] | 0.7853–0.8930 | Pass |
| p95 ms | 2.747271 | 1.891374 | 1.4580 [1.4319, 1.4788] | 1.3082–1.4962 | Pass |
| CPU ms/response | 0.132000 | 0.079500 | 1.6798 [1.6310, 1.7125] | 1.5783–1.7143 | Pass |
| End RSS MiB | 85.484375 | 92.664062 | 0.9224 [0.9152, 0.9621] | 0.9123–0.9690 | Pass |

### cpp-typed-slot-interpreter

| Metric | VJ absolute median | Node absolute median | Paired ratio [95% interval] | Observed paired ratio range | Gate |
| --- | ---: | ---: | --- | --- | --- |
| Ready ms | 53.281083 | 61.165188 | 0.8569 [0.8040, 0.8988] | 0.7831–0.9424 | Pass |
| All paths ready ms | 58.059188 | 68.601062 | 0.8399 [0.7845, 0.8770] | 0.7729–0.9571 | Pass |
| Requests/s | 10547.450581 | 14685.826396 | 0.7098 [0.7031, 0.7252] | 0.6811–0.7999 | Pass |
| p95 ms | 3.023250 | 1.845729 | 1.6518 [1.6237, 1.6686] | 1.4821–1.6991 | Pass |
| CPU ms/response | 0.124000 | 0.076500 | 1.6259 [1.5874, 1.6405] | 1.4819–1.6974 | Pass |
| End RSS MiB | 50.687500 | 88.921875 | 0.5685 [0.5476, 0.5720] | 0.5455–0.5765 | Pass |

### cpp-tiered-jit

| Metric | VJ absolute median | Node absolute median | Paired ratio [95% interval] | Observed paired ratio range | Gate |
| --- | ---: | ---: | --- | --- | --- |
| Ready ms | 64.157854 | 63.208979 | 1.0325 [0.9839, 1.0660] | 0.9388–1.0790 | Pass |
| All paths ready ms | 69.681333 | 71.018542 | 1.0010 [0.9389, 1.0275] | 0.9158–1.0424 | Pass |
| Requests/s | 11392.400274 | 14448.738199 | 0.7913 [0.7575, 0.8044] | 0.7280–0.8155 | Pass |
| p95 ms | 2.755333 | 1.865646 | 1.4813 [1.4527, 1.5128] | 1.4296–1.5967 | Pass |
| CPU ms/response | 0.145500 | 0.078000 | 1.8599 [1.8228, 1.9082] | 1.8125–2.0132 | Pass |
| End RSS MiB | 98.250000 | 92.929688 | 1.0578 [1.0544, 1.0805] | 1.0535–1.1106 | Pass |

### cpp-trace-jit

| Metric | VJ absolute median | Node absolute median | Paired ratio [95% interval] | Observed paired ratio range | Gate |
| --- | ---: | ---: | --- | --- | --- |
| Ready ms | 63.711062 | 60.999188 | 1.0546 [0.9720, 1.0832] | 0.8414–1.1649 | Pass |
| All paths ready ms | 69.150292 | 68.312895 | 1.0150 [0.9459, 1.0444] | 0.8508–1.1164 | Pass |
| Requests/s | 10359.386316 | 14849.930772 | 0.6959 [0.6884, 0.7081] | 0.6839–0.7375 | Pass |
| p95 ms | 3.073688 | 1.825833 | 1.6897 [1.6560, 1.6995] | 1.5601–1.7099 | Pass |
| CPU ms/response | 0.126000 | 0.076500 | 1.6515 [1.6142, 1.6801] | 1.5750–1.6892 | Pass |
| End RSS MiB | 67.054688 | 92.593750 | 0.7251 [0.7187, 0.7561] | 0.7162–0.7588 | Pass |

### cpp-whole-program-aot

| Metric | VJ absolute median | Node absolute median | Paired ratio [95% interval] | Observed paired ratio range | Gate |
| --- | ---: | ---: | --- | --- | --- |
| Ready ms | 63.906229 | 61.011875 | 1.0488 [1.0010, 1.0612] | 0.9339–1.0756 | Pass |
| All paths ready ms | 69.389646 | 68.595167 | 1.0120 [0.9779, 1.0427] | 0.9170–1.0602 | Pass |
| Requests/s | 11672.606442 | 14974.080995 | 0.7742 [0.7686, 0.7904] | 0.6833–0.8230 | Pass |
| p95 ms | 2.721604 | 1.820021 | 1.4931 [1.4799, 1.5220] | 1.4115–1.7362 | Pass |
| CPU ms/response | 0.192500 | 0.076000 | 2.5329 [2.5099, 2.5921] | 2.4872–2.8378 | Fail |
| End RSS MiB | 98.523438 | 90.843750 | 1.0844 [1.0625, 1.1108] | 1.0536–1.1194 | Pass |

## Controlled previous/new AOT comparison

These ratios compare the retained prior AOT implementation with this six-file implementation change in the same alternating session. Independent historical VJ/Node sweeps are not causal evidence.

| Metric | Previous absolute median | New absolute median | New/previous paired ratio [95% interval] | Interpretation |
| --- | ---: | ---: | --- | --- |
| timeToReadyMs | 63.347938 | 62.311625 | 0.9805 [0.9671, 0.9997] | Small decrease; interval barely excludes 1 |
| timeToAllPathsReadyMs | 72.329624 | 71.069229 | 0.9841 [0.9750, 1.0004] | No established change |
| throughputRequestsPerSecond | 11371.319233 | 11562.732692 | 1.0203 [0.9963, 1.0338] | No established change |
| cpuMsPerValidatedResponse | 0.203000 | 0.193000 | 0.9531 [0.9345, 0.9701] | 4.69% decrease |
| rssBytes (MiB) | 105.929688 | 98.500000 | 0.9310 [0.9287, 0.9349] | 6.90% decrease in end RSS |
| latencyMs.p95 | 2.779729 | 2.735917 | 0.9842 [0.9653, 1.0063] | No established change |

The runtime CPU and memory benefits support retaining the shared owner. Throughput and p95 speedups are not established. AOT CPU remains 2.5329x Node [2.5099, 2.5921], so the architecture change has not closed its acceptance gap.

## Current startup and compilation attribution

The old 44 ms semantic / 75 ms generic IR observation belongs to a historical product revision. Current startup does not construct the generic IR. Complete transitive static checking remains before effects, followed by direct checked-CFG construction. Nested import/interface timings are included in semantic analysis and must not be added to it.

| Strategy | Phase | Diagnostic median ms | Observed range ms |
| --- | --- | ---: | --- |
| cpp-typed-slot-interpreter | semantic.analysis | 20.765 | 20.761–20.843 |
| cpp-typed-slot-interpreter | cpp.checked-program-lowering | 6.111 | 6.076–6.133 |
| cpp-typed-slot-interpreter | cpp.typed-program-setup | 4.167 | 4.162–4.310 |
| cpp-tiered-jit | semantic.analysis | 20.744 | 20.581–20.962 |
| cpp-tiered-jit | cpp.checked-program-lowering | 6.148 | 6.068–6.222 |
| cpp-tiered-jit | cpp.typed-program-setup | 4.115 | 4.081–4.134 |

Six startup diagnostic processes qualified 180 responses. AOT compilation diagnostics for 10,000 and 120,000 requests each completed 63 successful demand jobs. Both published exactly 94 distinct bodies, despite 242 function appearances in copied closure metadata. Metadata repetition is not repeated body emission. Whole-job compiler CPU was 860.766 ms and 829.731 ms respectively; the diagnostic 120,000-response run measured 0.114750 CPU ms/response but is not a matched Node acceptance run.

The job interval spans startup, load and shutdown and cannot be subtracted from timed load CPU. Older job counts differ (60/89 or 63/94), so comparing aggregate diagnostic CPU alone does not establish a percentage gain. Shared bodies are now emitted once, but per-demand-unit wrapper generation, CFG copying/validation, LLVM setup/optimization/code generation, object emission and relocation still recur. Their individual costs are not yet attributed. The next investigation must partition those costs and runtime execution on the same revision before selecting compilation granularity or target policy.

## Correctness and remaining acceptance

- All five backend/executor pairs passed: ten component test executions, including standalone object emission and linked execution.
- Shared-object tests cover noncontiguous global IDs, distinct roots sharing one callee, published definition counts, exported function values, recursion, rejected null/duplicate/incompatible IDs and retained handles after session/other-handle release.
- Fifteen ordinary product fixtures, five uncalled imported-body rejection cases before side effects, and ten lifecycle cases passed.
- An initial test fixture omitted the execution context required for a function value; supplying the real arena owner corrected the fixture, and the full five-strategy component matrix was rerun. Production callable ownership was not bypassed.
- Read-only C++ review found no blocking issue. Actual object relocation/publication failure injection remains uncovered; validation rejection and retained resource lifetime are tested.
- Full application AOT, portable valid-artifact warm startup, broad mutation/error workloads, peak memory, sustained long-run behavior and platform parity remain incomplete or unknown. No full-goal completion is claimed.

## Evidence

The stage froze 7,274 source inputs and 15 retained product binary hashes, checked before and after measurement. Relative to the accepted host-effects stage, six C++ files changed; no Rust/Cargo input changed. Raw results, reproducible helper scripts, build/test output, startup traces and compilation JSONL records are archived under `docs/plan/evidence/cpp-aot-shared-symbol-five-2026-10-02-*` with a SHA-256 manifest. Production sources and products were not edited while builds or measurements were running.
