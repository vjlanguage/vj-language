# VJ Database Connection, Pool, Transaction, and Statement Ownership Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-014.2`  
**Status:** Contract defined on top of the `VJLANG-LT-014.1` inventory.
Public `DbPool` and `DbStatement` shapes shipped via `VJLANG-STDLIB-LAYER-003.2`
(`stdlib/std/db.vj`, `tests/misc/testStdDbPoolStatement.vj`).
Parameter/result conversion, migration entry points, and abandoned-resource
VM/native fixtures remain `VJLANG-LT-014.3`–`VJLANG-LT-014.5`.

## Scope

This contract fixes ownership for database connections, pools, transactions,
statements, and result sets on the SQLite-backed `std.db` path. It does not
add PostgreSQL/MySQL drivers, migration APIs, or structured error payloads.

## Public ownership types (target meanings)

| Type | Kind | Meaning |
|---|---|---|
| `DbConnection` | opaque handle | One acquired connection usable for exec/query/transaction |
| `DbResult` | opaque handle | Live result cursor from a query; owns its active statement |
| `DbStatement` | opaque handle | Prepared statement; not yet public in `std.db` |
| `DbPool` | opaque handle | Explicit pool; not yet public in `std.db` |

Today's `std.db` exposes connection and result values as interchangeable `int`
slot ids. That encoding is an implementation detail. Product ownership rules
below apply to the logical handles; later owners may replace `int` ids with
opaque wrappers without changing these rules.

## Connection ownership

1. Successful `connect(url)` returns a caller-owned connection handle.
2. Normal cleanup is explicit `close(conn)`, usually with `defer`.
3. Failed `connect` returns no live handle (`-1` today) and publishes at most
   one failure path; callers must not `close` the failure sentinel.
4. `close` is idempotent after release: a second close fails closed and does
   not reopen or re-acquire another connection.
5. Closing a connection does not invent `resultFree` for outstanding results.
   Outstanding results become invalid for read/next and must still be freed by
   their owner (or by abandoned-handle cleanup in `VJLANG-LT-014.5`).
6. GC timing is not the product cleanup protocol. Finalizers/runtime sweeps may
   release leaked connections as safety fallback only.

## Pool ownership

Two pool shapes exist; they must not be confused:

| Shape | Visibility | Ownership rule |
|---|---|---|
| Internal URL-keyed pool | VM/native implementation behind `connect` | Not a public VJ value. `close(conn)` returns the connection to that pool; process/runtime teardown destroys the pool. |
| Explicit `DbPool` | Future public API | Caller owns create/destroy. `acquire` yields a caller-owned `DbConnection`. `release`/`close` returns it to the pool. Destroy fails closed while connections remain acquired, or forcibly invalidates them exactly once under a documented shutdown path. |

Rules:

1. Silent internal pooling must not change the public protocol: callers still
   `connect` then `close` as if they owned the connection.
2. Public pool APIs, when added, must expose create/acquire/release/destroy
   explicitly. They must not silently share connections across unrelated
   modules without an owned pool handle.
3. Cached prepared statements inside a pool remain exclusive to one borrower
   until released. A query result keeps its statement acquired until
   `resultFree`.
4. Pool statistics are observational only and never retain connections.

## Transaction ownership

1. Transactions are connection-scoped. `begin(conn)` starts a transaction on
   that connection only.
2. The connection owner remains responsible for `commit` or `rollback` before
   `close`, except when runtime abandoned cleanup rolls back then releases.
3. Nested public savepoints are not part of the first public `std.db` surface.
   C savepoint helpers stay internal until a later owner promotes them.
4. Closing a connection with an open transaction must fail closed into a
   rolled-back released state; it must not commit implicitly.
5. `commit` / `rollback` without an open transaction fail closed and do not
   invent a new transaction.

## Statement ownership

| Operation | Statement owner during work | Release point |
|---|---|---|
| `exec` / `execParams` | runtime temporarily | released before the call returns |
| `query` / `queryParams` | transferred to the result | released in `resultFree` |
| Future public `prepare` | caller | explicit free/close, or transfer into a result |

Rules:

1. Public `std.db` does not currently expose statement handles. Hidden
   prepare/cache is an implementation detail under the connection/pool owner.
2. A result must not outlive a usable statement. Freeing the result releases
   the statement exactly once.
3. Reusing a statement after transfer to a result is forbidden until the
   result is freed and the statement returns to the cache/owner.
4. When a public `DbStatement` API lands, it follows the same defer-first
   ownership pattern as connections and must not be an interchangeable `int`
   with connections/results.

## Result ownership

1. Successful `query` / `queryParams` returns a caller-owned result handle.
2. Normal cleanup is explicit `resultFree(result)`.
3. `next` / getters require a live result. After `resultFree` or invalidation,
   they fail closed.
4. Results are independently owned from connections: freeing a result does not
   close the connection; closing the connection does not free the result.
5. Failed query returns no live result handle.

## Interaction with `defer` and tasks

1. `defer` is ordinary VJ control flow for `close` and `resultFree`.
2. Passing a database handle into `std.task` must use typed capture metadata
   when opaque wrappers exist. Untyped `int` reinterpretation is not a typed
   capture.
3. Default task cancel does not invent `close` / `resultFree` / `rollback`.
4. Opt-in `closeOnCancel` may be added later as an explicit flag; it is not
   the default.
5. Thrown exceptions unwind `defer` so owned cleanup still runs.

## Rejected alternatives

1. Treating connection and result `int` ids as interchangeable.
2. Implicit commit on `close`.
3. Public APIs that skip `resultFree` because a pool finalizer might run.
4. Exposing raw `sqlite3*` / `VjDbConnection*` pointers as VJ values.
5. Claiming PostgreSQL/MySQL pool ownership before those drivers exist.
6. Auto-closing connections whenever a capturing task completes successfully.

## Relationship to adjacent owners

- Driver inventory: `VJLANG-LT-014.1`
- Parameter binding and result conversion: `VJLANG-LT-014.3`
- Migration and failure recovery: `VJLANG-LT-014.4`
- Abandoned-resource VM/native verification: `VJLANG-LT-014.5`
- Network defer/task precedent: `VJLANG-LT-013.3`
- File capture precedent: `VJLANG-LT-005.3.4.2`

## Verification

`scripts/checks/language/check_vj_database_ownership_contract.py` verifies that connection,
pool, transaction, statement, and result ownership rules are recorded.
