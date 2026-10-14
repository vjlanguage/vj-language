# Native root-chain five-strategy validation

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: all five product builds, correctness qualification and equivalent application measurements completed. Native, tiered and AOT fail the current runtime performance gate. This is not a measured performance success for the root-chain redesign.

## Frozen version

The stage is `zig-out/performance/cpp-native-root-chain-five-2026-10-02`. It records 7,274 source-file identities and retains separate `vj`, `vj-compiler` and `vj-server` binaries and hashes for each strategy. All product builds select their strategy through `-Dcpp-solution` with `-Doptimize=ReleaseFast`. Rust was not modified.

## Current evidence

| Strategy | Product build | Module fixtures | Application benchmark |
| --- | --- | --- | --- |
| `cpp-native-baseline` | Passed; retained hashes verified | Three passed | Completed; runtime gate fails |
| `cpp-typed-slot-interpreter` | Passed; retained hashes verified | Three passed | Completed; sampled gate passes |
| `cpp-tiered-jit` | Passed; retained hashes verified | Three passed | Completed; runtime gate fails |
| `cpp-trace-jit` | Passed; retained hashes verified | Three passed | Completed; sampled gate passes |
| `cpp-whole-program-aot` | Passed; retained hashes verified | Three passed | Completed; runtime gate fails |

The 15 fixtures cover valid module-bound calls, rejection of an invalid module target before backend execution, and name-shadowing behavior. They are correctness checks, not startup measurements or full workload qualification. Their complete raw results are in the stage's `fixtures.json`. Both pending database response/graceful shutdown and client-abort lifecycle cases passed for each strategy (10 cases total); raw results are in `lifecycle-result.json`. Source and retained binary identities were rechecked after measurement.

## Equivalent measured results

All 100 measured processes completed normally and qualified 10,000 bodies and headers each: 1,000,000 valid responses in total. The following are medians of ten paired VJ/Node ratios. Bootstrap intervals use 10,000 resamples with seed 20261002; raw values, absolute VJ/Node medians, individual ratios and intervals are in the archived `summary.json` and application results.

| Strategy | Readiness | Throughput | p95 | CPU per response | End RSS |
| --- | ---: | ---: | ---: | ---: | ---: |
| Native | 1.0131 | 0.4772 | 2.4179 | 2.5000 | 0.9393 |
| Typed | 0.8247 | 0.7083 | 1.6594 | 1.6267 | 0.5519 |
| Tiered | 1.0296 | 0.4836 | 2.3735 | 2.6107 | 1.0599 |
| Trace | 0.9948 | 0.6842 | 1.7141 | 1.6623 | 0.7264 |
| AOT | 0.9982 | 0.4873 | 2.3825 | 3.7333 | 1.1370 |

Native, tiered and AOT fail throughput, p95 and CPU gates; their 95% intervals also remain outside the thresholds. CPU intervals are respectively 2.4533–2.5200, 2.5658–2.6689 and 3.7048–3.7703. Typed and trace pass the sampled central/interval gates. End RSS is not peak memory. The AOT product flag still compiles subsets in the background; this does not prove a completed whole-application artifact lifecycle.

Absolute VJ medians:

| Strategy | Ready ms | Valid responses/s | p95 ms | CPU ms/response | End RSS bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| Native | 64.429249 | 7,236.995891 | 4.339500 | 0.186500 | 89,587,712 |
| Typed | 51.111041 | 10,665.933084 | 2.991625 | 0.122500 | 53,723,136 |
| Tiered | 63.644958 | 7,290.179091 | 4.301333 | 0.196000 | 102,998,016 |
| Trace | 63.082271 | 10,344.985774 | 3.093271 | 0.126000 | 70,410,240 |
| AOT | 62.820750 | 7,391.259201 | 4.292542 | 0.279000 | 110,542,848 |

## Consequence for the redesign

Do not claim that removing native ancestor copies improved the application. Historical results used another source version, and the old retained binaries were removed with `zig-out`; this stage is not a controlled before/after attribution. The current implementation demonstrably fails runtime acceptance in three strategies. Source inspection identifies costs requiring attribution: fresh interpreter-root materialization at every compiled entry and fresh root-vector construction at every native host transition. These are candidates for the remaining excess CPU, not a measured cost partition. Finish the borrowed root-source contract and collection-capability boundary, profile the current product, and remeasure before selecting another optimization. C++ mechanisms already have useful results; these failures do not authorize switching to Rust.

Evidence prefix: `docs/plan/evidence/cpp-native-root-chain-five-2026-10-02-`.

## Measurement contract

Use the ordinary source product path with source caching disabled. Clear diagnostic trace/profile variables. Run the fixed 19 public-read paths at concurrency 16 with ten alternating VJ/Node pairs per strategy and 10,000 qualified responses per process. Require body/header equivalence and normal shutdown before accepting results. Publish absolute values, paired ratios and variation for readiness, throughput, p95, CPU per valid response and retained-process RSS. This workload does not establish full application, warm-artifact, long-duration or peak-memory acceptance.

The earlier tier-promotion stage remains evidence for its own version. It cannot prove a speedup for this source version. Interpreter roots still materialize at compiled entry, and async spawn still publishes eagerly; generated native ancestor copies have been replaced by borrowed frame links and host-boundary materialization.
