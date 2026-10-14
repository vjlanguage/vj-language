# VJ Runtime `Option` database floating-point-value contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates the SQLite floating-point result getter under P3-01. It
adds `std.db.getFloatResult(result, col)` and keeps the existing integer/string
surfaces independent; it does not add a second database value representation.

## Public contract

`std.db.getFloatResult(result: int, col: int) -> Option<float>` returns
`Option::Some(value)` for a present SQL REAL value, including `0.0`. It returns
`Option::None` for SQL `NULL`, invalid or closed result handles, and unavailable
column indexes. The checked builtin preserves this distinction before the VJ
wrapper constructs the public `Option` variant.

## Owning implementation

The VM and native checked builtins validate the result handle and ask the
database owner whether the selected column is NULL before reading its double
value. The native value owner boxes the IEEE-754 double bits as the canonical
VJ floating-point value; absence uses the canonical runtime null value. The
legacy database getter surface is not used to infer absence from a zero
sentinel.

## Evidence

`tests/misc/testDbFloatValueOption.vj` covers real SQLite `0.0`, `1.5`, SQL
NULL, invalid column, and invalid result handle cases. The fixture must pass as
direct bytecode VM and as a separately built native executable; the database
inventory check records the added public function and builtin.
