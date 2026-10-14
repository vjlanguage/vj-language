# C++ nullable array Task results

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: B source Task behavior and A-E common component correctness verified.
Complete application performance remains unmeasured.

## Confirmed root cause and representation

Taxonomy mutation awaits database rows with result `[[SqlValue]]?`. The lowerer
rejected the await result because optional representation admitted only primitive,
String and Bytes inner types. This was a type coverage failure, not a duplicate
result. Optional arrays use the existing nullable handle slot representation:
canonical Null for absence and the ordinary checked array handle for presence.
No second array store or extra wrapper allocation is introduced.

The optional runtime identity encodes the store-local array layout as layout + 6,
after the five primitive/reference identities. Lowering checks overflow and uses
the owned aggregate layout map. Every operation validates that the array layout
exists, including None. Present operations require the exact layout and ValueStore
owner. Empty arrays are present. Unwrap additionally requires exact checked inner
result compatibility; matching only the Array kind is insufficient.

Return wrapping, presence and lazy coalescing use the shared optional instruction
contract. Tasks continue to carry exact completion type identities, and managed
roots use the existing nullable slot tracing. Workers do not gain VM access.

## Qualification and remaining gates

The product/frontend build passes. B's ordinary source verifies absent,
present-empty and populated nested arrays across await, including one fallback
effect only for absence, and returns 42. String optional global regression returns
42. Four focused B tests pass. Fresh A-E component builds each pass nullable-handle
and checked-lowering tests, including wrong array layout/unknown layout rejection
and `[int]?` to `[string]` unwrap rejection. Read-only review's result-compatibility
finding was fixed and reviewed as resolved.

[B source evidence](../plan/evidence/cpp-nullable-array-task-source-2026-09-30.json)
and [five component builds](../plan/evidence/cpp-nullable-array-five-components-2026-09-30.json).
A/C/D/E source async Task integration is not established by shared component tests.
General null argument conversion also remains incomplete.

VJBlog advances beyond taxonomy await lowering and rejects integer division in
publicPostListRoutes::handlePosts. Source database capabilities, JSON execution,
crypto, timers and full application behavior remain incomplete. Every A-E complete
application metric remains Unknown. Rust/Cargo were not modified or built.
