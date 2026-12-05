# C++ execution tier promotion

<!-- VJ-DOC-SCOPE: current source boundary; reviewed 2026-12-05 -->

The October proposal is superseded by feedback-driven native, JIT, optimized,
and trace publication in `ComponentExecutionTiers`. It uses distinct counters
and thresholds; native code versions are prepared and published through
`ComponentBaselineCode`. This does not imply that any threshold is optimal for
all workloads.

Owners and probes:

- [Tier admission and feedback](../../engine/cpp/include/vj/component_execution_tiers.hpp)
- [Version owner](../../engine/cpp/src/component_baseline_code.cpp)
- [Version lifetime tests](../../tests/doctest/engine/component_baseline_cursor_test.cpp)
- [Product tier tests](../../tests/doctest/engine/component_product_session_test.cpp)
- [October workload report](vj-cpp-tier-promotion-five-result-2026-10-02.md)

The October acquisition artifacts cited by the result report are unavailable
in this checkout. Retain those values as attributed historical measurements;
they do not qualify current thresholds, products, or performance.
