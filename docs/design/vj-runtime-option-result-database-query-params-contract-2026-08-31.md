# VJ Runtime `Result` parameterized database query contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates the parameterized SQL query boundary under P3-01. It adds
`std.db.queryParamsResult(conn, sql, params)` while leaving the
sentinel-returning `queryParams` surface available during incremental
migration.

## Public contract

`std.db.queryParamsResult(conn: int, sql: string, params: [any]) -> Result<int, object>`
returns `Result::Ok(resultHandle)` for a successful parameterized query. The
result handle owns the query result and its statement until the caller invokes
`std.db.resultFree`. It returns `Result::Err(error)` for invalid arguments,
invalid connections, parameter binding failures, SQL preparation/query
failures, and result-handle allocation failures.

The stable DB error object contains `domain`, `code`, `operation`, `sql`,
`message`, and `nativeCode` fields. This slice uses
`db/queryParams/invalidArgument`, `db/queryParams/invalidConnection`,
`db/queryParams/parameterBindingFailed`, `db/queryParams/queryFailed`, and
`db/queryParams/resultAllocationFailed`.

## Owning implementation

The VM and native checked builtins validate the parameter array, prepare the
statement, bind through the existing driver owner, execute the query, and
transfer statement ownership to the result handle. They release the statement
on every failure and release both result and statement when result-handle
allocation fails. They do not call the legacy `_db_query_params` builtin or
infer a structured error from its `-1` sentinel. The VJ wrapper converts only
the structured exception into canonical `Result::Err`.

## Evidence

`tests/misc/testDbQueryParamsResult.vj` covers a real SQLite parameterized
query returning the bound value, an empty parameterized result, malformed SQL,
and an invalid connection. The fixture must pass as direct bytecode VM and as
a separately built native executable; the database inventory check records the
added public function and builtin.
