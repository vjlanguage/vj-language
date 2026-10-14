# VJ Task Captured Native Handle Ownership

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** `VJLANG-LT-005.3.4.2`  
**Status:** Implemented for VM-managed file wrappers; raw integer handles remain explicitly outside task capture

## Capture record

`VjVMTaskCall` now records each captured `VJ_OBJ_FILE` value as a native-handle
capture record containing:

- the VJ wrapper value;
- the captured handle kind (`FileObject`);
- the underlying `VjFile*` observed at admission.

The ordinary VM returned-value root owns the wrapper and therefore owns the
underlying file. The capture record is metadata and does not close the file.
This is intentional: task cancellation, queued rejection, and VM shutdown
must not invent cleanup for a file opened by the caller. The record is cleared
before the wrapper root is released on completion, cancellation, submission
failure, and VM teardown.

## Unsupported raw handles

The current database and network VM APIs pass `int`/`int64` IDs into process or
module tables. A plain integer does not carry its resource kind or a
retain/release owner, so the task bridge does not reinterpret it as a captured
native handle. Database connections/results remain owned by their explicit
close or pool-return paths; network IDs remain owned by their server/connection
lifecycle. Native-runtime integer handles follow the same rule.

Adding those resources to task capture requires a typed VJ wrapper or an
owner-registration API with an explicit retain/release pair. That is a later
finite task, not an implicit behavior of `vj_vm_task_submit`.

## Verification

`zig build test-vm` passes `65/65`, including a file wrapper captured as a task
argument, forced GC before owner pumping, and a native callback that observes
the still-open file. `zig build` succeeds.
