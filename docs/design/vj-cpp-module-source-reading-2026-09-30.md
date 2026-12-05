# C++ module source reading and async import boundary

Module source reads and loader-owned diagnostics are implemented in
`src/module/module.cpp`. The loader validates complete reads and retains the
actual failed path and operation in its diagnostics.

Language `async`/`await` still injects `std/promise` through
`async_await_prepare_imports` in `src/semantic/semantic_analyzer.cpp`. The
component scheduler has Task await support, covered by
`tests/doctest/engine/component_job_scheduler_await_test.cpp`; that fixture
does not establish that source-language async syntax has moved to the
component Task model. The old five-strategy product revalidation claim is
historical and does not describe the current execution owner set.
