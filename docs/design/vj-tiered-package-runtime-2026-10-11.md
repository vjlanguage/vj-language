# Execution tier source map

<!-- VJ-DOC-SCOPE: current-source-map; reviewed 2026-12-06 -->

The selected product path and separate Rust package are mapped in the
[current architecture](vj-current-architecture-2026-11-09.md). The C++ product
uses one checked-program execution owner for its typed-slot interpreter,
baseline/native optimized code, trace plans, and AOT package image. These are
implemented source owners; the older migration order and incomplete-producer
status below the original design are obsolete.

| Boundary | Current owner | Source |
| --- | --- | --- |
| Product routing | CLI and product runner | [`src/main.cpp`](../../src/main.cpp), [`cpp_product_runner.cpp`](../../engine/cpp/src/cpp_product_runner.cpp) |
| Checked package and artifact | `CheckedComponentProgram`, `CheckedProgramArtifact` | [`checked_program_artifact.hpp`](../../engine/cpp/include/vj/checked_program_artifact.hpp), [`cpp_product_artifact.cpp`](../../engine/cpp/src/cpp_product_artifact.cpp) |
| Shared tier catalog and promotion | `ComponentExecutionTiers` | [`component_execution_tiers.hpp`](../../engine/cpp/include/vj/component_execution_tiers.hpp), [`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp) |
| Trace representation | `ComponentTracePlan` | [`component_trace_plan.hpp`](../../engine/cpp/include/vj/component_trace_plan.hpp) |
| Relocatable native image | `ComponentNativeImage` | [`component_native_image.hpp`](../../engine/cpp/include/vj/component_native_image.hpp), [`cpp_product_artifact_reader.cpp`](../../engine/cpp/src/cpp_product_artifact_reader.cpp) |
| Execution lifecycle | `ComponentProductSession` and `ComponentJobRuntime` | [`component_product_session.hpp`](../../engine/cpp/include/vj/component_product_session.hpp), [`component_job_runtime.hpp`](../../engine/cpp/include/vj/component_job_runtime.hpp) |

This map identifies implementation owners; it does not establish language
parity, platform support, or workload performance acceptance. See the
[agent-first product direction](vj-agent-first-direction-2026-10-02.md) for the
remaining product-level judgment policy.
