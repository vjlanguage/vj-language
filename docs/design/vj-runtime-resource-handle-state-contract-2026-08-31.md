# VJ Runtime externally-owned handle state contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted vocabulary for `VJ-RUNTIME-SUPERSET-P3-02` — 2026-08-31

`vj::runtime::ownership::HandleState` is the one cross-layer vocabulary for
the lifecycle of an externally-owned resource. It does not erase
domain-specific error shapes or claim that every owner already exposes every
state to VJ code.

## States

| State | Meaning | Release obligation | Valid operation rule |
|---|---|---|---|
| `Owned` | This scope or record has the unique release obligation. | The owner must release exactly once or transfer ownership explicitly. | Normal use and an owning release are permitted. |
| `Borrowed` | This value observes a resource owned by another scope. | The borrower must not release it. | Use is permitted only while the documented owner remains live. |
| `Moved` | The release obligation transferred to another handle or owner. | The source has no release obligation. | The source is invalid for further use; only the destination may operate. |
| `Closed` | The handle identity is retained for diagnostics, but its backing resource was released. | None; cleanup is idempotent or fail-closed according to the domain contract. | No resource operation may succeed or reopen the handle. |
| `Invalid` | No resource was acquired, or the handle does not belong to this owner domain. | None; never register cleanup for it. | Operations fail closed with the domain's invalid-argument/handle shape. |

## Transition rules

The only ownership transitions are:

1. successful acquisition: `Invalid → Owned`;
2. explicit borrow: `Owned → Borrowed` for the view only, while the owner
   remains `Owned`;
3. explicit transfer: source `Owned → Moved`, destination `Invalid → Owned`;
4. explicit release: `Owned → Closed`; and
5. failed acquire or wrong owner/kind: `Invalid`.

`Borrowed` is a view state, not a release state. `Moved` is terminal for the
source handle. `Closed` is distinct from `Invalid` so a known released handle
can be diagnosed without being mistaken for an acquire failure. No transition
may reopen a closed handle or silently bind it to a newly acquired resource.

## Current owner mapping

The inventory in
[`vj-runtime-resource-handle-inventory-contract-2026-08-31.md`](vj-runtime-resource-handle-inventory-contract-2026-08-31.md)
maps these states onto the current records: `closed`/`reaped` flags for files,
sockets, and processes; slot absence or transfer for database handles;
retain/release for futures; and explicit joined/destroyed state for workers,
watchers, and debug-server resources. P3-02's later cleanup and transfer
children must make those transitions executable at each owner boundary.

## Evidence

`scripts/checks/runtime/check_vj_resource_handle_state_contract.py` verifies
the C++ enum, transition vocabulary, owner mapping, and negative no-reopen/no
global-release rules. Existing filesystem, socket, process, task, database,
collection, and FFI positive/negative VM/native or C++ lanes provide the
current state observations; this child defines their common semantics without
adding a compatibility shim.
