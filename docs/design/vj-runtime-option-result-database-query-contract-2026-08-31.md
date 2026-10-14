# VJ Runtime `Result` database query contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates the no-parameter SQL query boundary under P3-01. It adds
`std.db.queryResult(conn, sql)` while leaving the sentinel-returning `query`
surface available during incremental migration.

## Public contract

`std.db.queryResult(conn: int, sql: string) -> Result<int, object>` returns
`Result::Ok(resultHandle)` for a successful query. The result handle owns the
query result and its statement until the caller invokes `std.db.resultFree`.
It returns `Result::Err(error)` for invalid arguments, invalid connections,
SQL preparation/query failures, and result-handle allocation failures.

The stable DB error object contains `domain`, `code`, `operation`, `sql`,
`message`, and `nativeCode` fields. This slice uses
`db/query/invalidArgument`, `db/query/invalidConnection`,
`db/query/queryFailed`, and `db/query/resultAllocationFailed`.

## Owning implementation

The VM and native checked builtins own query preparation, execution, result
allocation, and statement cleanup directly. They capture the driver's error
code before releasing a failed statement and release both result and
statement when result-handle allocation fails. They do not call the legacy
`_db_query` builtin or infer a structured error from its `-1` sentinel. The VJ
wrapper converts only the structured exception into canonical `Result::Err`.

## Evidence

`tests/misc/testDbQueryResult.vj` covers a real SQLite query returning a
caller-freed result handle, malformed SQL with `queryFailed`, and an invalid
connection with `invalidConnection`. The fixture must pass as direct bytecode
VM and as a separately built native executable; the database inventory check
records the added public function and builtin.
