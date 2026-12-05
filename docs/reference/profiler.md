# Runtime function profile metadata

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical runtime reference.

`std.reflect.functionCallCount` and `functionTotalTimeNs` read function profile
snapshots from full-profile metadata. Other metadata profiles return zero.
The C++ runtime records these samples at native frame entry and exit.

Owners: `stdlib/std/reflect.vj`, `src/runtime/introspection.cpp`,
`src/runtime/vj_native_runtime.cpp`, and `src/runtime/types.cpp`. The registered
fixtures [`testReflectFullMetadata.vj`](../../tests/misc/testReflectFullMetadata.vj),
[`testReflectMinimalRuntime.vj`](../../tests/misc/testReflectMinimalRuntime.vj),
and [`testReflectStandardRuntime.vj`](../../tests/misc/testReflectStandardRuntime.vj)
cover full-profile counters and non-full-profile absence.
