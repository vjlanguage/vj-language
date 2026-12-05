# C++ native emitter ownership

<!-- VJ-DOC-SCOPE: historical qualification record; reviewed 2026-12-06 -->

The C++ direct baseline emitter is implemented in
[`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp)
and uses [`DirectCodeMemory`](../../engine/cpp/src/direct_code_memory.hpp) for
executable allocations. The maintained native cursor and publication regressions
are in [`component_baseline_cursor_test.cpp`](../../tests/doctest/engine/component_baseline_cursor_test.cpp)
and [`direct_code_memory_test.cpp`](../../tests/doctest/engine/direct_code_memory_test.cpp).

The original five-policy report's acquisition directory is absent from this
checkout. Its workload totals, paired metrics, and qualification counts cannot be
reconstructed here and are not current acceptance claims. Use the cited source
and registered tests for current ownership and behavior.
