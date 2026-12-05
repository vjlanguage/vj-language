# Managed call-frame decision record

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> Historical October 2026 design and implementation notes. Profile totals,
> performance conclusions, and checkpoint acceptance claims are not current
> measurements: the raw evidence directories cited by this record are absent.

The shared checked-frame implementation is now owned by
[`ComponentJobFrames`](../../engine/cpp/include/vj/component_job_frames.hpp),
the [job scheduler](../../engine/cpp/include/vj/component_job_scheduler.hpp),
and [execution tiers](../../engine/cpp/include/vj/component_execution_tiers.hpp).
The selected product route remains the C++ component runtime; see the
[current architecture map](vj-current-architecture-2026-11-09.md).

Focused owners include [frame publication/root lifetime tests](../../tests/doctest/engine/component_frame_test.cpp),
[job-frame reuse/transfer/root tests](../../tests/doctest/engine/component_job_frames_test.cpp),
and the [component product session suite](../../tests/doctest/engine/component_product_session_test.cpp).
The build registers `test-component-frame`, `test-component-job-frames`, and
`test-component-product` in [`runtime.zig`](../../build/runtime.zig). These are
scoped regression owners; they do not certify every historical checklist in this
record or establish a whole-product performance gain.

Use current source and registered gates for implementation claims. Retain no
parser/runtime instructions here; this record documents the dated design choice
and points to its current owners.
