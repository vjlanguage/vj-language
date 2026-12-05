# C++ startup results archive

<!-- VJ-DOC-SCOPE: historical report pointer; reviewed 2026-12-05 -->

The October 3 startup and CPU measurements remain in the [historical
performance scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md).
The original acquisition directory cited by this report is absent from this
checkout, so its measurements are attributed historical results, not
independently reproducible or current qualification.

The proposal to replace object serialization with an owned runtime code image
is superseded by the current `ComponentNativeImage` path. Current CLI routing
and product ownership are in the [architecture map](vj-current-architecture-2026-11-09.md);
implementation owners are [`ComponentNativeImage`](../../engine/cpp/include/vj/component_native_image.hpp),
[`ComponentBaselineCode`](../../engine/cpp/src/component_baseline_code.cpp),
and the [product runner](../../engine/cpp/src/cpp_product_runner.cpp).

Do not use this dated report to claim current startup, sustained performance,
or whole-application acceptance.
