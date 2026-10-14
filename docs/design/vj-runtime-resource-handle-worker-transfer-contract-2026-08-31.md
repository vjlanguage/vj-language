# VJ Runtime compiler-worker ownership transfer contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract closes the compiler-worker result transfer slice of P3-02. The
compiler worker pool is a host compiler owner; it has no public VJ VM ABI, so
native C++ evidence is the applicable boundary for this slice. VM task and
durable snapshot transfer remain separate contracts.

## Transfer rules

| Boundary value | Owner before transfer | Transfer and terminal release |
|---|---|---|
| Submitted input | Caller until `vj_compiler_worker_submit` | Successful admission moves the sole release obligation into the queue/job. The worker callback borrows the input until it returns; the job owner destroys it after execution or cancellation. Rejected admission destroys it before returning `false`. |
| Polled artifact | Worker result queue | `vj_compiler_worker_poll_result` moves the artifact's sole release obligation to the caller. The caller destroys it directly or moves it into `CompilerArtifactGuard`; the pool no longer releases a successfully polled artifact. |
| Artifact payload | Artifact owner until `vj_compiled_module_artifact_take_payload` | `take_payload` moves the payload release obligation to the caller and clears the artifact destructor hook. A second take returns `NULL`, and artifact destruction cannot release the moved payload. The caller invokes the payload's documented destroy function. |

The transfer is explicit at each owner boundary. No worker callback retains the
caller input after returning, and no artifact destructor remains responsible
for a payload after the caller takes it.

## Required evidence

`test_worker_artifact_payload_transfer` in
`tests/compiler/test_compiler_worker.cpp` now proves the positive payload move
with `CompilerArtifactGuard`, caller release, and exact one-time destruction;
the second `take_payload` is the negative use-after-move path. The existing
worker execution test proves input-to-job and artifact-to-caller transfer, and
the queued-generation cancellation test proves input cleanup on cancellation.

The focused native compiler-worker suite passed `4/4`. VM evidence is not
applicable because `VjCompilerWorkerPool` is host-only and no VJ source or VM
ABI can own it; the VM task boundary is covered by
`vj-runtime-resource-handle-task-transfer-contract-2026-08-31.md` instead.

This contract does not make a worker pool a VM resource, retain caller input
past callback return, or persist a live artifact through a snapshot.
