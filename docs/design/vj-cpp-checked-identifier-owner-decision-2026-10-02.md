# Checked Identifier Definition Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented; typed-slot controlled comparison completed; five-strategy sampled acceptance completed.

## Source-backed defect

`type_check_identifier` queried `module_loader_get_semantic_ready_module` for imported functions before testing whether the published signature was already concrete. This re-enters path-based module lookup even when its result is unused. Import binding already records `Symbol::definition_owner` for the compilation session.

## Decision and invariants

Return an existing concrete signature before any hydration work. When a signature requires hydration, consume the bound defining module. The C++ product rejects missing defining ownership instead of resolving a path again. Legacy builds retain their historical fallback. The module is borrowed from the compilation session; this change creates no new cache, runtime selector, or owner. Complete static checking remains enabled.

Expected effect: remove redundant path normalization and lookup during imported identifier checking. Its current aggregate cost is unknown; no end-to-end benefit is claimed until controlled ordinary-path measurements establish it.

## Verification

The guarded typed-slot ReleaseFast semantic/module test command and product build exited 0. Scoped code review approved the lifetime and ownership change. Five-strategy sampled acceptance is recorded in [the result](vj-cpp-checked-identifier-owner-five-result-2026-10-02.md). Rust code and Cargo are outside scope. This boundary repair does not implement direct checked-CFG generation.

## Controlled comparison

Ten alternating typed-slot pairs used 19 public read routes at concurrency 16, with 10,000 validated responses per process. No prepared execution or source cache was used.

| Metric | Before median | After median | Paired after/before | 95% interval |
|---|---:|---:|---:|---:|
| timeToReadyMs | 74.0987 | 73.6147 | 0.993506 | 0.979033–1.046634 |
| timeToAllPathsReadyMs | 81.4993 | 81.1263 | 0.994294 | 0.975070–1.042389 |
| throughputRequestsPerSecond | 10576.7 | 10537.5 | 0.997386 | 0.993096–0.999764 |
| latencyP95Ms | 3.01217 | 3.02233 | 1.003270 | 1.001921–1.006656 |
| cpuMsPerValidatedResponse | 0.123 | 0.1235 | 1.004065 | 0.995968–1.008130 |
| rssBytes | 7.07052e+07 | 7.07461e+07 | 0.999769 | 0.998611–1.002318 |

Startup intervals include 1, so this is not a verified startup improvement. Throughput falls approximately 0.26% and p95 increases approximately 0.33%; these intervals exclude 1 in this run family. CPU and end RSS intervals include 1. The lookup defect is not established as a major cost. The owner correction remains a semantic-boundary change under further acceptance, not a performance success. Full application equivalence, warm artifacts, peak RSS, and lifecycle parity remain unverified.

[Raw observations](../plan/evidence/cpp-checked-identifier-owner-controlled-comparison.json), [stage identity](../plan/evidence/cpp-checked-identifier-owner-stage.json).
