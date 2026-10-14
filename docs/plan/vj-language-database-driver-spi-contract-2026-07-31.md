# VJ Database Driver SPI Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-31  
**Owner task:** `VJLANG-STDLIB-LAYER-003.1`  
**Status:** Contract defined. Public `DbPool` / `DbStatement` shapes shipped
via `VJLANG-STDLIB-LAYER-003.2` (`stdlib/std/db.vj`). Out-of-tree driver
fixture proof remains `VJLANG-STDLIB-LAYER-003.3`. Deferred-matrix wording sync remains
`VJLANG-STDLIB-LAYER-003.4`.

## Product problem

Products need one language-owned database boundary that:

- keeps SQLite as the only in-tree L3 reference backend;
- lets out-of-tree drivers satisfy the same connect/query/result/close rules
  without forking `std.db`;
- does **not** treat PostgreSQL/MySQL (or any other engine) as language TODOs;
- preserves existing ownership, binding, and abandoned-cleanup contracts from
  `VJLANG-LT-014.*`.

## Layer ownership

| Layer | Owner | Does | Does not |
|---|---|---|---|
| L2 Driver SPI | language (`include/vj/db.hpp` `VjDbDriver`, this contract) | register, connect, prepare/bind, exec/query, iterate, close, errors, resource/GC rules | ship every backend |
| L3 reference | language SQLite (`db_sqlite`) | prove the SPI and public `std.db` product path | claim exclusivity forever |
| L4 ecosystem | packages / host / FFI | PG, MySQL, Redis, … behind the SPI | land inside `src/stdlib` as language debt |

**Policy one-liner:** language owns SPI + shapes; SQLite is the in-tree
reference; other drivers are ecosystem work.

## C SPI surface (authoritative vtable)

The C driver SPI is `VjDbDriver` in `include/vj/db.hpp`, registered through
`vj_db_register_driver` and selected by `vj_db_get_driver` / URL parse.

### Required registration fields

| Field | Requirement |
|---|---|
| `name` | Non-null stable driver name (e.g. `"sqlite"`) |
| `type` | Distinct `VjDbType` for URL selection |
| `connect` | Create a connection from parsed `VjDbConnectionInfo` |
| `close` | Release connection resources; idempotent after release |
| `error` / `error_code` | Last connection-scoped failure text/code; empty/`0` when clear |
| `prepare` / `stmt_free` | Prepared statement lifecycle |
| `bind_null` / `bind_int` / `bind_double` / `bind_string` / `bind_blob` | Positional bind (`?` indices, 1-based as today) |
| `clear_bindings` / `reset` | Statement reuse helpers |
| `execute` | Non-query exec; returns affected rows or negative on failure |
| `query` | Start a result cursor from a prepared statement |
| `result_free` / `next` | Result ownership and iteration |
| `column_count` / `column_name` / `column_type` / `is_null` | Result metadata |
| `get_int` / `get_double` / `get_string` / `get_blob` | Typed getters |
| `begin` / `commit` / `rollback` | Connection-scoped transactions |
| `last_insert_id` | Backend insert id after successful insert |
| `version` | Backend version string for diagnostics |

### Optional / deferred vtable entries

`ping`, `get_tables`, `get_columns`, `escape_string`, and `quote_identifier`
may be null until a later owner promotes them to the public `std.db` surface.
A driver that leaves them null must fail closed if the core ABI invokes them.

## URL scheme and type selection

1. Connection strings are parsed by the core ABI (`vj_db_parse_connection_string`).
2. Known prefixes today: `sqlite:`, `postgres://` / `postgresql://`, `mysql://`.
3. Selecting a type with **no registered driver** must fail closed (null /
   failed connect). It must not invent a fallback SQLite connection.
4. An out-of-tree driver registers under its `VjDbType` (or an extended type
   owned by that package) before product `connect` calls.
5. SQLite remains the only type registered by `vj_db_init()` in-tree.

## Connect / close

1. `connect(info)` returns an owned `VjDbConnection*` or null on failure.
2. Failure must leave at most one connection-scoped error visible through
   `error` / `error_code` on a transient failure object, or through the core
   connect failure path used by `std.db` today (`-1` / `db.error()`).
3. `close(conn)` releases driver resources exactly once for a live connection.
4. Closing must not implicitly `commit` an open transaction; roll back then
   release (see ownership contract `VJLANG-LT-014.2`).
5. Public VJ `std.db.connect` / `close` remain the product protocol; the SPI
   is the backend under those calls.

## Bind / exec / query

1. Bind indices are positional and match the public `execParams` /
   `queryParams` array order (`VJLANG-LT-014.3`).
2. Admitted bind kinds through the SPI: null, int, float/double, string, blob.
   Bool may map to int `0`/`1` at the public edge until a later conversion
   owner expands getters/setters.
3. `execute` runs non-SELECT statements and returns affected-row counts; query
   paths use `query` + `next`.
4. Drivers must not shell out to `psql` / `mysql` CLIs as the execution path.
5. SQL dialect remains backend-defined. The language does not invent a second
   SQL grammar for SPI satisfaction.

## Result iteration

1. A successful `query` transfers statement ownership into the result until
   `result_free` (`VJLANG-LT-014.2`).
2. `next` advances one row; false means end or error (inspect `error` /
   `error_code` to distinguish when the driver sets them).
3. Getters are valid only for the current row between successful `next` calls.
4. `result_free` releases the result and its statement exactly once.
5. Blob/string getters that allocate must document caller free rules; SQLite
   reference behavior is owned by the existing conversion contract.

## Error codes

1. Drivers publish a connection-scoped last error string and integer code.
2. Public `std.db` may continue collapsing failures to `-1` / `false` / `""`
   until a structured-error owner lands; the SPI must still retain the real
   backend error for diagnostics (`db.error()` today).
3. Permission, missing-database, syntax, constraint, and unavailable-driver
   failures must not be rewritten into successful empty results.
4. Unavailable OS/network backends fail closed; no silent fallback to SQLite.

## Resource and GC rules

1. Connections, statements, and results are external resources. GC timing is
   not the product cleanup protocol (`VJLANG-LT-014.2`, `014.5`).
2. Normal cleanup: `close` / `resultFree` (and future statement close) with
   `defer` at the VJ edge.
3. Abandoned VM/native handles are swept at process/VM teardown
   (`db_resources_close_at_vm_boundary`, `vj_native_db_cleanup`).
4. Internal URL-keyed pooling behind `connect` remains an implementation
   detail; explicit public `DbPool` is `VJLANG-STDLIB-LAYER-003.2`.
5. Drivers must not install process-global finalizers that commit work or
   mutate other connections.

## Out-of-tree driver obligations

An ecosystem driver that claims SPI compliance must:

1. Provide a filled `VjDbDriver` vtable with all required entries.
2. Register exactly once before use via `vj_db_register_driver`.
3. Honor connect/bind/query/result/close/error/resource rules above.
4. Keep PostgreSQL/MySQL/other engines out of the VJ language repository
   unless a separate product owner explicitly vendors them as L4 packages.
5. Not require changes to `stdlib/std/db.vj` for basic connect/query/close
   parity once URL selection reaches the registered type.

Proof that a fictional/out-of-tree driver can satisfy the SPI without forking
`std.db` is owned by `VJLANG-STDLIB-LAYER-003.3`.

## Rejected alternatives

1. Implementing PostgreSQL/MySQL inside `src/stdlib` as language foundation work.
2. A second parallel VJ SQL dialect or ORM as the SPI.
3. Silent fallback from an unregistered URL scheme to SQLite.
4. Treating internal pooling as a public `DbPool` without an explicit API.
5. Using seeded `std.math` PRNG or wall-clock alone for connection secrets.
6. Claiming multi-backend support in docs while only SQLite is registered.

## Relationship to adjacent owners

| Owner | Relationship |
|---|---|
| `VJLANG-LT-014.1` inventory | Current 18-function surface + SQLite-only registration |
| `VJLANG-LT-014.2` ownership | Connection/result/statement/pool lifetime rules the SPI must honor |
| `VJLANG-LT-014.3` binding/conversion | Positional `?` and admitted value conversions |
| `VJLANG-LT-014.4` migration | Separate from SPI; not required for driver registration |
| `VJLANG-LT-014.5` abandoned cleanup | VM/native sweep obligations remain |
| `VJLANG-STDLIB-LAYER-003.2` | Public `DbPool` / `DbStatement` shapes |
| `VJLANG-STDLIB-LAYER-003.3` | Fictional/out-of-tree SPI fixture |
| `VJLANG-STDLIB-LAYER-003.4` | Deferred-matrix ecosystem wording |

## Evidence anchors

- SPI vtable: `include/vj/db.hpp` (`VjDbDriver`, `vj_db_register_driver`)
- connection-header dispatch: `VjDbConnection.driver` / `VjDbStatement.conn` /
  `VjDbResult.stmt` headers enable polymorphic driver lookup from any
  connection/statement/result without hardcoding `VJ_DB_SQLITE`.
- Reference driver: `src/stdlib/db_sqlite.cpp`, `vj_db_sqlite_register`
- Core dispatch: `src/stdlib/db.cpp` (`vj_db_init` registers SQLite only;
  all per-object dispatch reads `conn->driver` instead of global lookup)
- Fictional out-of-tree SPI fixture: `tests/stdlib/test_db_spi_fixture.cpp`
  (10 tests proving a non-SQLite driver can register, connect, prepare/exec/
  query, and coexist with SQLite without modifying `stdlib/std/db.vj`)
- SPI fixture checker: `scripts/checks/language/check_vj_database_spi_fixture.sh`
- Public edge: `stdlib/std/db.vj`
- Inventory / ownership / binding contracts under `docs/plan/vj-language-database-*-2026-07-30.md`
- Checker: `scripts/checks/language/check_vj_database_driver_spi_contract.py`
