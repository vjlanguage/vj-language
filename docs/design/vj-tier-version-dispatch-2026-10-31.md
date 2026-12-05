# Native code-version dispatch

A function's native catalog publishes generic optimized and trace versions in
separate slots. `ComponentBaselineCode` validates the checked-program function
plan, retains an immutable version, then release-publishes its pointer. Invocation
selects a tier-specific slot while the checked-program generation owns the
catalog.

The catalog and publication boundary are in
[`component_baseline_code.hpp`](../../engine/cpp/include/vj/component_baseline_code.hpp)
and [`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp).
Tier policy is in [`component_execution_tiers.hpp`](../../engine/cpp/include/vj/component_execution_tiers.hpp);
frame dispatch is in [`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp).

[`optimized_and_trace_versions_dispatch_independently`](../../tests/doctest/engine/component_baseline_cursor_test.cpp)
checks that optimized execution does not count or run a trace and that trace
execution uses its own published version. The same fixture covers serialized
images. Invalidation, stale publication, concurrent publication, and retained
version limits have separate named cases in that test file.
