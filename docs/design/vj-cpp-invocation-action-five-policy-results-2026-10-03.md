# Shared Invocation Result Record

This dated report combined five-policy workload measurements with an invocation-owner refactor. Its cited raw archive is absent from this checkout, so the numerical comparisons, pass totals, and failure counts are unverified historical claims and are removed.

Current synchronous call admission and frame publication are owned by `ComponentJobFrames::enter_call_impl`; indirect callable resolution is in `select_indirect_impl`. Async child construction uses `prepare_async_child_impl` and is committed by the scheduler only after preparation succeeds. Owners: [component_job_frames.hpp](../../engine/cpp/include/vj/component_job_frames.hpp) and [component_job_scheduler.hpp](../../engine/cpp/include/vj/component_job_scheduler.hpp).

The scheduler call fixture exercises nested calls, yield/resume, collection, and failure outcomes in [component_job_scheduler_call_test.cpp](../../tests/doctest/engine/component_job_scheduler_call_test.cpp), registered in [build/tests/doctest.zig](../../build/tests/doctest.zig). This record makes no causal performance or full-application claim. See the [invocation ownership note](vj-cpp-invocation-action-owner-2026-10-03.md).
