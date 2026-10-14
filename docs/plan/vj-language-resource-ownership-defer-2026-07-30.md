# VJ Resource Ownership and `defer` Patterns

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-019.2`  
**Status:** Contract defined on top of `VJLANG-LT-019.1`. GC/abandoned cleanup
remains `VJLANG-LT-019.3`. Invalid-use diagnostics remain `019.4`. Verification
matrix remains `019.5`.

## Scope

Lock one defer-first ownership recipe for every shipped handle class in the
resource inventory. Domain contracts (`011`–`014`, task, collections) stay
authoritative for type-specific rules; this document only unifies the product
pattern.

## Primary protocol (all caller-owned handles)

1. **Acquire succeeds → caller owns** the returned opaque object or integer
   slot.
2. **Normal cleanup is explicit** via the domain release API (`close` or
   `*Free`), registered with `defer` immediately after a successful acquire.
3. **`defer` is ordinary control flow** — LIFO unwinding on return and on
   `throw`. It is not a second resource system and does not replace structured
   errors.
4. **GC is not the product cleanup protocol.** Finalizers (where present) are
   leak-safety only (`019.3`).
5. **Task capture retains, does not close** by default (`013.3`, task GC
   ownership). Cancel does not invent close unless an explicit `closeOnCancel`
   API is later opted in.
6. **Fail-closed acquire** (null / invalid int / throw) must not register a
   `defer` that closes a non-owned value.

## Canonical recipes by class

### Opaque object handles (`any`)

Surfaces: `std.socket`, `std.process`, `std.task`.

```vj
let listener = socket.listenTcp("127.0.0.1", 0)
// fail-closed: check null / predicate before defer
defer socket.close(listener)
// use listener …
```

```vj
let child = process.spawn(program, args)
defer process.close(child)
let status = process.waitFor(child, timeoutMs)
```

```vj
let handle = task.spawn(work)
defer task.close(handle)
let result = task.waitFor(handle, timeoutMs)
```

Rules:

- Prefer module-qualified `close` (`socket.close`, `process.close`,
  `task.close`) — names collide across modules if bare-imported.
- Half-close (`socket.shutdownWrite`) is not full ownership release; still
  `close` afterward.
- Process: `waitFor` does not replace `close`; both are part of the lifecycle
  (`012.1`).

### Integer slot handles (`int`)

Surfaces: `std.db` connection/result, `typedMap*` / `typedSet*`, string
collection handles.

```vj
let conn = db.connect(url)
defer db.close(conn)
let result = db.query(conn, sql)   // shape illustrative
defer db.resultFree(result)
```

```vj
let mapId = collections.typedMapNew()
defer collections.typedMapFree(mapId)
```

Rules:

- Connection `close` and `resultFree` are **different** releases; freeing a
  result does not close the connection (`014.2`).
- Collection `*Free` releases the slot; use-after-free is fail-closed (`018.3`).
- Do not `defer` on a failed acquire (`-1` / documented invalid id).

### Path-scoped non-handles (`std.fs`)

Whole-file ops open and close inside the call. **No** `defer close` for
`read`/`write`/`delete` results. Ownership of path strings is ordinary VJ
value ownership only. Future public file/dir handles, when shipped, must adopt
the opaque-object recipe above — helpers must not invent a fake open API now.

## Ordering and nesting

1. Register `defer` immediately after successful acquire, before further work
   that can throw.
2. Nested acquires: defer release of the inner resource before continuing;
   LIFO means inner frees run before outer closes.
3. Transfer of ownership (returning a handle to a caller) means the acquiring
   function must **not** defer-close that handle; document the transfer at the
   API boundary.
4. Shared/borrowed use across tasks: retain via typed capture; owning scope
   still closes once.

## Rejected alternatives

1. Relying on GC finalizers as the normal close path.
2. Auto-close on task cancel by default.
3. A single global `resource.close(any)` that type-switches all domains.
4. Pretending `std.fs` path ops return closable handles today.
5. Closing a DB connection from `resultFree` or freeing a map from `clear`.

## Relationship to adjacent owners

- Inventory: `VJLANG-LT-019.1`
- GC / abandoned: `VJLANG-LT-019.3`
- Diagnostics: `VJLANG-LT-019.4`
- Domain precedents: `011.4`, `012.1`, `013.3`, `014.2`, task handle ownership

## Verification

`scripts/checks/language/check_vj_resource_ownership_defer_contract.py` verifies the primary
protocol, class recipes, and rejected alternatives.
