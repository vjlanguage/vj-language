# C++ Access-Chain Borrowing: Five-Strategy Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: retained scoped implementation with controlled
typed-slot benefit. Full language and goal acceptance remain incomplete.

## Implementation and correctness

Checked lowering now distinguishes owned endpoints from borrowed intermediate
receivers in effect-free aggregate access chains. Compiler-owned borrowed read
operations retain layout, arena and bounds validation. No application selector,
source cache, prepared entry point, reduced workload, or Rust change was added.
The [ownership decision](vj-cpp-access-chain-borrowing-2026-10-02.md) specifies
the scope and escape rules.

ValueStore ASan/UBSan checks pass: borrowed aggregate reads allocate no wrapper,
borrowed child roots survive collection, owned copies isolate mutation, and
invalid bounds/layouts reject. All five guarded ReleaseFast products build.
All five ordinary source fixtures pass checked nested access, owned endpoint
mutation isolation, effectful-index whole-global replacement evaluation order,
and async resumed reads. Both borrowed read identities actually execute.

The first fixture attempted unsupported nested global aggregate mutation and
was rejected before execution. The corrected fixture uses supported whole-global
replacement; this does not claim that the unsupported form is fixed. Scoped
C++ review found no blocker for retaining this candidate. In-place mutation
through an aliased nested receiver and full-language coverage remain unproven.

## Controlled change versus retained prior product

Ten alternating typed-slot baseline/candidate groups each include an equivalent
Node control. All 400,000 responses qualify; all children exit normally.
The baseline is the immediately preceding host-census product with diagnostics
disabled. Both products share the same host census code; the candidate changes
only the three borrowing headers and its ValueStore test. Frozen inputs and
retained binary identities verify.

| Metric | Baseline median | Candidate median | Candidate/baseline | 95% interval |
| --- | ---: | ---: | ---: | ---: |
| Ready ms | 48.7194 | 48.7979 | 1.000086 | 0.992596-1.015775 |
| All paths ready ms | 56.4767 | 56.3919 | 1.000767 | 0.990959-1.013836 |
| Valid responses/s | 10330.7440 | 10624.9282 | 1.028473 | 1.023879-1.033895 |
| CPU ms/valid response | 0.1250 | 0.1220 | 0.979935 | 0.972127-0.983871 |
| p95 ms | 3.0741 | 2.9649 | 0.965263 | 0.961189-0.968086 |
| End RSS bytes | 53370880 | 53682176 | 1.006595 | 1.000614-1.008616 |

Controlled evidence supports throughput +2.85%, CPU/response -2.01%, and
p95 -3.47%. Startup is inconclusive. End RSS increases 0.66%; this is not a
measurement of retained heap or peak memory. The candidate is retained with
that disclosed cost. Ratios are paired medians, not ratios of absolute medians.
CPU is the harness's child-process accounting divided by validated requests;
it does not identify instruction-level or running-only CPU cost.

## Equivalent Node sweep

Five strategies each complete ten pairs and 10,000 requests per child at
concurrency 16 over the fixed 19 public read paths. All one million measured
responses qualify status/body/headers. Dataset is populated-response-contract-v2;
Node is v24.14.1; products use ReleaseFast on the local Apple M4 macOS ARM64 host.
Build flags, complete source hashes, fifteen retained binary hashes, and raw
workload/environment metadata are preserved in the evidence archive.

Ordinary `vj run vjblog/api.vj` is source-compiled with an empty run-cache
directory and source cache disabled. Source parses are observed. Application
readiness is spawn to the first valid health response; all-path readiness
includes the subsequent validated readiness probes. Schema provisioning is
excluded as disclosed by the harness. No benchmark diagnostic counters run
during performance measurement. Separate sweeps do not establish causal
improvement for the four strategies without retained controls.

All thirty sampled median/interval gates pass. This qualifies the disclosed
public-read workload only, not full application equivalence or the full goal.
Warm valid artifacts, writes/media, peak memory, long-running/platform behavior,
and complete lifecycle/native continuation acceptance remain incomplete.

## Allocation mechanism verification

Six separate instrumented source runs qualify another 152,000 responses.
Typed-slot and AOT again produce identical incremental host counts. Host calls
remain 852 per request, while synchronous host-attributed ValueStore allocation
events fall from 460.4737 to 395.6842: 64.7895 fewer, approximately 14.07%.
Record borrowed reads account for 63.7895 calls/request and array borrowed reads
for one; both allocate zero wrappers. Explicit record/array copies remain
unchanged. Allocation-event reduction is not a CPU reduction prediction.

This is a verified compiler ownership mechanism with a modest measured net
benefit, not a complete replacement of the aggregate value model. Next investigate
the remaining parameter/local copies and generic host transitions with effect,
escape, root and suspension contracts. Expected additional benefit is unknown.

## Evidence and reproduction

[Five-strategy summary](../plan/evidence/cpp-access-chain-borrowing-2026-10-02/summary.json),
[controlled samples](../plan/evidence/cpp-access-chain-borrowing-2026-10-02/controlled-summary.json),
[product fixtures](../plan/evidence/cpp-access-chain-borrowing-2026-10-02/chain-acceptance.json),
[sanitizer check](../plan/evidence/cpp-access-chain-borrowing-2026-10-02/asan-value-store.json),
[allocation diagnostic](../plan/evidence/cpp-access-chain-borrowing-2026-10-02/cpp-whole-program-aot-host-delta.json),
and [checksums](../plan/evidence/cpp-access-chain-borrowing-2026-10-02/SHA256-MANIFEST.json).

Retained stage: `zig-out/performance/cpp-access-chain-borrowing-2026-10-02`.
From the frozen source checkout, run `build_five.py`, `qualify_chain.py`,
`controlled_typed.py`, `compare_five.py`, and `summarize_five.py` sequentially.
Allocation reproduction additionally uses `run_census.py` and `summarize_hosts.py`.
The control requires retained baseline products in
`zig-out/performance/cpp-host-allocation-census-2026-10-02`.
Input or binary identity mismatches reject the run. Archive before/candidate
snapshots establish the exact scoped changes; raw samples retain every outlier.

## Five-strategy absolute results and variation

Ten pairs per strategy. Absolute columns give median [minimum, maximum]. Ratios
are medians of per-pair VJ/Node ratios; intervals use 10,000 seeded bootstrap
resamples. Throughput gates require the median and lower bound to be at least
0.5; all other gates require the median and upper bound to be at most 2.

| Strategy / metric | VJ median [min, max] | Node median [min, max] | VJ/Node [95% interval] | Gate |
| --- | ---: | ---: | ---: | --- |
| cpp-native-baseline / readyMs | 57.7240 [56.2702, 62.2281] | 60.4230 [59.3597, 65.7165] | 0.9443 [0.9179, 0.9771] | PASS |
| cpp-native-baseline / allPathsReadyMs | 62.8371 [61.2125, 67.3007] | 67.4451 [66.4255, 72.7350] | 0.9252 [0.8965, 0.9672] | PASS |
| cpp-native-baseline / throughput | 11801.4728 [11456.0162, 11894.2152] | 15147.7162 [15038.2008, 15246.8600] | 0.7788 [0.7758, 0.7807] | PASS |
| cpp-native-baseline / p95Ms | 2.6744 [2.6554, 2.7377] | 1.8027 [1.7955, 1.8211] | 1.4809 [1.4761, 1.4911] | PASS |
| cpp-native-baseline / cpuMsPerResponse | 0.1320 [0.1310, 0.1340] | 0.0750 [0.0750, 0.0760] | 1.7600 [1.7434, 1.7600] | PASS |
| cpp-native-baseline / endRssBytes | 89915392.0000 [89702400.0000, 90226688.0000] | 97517568.0000 [92749824.0000, 98205696.0000] | 0.9226 [0.9185, 0.9473] | PASS |
| cpp-typed-slot-interpreter / readyMs | 50.0327 [49.0914, 51.8651] | 60.1319 [58.9105, 67.1040] | 0.8367 [0.8170, 0.8507] | PASS |
| cpp-typed-slot-interpreter / allPathsReadyMs | 55.1373 [54.1682, 56.8548] | 67.0727 [65.7383, 74.4052] | 0.8235 [0.8082, 0.8318] | PASS |
| cpp-typed-slot-interpreter / throughput | 10871.5608 [10650.6320, 10950.4887] | 15160.8620 [15038.1141, 15267.5728] | 0.7146 [0.7139, 0.7194] | PASS |
| cpp-typed-slot-interpreter / p95Ms | 2.9262 [2.9053, 2.9550] | 1.8021 [1.7935, 1.8169] | 1.6243 [1.6197, 1.6307] | PASS |
| cpp-typed-slot-interpreter / cpuMsPerResponse | 0.1200 [0.1190, 0.1220] | 0.0750 [0.0750, 0.0760] | 1.6000 [1.5789, 1.6000] | PASS |
| cpp-typed-slot-interpreter / endRssBytes | 53567488.0000 [53329920.0000, 53739520.0000] | 97304576.0000 [93372416.0000, 97681408.0000] | 0.5503 [0.5494, 0.5712] | PASS |
| cpp-tiered-jit / readyMs | 58.2218 [56.5450, 65.6808] | 60.9555 [58.5707, 67.3637] | 0.9859 [0.9138, 1.0082] | PASS |
| cpp-tiered-jit / allPathsReadyMs | 63.3151 [61.7614, 70.5484] | 68.1117 [65.2357, 74.6698] | 0.9589 [0.9080, 0.9795] | PASS |
| cpp-tiered-jit / throughput | 12042.0284 [11795.3049, 12392.4996] | 15219.7018 [14973.0102, 15328.4504] | 0.7914 [0.7867, 0.8056] | PASS |
| cpp-tiered-jit / p95Ms | 2.6324 [2.5608, 2.6617] | 1.7980 [1.7868, 1.8222] | 1.4605 [1.4411, 1.4692] | PASS |
| cpp-tiered-jit / cpuMsPerResponse | 0.1390 [0.1360, 0.1400] | 0.0750 [0.0740, 0.0760] | 1.8477 [1.8289, 1.8591] | PASS |
| cpp-tiered-jit / endRssBytes | 103342080.0000 [102367232.0000, 103759872.0000] | 95330304.0000 [92651520.0000, 98058240.0000] | 1.0826 [1.0541, 1.1109] | PASS |
| cpp-trace-jit / readyMs | 62.7070 [58.4158, 63.8997] | 62.0739 [58.2412, 71.9586] | 0.9787 [0.9511, 1.0622] | PASS |
| cpp-trace-jit / allPathsReadyMs | 68.0136 [63.2187, 68.8021] | 68.8710 [65.1550, 80.0306] | 0.9500 [0.9403, 1.0309] | PASS |
| cpp-trace-jit / throughput | 10556.0425 [10412.7867, 10626.3211] | 15266.5113 [15123.8606, 15480.2636] | 0.6909 [0.6867, 0.6964] | PASS |
| cpp-trace-jit / p95Ms | 3.0105 [2.9963, 3.0537] | 1.7932 [1.7307, 1.8080] | 1.6820 [1.6665, 1.6949] | PASS |
| cpp-trace-jit / cpuMsPerResponse | 0.1230 [0.1200, 0.1260] | 0.0745 [0.0740, 0.0760] | 1.6511 [1.6358, 1.6622] | PASS |
| cpp-trace-jit / endRssBytes | 70254592.0000 [69959680.0000, 70762496.0000] | 97050624.0000 [92979200.0000, 98074624.0000] | 0.7226 [0.7207, 0.7384] | PASS |
| cpp-whole-program-aot / readyMs | 61.9472 [57.5300, 64.6005] | 59.9577 [58.1000, 66.3890] | 0.9941 [0.9697, 1.0534] | PASS |
| cpp-whole-program-aot / allPathsReadyMs | 67.3250 [63.4032, 69.5145] | 66.9323 [65.2573, 73.6224] | 0.9898 [0.9475, 1.0214] | PASS |
| cpp-whole-program-aot / throughput | 12101.4915 [12011.4746, 12299.6679] | 15198.3977 [15101.7689, 15316.9957] | 0.7971 [0.7914, 0.8032] | PASS |
| cpp-whole-program-aot / p95Ms | 2.6215 [2.5897, 2.6566] | 1.7929 [1.7806, 1.8168] | 1.4645 [1.4465, 1.4701] | PASS |
| cpp-whole-program-aot / cpuMsPerResponse | 0.1250 [0.1240, 0.1260] | 0.0750 [0.0740, 0.0760] | 1.6667 [1.6533, 1.6914] | PASS |
| cpp-whole-program-aot / endRssBytes | 89358336.0000 [88883200.0000, 89964544.0000] | 97599488.0000 [93011968.0000, 97796096.0000] | 0.9174 [0.9148, 0.9410] | PASS |
