# C++ Job Environment Ownership

<!-- VJ-DOC-SCOPE: partial; reviewed 2026-12-05 -->
> **Applicability:** Current component runtime ownership of shared cells and
> closure captures. Dated performance and acquisition claims are not current
> qualification.

ComponentJobRuntime creates a bounded ComponentEnvironmentStore and binds it
to the exact ComponentReferenceOwner and ConstructionRoots used by the runtime.
ComponentProductSession uses this runtime. The store is confined to its creating
thread.

A shared cell retains its canonical type, initialized state, and current words
in a fixed-width allocation. Construction and canonical-value assignment share
the staged publication path. Closures retain copied capture words or references
to shared cells. Both are managed graph nodes; collection traces reachable
environment values instead of treating every cell and closure as a root.

ComponentJobFrames maps promoted shared locals to binding slots and preserves
the owning storage on frame handles. Scheduler and async capture paths use the
same environment owner, including Task-valued captures and cancellation.

Owners and focused fixtures:

- [Environment store](../../engine/cpp/include/vj/component_environment_store.hpp)
- [Job runtime binding](../../engine/cpp/include/vj/component_job_runtime.hpp)
- [Product session](../../engine/cpp/include/vj/component_product_session.hpp)
- [Job frames](../../engine/cpp/include/vj/component_job_frames.hpp)
- [Captured cell access](../../tests/doctest/engine/component_environment_cell_access_test.cpp)
- [Task capture and collection](../../tests/doctest/engine/component_environment_task_capture_test.cpp)
- [Zero-width capture](../../tests/doctest/engine/component_environment_zero_capture_test.cpp)
- [Scheduled captured environments](../../tests/doctest/engine/component_job_environment_test.cpp)

The cited October acquisition directories are absent from this checkout. This
map makes no throughput, latency, or startup claim.
