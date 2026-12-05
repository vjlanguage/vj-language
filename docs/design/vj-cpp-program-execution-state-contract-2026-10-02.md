# C++ product execution-state ownership

The five-strategy comparison contract in this 2026-10-02 design is superseded.
The ordinary C++ product now has one checked component execution owner. A
`ComponentProductSession` retains a `ComponentJobRuntime`, which owns the
checked program, heap, Task store, typed module state, environment store,
operations, and scheduler. `ComponentJobPump` drives scheduler roots; the HTTP
coordinator supplies the HTTP effect boundary. See
[`component_job_runtime.hpp`](../../engine/cpp/include/vj/component_job_runtime.hpp),
[`component_product_session.hpp`](../../engine/cpp/include/vj/component_product_session.hpp),
[`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp),
and [`component_job_pump.hpp`](../../engine/cpp/include/vj/component_job_pump.hpp).

Maintained tests exercise independent product execution owners, scheduler
settlement and collection, async continuations, and HTTP lifecycle in
[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp),
[`component_job_async_test.cpp`](../../tests/doctest/engine/component_job_async_test.cpp),
and [`component_job_gc_test.cpp`](../../tests/doctest/engine/component_job_gc_test.cpp).
These source and test boundaries do not establish cross-strategy parity or the
former five-flag acceptance requirements; those strategy selectors are not the
ordinary product contract.
