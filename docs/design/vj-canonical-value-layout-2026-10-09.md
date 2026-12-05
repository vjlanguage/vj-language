# Canonical Value Layout and Execution Boundary

<!-- VJ-DOC-SCOPE: reviewed; historical design checkpoints removed 2026-12-05 -->
> Current source map for the checked C++ component execution path. October 2026
> performance and acquisition claims were removed because their cited evidence
> directories are absent from this checkout.

`CheckedValueLayouts` derives word widths, child offsets, and reference
requirements from the admitted type graph. `ComponentFrameLayout` freezes typed
ranges for execution, and `ComponentValueAccess` validates reads and
publication against those layouts. Arrays remain reference-backed and retain
their element shape separately.

`ComponentCollector` can trace the heap with the Task store and environment
store when they share the exact reference and shape owners. Standalone heap
collection does not trace those other domains. This map does not define native
C ABI or serialized layouts.

The selected C++ product facade routes source and checked artifacts through
`ComponentProductSession` and `ComponentJobRuntime`. These implementation links
establish the current route and storage owners; they do not establish complete
workload coverage or comparative performance.

Owners and focused fixtures:

- [Checked value layouts](../../engine/cpp/include/vj/checked_value_layout.hpp)
- [Frame layout](../../engine/cpp/include/vj/component_frame_layout.hpp)
- [Checked value access](../../engine/cpp/include/vj/component_value_access.hpp)
- [Typed heap](../../engine/cpp/include/vj/component_heap.hpp)
- [Joint collector](../../engine/cpp/include/vj/component_collection.hpp)
- [Product session](../../engine/cpp/include/vj/component_product_session.hpp)
- [Product runner](../../engine/cpp/src/cpp_product_runner.cpp)
- [Layout tests](../../tests/doctest/engine/checked_value_layout_test.cpp)
- [Value-flow tests](../../tests/doctest/engine/canonical_value_flow_test.cpp)
- [Heap tests](../../tests/doctest/engine/component_heap_test.cpp)
- [Product-session tests](../../tests/doctest/engine/component_product_session_test.cpp)

For the ordinary route map, see [current architecture](vj-current-architecture-2026-11-09.md).
