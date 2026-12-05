# Fast baseline owner

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

The C++ native-baseline product uses
[`ComponentBaselineCode`](../../engine/cpp/include/vj/component_baseline_code.hpp)
and its implementation in
[`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp).
The owner directly emits checked continuations for this tier; LLVM MC/object
storage remains an implementation dependency. The focused cursor and publication
regressions are in
[`component_baseline_cursor_test.cpp`](../../tests/doctest/engine/component_baseline_cursor_test.cpp),
registered by [`runtime.zig`](../../build/runtime.zig).

The former worker-cost and application measurements cite an unavailable
acquisition (`docs/plan/evidence/cpp-native-worker-phases-2026-10-03/`). They
cannot establish the cost attribution or speedup of the owner change. This page
makes no current performance qualification; see the
[architecture map](vj-current-architecture-2026-11-09.md) for product routing.
