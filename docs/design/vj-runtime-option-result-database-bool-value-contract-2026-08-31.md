# VJ Runtime `Option` database boolean-value contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates the SQLite boolean result getter under P3-01. It adds
`std.db.getBoolResult(result, col)` and keeps the existing integer/string/
floating-point conversion surfaces independent; it does not add a second
database value representation.

## Public contract

`std.db.getBoolResult(result: int, col: int) -> Option<bool>` returns
`Option::Some(value)` for a present SQL boolean encoding, including `false`. It
returns `Option::None` for SQL `NULL`, invalid or closed result handles, and
unavailable column indexes. The checked builtin preserves this distinction
before the VJ wrapper constructs the public `Option` variant.

## Owning implementation

The VM and native checked builtins validate the result handle and ask the
database owner whether the selected column is NULL before reading its boolean
value. The native value owner boxes the boolean through the canonical tagged VJ
value representation; absence uses the canonical runtime null value. The
legacy database getter surface is not used to infer absence from `false`.

## Evidence

`tests/misc/testDbBoolValueOption.vj` covers real SQLite false, true, SQL NULL,
invalid column, and invalid result handle cases. The fixture must pass as
direct bytecode VM and as a separately built native executable; the database
inventory check records the added public function and builtin.
