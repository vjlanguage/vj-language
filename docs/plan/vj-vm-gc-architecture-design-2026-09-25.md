# VM garbage-collector architecture checkpoint

**Date:** 2026-09-25

**Status:** Historical analysis of the legacy `VjVM`; not a current product GC contract.

The checkpoint considered a non-moving generational extension to the legacy
`VjVM` collector. Its diagnostic benchmark and profile paths are absent from this
checkout, so their measurements are not current qualification evidence. The
checkpoint did not establish a collector performance gain.

The ordinary product architecture now selects `ComponentProductSession` and the
component job runtime. Managed values and root tracing for that path are owned by
`ValueStore`; the maintained component root and collection regression is
`tests/doctest/engine/component_job_gc_test.cpp`. The standalone `GenGC` API is a
separate collector representation and is not the component runtime heap.

Use the [current architecture map](../design/vj-current-architecture-2026-11-09.md),
[`ValueStore`](../../engine/cpp/include/vj/value_store.hpp), and the maintained
GC regression for current ownership and behavior. The detailed legacy root-scan
proposal and unavailable diagnostic results are not current implementation
instructions or acceptance claims.
