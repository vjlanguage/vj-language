# VJ Runtime `Option` database integer-value contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates the database integer getter under P3-01. It adds
`std.db.getIntResult(result, col)` while leaving the sentinel-shaped `getInt`
surface available for incremental migration.

## Public contract

`std.db.getIntResult(result: int, col: int) -> Option<int>` returns
`Option::Some(value)` for a present SQL integer, including zero. It returns
`Option::None` for SQL `NULL`, invalid or closed result handles, and unavailable
column indexes. The checked builtin preserves this distinction before the VJ
wrapper constructs the public `Option` variant.

## Owning implementation

The VM and native checked builtins validate the result handle and ask the
database owner whether the selected column is NULL before reading its integer
value. A valid zero is boxed as an integer value; absence returns the canonical
runtime null value. The legacy getter remains unchanged and is not used to
infer absence from a zero sentinel.

## Evidence

`tests/misc/testDbIntegerValueOption.vj` covers real SQLite zero, nonzero,
SQL NULL, invalid column, and invalid result handle cases. The fixture must
pass as direct bytecode VM and as a separately built native executable; the
database inventory check records the added public function and builtin.
