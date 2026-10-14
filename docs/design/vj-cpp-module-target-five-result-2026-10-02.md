# C++ Module Declaration Ownership: Five-Strategy Results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

All five ReleaseFast strategies completed ten alternating ordinary cold-source VJ/Node pairs over the fixed 19 public-read paths, concurrency 16. All 1,000,000 measured response bodies and headers validated; all 100 processes exited normally. Frozen source and retained binary identities passed checks. Three focused product fixtures requalified under each explicit retained artifact owner (15/15); both negative fixtures reject before execution. Namespace overload selection is not yet covered by those fixtures. Rust was not changed.

| Strategy | Ready ratio | Throughput ratio | p95 ratio | CPU ratio | End RSS ratio |
|---|---:|---:|---:|---:|---:|
| cpp-native-baseline | 1.0544 | 0.6827 | 1.6786 | 1.8933 | 0.9659 |
| cpp-typed-slot-interpreter | 0.8563 | 0.7024 | 1.6702 | 1.6133 | 0.5639 |
| cpp-tiered-jit | 1.0412 | 0.6870 | 1.6706 | 2.7333 | 1.0654 |
| cpp-trace-jit | 1.0585 | 0.5186 | 2.2279 | 2.1006 | 0.7202 |
| cpp-whole-program-aot | 1.0516 | 0.6373 | 1.7916 | 3.1419 | 1.1864 |

Ratios are paired VJ/Node medians. [Absolute values, raw ratios and bootstrap intervals](../plan/evidence/cpp-module-target-five-2026-10-02-summary.json). End RSS is not peak memory. Controlled retained native before/after comparison completed; details follow. Separate stage sweeps cannot establish causal benefit. Hot artifacts, broader business workloads, long-run behavior and full lifecycle semantics remain unproven.

## Controlled retained native result

Ten alternating before/after pairs validated 200,000 responses with normal shutdown and positive cold-source selection. Build configurations match. Existing-source delta is exactly `src/semantic/type_checker.cpp`; added paths are exactly the three regression fixtures.

| Metric | Before | After | Paired after/before | Ratio 95% interval |
|---|---:|---:|---:|---|
| readyMs | 61.517667 | 62.174437 | 1.010969 | 0.990101–1.027291 |
| throughput | 9649.272340 | 10341.226230 | 1.068452 | 1.046352–1.073506 |
| p95Ms | 3.290313 | 3.040605 | 0.926345 | 0.923204–0.933017 |
| cpuMsPerResponse | 0.136000 | 0.141000 | 1.044120 | 1.033088–1.058394 |
| rssBytes | 82468864.000000 | 90185728.000000 | 1.093970 | 1.088422–1.096716 |

The change improves throughput by 6.85% and p95 by 7.37%, but increases CPU per response by 4.41% and end RSS by 9.40%. Do not describe this as an across-the-board performance win. The semantic identity and shadowing corrections preserve correctness; native compilation policy must be investigated to reduce its additional cost.

[Controlled evidence](../plan/evidence/cpp-module-target-five-2026-10-02-native-ab-result.json).
