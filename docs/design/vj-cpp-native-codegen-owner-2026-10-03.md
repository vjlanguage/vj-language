# C++ native code generation ownership

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-05 -->

The active C++ product prepares checked components in
`engine/cpp/src/cpp_product_artifact.cpp` and executes them through the product
runner. `ComponentBaselineCode` owns baseline native code and generated-image
loading; its versions retain the checked program and function plan needed by
published entries. Runtime selection is described in the [current architecture
map](vj-current-architecture-2026-11-09.md).

Source owners:

- [Native code owner](../../engine/cpp/include/vj/component_baseline_code.hpp)
- [Native code implementation](../../engine/cpp/src/component_baseline_code.cpp)
- [Artifact preparation](../../engine/cpp/src/cpp_product_artifact.cpp)
- [Product runner](../../engine/cpp/src/cpp_product_runner.cpp)
- [Product session tests](../../tests/doctest/engine/component_product_session_test.cpp)

The linked result report retains attributed October measurements. Its cited
acquisition archive is absent from this checkout, so those values are not
reproduced current qualification. The prior detailed migration walkthrough is
superseded by the owners above and the current architecture map.
