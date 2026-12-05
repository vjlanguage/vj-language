# C++ component baseline execution boundary

<!-- VJ-DOC-SCOPE: current-source-map; reviewed 2026-12-05 -->
> **Applicability:** The selected Zig-built C++ component product only. This page makes no platform-wide or performance qualification claim.

The ordinary C++ product creates a `ComponentProductSession`. `ComponentExecutionTiers` prepares and publishes `ComponentBaselineCode`; background preparation leaves the checked interpreter available while compilation runs. The current route is mapped in the [architecture overview](vj-current-architecture-2026-11-09.md).

The native frame, cursor, exit, budget, executable ownership, and focused probes are documented in the [native invocation contract](vj-component-native-invocation-2026-10-10.md). Source owners are [`component_product_runner.cpp`](../../engine/cpp/src/cpp_product_runner.cpp), [`component_execution_tiers.hpp`](../../engine/cpp/include/vj/component_execution_tiers.hpp), and [`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp).

Earlier CPU comparisons and sampling notes are dated reports. The cited attribution acquisition is unavailable in this checkout; these values do not qualify current performance. Use the [mainstream performance scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md) only with its stated generation and evidence limits.
