# VJ Runtime task invalid-use diagnostic contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract records the first executable slice of P3-02's invalid-use
diagnostics child. A native task token is an owner-domain identity, not a
reusable numeric slot: after explicit close or runtime cleanup, it must not
be accepted as a live task or rebound to a later task.

`native_task_close_impl` removes the record and releases its fiber, closure,
future, promise, and cancel-on-close storage. Subsequent `isTask` and close
operations fail closed, while `native_task_state_impl` returns the stable
`"invalid"` diagnostic for the closed/unknown token. The VM task owner uses
the same rule: `state` accepts a task-shaped value for diagnosis, but returns
`"invalid"` after close instead of routing the closed value through the
live-task argument error. This makes the closed state observable without
dereferencing released storage.

## Required evidence

`tests/misc/testTaskCloseAbandoned.vj` now asserts `task.state(handle) ==
"invalid"` after both abandoned and completed task close. The maintained
`check_vj_task_close_matrix.sh` runs this fixture through the source-backed VM
and a separately built native executable; both paths must also preserve the
existing positive close and negative repeated-close assertions.

Non-task values still produce the normal task-handle type error in the VM;
only a task-shaped value whose owner is closed receives the invalid-state
diagnostic. This slice closes task-token invalid-use diagnostics only. Other
resource domains and P3-02 transfer/evidence-gate children remain open.
