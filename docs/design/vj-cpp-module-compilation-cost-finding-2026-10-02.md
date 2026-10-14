# C++ Compilation Cost After Module Identity Correction

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Diagnostic evidence

Three sequential ordinary ReleaseFast application runs used the retained native, tiered and AOT artifacts. Each validated 10,000 response bodies and headers over the fixed 19 paths at concurrency 16 and exited normally. The existing compilation profile interface was enabled; these timings are diagnostics, not benchmark scores.

| Strategy | Successful jobs | Summed compilation wall ms | Submitted function occurrences | Unique submitted functions | Newly published native functions |
|---|---:|---:|---:|---:|---:|
| Native | 41 | 177.0275 | 180 | 79 | 79 |
| Tiered | 43 | 849.0501 | 179 | 78 | 78 |
| AOT | 61 | 1229.9929 | 227 | 91 | Not reported |

The sum is sequential compiler-worker wall time, not thread CPU time or foreground request delay. Job order and completion depend on asynchronous scheduling; these single diagnostic runs do not isolate compiler-policy causality.

## Source-backed mechanism

Each compilation request owns a reachable function subset. In-flight overlap is suppressed, but later root subsets can still contain previously compiled functions. Native and tiered share a session that skips machine-code generation for already published function IDs; their newly published count equals unique submitted functions. Therefore repeated submitted occurrences must not be described as repeated native code generation. Validation, copying and subset processing can nevertheless repeat.

AOT submits each subset to its standalone program compiler without the shared native session used by the other two strategies. The current ordinary AOT flag therefore performs multiple background subset compilations rather than one complete ahead-of-execution application build. This strategy identity and lifecycle require redesign; its label must not imply whole-application AOT coverage.

Tiered uses optimizing code generation while native uses fast code generation. Similar unique-function counts with much higher worker wall time indicate expensive compilation as a credible contributor, but do not establish its CPU fraction. The next investigation must collect compiler-thread CPU and request-thread attribution, then compare shared-session compilation units and tier promotion costs before implementation. Do not hide compilation cost by excluding it from ordinary product CPU.

## Evidence

- [Summary](../plan/evidence/cpp-module-compilation-summary-2026-10-02.json)
- Raw workload and compilation JSONL use the `cpp-module-compilation-` prefix in `docs/plan/evidence/`.

## Compiler-thread CPU confirmation

The optional diagnostic now measures `CLOCK_THREAD_CPUTIME_ID` around the same compile work as the wall timer, before source-index extraction and output. Unsupported clocks emit null. The ReleaseFast tiered build and read-only review passed. One ordinary application diagnostic validated 10,000 bodies and headers and exited normally: 39 completed compilation jobs consumed 850.445417 ms of compiler-thread CPU and 870.879376 ms of wall time. Thus this worker cost is actual CPU consumption, not predominantly waiting.

The harness measured 2,200 ms process CPU during its load interval. Compiler totals span its full task lifecycle, including readiness/qualification and teardown, so they must not be divided into a load-CPU percentage. This single diagnostic is not a performance comparison. Next establish matching measurement windows and compare fast/optimizing compilation costs before choosing a tier-promotion policy.

- [Thread CPU summary and compiler identity](../plan/evidence/cpp-tiered-thread-cpu-summary-2026-10-02.json)
- [Per-job CPU records](../plan/evidence/cpp-tiered-thread-cpu-2026-10-02.jsonl)
- [Qualified workload](../plan/evidence/cpp-tiered-thread-cpu-2026-10-02.json)
