# Runtime feedback site layout (2026-09-25)

<!-- VJ-DOC-SCOPE: historical proposal; cited profile acquisitions are unavailable -->

The 2026 proposal considered replacing bytecode-offset lookup with function-local feedback site IDs while retaining sparse observation payloads. Its cited profiler captures and workload records are absent from this checkout, so their sample counts and cost estimates are not independently verified and do not justify the proposed layout.

The public [`VjRuntimeOperationFeedback`](../../include/vj/runtime_feedback.hpp) still records `bytecode_offset`; this header does not declare a `FeedbackSiteId` catalogue. The proposal is not an accepted implementation contract. Any future change requires a current workload profile and source-backed measurements of lookup cost, memory, serialization, and tier consumers.
