# Native Host Collection Contract: Five C++ Strategy Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: measured ordinary cold-source public-read workload only.

## Replacement and correctness

The general execution-context ABI now carries collection effects. Default host callbacks may collect and retain root publication. Only an explicit no-collection promise, including synchronous reentry, omits root flattening. The ordinary product collects between scheduler turns and declares that promise for its owned host services. This removes a cross-layer contract mismatch rather than selecting benchmark routes. Native frame metadata and collecting embedding behavior remain. See the [design decision](vj-cpp-native-host-collection-contract-2026-10-02.md).

All five guarded ReleaseFast builds and ten focused component executions passed. Fifteen ordinary module fixtures, five invalid uncalled imported-body rejection cases, and ten shutdown/client-abort cases passed. Scoped C++ review found no remaining blocker. An initial AOT test selected the non-host branch while expecting a host call; the fixture was corrected and the full component matrix rerun. Source identities differ from the previous checked-import-edge stage in exactly ten C++ source/test files. No Rust or Cargo source changed. All 7,274 source identities and fifteen retained product binary hashes were checked.

## Benchmark contract

The unchanged 19-route populated SQLite fixture uses concurrency 16, 10,000 measured requests per process and ten alternating VJ/Node pairs per strategy. Every response passes status, content and relevant-header checks. Each child exits normally without forced shutdown. All five ordinary `vj run vjblog/api.vj` products use the source compiler with execution cache disabled. The five-strategy comparison qualified 1,000,000 responses. A separate ten-pair alternating old/new tiered comparison with contemporaneous Node controls qualified 400,000 more. Raw JSON records commands, versions, application identities, build configuration, fixture and rounds.

Medians of paired ratios and bootstrap 95% intervals below use ten pairs, 10,000 bootstrap samples, seed 20261002, and sorted indices 249 and 9749. Throughput must be at least 0.5; elapsed/resource metrics must be at most 2. End RSS is not peak memory.

## Current ratios to Node

| Strategy | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
| --- | --- | --- | --- | --- | --- | --- |
| cpp-native-baseline | 1.0517 [0.9543, 1.0824] | 1.0237 [0.9314, 1.0463] | 0.7707 [0.7612, 0.7753] | 1.5087 [1.5046, 1.5231] | 1.7400 [1.7315, 1.7584] | 0.9421 [0.9199, 0.9674] |
| cpp-typed-slot-interpreter | 0.8558 [0.8298, 0.8843] | 0.8348 [0.8108, 0.8610] | 0.7014 [0.6966, 0.7048] | 1.6728 [1.6649, 1.6760] | 1.6351 [1.6200, 1.6376] | 0.5657 [0.5504, 0.5783] |
| cpp-tiered-jit | 1.0391 [0.9670, 1.0573] | 1.0143 [0.9462, 1.0226] | 0.7866 [0.7813, 0.7888] | 1.4848 [1.4804, 1.4939] | 1.8649 [1.8523, 1.8904] | 1.0576 [1.0542, 1.0983] |
| cpp-trace-jit | 1.0514 [1.0225, 1.0657] | 1.0147 [0.9884, 1.0332] | 0.6832 [0.6810, 0.6868] | 1.7094 [1.7064, 1.7156] | 1.6757 [1.6645, 1.6872] | 0.7402 [0.7231, 0.7556] |
| cpp-whole-program-aot | 1.0300 [0.9936, 1.0689] | 1.0058 [0.9632, 1.0363] | 0.7685 [0.7577, 0.7729] | 1.5032 [1.4962, 1.5281] | 2.6532 [2.6133, 2.6823] | 1.1329 [1.1296, 1.1664] |

Native, typed-slot, tiered and trace pass the sampled central-value and interval gates. AOT fails CPU/response; no other metric offsets that failure. Full-application mutation/error workloads, warm artifacts, peak and long-run memory, longer operation and other platforms remain unaccepted. This does not complete the overall performance goal.

## Absolute medians (VJ / Node)

| Strategy | Ready ms | All paths ready ms | Requests/s | p95 ms | CPU/response ms | End RSS bytes |
| --- | --- | --- | --- | --- | --- | --- |
| cpp-native-baseline | 62.8390 / 59.7813 | 68.5355 / 66.6565 | 11754.3010 / 15273.7292 | 2.7080 / 1.7953 | 0.1300 / 0.0750 | 89849856.0000 / 95166464.0000 |
| cpp-typed-slot-interpreter | 51.4611 / 59.9787 | 56.1546 / 67.0954 | 10721.1228 / 15255.1869 | 2.9767 / 1.7816 | 0.1215 / 0.0745 | 53682176.0000 / 95272960.0000 |
| cpp-tiered-jit | 63.3357 / 60.7789 | 68.7593 / 67.8377 | 12034.1718 / 15340.2668 | 2.6509 / 1.7831 | 0.1385 / 0.0740 | 103170048.0000 / 97394688.0000 |
| cpp-trace-jit | 63.9029 / 59.8964 | 68.5820 / 67.1853 | 10499.5740 / 15335.8367 | 3.0435 / 1.7818 | 0.1240 / 0.0740 | 70377472.0000 / 95207424.0000 |
| cpp-whole-program-aot | 63.4755 / 60.9490 | 69.3841 / 68.0338 | 11803.9951 / 15296.9777 | 2.6767 / 1.7837 | 0.1960 / 0.0750 | 110788608.0000 / 97656832.0000 |

## Controlled old/new tiered comparison

Ratios in this table are candidate/baseline. The baseline is the retained checked-import-edge stage, not an earlier architecture or a different workload.

| Metric | Baseline median | Candidate median | Paired ratio | 95% interval |
| --- | --- | --- | --- | --- |
| timeToReadyMs | 62.411937 | 61.703125 | 0.974281 | 0.964490-1.036117 |
| timeToAllPathsReadyMs | 70.644729 | 69.975813 | 0.976794 | 0.968104-1.023199 |
| throughputRequestsPerSecond | 7190.903484 | 11935.104530 | 1.661145 | 1.654677-1.665523 |
| cpuMsPerValidatedResponse | 0.197000 | 0.139000 | 0.703802 | 0.700256-0.707384 |
| rssBytes | 103268352.000000 | 103137280.000000 | 0.999128 | 0.996511-1.000636 |
| latencyMs.p95 | 4.351062 | 2.663375 | 0.611277 | 0.610371-0.613109 |

The controlled paired results confirm a 66.11% throughput increase, a 29.62% CPU/response reduction and a 38.87% p95 reduction in this workload. Their intervals exclude 1. Readiness, all-path readiness and end RSS improvements are not confirmed: their intervals include 1. Removing repeated root expansion explains a substantial part of this measured runtime gap, not every remaining request cost. It is not a startup speedup.

## Current startup diagnostics

Six separate traced ordinary processes each qualified 30 responses. Instrumented durations are diagnostic evidence, not performance scores. Generic IR is absent. The historical 44 ms semantic and 75 ms generic-IR figures do not describe this revision. Phase ranges are recorded below without subtracting independent runs or adding nested intervals.

| Phase | Typed-slot range ms | Tiered range ms |
| --- | --- | --- |
| source.parse | 0.767-0.779 | 0.766-0.826 |
| source.interface-prepare | 19.821-20.064 | 19.895-20.268 |
| semantic.analysis | 20.451-20.675 | 20.509-20.878 |
| cpp.checked-program-lowering | 6.162-6.238 | 6.100-6.167 |
| cpp.typed-program-setup | 4.123-4.236 | 4.121-4.149 |
| cpp.host-services-setup | 0.528-0.544 | 0.511-0.523 |

## Remaining work and evidence

AOT CPU/response remains above the gate. Compilation work, residual runtime execution and host costs must be separately attributed before choosing another implementation change. Complete static checking stays mandatory; the remaining semantic and direct-CFG startup costs require measured owner-level attribution before another startup rewrite. Do not resume optimizing canonical-resolution queries as the presumed main cause: the preceding controlled experiment did not establish that claim.

Frozen products and runnable scripts remain at `zig-out/performance/cpp-native-host-effects-five-2026-10-02`. Build, correctness, lifecycle, raw benchmark, controlled comparison, startup traces and scripts are archived under `docs/plan/evidence/cpp-native-host-effects-five-2026-10-02-*`, with a SHA-256 evidence manifest. Scripts expect the retained stage layout; flattened archived filenames are not a new product execution path. No commit or push was performed.
