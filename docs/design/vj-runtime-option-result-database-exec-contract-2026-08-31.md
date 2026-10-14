# VJ Runtime `Result` database execution contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates the no-parameter SQL execution boundary under P3-01. It
adds `std.db.execResult(conn, sql)` while leaving the sentinel-returning
`exec` surface available during incremental migration.

## Public contract

`std.db.execResult(conn: int, sql: string) -> Result<int, object>` returns
`Result::Ok(affectedRows)` for a successful DDL or DML statement, including
`Ok(0)` when the statement succeeds without changing rows. It returns
`Result::Err(error)` for invalid arguments, invalid connection handles, SQL
preparation failures, and SQL execution failures.

The stable DB error object contains `domain`, `code`, `operation`, `sql`,
`message`, and `nativeCode` fields. This slice uses `db/exec/invalidArgument`,
`db/exec/invalidConnection`, and `db/exec/executionFailed`. The native code is
the owning driver's error code when preparation or execution fails.

## Owning implementation

The VM and native checked builtins execute through the existing statement
preparation and execution owners. They capture the driver's error code before
releasing the statement, and raise the structured DB error directly. They do
not call the legacy `_db_exec` builtin or infer a structured error from its
`-1` sentinel. The VJ wrapper converts only the structured exception into
canonical `Result::Err`.

## Evidence

`tests/misc/testDbExecResult.vj` covers a real SQLite DDL success with an
explicit `Ok(0)` assertion, malformed SQL with `executionFailed`, and an
invalid connection with `invalidConnection`. The fixture must pass as direct
bytecode VM and as a separately built native executable; the database
inventory check records the added public function and builtin.
