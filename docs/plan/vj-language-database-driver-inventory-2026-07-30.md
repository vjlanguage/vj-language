# VJ Database Boundary Driver and Capability Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-014.1`  
**Status:** Inventory complete for the current `std.db` and C driver surface.
Connection/pool/transaction ownership, parameter and result conversion,
migration entry points, and abandoned-resource verification remain
`VJLANG-LT-014.2`–`VJLANG-LT-014.5`.

## Product problem

Server and tool products need a clear database boundary that:

- states which drivers are actually supported today;
- separates public VJ API claims from C-header aspirational multi-driver text;
- records ownership and capability gaps before inventing new syntax or drivers;
- keeps SQLite as the only in-tree L3 backend while PostgreSQL/MySQL remain
  ecosystem / L4 work behind the Driver SPI (not language TODOs).

## Current public VJ surface

The current public module is `stdlib/std/db.vj`. It exports **50 functions**:
41 synchronous/core functions plus 9 async/url entry points for moving
blocking database work off the owner loop.

| Area | Current functions | Current failure shape |
|---|---|---|
| Connection | `connect`, `connectResult`, `close`, `error`, `version` | `Result` for checked connect; legacy `-1`, `false`, or empty string otherwise |
| Execute | `exec`, `execResult`, `execParams`, `execParamsResult`, `lastInsertId`, `execAsync`, `execParamsAsync`, `execUrlAsync`, `execUrlParamsAsync` | `Result` for checked exec; async operations resume on the owner loop; legacy `-1` otherwise |
| Query | `query`, `queryResult`, `queryParams`, `queryParamsResult`, `queryAsync`, `queryParamsAsync`, `queryParamsI64PairAsync`, `queryUrlAsync`, `queryUrlParamsAsync`, `queryUrlParamsI64PairAsync` | `Result` for checked query; async operations detach/snapshot worker inputs and resume on the owner loop; legacy `-1` otherwise |
| Result iteration | `next`, `nextResult`, `resultFree`, `colCount`, `colName`, `getStr`, `getStrResult`, `getInt`, `getIntResult`, `getFloatResult`, `getBoolResult`, `getBlobResult` | `false`, empty string, or `0`; checked values use `Option` |
| Transactions | `begin`, `commit`, `rollback` | `false` |
| Pool | `poolCreate`, `poolAcquire`, `poolRelease`, `poolDestroy`, `isPool` | `-1` or `false` |
| Statement | `prepare`, `stmtExec`, `stmtExecParams`, `stmtQuery`, `stmtQueryParams`, `stmtFree`, `isStatement` | `-1` or `false` |

These are VJ-facing wrappers over `_db_*` builtins. Handles are plain `int`
slot ids, not opaque typed connection/result/statement values.

Documented connection strings in `std.db`:

- `sqlite::memory:` — in-memory SQLite
- `sqlite:./path.db` — file SQLite

## Registered drivers versus claimed types

| Driver / type | C enum / parse prefix | Registered implementation | Public VJ support |
|---|---|---|---|
| SQLite | `VJ_DB_SQLITE`, `sqlite:` | Yes — `src/stdlib/db_sqlite.cpp` via `vj_db_sqlite_register` | Yes — only supported public backend |
| PostgreSQL | `VJ_DB_POSTGRES`, `postgres://` / `postgresql://` | No in-tree driver; URL prefix reserved for ecosystem SPI | No — connect fails closed until an out-of-tree driver registers |
| MySQL | `VJ_DB_MYSQL`, `mysql://` | No in-tree driver; URL prefix reserved for ecosystem SPI | No — connect fails closed until an out-of-tree driver registers |

`vj_db_init()` registers only SQLite. Parsing a `postgres://` or `mysql://`
URL selects a type with no in-tree driver and fails closed. That is intentional
L4 / SPI policy (`VJLANG-STDLIB-LAYER-003`), not unfinished language work.
`include/vj/db.hpp` documents SQLite as the in-tree backend and those prefixes as
ecosystem-reserved.

## Existing lower-level capability

C/C++ owners beyond the public VJ module:

| Owner | Path | Capability present |
|---|---|---|
| Core ABI | `include/vj/db.hpp`, `src/stdlib/db.cpp` | connect/close, prepare/bind/execute, results, transactions, savepoints, isolation, pool API |
| SQLite driver | `include/vj/db_sqlite.hpp`, `src/stdlib/db_sqlite.cpp` | bundled SQLite, prepare, transactions, vacuum/backup helpers |
| Pool | `src/stdlib/db_pool.cpp` | create/acquire/release, cached prepare |
| VM owner | `src/vm/vm_stdlib_db.cpp` | int-slot registry; silent URL-keyed pool behind `connect` |
| Native owner | `src/runtime/vj_native_db.cpp` | matching `vj_native_db_*` int-slot surface for LLVM |
| C++ tests | `tests/stdlib/test_db.cpp` | direct C driver/pool coverage |

Public `std.db` does **not** export pool create/acquire/release, prepared
statement handles, savepoints, isolation levels, float/blob/bool getters, or
migration helpers. VM/native `connect` still uses an internal pool as an
implementation detail.

## Current evidence surfaces

- `tests/misc/testDbJsonParams.vj` — `execParams` with native array strings
- `tests/misc/testDbNativeArrayParams.vj` — native array parameter binding
- `tests/misc/testDbExecParamsArrayContract.vj` — execParams contract shape
- `tests/stdlib/test_db.cpp` — C SQLite and pool behavior
- LLVM declares `vj_native_db_*` for the checked and legacy operation surface used by `std.db`
- `tests/misc/testDbConnectResult.vj` — checked connection Result with VM/native parity
- `tests/misc/testDbExecResult.vj` — checked execution Result with VM/native parity
- `tests/misc/testDbQueryResult.vj` — checked query Result with VM/native parity
- `tests/misc/testDbExecParamsResult.vj` — checked parameterized execution Result with VM/native parity
- `tests/misc/testDbQueryParamsResult.vj` — checked parameterized query Result with VM/native parity
- `tests/misc/testDbStringValueOption.vj` — checked string value Option with VM/native parity
- `tests/misc/testDbIntegerValueOption.vj` — checked integer value Option with VM/native parity
- `tests/misc/testDbFloatValueOption.vj` — checked floating-point value Option with VM/native parity
- `tests/misc/testDbBoolValueOption.vj` — checked boolean value Option with VM/native parity
- `tests/misc/testDbBlobValueOption.vj` — checked blob value Option with VM/native parity
- `tests/misc/testDbNextOption.vj` — checked result iteration Option with VM/native parity

## Confirmed gaps

These are gaps for later 014 owners, not implementation claims:

1. **Opaque ownership types:** public API uses interchangeable `int` ids for
   connections and results; statement ownership is hidden.
2. **Public pool contract:** pooling exists under VM/native connect but has no
   explicit VJ acquire/release/lifetime rules (`VJLANG-LT-014.2`).
3. **Parameter and result conversion:** string/int/float/bool/blob getters
   now have checked Option boundaries, but loosely typed `any` parameter arrays
   and result lifetime rules remain undefined for the public surface
   (`VJLANG-LT-014.3`).
4. **Migration and recovery:** no public migrate/up/down entry points; SQLite
   vacuum/backup stay C-only (`VJLANG-LT-014.4`).
5. **Abandoned-resource cleanup:** VM/native cleanup exists, but product
   fixtures and parity gates for leaked connections/results are incomplete
   (`VJLANG-LT-014.5`).
6. **Non-SQLite drivers:** PostgreSQL/MySQL are **ecosystem / L4** behind the
   Driver SPI (`VJLANG-STDLIB-LAYER-003`). They are not language stdlib TODOs;
   reserved URL prefixes fail closed until an out-of-tree driver registers;
   docs must not claim them as shipped until that registration exists.
7. **Structured errors:** failures collapse to `-1` / `false` / `""` rather
   than owned database error values.

## Rejected inventory mistakes

1. Treating `include/vj/db.hpp` multi-driver comments as shipped product support.
2. Counting internal pool/savepoint C APIs as public `std.db` surface.
3. Inventing a second database module before closing ownership and conversion
   contracts for the existing SQLite path.

## Relationship to adjacent owners

- Connections, pools, transactions, statement ownership: `VJLANG-LT-014.2`
- Parameter binding, result lifetime, conversion: `VJLANG-LT-014.3`
- Migration and failure-recovery entry points: `VJLANG-LT-014.4`
- VM/native and abandoned-resource cleanup: `VJLANG-LT-014.5`
- Network foundation completed before this wave: `VJLANG-LT-013`

## Verification

`scripts/checks/language/check_vj_database_driver_inventory.py` verifies that this inventory
matches the current 50-function `std.db` surface, including async/url entry points,
SQLite-only registration,
and recorded evidence owners.
