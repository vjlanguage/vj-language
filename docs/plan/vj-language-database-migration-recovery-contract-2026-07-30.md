# VJ Database Migration and Failure-Recovery Entry Points Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-014.4`  
**Status:** Contract defined on top of `VJLANG-LT-014.1`–
`VJLANG-LT-014.3`. Abandoned-resource VM/native verification remains
`VJLANG-LT-014.5`.

## Scope

This contract fixes the first public migration and failure-recovery entry
points for the SQLite-backed `std.db` boundary. It does not implement a second
ORM, ship PostgreSQL/MySQL drivers, or replace ownership/binding rules from
earlier 014 owners.

## Current baseline

Public `std.db` today has no migrate/up/down/vacuum/backup exports.
C/SQLite-only helpers already exist:

- `vj_db_sqlite_vacuum(conn)`
- `vj_db_sqlite_backup(conn, dest_path)`

Schema changes today are ordinary `exec` / `execParams` SQL under caller
transactions. That remains valid, but products need named recovery entry
points so vacuum/backup/migrate are not reinvented ad hoc.

## Public entry points (normative names)

The first public recovery surface, when exported from `std.db` or a tightly
owned companion module, uses these meanings:

| Entry point | Meaning |
|---|---|
| `migrate(conn, migrations)` | Apply an ordered migration list to bring the schema to the latest recorded version |
| `migrateTo(conn, migrations, version)` | Apply or roll forward/back only as needed to reach an explicit version |
| `schemaVersion(conn)` | Read the current applied schema version owned by the migration table |
| `vacuum(conn)` | SQLite vacuum / compact recovery helper |
| `backup(conn, destPath)` | Consistent file backup of the open SQLite database to `destPath` |

Until those exports land in `std.db`, the contract still owns their semantics
so later implementation cannot redefine them as shell/`sqlite3` CLI wrappers.

## Migration model

1. A migration is an ordered record with:
   - `version`: positive monotonic integer;
   - `upSql`: SQL applied when moving forward;
   - `downSql`: optional SQL applied when moving backward; absence means
     downgrade to that version fails closed.
2. Applied versions are recorded in a dedicated schema table owned by the
   migration entry points (name fixed by the implementation owner, default
   intent: `vj_schema_migrations`).
3. `migrate` / `migrateTo` run inside transactions when the driver supports
   transactional DDL for the statements used. A failed migration rolls back
   that attempt and leaves `schemaVersion` unchanged.
4. Migrations are applied in ascending version order for upgrades and
   descending order for supported downgrades.
5. Re-applying an already-recorded version is a no-op success, not a second
   execution of `upSql`.
6. Gaps, duplicate versions, or unknown target versions fail closed.
7. Ordinary product SQL through `exec` / `query` remains available; migration
   entry points do not become the only way to change schema.

## Failure-recovery model

| Situation | Required recovery entry / rule |
|---|---|
| Failed statement in a caller transaction | `rollback(conn)`; no implicit commit |
| Failed migration attempt | abort that attempt; do not record the version; connection remains usable or returns a clear error via `error(conn)` |
| Corrupt / needs-compact SQLite file | `vacuum(conn)` as the named compact entry; failure leaves the DB unmodified if the driver reports failure |
| Need a consistent on-disk copy | `backup(conn, destPath)`; destination path must be a filesystem path string, not a shell command |
| Connection lost / invalid handle | fail closed; caller reconnects with `connect`; recovery APIs never invent a silent reconnect |
| Open transaction at `close` | roll back then release, matching `VJLANG-LT-014.2` |

Rules:

1. Recovery entry points never shell out to `sqlite3`, `cp`, or `rsync`.
2. `backup` overwrites only the destination file path supplied by the caller
   and must not interpret the path as a shell pipeline.
3. `vacuum` and `backup` require a live caller-owned connection and do not
   create a second hidden connection pool identity.
4. Failure recovery does not auto-run migrations.
5. Structured database errors remain deferred; until then failures use the
   existing collapse sentinels plus `error(conn)` text.

## Explicit non-goals for this wave

1. Multi-tenant online schema rewrite engines.
2. Automatic migrate-on-connect.
3. Binary blob streaming backup APIs beyond file-path SQLite backup.
4. PostgreSQL/MySQL migration dialects before those drivers exist.
5. Treating Workflow package migration policy (`VJLANG-LT-043`) as the
   database schema migrator.

## Rejected alternatives

1. Documenting only C `vacuum`/`backup` without public VJ entry-point names.
2. `exec(conn, "shell:...")` or process-spawn migration runners as the default.
3. Storing migration state only in process memory.
4. Implicit commit of a partial migration version on failure.
5. Using Express/HTTP routes as the language database recovery identity.

## Relationship to adjacent owners

- Driver inventory: `VJLANG-LT-014.1`
- Ownership: `VJLANG-LT-014.2`
- Binding/conversion: `VJLANG-LT-014.3`
- Abandoned-resource VM/native verification: `VJLANG-LT-014.5`
- Language compatibility/migration policy (separate): `VJLANG-LT-043`

## Verification

`scripts/checks/language/check_vj_database_migration_recovery_contract.py` verifies that
migrate/version/vacuum/backup entry points and fail-closed recovery rules are
recorded.
