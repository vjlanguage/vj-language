# VJ Runtime `Option` database result iteration contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

This slice migrates result iteration under P3-01. It adds
`std.db.nextResult(result)` while leaving the boolean `next` surface available
for incremental migration.

## Public contract

`std.db.nextResult(result: int) -> Option<bool>` returns
`Option::Some(true)` when iteration advances to a row and
`Option::Some(false)` at end of result data. It returns `Option::None` for an
invalid or closed result handle. EOF is therefore distinct from invalid
ownership, while the existing result handle remains caller-owned.

## Owning implementation

The VM and native checked builtins validate the result slot before calling the
database driver's iterator. A valid driver's boolean is boxed as a VJ boolean,
including `false` at EOF; invalid slots return the canonical runtime null. The
legacy boolean getter is not used to infer invalid-handle state.

## Evidence

`tests/misc/testDbNextOption.vj` covers a real SQLite two-row result, the
`Some(true)` and `Some(false)` iteration states, and invalid/closed handles.
The fixture must pass as direct bytecode VM and as a separately built native
executable; the database inventory check records the added public function and
builtin.
