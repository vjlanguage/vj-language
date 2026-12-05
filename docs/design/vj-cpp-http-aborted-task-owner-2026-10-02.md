# C++ HTTP request cancellation

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

This record's 2026-10-02 retention policy is superseded. In the current
component coordinator, a transport abort cancels the scheduler request and its
host notification, then retires the request entry. An aborted request does not
remain counted until normal handler completion.

## Current owners and coverage

- [`ComponentHttpJobCoordinator::abort`](../../engine/cpp/include/vj/component_http_job_coordinator.hpp)
  handles pending admissions and admitted request slots; `pending_count()`
  reports live request entries.
- The same coordinator waits for request retirement and transport output drain
  before settling the service Task during graceful drain.
- [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp)
  registers `http_source_active_query_cancel_generation_drain` and
  `http_program_active_query_cancel_generation_drain`. The source/program
  scenarios reset a client while a Blog write is blocked, observe database
  cancellation, verify the write did not commit, and check old-generation drain
  and replacement health behavior.

These tests establish the exercised abort and drain cases only; they do not
qualify every host operation or shutdown sequence.
