# Async continuation fusion

<!-- VJ-DOC-SCOPE: current-source-map; reviewed 2026-12-06 -->

The checked C++ product marks a direct async call as a continuation-fusion
candidate only when the call is the final instruction in its block and its
result is the block's suspend value. The scheduler may complete that admitted
child in the current turn and deliver its result without publishing an
intermediate task notification. Pending work and other call shapes use the
ordinary scheduler protocol.

| Boundary | Owner | Source and probes |
| --- | --- | --- |
| Immutable candidate classification | `CheckedComponentProgram::DirectSite` | [`checked_component_program.hpp`](../../engine/cpp/include/vj/checked_component_program.hpp); serialized by [`checked_program_artifact.hpp`](../../engine/cpp/include/vj/checked_program_artifact.hpp) |
| Fused execution and scheduler handoff | `ComponentJobScheduler` and `ComponentJobFrames` | [`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp), [`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp) |
| Result delivery probes | product doctests | [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp): `cpp_direct_async_result_skips_task_publication`, `cpp_native_async_result_skips_task_publication`, `cpp_native_indirect_async_result_skips_task_publication`, `cpp_forwarded_async_result_skips_task_publication` |

The 2026-10 diagnostic reported no reduction in the dominant database-host
await boundary count and no uninstrumented performance gain for its workload.
That result is scoped to that diagnostic; it does not mean the implementation
was removed. No current workload performance claim is made here.
