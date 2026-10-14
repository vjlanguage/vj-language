# VJ Runtime task-boundary ownership transfer contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract closes the task-boundary slice of P3-02 ownership transfer. It
covers the VM task bridge and its returned future; worker pools, FFI contexts,
and durable snapshots remain separate boundaries.

## Transfer rules

| Boundary value | Admission owner | Transfer and terminal release |
|---|---|---|
| `callee` and `args` | Caller during `vj_vm_task_submit*` only | The VM copies the value words into `VjVMTaskCall`, roots managed values before queue admission, and releases those roots when the call settles, is cancelled, or is discarded during VM teardown. The caller's source storage is never retained. |
| Admitted task call | VM task runtime | The queued `VjVMTaskCall` is move-only: the executor transport owns it until the VM owner queue accepts it, then the VM owner pump owns it until settlement. A rejected admission releases the record at the failure owner. |
| Returned `VjFuture` | Caller observation | The submission returns one shared future reference. `vj::FutureGuard` may move that reference between scopes; copying retains it. Waiting observes the future and does not transfer the VM, executor, or task-record owner. |
| Managed result or error value | VM task runtime/future | The future's configured ownership hooks retain the result or error, and the VM future-root barrier keeps managed values live until the caller releases its final future reference. |

Submission inputs are borrowed for the admission call only. A non-owner VM
thread is rejected before a task record is admitted. A cancelled pending
future never invokes the callable, and task teardown releases all admitted
roots exactly once.

## Required evidence

The VM positive path
`vm_task_bridge_queued_closure_graph_survives_gc` submits a closure graph,
moves the returned future into its C++ owner, collects the VM before the owner
pump, and verifies the queued call still observes the graph. The VM negative
path `vm_task_bridge_cancels_before_owner_pump` proves cancellation prevents
execution and releases the task roots. The existing task failure-injection,
shutdown, and non-owner submission tests cover failed admission and teardown.

The focused native parity gate is
`scripts/checks/workflow/check_vj_task_vm_native_parity.sh`; it runs the
source-backed task success, failure, cancellation, timeout, close, and
cross-boundary rows through both VM and native artifacts. The C++ VM task suite
and this native parity gate are required evidence for this slice.

This contract does not transfer VM ownership to a worker thread, persist a
live task through a snapshot, or make a future a task-record release handle.
