# Component native invocation

<!-- VJ-DOC-SCOPE: current-source-map; reviewed 2026-12-05 -->

The C++ component baseline executes against the canonical checked frame. Its
native frame and cursor are standard-layout, trivially copyable records;
callbacks are typed `noexcept` function pointers. The frame borrows the active
word, initialization, staging, and destination buffers for one invocation.
Native code reports an explicit exit and budget to the checked owner.

| Boundary | Owner | Source and probes |
| --- | --- | --- |
| Native frame/control/cursor ABI | `ComponentNativeFrame`, `ComponentNativeControl`, `ComponentNativeCursor` | [`component_native_invocation.hpp`](../../engine/cpp/include/vj/component_native_invocation.hpp) |
| Executable generation and invocation | `ComponentBaselineCode` | [`component_baseline_code.hpp`](../../engine/cpp/include/vj/component_baseline_code.hpp), [`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp), [`component_baseline_x86.cpp`](../../engine/cpp/src/component_baseline_x86.cpp) |
| Frame lease and helper construction | `ComponentJobFrames` | [`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp) |
| Cursor, fallback, invalidation, and lifetime behavior | maintained native tests | [`component_baseline_cursor_test.cpp`](../../tests/doctest/engine/component_baseline_cursor_test.cpp): `mixed_cursor_resumes`, `cursor_boundaries`, `invalidated_native_plan_preserves_checked_fallback`, `native_execution_survives_concurrent_plan_invalidation`, `invalidated_versions_keep_exact_frame_owner` |

The October document's implementation order is complete in the current source.
Its dated CPU comparisons depended on unavailable acquisition files and are
not current performance evidence. This map establishes ABI and test ownership,
not platform-wide support or workload acceptance.
