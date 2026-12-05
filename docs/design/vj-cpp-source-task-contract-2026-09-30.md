# C++ Task execution owners

Status: current C++ implementation map, rechecked 2026-12-05. This page does not
establish language-wide async semantics, backend parity, application coverage,
or performance qualification.

## Ownership

- Checked Task type graphs and CFG completion identities:
  [`checked_type_graph.hpp`](../../engine/cpp/include/vj/checked_type_graph.hpp),
  [`checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp),
  and [`checked_cfg_type_transfer.hpp`](../../engine/cpp/include/vj/checked_cfg_type_transfer.hpp).
- Task identity, terminal outcomes, and external results:
  [`component_task_store.hpp`](../../engine/cpp/include/vj/component_task_store.hpp).
- Async activation frames and suspension state:
  [`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp).
- Waiter registration, ready scheduling, and drive loop:
  [`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp),
  [`component_ready_queue.hpp`](../../engine/cpp/include/vj/component_ready_queue.hpp),
  and [`component_job_pump.hpp`](../../engine/cpp/include/vj/component_job_pump.hpp).

## Focused tests

- [`component_task_store_test.cpp`](../../tests/doctest/engine/component_task_store_test.cpp)
  checks fulfilled, rejected, and cancelled outcomes; close behavior; handle
  ownership; retained values; and allocation-failure paths.
- [`component_job_scheduler_await_test.cpp`](../../tests/doctest/engine/component_job_scheduler_await_test.cpp)
  covers immediate and deferred fulfillment, rejection, cancellation, shutdown,
  and allocation failures around await suspension/resumption.
- [`component_job_async_test.cpp`](../../tests/doctest/engine/component_job_async_test.cpp)
  covers record and Void Task results, captured values, cancellation, and
  settlement allocation failures.
- [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp)
  contains product-session and source/artifact integration fixtures.

The dated 2026-09-30 rollout cited fourteen JSON evidence files; all fourteen
are absent from this checkout. Their test counts, strategy results, and source
probe outcomes are not retained here as independently verified acceptance.
