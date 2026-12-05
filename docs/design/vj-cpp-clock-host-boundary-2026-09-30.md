# C++ clock host boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

The compiler publishes checked clock signatures. The host runtime implements Unix seconds, Unix milliseconds, monotonic milliseconds, and asynchronous sleep. Clock reads use wall or monotonic clocks according to their contract; sleep publishes a Task through the admitted timer and task owners and is drained with the other host services.

Implementation owners: [`clock_host.hpp`](../../engine/cpp/include/vj/clock_host.hpp) for scalar reads and [`component_host_executor.hpp`](../../engine/cpp/include/vj/component_host_executor.hpp) for checked job host execution, timer admission, sleep publication, and service drain. The ordinary async product regression awaits `std.clock.sleep` in [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).

The September 2026 statement that sleep fails explicitly is stale for the component job host. Its CMake and source fixture results are historical; the linked evidence is unavailable and does not qualify all strategies or application performance.
