# VJ Runtime `Result` parameterized database execution contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates the parameterized SQL execution boundary under P3-01. It
adds `std.db.execParamsResult(conn, sql, params)` while leaving the
sentinel-returning `execParams` surface available during incremental migration.

## Public contract

`std.db.execParamsResult(conn: int, sql: string, params: [any]) -> Result<int, object>`
returns `Result::Ok(affectedRows)` for successful DDL/DML after binding the
caller-provided array. It returns `Result::Err(error)` for invalid arguments,
invalid connections, statement preparation failures, parameter binding
failures, and statement execution failures.

The stable DB error object contains `domain`, `code`, `operation`, `sql`,
`message`, and `nativeCode` fields. This slice uses
`db/execParams/invalidArgument`, `db/execParams/invalidConnection`,
`db/execParams/parameterBindingFailed`, and
`db/execParams/executionFailed`.

## Owning implementation

The VM and native checked builtins validate the parameter array, prepare the
statement, bind through the existing driver owner, and execute directly. They
release the statement on every failure and capture the driver code before
release when binding or execution fails. They do not call the legacy
`_db_exec_params` builtin or infer a structured error from its `-1` sentinel.

## Evidence

`tests/misc/testDbExecParamsResult.vj` covers a real SQLite parameterized
insert, an invalid connection, and malformed parameterized SQL. The fixture must
pass as direct bytecode VM and as a separately built native executable; the
database inventory check records the added public function and builtin.
