# WF-POSTGA-006 Evidence — Durable Join Replay and Cancellation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Status:** Closed
**Date:** 2026-08-16
**Owner:** Workflow parallel snapshot serializer, SQLite state store, structured runtime
**Matrix:** `docs/plan/vj-language-native-workflow-post-ga-residual-matrix-2026-08-16.md`

## Scope

This cell closes durable state for `join all:` and `join any:` without changing
the existing SQLite table ownership. The parallel snapshot wire format is now
ABI version 4 and carries:

- explicit join policy identity;
- terminal flag, terminal result, and terminal child index;
- per-child terminal state;
- per-child cancellation-requested state;
- per-child late-terminal marker;
- existing frame, pending-suspension, timeout, and compensation state.

Versions 1–3 remain readable as legacy wait-all snapshots. A restored snapshot
is checked against the workflow IR operation kind and numeric join policy before
it can create a runtime, so a policy mismatch fails closed.

## Focused verification

| Gate | Result | Evidence |
| --- | --- | --- |
| macOS arm64 durable JOIN ANY | PASS | `zig build test-workflow-join-any-snapshot --summary all` |
| SQLite close/reopen | PASS | focused test saves generation 41, closes the store, reopens it, loads policy `ANY`, and restores the runtime |
| cancellation replay | PASS | restored first terminal child succeeds; loser child index 1 receives exactly one JOIN cancellation; duplicate resume is rejected |
| existing parallel durable snapshot | PASS | `zig build test-workflow-parallel-snapshot --summary all` |
| existing root/runtime snapshot regression | PASS | `zig build test-workflow-runtime-snapshot --summary all` |
| Linux arm64 no-LLVM static profile | PASS | `vj-linux-editor-gate:latest` focused `test-workflow-join-any-snapshot`; executable completed successfully with the pre-existing LLD archive-member warning profile recorded under B01 |

## Implementation evidence

The owning path is:

```text
ParallelScope policy/state
  -> VJ_WORKFLOW_PARALLEL_SNAPSHOT_ABI_VERSION = 4
  -> deterministic binary serialization/deserialization
  -> workflow_parallel_snapshots SQLite payload
  -> close/reopen load
  -> IR policy validation
  -> restored runtime cancellation and terminal transition
```

The state store remains transactional: snapshot save and load audit records
share the existing `BEGIN IMMEDIATE` / `COMMIT` boundary. No helper-call
compatibility path was added.

## Profile boundary

The Linux focused profile has no target-compatible LLVM and emits the known
static archive-member warnings from the B01 dependency closure. The test still
compiled and executed successfully; generated-native Linux proof remains a
release-profile concern. Windows is outside the standard acceptance matrix.
