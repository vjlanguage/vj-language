# VJ durable workflow state and snapshot boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the current Workflow VM/native runtime surfaces —
2026-08-31

This document closes the durable workflow state and snapshot definition in
`VJ-RUNTIME-SUPERSET-P0-03`. It freezes what is persisted and how recovery is
claimed. It does not turn a workflow snapshot into a general VM heap image or
claim distributed exactly-once execution.

## Durable ownership map

| State | Durable owner | Contents | Recovery boundary |
|---|---|---|---|
| Instance row | SQLite state store | Instance id, runtime status, and monotonic generation | Status changes are accepted only at the expected generation. |
| Root checkpoint | State store | Generation, suspension id, operation id, and runtime status | Restores a source operation boundary, not a C++ call stack. |
| Runtime/nested snapshot | State store plus the Workflow runtime serializer | Versioned block/operation position, execution context, pending suspension, and owned serializable child-frame/result state | Deserialize validates the snapshot ABI and the owning Workflow IR/artifact before resume. |
| Timer, event, task result, retry, and idempotency record | State store as external input/event records | Stable instance/operation/suspension identity, due time or sequence, bounded claim token, and result payload/status | Claim and completion are separate durable transitions; duplicate or stale claims are rejected or retried. |
| Audit record | State store | Ordered generation and transition evidence | Audit is evidence of the durable transition, not the workflow state itself. |

The host owns the state-store path and its parent directory. The runtime owns
serialization/deserialization of snapshot payloads; the host owns SQLite
availability, artifact deployment, external resources, and delivery of timers,
events, and task results.

## What may cross a snapshot boundary

1. A snapshot contains versioned, relocatable Workflow data: block and
   operation identity, loop/child-frame indices, pending suspension identity,
   retry/compensation state, and copied result values defined by the snapshot
   ABI.
2. It contains no raw process pointer, `VjVM*`, GC address, stack address,
   native closure, mutex, thread, actor, open socket/file/database/process
   handle, or live event-loop registration. Those are host/runtime resources
   and must be recreated or rebound after restore.
3. An instance is bound to the exact artifact identity and entry name that
   created it. Source hash, IR hash, artifact/profile/IR ABI, bytecode version,
   and entry mismatch fail closed; recovery cannot silently substitute a
   different Workflow program.
4. Root and nested snapshot serializers own their returned buffers/records.
   C++ callers release them through the matching destroy function after store
   persistence or restore. The store copies serialized payloads into SQLite.

## Generation, claim, and commit protocol

Every persisted progression carries a monotonic generation. A save records
the snapshot/checkpoint and its audit transition. A timer, event, task result,
or root snapshot is claimed under a SQLite write transaction with a non-zero,
bounded lease. A live claim prevents another dispatcher from interpreting the
same input; an expired claim may be reclaimed.

The dispatcher must complete the claim only after the resumed runtime reaches a
terminal state or the next suspended state is durable. Successful completion
removes the consumed snapshot/input claim and advances the instance generation.
If resume or re-persistence fails, the claim remains recoverable by lease
expiry (or is explicitly rescheduled with the next generation); the runtime
does not acknowledge an input before its resulting state is durable.

Idempotency records are a separate guard for external side effects. A durable
snapshot or retry record alone is not proof that an external publish happened
once. Hosts must claim an idempotency key and persist the result before replay
can treat a duplicate as completed.

## Recovery and failure semantics

- Missing, corrupt, ABI-incompatible, artifact-mismatched, or identity-mismatched
  state fails closed before invoking the resumed operation.
- A stale claim is not an additional execution; it is eligible for bounded
  lease recovery. A duplicate claim while the lease is live is rejected as a
  retryable condition.
- Timer/event delivery must match instance, operation, and suspension identity.
  Delivery at the wrong time or to the wrong source boundary is not accepted.
- Runtime cancellation consumes the claimed root state and timer state in one
  durable transition, recording `CANCELLED` at the next generation.
- Snapshot completion/removal is not deletion of the audit trail. The audit
  sequence remains the evidence for save, claim, restore, reschedule, and
  completion transitions.

The recovery unit is a Workflow operation boundary, not an arbitrary point in
the middle of a host callback. A host callback that has performed an external
side effect must use the idempotency boundary or an explicit compensation
record before the workflow can be safely replayed.

## Evidence and non-goals

The focused gate is
`scripts/checks/runtime/check_vj_durable_workflow_state_contract.py`. It runs
the SQLite store, runtime snapshot, idempotency crash/result, durable cancel,
and timer-identity tests; the source-backed VM compensation snapshot test; and
the native compensation snapshot host. Those tests include positive save/load
and restore paths plus negative artifact mismatch, duplicate/live claim,
expired-claim, corrupt/invalid identity, cancellation, and duplicate-input
assertions.

This contract does not close a general startup image, arbitrary VM heap
serialization, distributed consensus, durable mailbox delivery, or automatic
side-effect retry. Those remain separate runtime boundaries.
