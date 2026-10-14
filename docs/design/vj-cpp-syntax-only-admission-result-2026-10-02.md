# Syntax-only Graph Admission Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented in the C++ module owner; typed-slot product qualified. Other four strategy rebuilds and comparisons remain pending.

## Ownership change

Parse-only graph discovery retains syntax without manufacturing exported types, resolving re-exports, or publishing a shallow semantic table. The old shallow constructor was deleted. Subsequent dependency-ordered admission checks the retained AST once. An idle parsed module is UNLOADED/PARSED; active semantic admission sets LOADING, preserving recursive cycle rejection. Complete checking remains required before application effects. Existing accepted semantic-image interface promotion remains a distinct consumer.

## Verification

The guarded Debug module target passed 65 main tests and 37 edge tests. The new edge case asserts retained syntax, no semantic table or exported symbols, and checked admission without AST replacement. C++ scoped review found no correctness blocker. ReleaseFast typed-slot build passed.

Ten alternating ordinary cold-source VJ/Node pairs qualified all 19 fixed public-read paths and 10,000 status/body/header-validated load responses per process: 200,000 load responses total. Profiling and startup tracing were disabled.

| Metric | VJ median | Node median | Paired VJ/Node median | Ratio 95% interval |
|---|---:|---:|---:|---:|
| timeToReadyMs | 70.051104 | 65.145854 | 1.128333 | 1.043508–1.156047 |
| timeToAllPathsReadyMs | 74.893292 | 72.323458 | 1.075195 | 1.004945–1.099306 |
| throughputRequestsPerSecond | 10578.840910 | 15275.866653 | 0.690814 | 0.687423–0.697496 |
| latencyP95Ms | 3.019938 | 1.785042 | 1.691258 | 1.674627–1.701635 |
| cpuMsPerValidatedResponse | 0.123500 | 0.074000 | 1.668919 | 1.644737–1.697368 |
| rssBytesAtEnd | 70246400.000000 | 97271808.000000 | 0.722072 | 0.719508–0.738057 |

No performance improvement is established. VJ ready-time median is 70.051 ms versus the previous revision's separately measured 69.716 ms; a smaller Node-relative ratio does not establish a speedup because the Node control also changed. Throughput remains approximately 69% of Node. This removes redundant provisional ownership, but does not replace generic IR or explain the full startup/runtime gap.

Evidence: `../plan/evidence/cpp-syntax-only-admission-typed-node-paired-2026-10-02.json`, adjacent log, and `../plan/evidence/cpp-syntax-only-admission-identities-2026-10-02.json`. Hashes were recorded after measurement, not a pre/post immutability proof. Warm artifacts, mutation/auth/media/HTML, long runs, peak RSS, and graceful shutdown remain outside this acceptance.
