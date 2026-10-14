# C++ Direct-Source Pipeline: Five-Strategy Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope and status

All five explicit C++ build flags completed guarded ReleaseFast builds from the same frozen source. Each completed ten alternating ordinary-source VJ/Node pairs over 19 fixed public-read paths at concurrency 16, with 10,000 response bodies and headers validated per process. Total: 50 pairs, 100 processes, and 1,000,000 validated load responses. Source and retained binary hashes were verified after measurement. Rust was not modified.

The ordinary C++ command now lowers checked source directly to CFG. Source definite-initialization admission precedes executable-closure pruning. Twenty-five ordinary-command fixtures passed across the five strategies, including uncalled, unreachable-lambda and transitive-import rejection, plus valid import controls.

The typed-slot strategy passes the measured cold-source public-read metric gates. This does **not** establish full goal completion. Valid-artifact hot startup, authenticated writes, media workloads, peak memory and long-run acceptance remain unmeasured. C++ exited by SIGTERM while Node exited normally; graceful lifecycle equivalence remains unsatisfied.

## Absolute medians

| Strategy | Ready ms | All paths ready ms | Requests/s | p95 ms | CPU ms/response | End RSS MiB |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 63.7675 | 69.2383 | 8638.1370 | 3.6798 | 0.1480 | 77.5156 |
| cpp-typed-slot-interpreter | 51.4445 | 56.0561 | 9793.9818 | 3.2595 | 0.1320 | 50.6562 |
| cpp-tiered-jit | 63.9841 | 69.4051 | 8677.7904 | 3.6562 | 0.1560 | 82.1797 |
| cpp-trace-jit | 63.5805 | 68.5381 | 8114.6473 | 3.9192 | 0.1540 | 66.9844 |
| cpp-whole-program-aot | 63.6182 | 68.9083 | 8600.8643 | 3.6456 | 0.1620 | 87.3281 |

Each strategy has its own paired Node samples; do not substitute a single Node median across sweeps. Full absolute distributions and confidence intervals are retained in the linked JSON evidence.

## Paired VJ/Node median ratios

| Strategy | Ready | All paths ready | Throughput | p95 | CPU/response | End RSS |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.0649 | 1.0420 | 0.5604 | 2.0727 | 2.0068 | 0.8374 |
| cpp-typed-slot-interpreter | 0.8607 | 0.8394 | 0.6350 | 1.8293 | 1.7786 | 0.5470 |
| cpp-tiered-jit | 1.0713 | 1.0414 | 0.5638 | 2.0558 | 2.1149 | 0.9043 |
| cpp-trace-jit | 1.0415 | 1.0088 | 0.5284 | 2.2015 | 2.0811 | 0.7197 |
| cpp-whole-program-aot | 1.0602 | 1.0282 | 0.5560 | 2.0570 | 2.1946 | 0.9443 |

Throughput must be at least 0.5; time and resources must be at most 2.0. Native, tiered, trace and AOT fail at least p95 and CPU median gates. No metric compensates for another.

## Typed-slot evidence and uncertainty

| Metric | VJ median | Node median | Paired ratio | Ratio 95% bootstrap interval |
|---|---:|---:|---:|---|
| Ready ms | 51.4445 | 59.8840 | 0.8607 | 0.8396–0.8758 |
| All paths ready ms | 56.0561 | 67.0667 | 0.8394 | 0.8216–0.8542 |
| Requests/s | 9793.9818 | 15423.8861 | 0.6350 | 0.6331–0.6405 |
| p95 ms | 3.2595 | 1.7799 | 1.8293 | 1.8176–1.8397 |
| CPU ms/response | 0.1320 | 0.0740 | 1.7786 | 1.7651–1.7838 |
| End RSS MiB | 50.6562 | 92.6484 | 0.5470 | 0.5447–0.5591 |

## Interpretation and next work

Startup is within the target range for all five strategies in this workload. Runtime is the remaining measured difference: typed-slot uses roughly 1.78 times Node CPU per validated response and delivers roughly 0.64 times its throughput. The four other strategies exceed the p95 and CPU gates. Their common runtime costs require fresh request-level attribution on this direct-source revision before another execution-engine change.

Historical IR-based five-strategy scores belong to earlier binaries. The current typed-slot throughput ratio is lower than the earlier recorded ratio; startup improvement must not conceal this runtime shortfall. These separate sweeps do not isolate a causal rewrite benefit or regression. A controlled retained-binary comparison is required for causal claims.

The source checker follows the must-dataflow principle described in [Rust compiler dataflow](https://rustc-dev-guide.rust-lang.org/mir/dataflow.html). It is conservative for enum exhaustiveness without wildcard coverage, constant-condition loops and exceptional/deferred flow. It does not implement ownership or borrowing.

## Reproduction and evidence

Retained binaries and scripts: `zig-out/performance/cpp-direct-source-five-2026-10-02/`. Build flags, binary identities, raw results, fixture outputs and logs are preserved under `cpp-direct-source-five-2026-10-02-`.

- [Builds](../plan/evidence/cpp-direct-source-five-2026-10-02-builds.json)
- [Ordinary-command fixtures](../plan/evidence/cpp-direct-source-five-2026-10-02-initialization-fixtures.json)
- [All metrics and identity verification](../plan/evidence/cpp-direct-source-five-2026-10-02-result.json)
- [Typed-slot raw samples](../plan/evidence/cpp-direct-source-five-2026-10-02-cpp-typed-slot-interpreter.json)
- [Build reproduction](../plan/evidence/cpp-direct-source-five-2026-10-02-build_five.py)
- [Benchmark reproduction](../plan/evidence/cpp-direct-source-five-2026-10-02-compare_five.py)
