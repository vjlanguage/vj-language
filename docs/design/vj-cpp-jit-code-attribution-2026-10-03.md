# JIT code attribution

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

Executable-code attribution is emitted through
[`JitCodeProfileSink`](../../engine/cpp/include/vj/jit_code_profile.hpp).
`DirectCodeAllocation::profile_component_code_range` records named component
function ranges in
[`direct_code_memory.cpp`](../../engine/cpp/src/direct_code_memory.cpp), called
from native-baseline publication in
[`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp).

The 2026-10 profiler acquisition and frozen comparison are absent from this
checkout, so its thread CPU samples and percentages cannot be independently
verified or used as current workload evidence. A focused maintained test for
the attribution record path was not located in the test tree during this review.
