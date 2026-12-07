# Typed Database Boundary

<!-- VJ-DOC-SCOPE: reviewed; reviewed 2026-12-05 -->
> Current source map for typed SQLite access in the checked component runtime.
> Historical acquisition details and design iterations are retained in the
> dated evidence artifacts, not duplicated here.

`std.db` exposes checked `SqlValue` rows, asynchronous query and transaction
operations, and an owner-thread synchronous read. Compiler-selected Host
signatures bind to `ComponentDatabaseService`; native workers exchange owned
SQLite values and do not access managed frames or settle Tasks. The execution
owner validates and publishes checked results.

The checked product session constructs `ComponentJobRuntime`, whose
`ComponentHostExecutor` binds only the database Hosts present in the admitted
program. The product facade routes source and checked artifacts through
`ComponentProductSession`. This establishes implementation integration; it
does not assert a particular benchmark outcome.

Current implementation owners and focused tests:

- [Database API](../../engine/vj/cpp/std/db.vj)
- [SQL value schema](../../engine/stdlib/std/dbTypes.vj) (unavailable)
- [Typed SQL codec](../../engine/cpp/include/vj/component_sql_codec.hpp)
- [Database service](../../engine/cpp/include/vj/component_database_service.hpp)
- [Native database operations](../../engine/cpp/include/vj/native_database_operations.hpp)
- [SQLite connection and pool](../../engine/cpp/include/vj/sqlite_connection.hpp)
- [Host dispatch and binding](../../engine/cpp/include/vj/component_host_executor.hpp)
- [Execution runtime](../../engine/cpp/include/vj/component_job_runtime.hpp)
- [Product session](../../engine/cpp/include/vj/component_product_session.hpp)
- [Product facade](../../engine/cpp/src/cpp_product_runner.cpp)
- [Database service tests](../../tests/doctest/engine/component_database_service_test.cpp)
- [SQLite connection tests](../../tests/doctest/engine/sqlite_statement_owner_test.cpp)
- [Product session tests](../../tests/doctest/engine/component_product_session_test.cpp)

Detailed historical qualification receipts are in the dated
`docs/plan/evidence/` acquisitions. Their correctness results are not product
performance measurements.
