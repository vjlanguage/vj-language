# C++ PHI Exit Ownership: Five-Strategy Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

All five frozen ReleaseFast builds completed ten alternating ordinary cold-source VJ/Node pairs over 19 public-read paths, concurrency 16. All 1,000,000 measured bodies and headers validated; all 100 processes exited normally. Source and retained binary identities passed checks. Rust was not changed.

| Strategy | Ready ratio | Throughput ratio | p95 ratio | CPU ratio | End RSS ratio |
|---|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.0543 | 0.6468 | 1.7890 | 1.7733 | 0.8476 |
| cpp-typed-slot-interpreter | 0.8591 | 0.7076 | 1.6467 | 1.6175 | 0.5486 |
| cpp-tiered-jit | 1.0546 | 0.6526 | 1.7720 | 1.9324 | 0.9449 |
| cpp-trace-jit | 1.0567 | 0.5522 | 2.1023 | 1.9865 | 0.7234 |
| cpp-whole-program-aot | 1.0538 | 0.6327 | 1.7808 | 2.0333 | 0.9907 |

Ratios are paired VJ/Node medians. Absolute values, raw ratios and bootstrap 95% intervals are in the [summary](../plan/evidence/cpp-phi-exit-five-2026-10-02-summary.json). End RSS is not peak memory. Separate stage sweeps do not establish causal improvement. Controlled retained native before/after measurement completed; details follow. Hot artifact startup, broader workloads and complete lifecycle acceptance remain unproven.

## Controlled retained native comparison

Ten alternating before/after pairs validated 200,000 additional responses through ordinary cold-source execution. Build configurations match; frozen source delta is exactly `native_program.cpp` and `native_baseline_test.cpp`. All processes exited normally.

| Metric | Before median | After median | Paired after/before | Bootstrap 95% interval |
|---|---:|---:|---:|---|
| readyMs | 61.486292 | 62.181979 | 1.012428 | 0.984567–1.068704 |
| throughput | 8889.755670 | 9697.245531 | 1.091124 | 1.081929–1.094294 |
| p95Ms | 3.564312 | 3.270729 | 0.918874 | 0.915426–0.924249 |
| cpuMsPerResponse | 0.144000 | 0.135000 | 0.934267 | 0.930556–0.940972 |
| rssBytes | 81076224.000000 | 82378752.000000 | 1.016770 | 1.013721–1.019878 |

This controlled workload supports a 9.11% throughput increase, 8.11% p95 reduction and 6.57% CPU/response reduction. End RSS increased by 1.68%; startup improvement is not established because its interval includes 1. The intervention restores native compilation for previously rejected real route/policy functions. It does not explain the entire Node gap or complete the language goal.

[Controlled result and identities](../plan/evidence/cpp-phi-exit-five-2026-10-02-native-ab-result.json). [Reproduction](../plan/evidence/cpp-phi-exit-five-2026-10-02-compare_retained_native.py).

Review identified missing reproduction source-path gates in the sweep script. Cache sanitization and positive source/cache/artifact assertions were added. The same assertions independently passed every already measured VJ row in all five strategies; no benchmark was rerun for this gate-only correction.
