# Job-Owned Execution Storage

<!-- VJ-DOC-SCOPE: reviewed; historical implementation checkpoints removed 2026-12-05 -->
> Current source map for checked C++ job storage. Dated sanitizer and
> performance receipts are not retained here because their cited evidence
> files are absent from this checkout.

`ComponentJobStorage` owns bounded, owner-thread word storage in stable
segments. Handles carry storage identity and generation. `ComponentJobFrames`
owns typed frame records, ordinary and continuation storage, root enumeration,
and cleanup cursors. Layout and frame owners supply checked shape/range metadata;
storage alone does not infer roots.

`ComponentJobScheduler` owns root submission, synchronous calls, async jobs,
await continuation, and retirement. `ComponentJobRuntime` constructs the
checked execution owners; `ComponentProductSession` creates and drives that
runtime, and the product facade delegates execution to the session.

Implementation owners and focused fixtures:

- [Job storage](../../engine/cpp/include/vj/component_job_storage.hpp)
- [Job frames](../../engine/cpp/include/vj/component_job_frames.hpp)
- [Job scheduler](../../engine/cpp/include/vj/component_job_scheduler.hpp)
- [Job runtime](../../engine/cpp/include/vj/component_job_runtime.hpp)
- [Product session](../../engine/cpp/include/vj/component_product_session.hpp)
- [Product runner](../../engine/cpp/src/cpp_product_runner.cpp)
- [Frame reuse, transfer, and roots](../../tests/doctest/engine/component_job_frames_test.cpp)
- [Joint job GC](../../tests/doctest/engine/component_job_gc_test.cpp)
- [Scheduler calls](../../tests/doctest/engine/component_job_scheduler_call_test.cpp)
- [Scheduler await](../../tests/doctest/engine/component_job_scheduler_await_test.cpp)
- [Scheduler spawn](../../tests/doctest/engine/component_job_scheduler_spawn_test.cpp)
- [Product session](../../tests/doctest/engine/component_product_session_test.cpp)

These owners and fixture links establish implementation scope, not whole-product
performance. For the selected product route, see [current architecture](vj-current-architecture-2026-11-09.md).
