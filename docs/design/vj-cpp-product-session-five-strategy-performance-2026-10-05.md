# C++ product session

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

This dated report compared five C++ product strategies on macOS ARM64. Its
acquisition directory is absent from this checkout, and raw latency samples
were not retained, so its reported metrics cannot be reconstructed or used as
current qualification.

Current product-session ownership is defined by
[`ComponentProductSession`](../../engine/cpp/include/vj/component_product_session.hpp)
and the C ABI façade in
[`cpp_product_runner.cpp`](../../engine/cpp/src/cpp_product_runner.cpp). The
maintained regression module is
[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp),
registered by [`runtime.zig`](../../build/runtime.zig).
