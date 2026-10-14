# VJ Resource-Handle Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-019.1`  
**Status:** Inventory complete. Explicit ownership/`defer` patterns remain
`VJLANG-LT-019.2`. GC/abandoned cleanup remains `019.3`. Invalid-use
diagnostics remain `019.4`. Cross-type verification remains `019.5`.

## Scope

Enumerate live public VJ resource handles across files, sockets, database,
process, tasks, and related integer-handle surfaces. This inventory does not
change APIs. Per-domain ownership contracts from `VJLANG-LT-011`–`014` and
task ownership remain authoritative for their domains; this document is the
cross-cutting index for helper-API work.

## Inventory table

| Domain | Public type / representation | Acquire | Release | State / notes | Owning contract |
|---|---|---|---|---|---|
| Filesystem paths | Path-scoped non-handle | `std.fs.read/write/…` open+close inside the call | N/A (internal) | Whole-file operations remain available | `011.4` cleanup/platform |
| Filesystem checked | Same (path ops with throw) | `*Checked` variants | N/A | Errors via throw/catch | `011.3` error ownership |
| File handle | Opaque `any` (`VJ_OBJ_FILE`) | `std.fs.open` | `std.fs.close` | Binary mode; chunk read/write, seek/tell/eof; idempotent close | `011.4` / `VJLANG-STDLIB-LAYER-002.3` |
| Directory handle | Opaque `any` (`VJ_OBJ_DIR`) | `std.fs.openDir` | `std.fs.close` | Incremental `readDirNext`; dot entries omitted; idempotent close | `011.4` / `VJLANG-STDLIB-LAYER-002.3` |
| TCP listener | Opaque `any` (`VJ_OBJ_SOCKET`) | `socket.listenTcp` | `socket.close` | `isListener` | `013.x` network/resource |
| TCP connection | Opaque `any` | `connectTcp` / `acceptTcp` | `close` / `shutdownWrite` then `close` | Fail-closed null on error | `013.x` |
| UDP socket | Opaque `any` | `bindUdp` | `close` | `isUdpSocket` | `013.x` |
| DB connection | `int` handle | `db.connect(url)` / `db.poolAcquire(pool)` | `db.close(conn)` / `db.poolRelease(pool, conn)` | Pooling via explicit `DbPool` or internal URL-keyed | `014.2` / `003.2` |
| DB pool | `int` handle | `db.poolCreate(url, min, max)` | `db.poolDestroy(pool)` — fails closed if acquired > 0 | Separate handle space from connections | `003.2` |
| DB result | `int` handle | `query` / `stmtQuery` / `stmtQueryParams` | `db.resultFree` | Distinct from connection close; frees transferred stmt | `014.2` / `003.2` |
| DB statement | `int` handle | `db.prepare(conn, sql)` | `db.stmtFree(stmt)` — false if transferred to live result | Separate handle space; ownership transfers on query | `003.2` |
| Process | Opaque `any` (`Process`) | `process.spawn` / `run` | `waitFor` + `close`; `terminate`/`kill` | Argv-only; no shell string | `012.1` |
| Task | Opaque `any` (`task`) | `task.spawn` | `task.close` (future release) | Cancel ≠ auto-close | task handle / `013.3` task+resource |
| Typed Map/Set | `int` handle | `typedMapNew` / `typedSetNew` | `typedMapFree` / `typedSetFree` | Not OS resources; explicit free | `018.x` |
| String map/set/vec | `int` handle | `mapNew` / `setNew` / `vecNew` | `*Free` | Compatibility only | `018.1` |
| Logging sinks | C / future `std.log` | create/open | flush/free/shutdown | `std.log` not shipped | `016.2` |
| Native C handles | `VjFile*`, raw fd/`HANDLE`, `sqlite3*` | C API | matching C close | Must not appear as bare VJ ints pretending to be typed resources | domain contracts + `005.5.3` |

## Representation classes

1. **Opaque object handles (`any`):** files, directories, sockets, process,
   task — identity is the
   object; close is explicit; predicates (`isProcess`, `isListener`, …) exist
   where shipped.
2. **Integer slot handles (`int`):** database connection/result, typed and
   string collections — caller owns the slot; use-after-free fail-closed.
3. **Path-scoped non-handles:** whole-file and checked `std.fs` operations
   remain available when no long-lived handle is needed.
4. **C-only / non-public:** raw OS descriptors and C library pointers — not a
   second VJ product surface.

## Close / free naming (honest)

| Pattern | Surfaces |
|---|---|
| `close` | `std.fs`, `std.socket`, `std.process`, `std.task`, `std.db` (connection) |
| `*Free` | `std.db.resultFree`, `typedMapFree` / `typedSetFree`, string-collection frees |
| Implicit in-call close | `std.fs` whole-file ops |
| Explicit file/directory close | `std.fs.close` is idempotent; GC finalization closes leaked VM handles |

## Cross-cutting gaps deferred

1. **019.2** — one defer-first ownership recipe spanning all classes above
   (including when `close` vs `Free` is required).
2. **019.3** — GC finalizer vs explicit close for opaque objects; abandoned
   integer slots; interaction with `std.task` capture.
3. **019.4** — double-close, use-after-close, and invalid-handle diagnostics
   that are uniform enough for helpers.
4. **019.5** — one verification matrix covering every shipped handle class.
5. Public `std.fs` file/directory handles shipped under
   `VJLANG-STDLIB-LAYER-002.3`; the first-class binary payload gap remains
   separately owned by `002.4`.

## Explicit non-goals

- Unifying all handles into one `Resource` type in this inventory.
- Treating typed-collection ints as OS resources.
- Exposing raw pid/`HANDLE`/`sqlite3*` as VJ values.
- Claiming `std.log` sink handles as shipped.

## Verification

`scripts/checks/language/check_vj_resource_handle_inventory.py` verifies the inventory against
public stdlib exports and prior ownership-contract anchors.
