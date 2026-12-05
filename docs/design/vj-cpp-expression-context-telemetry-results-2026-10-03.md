# C++ Expression Context Ownership and Telemetry Diagnostic

Status: semantic owner implemented and qualified for the listed source gates; real telemetry correctness verified; sustained performance and causal request attribution unknown.

The initial workload generation failed after successful semantic admission because empty-array assignment was checked without its storage target. Two candidate generations were rejected before performance admission when review and actual ordinary-source reproductions exposed coalesce and match completion regressions. The accepted owner separates inference hints, expression completion/join conversions, and enclosing-use storage conversions. Rust/Cargo and executable backend lowering are unchanged.

Five ReleaseFast product builds and 175 ordinary-source gates pass. Added runtime cases cover local/global/field/indexed/nested/grouped arrays, contextual lambdas, optional assignment results, both coalesce branches, both enum-match branches, optional join present/absent and narrowed reads. Numeric assignment is checked in an uncalled body; floating-point literal execution remains outside that proof. The two independent telemetry oracle tests pass with zero skips.

The actual ordinary services qualify all 26 corpus cases each, ten exact first-health responses, 2,560 loaded responses with unique identifiers, ten normal exits and fifty raw resource snapshots. Independent Python replay checks typed JSON, required headers, status, command/source/product identities, alternating order and CPU/RSS arithmetic. Qualified Darwin observer reuse is additionally audited against its sealed 111-file generation and compiler/header/source/binary/test records.

## Unscored short diagnostic

One process pair per strategy and only 256 loaded requests per process at concurrency 16. Load lasts 13–53 ms. These windows are insufficient for sustained scores, variability, confidence intervals or speedup claims. Throughput includes client request pumping and validation. CPU is a near-load counter interval with query gaps and possible background compilation. First-health startup does not establish all-path readiness.

| Policy | First health VJ / Node ms | All cases ready VJ / Node ms | Load VJ / Node ms | CPU per response VJ / Node ms | p95 VJ / Node ms | RSS peak through load VJ / Node MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cpp-native-baseline | 23.193250 / 36.081042 | 881.708167 / 46.342042 | 49.173500 / 16.221708 | 0.299681 / 0.079094 | 7.257917 / 1.766459 | 38.296875 / 64.828125 |
| cpp-typed-slot-interpreter | 20.330125 / 40.991375 | 29.196083 / 50.647875 | 53.114833 / 14.230208 | 0.203686 / 0.074366 | 5.978792 / 1.463625 | 14.375000 / 64.921875 |
| cpp-tiered-jit | 20.759167 / 34.975250 | 30.630625 / 44.208458 | 47.002958 / 13.319625 | 0.340224 / 0.074284 | 5.373375 / 1.651833 | 37.968750 / 65.468750 |
| cpp-trace-jit | 19.517333 / 34.551958 | 28.600000 / 43.976667 | 53.188542 / 12.746916 | 0.204037 / 0.070964 | 5.930292 / 1.246000 | 14.578125 / 65.203125 |
| cpp-whole-program-aot | 33.435041 / 35.344375 | 42.274208 / 45.028042 | 46.983208 / 12.979791 | 0.179415 / 0.071413 | 5.265833 / 1.302625 | 25.656250 / 65.156250 |

Native all-cases readiness of 881.708 ms is retained as an unexplained observation. It cannot be replaced by its 23.193 ms first-health value or dismissed as noise without attribution. The short CPU signal and application loops justify an instrumented ordinary-request profile before selecting an engine change. They do not identify JSON, calls, copying, GC or compilation as the dominant owner yet.

The comparator uses Node built-in HTTP because this stateless service requires no Express-specific middleware. Input/schema/output/errors are qualified under the scoped corpus; arbitrary JSON/protocol/lifecycle parity remains unknown. Source caches and adjacent artifacts are disabled in the normal source lane; OS caches are not purged. Prior VJBlog scores remain tied to their previous generation and are not new-generation performance evidence.

Evidence: [sealed cohort](../plan/evidence/cpp-expression-context-owner-2026-10-03/README.md) (unavailable). Design: [context ownership](vj-cpp-assignment-context-owner-2026-10-03.md). Workload: [telemetry contract](vj-cpp-telemetry-workload-decision-2026-10-03.md).
