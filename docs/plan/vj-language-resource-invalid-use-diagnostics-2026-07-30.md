# VJ Resource Invalid-Use and Double-Close Diagnostics

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-019.4`  
**Status:** Contract defined on top of `VJLANG-LT-019.1`,
`VJLANG-LT-019.2`, and `VJLANG-LT-019.3`. Cross-type verification remains
`VJLANG-LT-019.5`.

## Scope

Unify diagnostics for invalid handles, use-after-close, and double close across
shipped handle classes. Domain contracts keep type-specific codes and return
shapes; this document fixes the cross-cutting product rules helpers and docs
must follow. It does not invent a second error system.

## Primary rules

1. **Never reopen.** After release, no public API may substitute another live
   resource for the same handle value.
2. **Fail closed on use-after-close.** Reads/writes/queries on a released
   handle return the domain's documented failure shape (`null`, `-1`,
   `false`/`null` defaults, throw, or structured `invalidHandle`/`closed`) —
   never silent success against a new underlying resource.
3. **Double close / second `*Free` is defined.** Either:
   - **Idempotent full close** at the public boundary (opaque sockets,
     process, task `close`), or
   - **Fail-closed second release** that does not reopen (DB connection
     `close`, result/`*Free` after the slot is gone).
   Both are valid; helpers must document which class applies and must not
   treat a second close as undefined behavior.
4. **Acquire failure is not closable.** Sentinels (`null`, `-1`, documented
   invalid id) must not be passed to `close`/`*Free` as if owned; if they are,
   the operation fails closed as `invalidHandle` / `invalidArgument` without
   side effects on other handles.
5. **Wrong-kind misuse fails closed.** Using a listener as a connection, a
   result id as a connection, or a free'd collection id as a live map must not
   succeed against another slot.
6. **Diagnostics stay in the domain error set.** Preferred stable codes:
   `invalidHandle`, `closed`, `invalidArgument`. Domains may also use null /
   sentinel returns where already shipped; helpers must not invent a parallel
   global `ResourceError` hierarchy in this wave.

## Per-class diagnostic matrix

| Class | Surfaces | Use-after-close | Double close / Free | Notes |
|---|---|---|---|---|
| Opaque object | socket, process, task | `invalidHandle` / `closed` (or null fail-closed) | Idempotent `close` after `closed` | Half-close ≠ full close; still need `close` |
| Integer slot | db conn/result, typed/string collections | Fail-closed getters / ops | Second `close`/`*Free` fail-closed, no reopen | `resultFree` ≠ connection `close` |
| Path-scoped | `std.fs` whole-file ops | N/A (no public handle) | N/A | Invalid path/args use fs error ownership (`011.3`), not handle codes |

## Double-close vs abandoned cleanup

- Explicit second close in user code follows the matrix above.
- Abandoned sweeps / GC finalizers (`019.3`) must treat already-closed handles
  as no-ops so they never surface as product double-close failures to callers
  who already released correctly.
- `defer close` plus an earlier manual `close` in the same scope must remain
  safe under the idempotent or fail-closed rule for that class.

## Helper and documentation obligations

1. Product examples use `defer` immediately after successful acquire (`019.2`).
2. Negative examples must show use-after-close and double-close outcomes, not
   “undefined” or “crash expected”.
3. Predicates (`isListener`, `isProcess`, …) when shipped may classify kind;
   they must not resurrect a closed handle.
4. Task cancel / `closeOnCancel` (if later shipped) still uses the same close
   diagnostics; cancel does not invent a separate invalid-use vocabulary.

## Rejected alternatives

1. Treating double close as undefined behavior or a crash requirement.
2. Silently rebinding a closed id to a newly acquired resource.
3. A single global `resource.close(any)` that erases domain diagnostic shapes.
4. Documenting GC finalizer timing as the way callers detect invalid use.
5. Requiring every domain to throw when some already ship sentinel/`null`
   fail-closed returns.

## Relationship to adjacent owners

- Inventory / ownership / GC: `VJLANG-LT-019.1`–`019.3`
- Verification matrix: `VJLANG-LT-019.5`
- Domain precedents: `012.1`, `013.2`/`013.3`, `014.2`, `018.3`, task API
  `close`, foundation error/resource contract

## Verification

`scripts/checks/language/check_vj_resource_invalid_use_diagnostics_contract.py` verifies the
primary rules, class matrix, and rejected alternatives.
