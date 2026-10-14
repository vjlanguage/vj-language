# VJ Workflow snapshot transfer contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the P3-02 snapshot boundary — 2026-08-31

This contract makes the ownership of the existing Workflow VM/native snapshot
ABI explicit. It does not change the serialized format or make snapshots VM
heap images.

## Transfer rules

| Boundary | Transfer | Release rule |
|---|---|---|
| Runtime/instance snapshot creation | Move-only result | The caller releases the returned snapshot with its matching `*_snapshot_destroy`; a C++ caller may use the matching `Workflow*SnapshotGuard`. |
| Snapshot deserialization and state-store load | Move-only result | The caller owns the new snapshot and releases it exactly once. |
| Snapshot size, serialize, restore, and state-store save | Borrowed view | The callee observes the snapshot only during the call and does not consume or destroy it. |
| Serialize output buffer | Borrowed caller buffer | The caller owns the byte storage and keeps it alive for the call; the runtime and store do not retain it. |
| State-store save | Copy into store | The store copies the serialized payload before the caller releases its snapshot. |

Snapshot guards are move-only. Moving a guard transfers the sole destroy
obligation and leaves the source empty. Copying a guard, destroying a snapshot
after moving it, or using a snapshot after its guard has released it is invalid.

## Positive and negative evidence

The source-backed VM map/compensation snapshot test and the native retry
snapshot/state-store test exercise the positive move, serialize, deserialize,
save, load, and restore paths. Both tests also assert that a too-small output
buffer is rejected before the valid serialization, covering the negative
buffer-boundary path without changing ownership.

The C++ view contains compile-time assertions for move-only snapshot ownership,
borrowed serialization/restore inputs, and state-store payload copying. The
focused checker is
`scripts/checks/runtime/check_vj_runtime_snapshot_transfer_contract.py`.

No snapshot pointer crosses into a worker, VM heap, native callback, or live
external resource. Those remain separate ownership boundaries.
