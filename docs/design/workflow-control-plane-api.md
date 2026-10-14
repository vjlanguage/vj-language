# Workflow Control-Plane API Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Scope

`include/vj/workflow_orchestrator.h` is the current local control-plane C ABI.
The embedded runtime and `vj-orchestrator` process use the same SQLite/WAL
state machine; neither is a second workflow runtime.

## Definition and instance contract

- `publish_definition(id, version)` creates an immutable publication record.
  Repeating the same pair is rejected.
- `validate_definition(id, version)` and `definition_is_published` accept only
  an existing published pair.
- `start_instance` requires that validation and records generation `1`.
- `transition_instance` is compare-and-swap on generation. Stale writers fail.

## Commands and observation

- `signal(instance, signalId)` is durable and idempotent: first delivery is
  accepted; repeats return `DUPLICATE` without another event.
- `cancel_instance` atomically cancels unfinished task/timer work, increments
  generation, and is idempotent.
- `observe_run`, `event_at`, and `active_lease_at` are read-only. They never
  advance state or acknowledge work.

## Scheduling and executors

- Only registered, unexpired executors may claim tasks.
- Lease tokens fence stale task completion.
- Timer owners use the same durable lease model but do not require executor
  registration.
- `reconcile` runs executor recovery, task lease recovery, then timer recovery.
  Repeating it at the same time is idempotent.

## Version boundary

This contract is local control-plane API v1. It does not yet define network
transport, remote executor protocol, distributed ownership, or consensus.
Those belong to the distributed control-plane plan and must preserve this
instance/event/lease ownership model.

## Verification

`zig build test-workflow-orchestrator` verifies the embedded ABI. `zig build
test-workflow-orchestrator-cli` verifies the standalone process against the
same persisted semantics.
