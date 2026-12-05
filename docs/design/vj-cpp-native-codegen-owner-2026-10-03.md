# C++ native code generation ownership

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-05 -->

The active C++ product prepares checked components in
[`cpp_product_artifact.cpp`](../../engine/cpp/src/cpp_product_artifact.cpp) and
executes them through [`cpp_product_runner.cpp`](../../engine/cpp/src/cpp_product_runner.cpp).
[`ComponentBaselineCode`](../../engine/cpp/include/vj/component_baseline_code.hpp)
owns baseline code and generated-image loading. Published versions retain the
checked program and function plan in
[`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp).
Maintained regressions are in
[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).
Runtime selection is in the [current architecture map](vj-current-architecture-2026-11-09.md).

The linked historical report retains attributed October measurements, but its
acquisition archive is absent; they do not qualify current performance.
