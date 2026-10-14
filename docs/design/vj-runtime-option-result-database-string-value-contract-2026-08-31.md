# VJ Runtime `Option` database string-value contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates the database string getter under P3-01. It adds
`std.db.getStrResult(result, col)` while leaving the sentinel-shaped `getStr`
surface available for incremental migration.

## Public contract

`std.db.getStrResult(result: int, col: int) -> Option<string>` returns
`Option::Some(value)` for a present SQL text value, including a valid empty
string. It returns `Option::None` for SQL `NULL`, invalid or closed result
handles, and unavailable column indexes. The checked builtin returns the
canonical null or boxed string value directly; the VJ wrapper only constructs
the public `Option` variant.

## Owning implementation

The VM and native checked builtins call the database driver's string getter and
preserve its null pointer result as the runtime null value. They allocate and
box a real string only when the driver returned text, and release temporary
native buffers after boxing. The legacy getter remains unchanged and is not
used to infer absence from an empty-string sentinel.

## Evidence

`tests/misc/testDbStringValueOption.vj` covers a real SQLite empty string,
SQL `NULL`, invalid column, and invalid result handle. The fixture must pass as
direct bytecode VM and as a separately built native executable; the database
inventory check records the added public function and builtin.
