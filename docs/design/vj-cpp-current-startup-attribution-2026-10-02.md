# C++ startup trace owner map

Status: dated source map, rechecked 2026-12-05. This page makes no startup
performance claim. The October 2026 attribution JSON files are absent from this
checkout, so their timing values and causal interpretations are not retained.
The former `CheckedScalarProgram::lower_function` boundary is not present in
the current source tree; current product routing is mapped in
[`vj-current-architecture-2026-11-09.md`](vj-current-architecture-2026-11-09.md).

## Current trace contract

[`StartupTraceState`](../../include/vj/runtime/startup_trace_impl.hpp) and
[`startup_trace.cpp`](../../src/runtime/startup_trace.cpp) own bounded startup
and compiler-phase records. The trace caps output at 256 MiB and two million
events, retains priority phase buckets separately from dynamic phases, and
records one overflow summary instead of allocating an unbounded event list.
Native artifact trace lifecycle is in
[`native_startup_trace.cpp`](../../src/runtime/native_startup_trace.cpp).

The maintained `test-startup-trace` target runs enabled and disabled cases from
[`test_startup_trace_clock.cpp`](../../tests/unit/runtime/test_startup_trace_clock.cpp).
It exercises trace limits, priority-phase retention after dynamic-table
saturation, and overflow reporting. The target exited successfully on the
Apple Silicon Debug configuration on 2026-12-05. These tests verify diagnostic
recording behavior; they do not validate startup attribution metrics or prove
performance improvement.
