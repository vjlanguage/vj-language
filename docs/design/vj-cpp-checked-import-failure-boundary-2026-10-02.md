## Subsequent product acceptance

The later selected-product test environment and HTTP contract alignment passes 44 IR tests in both profiles and validates all five variants. The failure description below records the earlier revision. Legacy responseCore is retained for legacy only and is not claimed passed. [Current stage result](vj-cpp-checked-import-five-result-2026-10-02.md).

# Checked Import Failure Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented correctness change. No startup or throughput gain is claimed.

The generic IR dependency collector previously ignored failed checked-owner resolution. It could emit an entry function while silently omitting imported support. Resolver failures now stop IR generation before function emission. Both namespace and ordinary imports require a compilation graph; ordinary imports require a definition identity. Compiler builtin registration is not an imported declaration, and no broad builtin exemption was added.

Six negative cases pass. The Debug IR suite reports 43 passed and one failed: its responseCore fixture imports std.datetime, which is absent from its configured legacy stdlib/std. The C++ product installs engine/stdlib and publishes intrinsic declarations. Changing only that fixture directory does not establish environment parity, so the tentative change was reverted. This suite is not green. Broader W15 acceptance also remains incomplete.

The typed-slot ReleaseFast product builds and completes three ordinary source Node comparison pairs, each with 10,000 responses per runtime, concurrency 16 and 19 public-read paths. Status, bodies, and required headers are validated. This is 60,000 measured qualified responses. Three pairs are below the benchmark acceptance sample gate.

| Metric | VJ median | Node median | Paired VJ/Node median |
| --- | ---: | ---: | ---: |
| timeToReadyMs | 80.773916 | 60.224250 | 1.338074 |
| timeToAllPathsReadyMs | 85.731917 | 67.772208 | 1.260730 |
| throughputRequestsPerSecond | 10261.312006 | 15211.072655 | 0.674595 |
| latencyP95Ms | 3.096625 | 1.801458 | 1.718796 |
| cpuMsPerValidatedResponse | 0.125000 | 0.075000 | 1.666667 |
| rssBytesAtEnd | 88178688.000000 | 93421568.000000 | 0.943879 |

The JSON retains absolute observations, spread, and bootstrap intervals. There is no before/after causal comparison for this change. RSS is end-of-load, not peak. C++ exits by SIGTERM. Authentication, mutation, media, source-free warm artifacts, and graceful lifecycle parity are not established. Other four strategies are not revalidated at this revision.

## Architecture work still required

The existing production path remains AST and semantic tables to generic IR to checked typed CFG. The direct checked producer has not been implemented. Full semantic validation must remain before effects; resolved call targets, conversions, member identities, captures, effects, and async contracts must be published once by the checker. The later producer should consume those facts rather than repeat spelling lookup and inference.

[V8 lazy parsing](https://v8.dev/blog/preparser) separates syntax and scope work from deferred bytecode compilation. VJ cannot copy its validation timing unchanged because VJ requires complete static checking before effects. [Go compiler architecture](https://github.com/golang/go/blob/master/src/cmd/compile/README.md) separates syntax and type checking from compiler IR production and subsequent lowering. These are design references, not evidence of VJ performance gains.

[Stage identity and limitations](../plan/evidence/cpp-checked-import-errors-stage-2026-10-02.json), [benchmark observations](../plan/evidence/cpp-checked-import-errors-typed-node-2026-10-02.json), and [remaining IR diagnostics](../plan/evidence/cpp-checked-import-errors-ir-diagnostics-2026-10-02.txt).

Reproduce the product build with scripts/maintenance/vj_build.sh -Dcpp-solution=cpp-typed-slot-interpreter -Doptimize=ReleaseFast. Reproduce the scoped suite with the same command plus test-ir-builder and -Doptimize=Debug. Benchmark workload, binary selection, environment, and sampling parameters are retained in the benchmark JSON.
