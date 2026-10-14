# VJ Runtime `Result` database connection contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates the database connection boundary under P3-01. It adds
`std.db.connectResult(url)` while keeping the handle-based `connect` API
available for callers that are still being migrated.

## Public contract

`std.db.connectResult(url: string) -> Result<int, object>` returns
`Result::Ok(connectionHandle)` for a successfully opened SQLite connection.
The handle remains caller-owned and must be passed to `std.db.close`.

Connection failures return `Result::Err(error)` with the stable fields
`domain`, `code`, `operation`, `url`, `message`, and `nativeCode`:

- an empty or malformed VJ string is `db/connect/invalidConnectionString`;
- a recognized but unregistered driver is `db/connect/unsupportedDriver`;
- a SQLite open or capacity failure is `db/connect/connectFailed`.

The checked VM and native implementations share the existing connection-handle
allocation core and raise the structured error directly. They do not call the
legacy sentinel-returning builtin or infer an error from an already returned
`-1` value. The VJ wrapper only converts the structured exception into the
canonical `Result::Err` variant.

## Ownership and transport

`Result::Ok` owns no additional resource beyond the returned connection handle.
`Result::Err` owns a database error object and never allocates a connection.
The native exception ABI transports that object as the `IOError` payload so the
same fields are available to VJ `catch` code in both execution lanes.

## Evidence

`tests/misc/testDbConnectResult.vj` covers a real in-memory SQLite connection,
an unregistered PostgreSQL driver, and an empty URL. The positive case closes
the real connection explicitly; the two negative cases assert stable DB error
domain, operation, and classification. The fixture must pass as direct
bytecode VM and as a separately built native executable.
