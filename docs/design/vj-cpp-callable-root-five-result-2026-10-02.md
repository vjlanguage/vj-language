# C++ Callable-Root Ownership: Five-Strategy Results

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

## Historical implementation and measurements

Callable identity validation now resolves the owned function signature once from the function/closure handle. Root admission no longer scans every program signature. The shared scheduler preserves ownership, tags, closure generation, bounds, full reachable-root validation and transactional publication. The focused typed-slot tests and read-only review passed. An outdated indirect-host diagnostic assertion was updated to the current checked host result-contract rejection; the fixture still cannot execute the colliding program function. Rust was not modified.

## Ordinary application comparison

All five explicit flags rebuilt in ReleaseFast from 7,269 frozen source files. Each completed ten alternating VJ/Node pairs on 19 public-read paths, concurrency 16, 10,000 validated response bodies and headers per process. Total: 50 qualified pairs, 100 processes and 1,000,000 qualified load responses. Every process exited normally. Each flag also passed the two repeated-SIGTERM pending-handler response/client-abort cases. Source and all retained binary hashes were verified before and after. These are cold-source results; profiling and startup/tier traces were disabled.

| Strategy | Ready ratio | All-path ratio | Throughput ratio | p95 ratio | CPU ratio | End RSS ratio |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 0.9749 | 0.9573 | 0.5933 | 1.9471 | 1.8994 | 0.8318 |
| cpp-typed-slot-interpreter | 0.8556 | 0.8360 | 0.7041 | 1.6578 | 1.6133 | 0.5663 |
| cpp-tiered-jit | 1.0521 | 1.0267 | 0.5930 | 1.9465 | 2.0268 | 0.8827 |
| cpp-trace-jit | 1.0552 | 1.0228 | 0.5519 | 2.1008 | 1.9933 | 0.7509 |
| cpp-whole-program-aot | 1.0736 | 1.0396 | 0.5802 | 1.9643 | 2.1067 | 0.9377 |

Ratios are VJ/Node paired medians. Typed-slot and native pass the measured median gates. Tiered and AOT fail CPU/response; trace fails p95. Trace CPU is close to the threshold and its interval must not be presented as a stable universal pass. No metric compensates for another failure.

## Absolute VJ medians

| Strategy | Ready ms | All paths ms | Requests/s | p95 ms | CPU ms/response | End RSS MiB |
|---|---:|---:|---:|---:|---:|---:|
| cpp-native-baseline | 58.5261 | 64.1742 | 9055.3070 | 3.4984 | 0.1420 | 77.3750 |
| cpp-typed-slot-interpreter | 51.7146 | 56.3426 | 10760.3520 | 2.9699 | 0.1210 | 50.5703 |
| cpp-tiered-jit | 63.5876 | 69.4407 | 9051.4094 | 3.4983 | 0.1510 | 81.9141 |
| cpp-trace-jit | 63.4828 | 68.7489 | 8437.1299 | 3.7648 | 0.1480 | 66.6484 |
| cpp-whole-program-aot | 63.6447 | 68.9923 | 8907.5804 | 3.4996 | 0.1570 | 86.8906 |

Each strategy has its own paired Node samples. Full absolute values, raw distributions and 95% bootstrap intervals are preserved in the linked results. End RSS is not peak memory.

## Controlled retained typed-slot comparison

Ten before/after pairs alternated binary order. The same ordinary cold-source 19-path application workload validated 200,000 additional responses, with no profiling. All 20 rows positively confirmed source compilation through the frontend banner and reported source-compiled/cold-cache/source-compiler selection. Both retained build commands and artifact configurations match. Frozen source identity comparison identifies one changed production file (`typed_slot_interpreter.cpp`) and its test file; no other frozen source identity changed.

| Metric | Before median | After median | After/before paired median | Ratio 95% interval |
|---|---:|---:|---:|---|
| readyMs | 49.307125 | 48.450354 | 0.970475 | 0.906386–0.994564 |
| throughput | 10039.721825 | 10544.168218 | 1.049581 | 1.045015–1.052868 |
| p95Ms | 3.173376 | 3.015645 | 0.950527 | 0.947847–0.954383 |
| cpuMsPerResponse | 0.129000 | 0.123000 | 0.953488 | 0.949821–0.957213 |
| rssBytes | 53411840.000000 | 53067776.000000 | 0.995089 | 0.992037–0.996311 |

This controlled application comparison supports a roughly 4.96% throughput increase, 4.95% p95 reduction and 4.65% CPU/response reduction for this intervention and workload. It does not establish that callable root validation explains the entire VJ/Node gap. The startup interval is broader; avoid generalizing its small improvement beyond this run.

## Remaining gap

Typed-slot still uses about 1.61 times Node CPU per response and delivers about 0.70 times its throughput. Full goal completion remains unproven: warm artifact startup, authenticated writes/media, peak memory, long-run behavior and complete lifecycle semantics lack acceptance. The next investigation should quantify other repeated root publication/graph traversal and execution representation costs on the current revision before selecting a larger ownership redesign. Current sampled diagnostics refer to the pre-change signal-owner revision; they are not a post-change attribution.

## Evidence

The referenced raw result archives, build scripts, and binary identities are unavailable in this checkout. Tables below describe the reported 2026 acquisition only and do not qualify the current source revision.

- [All metrics, build identities and controlled comparison](../plan/evidence/cpp-callable-root-five-2026-10-02-result.json) (unavailable)
- [Five-strategy build reproduction](../plan/evidence/cpp-callable-root-five-2026-10-02-build_five.py) (unavailable)
- [Five-strategy performance reproduction](../plan/evidence/cpp-callable-root-five-2026-10-02-compare_five.py) (unavailable)
- [Controlled retained-binary reproduction](../plan/evidence/cpp-callable-root-five-2026-10-02-compare_retained_typed.py) (unavailable)
- [Lifecycle results](../plan/evidence/cpp-callable-root-five-2026-10-02-lifecycle-result.json) (unavailable)
- [Ownership design and source research](vj-cpp-callable-root-signature-decision-2026-10-02.md)
