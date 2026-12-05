# C++ execution-tier promotion boundary

`ComponentExecutionTiers` owns feedback and candidate promotion in the current
component runtime. Candidate compilation is background work; tier admission can
continue through checked execution while compilation is pending, and retired
compilation work is drained before owner destruction. Promotion eligibility,
feedback thresholds, and retry policy are implementation-owned in
`engine/cpp/include/vj/component_execution_tiers.hpp` and
`engine/cpp/include/vj/component_job_runtime.hpp`.

Maintained tests cover admission without waiting for compilation, draining
retired compilation, retry after allocation failure, and preservation of
checked results when candidate work is cancelled or fails. The tests establish
these lifecycle paths, not comparative performance or universal tier coverage.

The October 2026 trace and benchmark files cited by the former decision are
absent. Its native-baseline/AOT strategy comparisons, throughput tables, and
request-thread compilation diagnosis are removed. They do not describe current
product selection or establish a current hotspot. Reassess tier behavior with
retained builds and workload-specific traces before changing promotion policy.
