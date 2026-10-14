# VJ Resource GC Interaction and Abandoned-Handle Cleanup

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-019.3`  
**Status:** Contract defined on top of `VJLANG-LT-019.1` and
`VJLANG-LT-019.2`. Invalid-use diagnostics remain `019.4`. Cross-type
verification remains `019.5`.

## Scope

Unify how GC, finalizers, runtime/VM teardown, and abandoned-handle sweeps
interact with every shipped handle class from the resource inventory. Domain
contracts (`011`–`014`, task, collections) stay authoritative for type-specific
rules; this document only states the cross-cutting safety model.

## Primary rule

**Explicit `defer` close/`*Free` is the product cleanup protocol.** GC timing,
finalizers, and abandoned sweeps are leak-safety and process teardown only.
They must never be documented or taught as the normal path, and they must not
change observable success semantics of correct caller-owned code.

## Layers (ordered)

| Layer | When it runs | Role |
|---|---|---|
| 1. Caller `defer` / explicit release | Scope exit, throw unwind | Product ownership |
| 2. Object finalizer (opaque GC objects) | Unreachable object sweep with `GC_FLAG_FINALIZER` | Best-effort OS/resource release for leaked handles |
| 3. Integer-slot abandoned sweep | VM/native destroy or domain registry teardown | Release leaked int slots once |
| 4. Runtime/process shutdown | After task admission stops | Exactly-once close of remaining owner-registry entries |

Layer 2 does not apply to bare `int` slots. Layer 3 does not invent GC
finalizers for integers. Layer 4 must not double-close handles already released
by layers 1–3.

## Per-class GC / abandoned model

### Opaque object handles (`any`)

Surfaces: `std.socket`, `std.process`, `std.task`.

1. Live handles are ordinary GC objects. Reachability keeps them alive; GC does
   not mean “still open” in the product sense.
2. A registered finalizer **may** stop/reap/close a still-open leaked handle as
   safety fallback (`012.1` process; `013.3` sockets). Finalization is not
   product cleanup (`019.2`).
3. Explicit `close` must leave the object in a closed/invalid state so a later
   finalizer is a no-op (idempotent full close).
4. Task capture retains owner registration; it does **not** close on task
   completion, rejection, or default cancel (`013.3`, task GC ownership).
5. Runtime/VM teardown closes abandoned foundation handles **exactly once**
   through owner registries, then invalidates them. Independent connections are
   not closed merely because their listener is closed during shutdown (`013.3`).
6. Process teardown reaps admitted children exactly once after task shutdown
   has stopped new work (`012.1`).
7. Task/`VjFuture` owner finalizers release result roots and owner context;
   they do not invent close of captured sockets, processes, or file wrappers
   (`005.3` / task GC ownership).

### Integer slot handles (`int`)

Surfaces: `std.db` connection/result, typed and string collection handles.

**Typed Map/Set supersession (2026-09-25):** The typed Map/Set rows below are
historical handle-contract requirements, not verified behavior. The current VM
destroy path does not sweep `vj_typed_maps` / `vj_typed_sets`, and their global
root visitor has no VM owner filter. The target design replaces those VJ-facing
integer collection handles with first-class VM-managed Map/Set values; do not
implement the old VM-destroy sweep as the final fix. See the [runtime
value-boundary redesign](../design/vj-runtime-value-boundary-redesign-2026-09-25.md#typed-collection-stale-value-path).
This supersession does not apply to database handles or legacy string
collection handles, whose ownership must be audited separately.

1. Integer ids are not GC objects. There is **no** product GC finalizer path
   for DB or collection slots.
2. Normal release remains `close` / `resultFree` / `*Free` with `defer`.
3. Abandoned cleanup runs at VM destroy / native registry teardown:
   - DB: roll back open work as required, then release connection and result
     slots once (`014.5`, `vj_native_db_cleanup` / VM destroy path).
   - Collections: free remaining live slots; use-after-free stays fail-closed
     (`018.3`).
4. Closing a connection does not invent `resultFree`; outstanding results stay
   owned until freed or abandoned sweep (`014.2`).
5. Pool return on `close` must not confuse abandoned teardown: teardown destroys
   pools and invalidates outstanding borrows exactly once.

### Path-scoped non-handles (`std.fs`)

Whole-file ops open and close inside the call. There is no abandoned public
file handle to sweep. Internal C/`FILE*` failures must not escape as live VJ
handles. Future public file/dir handles adopt the opaque-object model above
when shipped — do not invent GC cleanup for a non-existent public API.

## Exactly-once and ordering constraints

1. Every abandoned path must release a given handle **at most once**.
2. Explicit close before teardown must leave registries in a state where
   abandoned sweeps skip or no-op.
3. Shutdown order: stop new task admission → drain/cancel per task contract →
   abandon-sweep domain registries (network, process, db, collections) →
   remaining GC finalizers for unreachable objects.
4. Cross-thread release of task results continues to use owner-thread deferred
   queues; abandoned VM destroy must not touch destroyed VM roots after detach
   (`005.3`).

## Interaction with task capture

| Captured value | Retain | Abandoned if never closed |
|---|---|---|
| Socket / process / task opaque | Typed capture retain | Finalizer and/or shutdown registry sweep |
| DB / collection `int` | Not reinterpreted as task-owned OS resource unless a typed wrapper later exists | Integer abandoned sweep at destroy |
| File wrapper (VM) | Wrapper root owns underlying file metadata | Explicit close / VM destroy; capture does not invent close |

Default cancel never substitutes for abandoned cleanup. Opt-in `closeOnCancel`
(when later shipped) remains an explicit close path, not a GC substitute.

## Rejected alternatives

1. Teaching GC finalizers as the normal `close` / `*Free` path.
2. Auto-close of all captured resources when a task finishes or is cancelled.
3. Relying on GC mark timing to decide when DB integer slots are freed.
4. Closing peer connections solely because a listener object became unreachable.
5. Skipping `resultFree` because “VM destroy will clean it up” in product docs.
6. A single global abandoned sweeper that type-switches every domain without
   owner registries.

## Relationship to adjacent owners

- Inventory: `VJLANG-LT-019.1`
- Defer ownership: `VJLANG-LT-019.2`
- Diagnostics: `VJLANG-LT-019.4`
- Domain precedents: `011.4`, `012.1`, `013.3`, `014.2`/`014.5`, `005.3`,
  task handle ownership, `018.3`

## Verification

`scripts/checks/language/check_vj_resource_gc_abandoned_cleanup_contract.py` verifies the
layered model, per-class rules, and rejected alternatives.
