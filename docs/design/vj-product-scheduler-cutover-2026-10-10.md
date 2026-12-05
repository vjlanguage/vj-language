# C++ product scheduler ownership

The scheduler cutover is implemented for the ordinary C++ product route. The
older status and seam checklist in this record was superseded: source and
checked-artifact process entry both reach `vj_cpp_product_run_process`, which
creates a `ComponentProductSession` over the checked component runtime.

`ComponentJobRuntime` owns the checked program, heap, Task store, module state,
host operations, and `ComponentJobScheduler`. `ComponentProductSession` drives
synchronous and asynchronous work; HTTP entries use
`ComponentHttpJobCoordinator` and `ComponentJobPump`. The ordinary product
source set does not select the five legacy strategy backends. See
[`main.cpp`](../../src/main.cpp),
[`cpp_product_runner.cpp`](../../engine/cpp/src/cpp_product_runner.cpp),
[`component_product_session.hpp`](../../engine/cpp/include/vj/component_product_session.hpp),
and [`component_job_runtime.hpp`](../../engine/cpp/include/vj/component_job_runtime.hpp).

Maintained product tests exercise HTTP request handling, Task settlement,
worker lifecycle, shutdown, and independent execution owners in
[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).
These tests and routing establish the current owner boundary; they do not
establish whole-language parity or performance parity with Node.
