# VJ Database Parameter Binding, Result Lifetime, and Conversion Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-014.3`  
**Status:** Contract defined on top of `VJLANG-LT-014.1` and
`VJLANG-LT-014.2`. Migration entry points and abandoned-resource VM/native
fixtures remain `VJLANG-LT-014.4`–`VJLANG-LT-014.5`.

## Scope

This contract fixes how `std.db` binds positional parameters, how result sets
live across `next`/getters/`resultFree`, and how SQL values convert to and from
VJ values on the SQLite path. It does not add drivers, migrations, or opaque
handle wrappers.

## Parameter binding shape

Public binding APIs:

- `execParams(conn, sql, params)`
- `queryParams(conn, sql, params)`

`params` must be a VJ array value (`any` array / native array). Non-array
`params` fail closed and leave no successful exec/query result.

Placeholders are positional `?` markers. Binding indices are 1-based and follow
array order: `params[0]` binds to the first `?`, `params[1]` to the second, and
so on. Named `$1` / `:name` public binding is out of scope for this wave.

### Admitted element conversions (bind)

| VJ value | Bound SQL value |
|---|---|
| `null` | SQL NULL |
| `string` | TEXT (empty string binds as empty TEXT, not NULL) |
| `int` | INTEGER |
| `float` / `double` | REAL |
| `bool` | SQL boolean/integer boolean encoding owned by the driver |
| other (object, function, unmatched handle, …) | SQL NULL (fail-closed bind, not a thrown conversion) |

Rules:

1. Parameter arrays are copied into bindings for the duration of the call; the
   caller retains ownership of the array value.
2. String bindings must preserve exact bytes/characters already owned by the
   VJ string (including quotes and HTML). They must not invent JSON/SQL
   escaping layers in the binder.
3. Length mismatch between `?` count and array length is a driver/exec failure
   and must not invent missing parameters as NULL unless the driver reports
   that failure through the normal exec/query error path.
4. VM and native binders must admit the same element type set above. Legacy
   native DynArray handles may be accepted only when they are already typed as
   arrays by the native value ABI; they are not a second public param shape.

## Result-set lifetime

1. A successful `query` / `queryParams` creates a live result positioned before
   the first row.
2. `next(result)` advances one row and returns `true` while a row is available.
   After the last row, further `next` returns `false` and the result remains
   owned until `resultFree`.
3. Getters (`getStr`, `getInt`, `colCount`, `colName`) are valid only on a live
   result that currently has a row (after a successful `next`) or for metadata
   that the implementation defines as available before the first row.
   `colCount` / `colName` remain readable on a live result even before/after
   rows when the driver exposes them; row value getters require a current row.
4. After `resultFree`, all result operations fail closed.
5. Closing the parent connection does not free the result. Outstanding results
   become unreadable and must still be freed by the caller or by abandoned
   cleanup (`VJLANG-LT-014.5`).
6. A result owns its active statement until `resultFree`, matching
   `VJLANG-LT-014.2`.

## Result conversion (get)

Public getters today:

| API | Conversion |
|---|---|
| `getStr(result, col)` | column coerced to VJ `string`; SQL NULL becomes empty string today |
| `getInt(result, col)` | column coerced to VJ `int`; SQL NULL / non-integer coerce per driver int getter (typically `0`) |
| `colName(result, idx)` | VJ `string` name; invalid index fails closed to empty string |
| `colCount(result)` | VJ `int` count; invalid result fails closed to `0` |

Columns are 0-based.

Rules:

1. Getters never return borrowed driver pointers as VJ values. Strings returned
   to VJ are owned VJ strings.
2. Silent NULL→empty-string / NULL→`0` coercion is recorded as the current
   public collapse shape, not as a structured null API. A future `isNull` /
   typed getter wave may replace that collapse but must not break ownership.
3. Public `getFloat`, `getBool`, `getBlob`, and `isNull` are not part of the
   current `std.db` surface even though the C ABI has them. Adding them is a
   later explicit owner task, not implied by this contract.
4. Column-name getters (`get_*_by_name`) remain C-only until promoted.

## Failure and diagnostics

1. Bind/exec/query failures return the existing collapse sentinels (`-1` /
   `false` / `""`) and leave connection error text available via `error(conn)`
   when a connection exists.
2. Binding must not throw for unsupported element types; unsupported elements
   bind as NULL under the table above, while non-array `params` fail the call.
3. Structured database errors remain deferred with the broader error-resource
   work; this contract does not invent a second error system.

## Evidence anchors

- VM binder: `src/vm/vm_stdlib_db.cpp` (`bind_array_params`)
- Native binder: `src/runtime/vj_native_db.cpp` (`native_db_bind_array_params`)
- Fixtures: `tests/misc/testDbJsonParams.vj`,
  `tests/misc/testDbNativeArrayParams.vj`,
  `tests/misc/testDbExecParamsArrayContract.vj`

## Rejected alternatives

1. JSON-encoding the whole params array as one SQL text blob.
2. Shell/`sqlite3` CLI interpolation as the binder.
3. Treating result `int` ids as connection ids for getters.
4. Requiring GC finalizers instead of `resultFree` for normal lifetime.
5. Claiming blob/float/bool public getters without exporting them from `std.db`.

## Relationship to adjacent owners

- Driver inventory: `VJLANG-LT-014.1`
- Connection/pool/statement ownership: `VJLANG-LT-014.2`
- Migration and recovery: `VJLANG-LT-014.4`
- Abandoned-resource verification: `VJLANG-LT-014.5`

## Verification

`scripts/checks/language/check_vj_database_binding_conversion_contract.py` verifies that
positional array binding, result lifetime, and conversion collapse rules are
recorded.
