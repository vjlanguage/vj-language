# Database Read and Async Continuation Boundaries

<!-- VJ-DOC-SCOPE: partial; reviewed 2026-12-05 -->
> **Applicability:** Current checked database-read and async continuation owners.
> Historical performance measurements from the October 2026 investigation are
> omitted because their cited acquisition files are absent from this checkout.

The standard library exposes two read paths. db.query and db.queryOrNull return
Tasks; db.querySync returns rows directly. The synchronous host owner requires
an available database lease and rejects a statement that is not read-only. Use
the Task path when a read may wait for connection admission or contention.

The VJBlog health handler currently awaits db.queryOrNull; the earlier
investigation's inline-read route is not its current implementation.

ComponentJobFrames owns separate bounded storage for ordinary activations and
suspended async continuations. A fused child first uses the caller's arena and
moves to the continuation arena only when that allocation fails. Each frame
handle retains its owning storage so transfer, retirement, and root traversal
can address the correct arena.

Owners and focused tests:

- [Database API](../../engine/vj/cpp/std/db.vj)
- [Database service](../../engine/cpp/include/vj/component_database_service.hpp)
- [Database host dispatch](../../engine/cpp/include/vj/component_host_executor.hpp)
- [VJBlog health handler](../../vjblog/src/api/publicHealthRoutes.vj)
- [Continuation frame owner](../../engine/cpp/include/vj/component_job_frames.hpp)
- [Database service fixture](../../tests/doctest/engine/component_database_service_test.cpp)
- [Language-level synchronous-read fixtures](../../engine/rust/tests/cli.rs)
- [Product frame fixture](../../tests/doctest/engine/component_product_session_test.cpp)

The language-level synchronous-read fixture exercises the specialized Rust
interpreter; it is not evidence of successful C++ product execution. The C++
database fixture covers rejection after close admission. No performance
qualification is stated here.
