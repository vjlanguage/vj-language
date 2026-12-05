# C++ SQLite execution boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.

Status: historical boundary record. Its September and October C++ strategy
checkpoints predate the selected checked-component runtime. The current database
owner is `ComponentDatabaseService` with checked SQL shapes, native SQLite
operations, execution-owner publication, cancellation and transaction capabilities.
This document is not current release or application-performance acceptance.

## Ownership and data flow

The selected checked-component database service admits typed work to bounded native workers that own SQLite connections. A connection is used serially by its worker; transactions
reserve that connection until commit, rollback, failure cleanup, or service shutdown.
Only detached native values cross the worker boundary. A worker never reads or
writes the execution ValueStore, task scheduler, or source closure arena. The
execution owner converts checked SqlValue parameters into native values, submits
work, and publishes detached results when it receives completion.

The first component is a noncopyable connection object with serialized methods.
It performs exact parameter binding, one-statement execution, detached row copying,
and explicit close. It uses no statement cache. The native value is a tagged
Null/Bool/Int64/Double/String alternative; SQLite integer results remain integers,
including when a Bool parameter was bound as integer. Blob results are rejected
because the current public SqlValue contract has no Blob alternative.

## Failure and lifecycle invariants

No statement steps until the entire SQL tail and parameter count are validated.
The tail scanner accepts only ASCII whitespace, empty delimiters, and SQLite
comments; it never prepares a second statement. A SQLite authorizer denies PRAGMA
statements because their preparation can change connection settings before tail
validation. Connection configuration belongs to the service rather than request
SQL. This restriction is explicit and is not a claim of arbitrary SQLite SQL
coverage.
Embedded NUL in SQL or filename is rejected, while bound text preserves embedded
NUL with an explicit byte length. Every prepared statement is finalized through
RAII. Query results own their strings after stepping, finalization, and connection
close. Errors carry SQLite codes and text; database failures are mapped to source
null only by the explicit OrNull entry points. Close rolls back an active
transaction. Raw SQLite pointers and connection-local column buffers never escape.

The connection mutex establishes serialization; it does not make a source
transaction portable across pool connections. A transaction owns one reserved
connection, and cancellation or shutdown cannot release that connection while a
worker is using it. The current service and native-operation owners enforce those
boundaries; see their code and the focused fixtures linked below.

## Mature mechanisms and tradeoffs

SQLite's [binding contract](https://www.sqlite.org/c3ref/bind_blob.html) provides
explicit text lengths and SQLITE_TRANSIENT ownership. Its
[preparation interface](https://www.sqlite.org/c3ref/prepare.html) exposes the
uncompiled tail and requires explicit finalization. VJ uses those mechanisms to
validate the complete statement before execution and detach outputs. Copying
parameters/results costs memory and CPU, but removes borrowed runtime pointers
from asynchronous I/O. A bounded queue and connection leases will bound concurrency;
no performance benefit is claimed before an equivalent application benchmark.

## Current source owners

- Checked SQL-value schema and row conversion: [`component_sql_codec.hpp`](../../engine/cpp/include/vj/component_sql_codec.hpp).
- Checked host operation binding, Task publication, cancellation and close accounting: [`component_database_service.hpp`](../../engine/cpp/include/vj/component_database_service.hpp).
- Transaction ordering, native operations, lease ownership and retirement: [`native_database_operations.hpp`](../../engine/cpp/include/vj/native_database_operations.hpp).
- Opaque Database/Transaction resources: [`component_database_capabilities.hpp`](../../engine/cpp/include/vj/component_database_capabilities.hpp).
- Registered focused host-owner suite: [`component_database_service_test.cpp`](../../tests/doctest/engine/component_database_service_test.cpp), target `test-component-database` in `build/runtime.zig`.
- Current product routing: [architecture map](vj-current-architecture-2026-11-09.md).

The current component suite contains direct Execute, transaction Execute/Query,
Commit/Rollback, nullable error mapping, Close, cancellation and shutdown cases.
The `active_write_cancellation` and `active_database_shutdown` cases check that
cancelled in-flight transactions do not commit, cleanup completes, and an
independent transaction remains usable. `test-component-database` registers the
suite; no test run or application performance acceptance is asserted here. The
October 2 write-workload record claims a fixed ordinary-source qualification,
but its referenced evidence folder is absent in this checkout, so its recorded
measurements are not reverified by this page.

## Historical qualification notes

The connection, pool and worker-queue checkpoints below the original design
record report CMake-selection component tests, not application acceptance. Their
referenced JSON receipts are unavailable in this checkout. Later source-open,
query, UUID and health-route checkpoints record successive VM-era revisions;
their final statuses conflict with the October checked-component implementation
and must not be read as current implementation guidance. The active implementation
owners and maintained regression fixture are linked above.
