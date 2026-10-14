# VJ Runtime database column-name `Option` boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the P3-01 database column-name slice

## Policy

`std.db.colName(result, index)` returns the canonical `Option<string>` type.
`Option::Some(name)` means the result contains a non-empty name at the
requested zero-based column index. `Option::None` means the result handle is
invalid, the index is outside the result, the result has no name, or the
backend cannot provide one.

The public database module converts the existing empty-string sentinel at the
result boundary. The private `_db_col_name` builtin remains an internal raw
transport and is not exposed as a second public API. No empty-string
compatibility alias is added.

## Ownership

`colName` borrows the result handle and never frees or transfers it. The caller
retains explicit result ownership through `std.db.resultFree`, and
`Option::None` never releases or replaces the result.

This slice intentionally does not classify invalid handles, invalid indices,
and backend failures separately. A later database `Result` slice must add that
distinction at the owning database implementation rather than infer it from
`Option::None`.

## Evidence

`tests/misc/testDbColumnNameOption.vj` opens an in-memory SQLite database,
queries two real columns, matches `Some("id")`, and matches `None` for an
invalid column index before explicitly freeing the result and closing the
connection. The fixture is run in the VM and as a separately built native
executable.

This closes only the database column-name `Option` conversion slice. Connection,
query, execution, value extraction, error classification, and aggregate P3-01
evidence remain open.
