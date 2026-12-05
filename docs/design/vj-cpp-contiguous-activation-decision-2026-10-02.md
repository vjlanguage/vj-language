# Contiguous C++ activation storage

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

Each admitted function has an immutable [`ComponentFrameLayout`](../../engine/cpp/include/vj/component_frame_layout.hpp). Activations receive component storage from [`ComponentJobStorage`](../../engine/cpp/include/vj/component_job_storage.hpp); `ComponentJobFrames` owns the activation handle and lifecycle. The frame layout centralizes value, flag, traversal, and binding regions.

The October 2026 sample and reported controlled throughput change are historical; their raw acquisition is unavailable here and they do not qualify current performance. The implementation contract is owned by the source files above and the [current architecture map](vj-current-architecture-2026-11-09.md).
