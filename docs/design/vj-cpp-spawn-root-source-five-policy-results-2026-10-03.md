# Borrowed Spawn Root Source Result Record

This dated report combined five-policy measurements and a callback-ownership change. Its cited raw archive is absent from this checkout, so its performance tables, response counts, and acceptance totals are unverified and removed.

The current runtime exposes synchronous `RootSource` enumeration and composes sources for job frames and scheduler roots. The external spawn callback can enumerate borrowed roots during its call; the built-in scheduler's root-source owner is in [component_job_scheduler.hpp](../../engine/cpp/include/vj/component_job_scheduler.hpp), with the descriptor contract in [root_source.hpp](../../engine/cpp/include/vj/root_source.hpp). The focused callback regression is in [component_job_scheduler_spawn_test.cpp](../../tests/doctest/engine/component_job_scheduler_spawn_test.cpp).

The retained implementation and tests establish the API boundary only. They do not independently prove the missing five-policy performance or full workload acceptance claims. See the [root-source ownership design](vj-cpp-spawn-root-source-owner-2026-10-03.md).
