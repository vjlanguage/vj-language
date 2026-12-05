# Shared C++ Invocation Ownership

## Current boundary

`ComponentJobFrames::enter_call_impl` admits synchronous direct and resolved indirect calls, validates the current site/target/body identity, prepares a child activation, and publishes the caller's pending result and calling phase after the child is ready. `select_indirect_impl` resolves a checked callable. Async child preparation remains a separate path in `prepare_async_child_impl`; the scheduler commits the prepared task and advances the caller only after preparation succeeds.

Owners: [component_job_frames.hpp](../../engine/cpp/include/vj/component_job_frames.hpp) and [component_job_scheduler.hpp](../../engine/cpp/include/vj/component_job_scheduler.hpp).

## Maintained probe

The registered [scheduler call test](../../tests/doctest/engine/component_job_scheduler_call_test.cpp) covers nested call chains at depths 1, 3, and 24, quantum-driven yields, collection, successful task settlement, and selected failure cases. It does not test depths 64, 65, or 129, nor does it independently establish generated native-call parity, closure-failure recovery, or every allocation-failure boundary. Registration is in [build/tests/doctest.zig](../../build/tests/doctest.zig).

The old report's claim that a depth-65 test crosses an initial 64-activation reservation was incorrect. Its cited performance archive is absent, so its measurement totals and causal claims are not retained. Full application parity and broad product performance remain separate qualifications.
