# VJ Process Handle and Ownership Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-012.1`  
**Status:** Contract defined. Public `std.process` implementation, stdio,
timeout/signal, shell rejection, and VM/native evidence remain later
`VJLANG-LT-012.2`–`VJLANG-LT-012.5` work.

## Product problem

Server, game, and compiler-tool products need to start child processes, observe
their lifetime, and release OS process resources without:

- treating a raw `pid`/`HANDLE` integer as a VJ value;
- inventing a second ownership model beside `throw`/`catch`, `defer`, and
  explicit close;
- defaulting to shell-string execution;
- racing process-global environment mutation across tasks.

`std.env` already exposes process-environment get/set. It does not own child
processes. This contract defines the child-process handle boundary only.

## Public ownership model

The first public process abstraction is an opaque `Process` handle owned by
`std.process`. A handle is not:

- a platform `pid_t`, Windows process id, or `HANDLE` integer;
- a borrowed pointer into VM or native memory;
- interchangeable with a task handle from `std.task`.

Creation admits an argv-style program invocation. The handle owns the OS child
registration from successful spawn until explicit wait/close release. VJ code
never receives the raw OS identifier.

## Handle state machine

```text
new -> spawning -> running -> exiting -> closed
          \-> failed -----------------> closed
```

| State | Meaning |
|---|---|
| `new` | Local handle allocated before OS spawn begins. |
| `spawning` | Owner is creating pipes/process records and launching the child. |
| `running` | The OS child exists and has not been fully reaped. |
| `exiting` | The child has terminated or been killed; the owner is collecting status and releasing launch resources. |
| `failed` | Spawn failed before a live child existed; no OS reaping is required. |
| `closed` | The handle is invalid for further use. |

Rules:

1. Successful spawn transitions `new -> spawning -> running`.
2. Spawn failure transitions to `failed` then `closed` after publishing one
   structured error; no zombie child is left behind.
3. `wait`/`close` move a live child through `exiting` before `closed`.
4. `close` is idempotent at the public boundary after `closed`.
5. Operations on an unknown or already-closed handle return
   `invalidHandle`/`closed`; they never reopen or substitute another process.
6. The handle cannot be converted to an integer process id for arithmetic,
   hashing as an OS id, or FFI casting.

## Ownership and cleanup

- The caller owns every successfully returned `Process` handle.
- Normal cleanup is explicit: wait for completion and/or `close`, usually with
  `defer`.
- Whole-operation helpers such as `run(argv)` may create, wait, and close a
  process inside one owner call. They still produce an owned internal handle
  and must not leak zombies on success, failure, timeout, or exception paths.
- VM GC roots and native registries retain a live handle exactly once.
- A finalizer may stop and reap a leaked handle as safety fallback. Finalization
  is not the normal ownership protocol and must not be presented as product
  cleanup.
- Process shutdown after VJ runtime teardown reaps admitted children exactly
  once after task shutdown has stopped new work.
- Capturing a process handle into a task retains the owner registration; it
  does not copy a raw OS id. Cancellation of the task does not silently kill
  the child unless a later cancellation contract explicitly defines that
  behavior.

## Creation boundary

The first creation shape is argv-based:

```text
spawn(program, args) -> Process
```

- `program` is an executable path or PATH lookup name owned by the later
  resolution contract; it is not a shell command line.
- `args` is a VJ string array of discrete arguments. The owner copies the
  argument vector at the call boundary.
- Embedded NUL characters in `program` or any argument are rejected as
  `invalidArgument`.
- There is no public API that accepts one shell string such as
  `"cmd && other"`. Shell-string defaults are rejected by `VJLANG-LT-012.4`.
- Working directory and environment overlays are optional later fields. When
  absent, the child inherits the process working directory and environment at
  spawn time. Process-wide `std.env.set` remains process-global and is not
  task-local.

## Relationship to adjacent owners

| Concern | Owner |
|---|---|
| stdin/stdout/stderr pipes and captured output | `VJLANG-LT-012.2` |
| exit status values and wait results | `VJLANG-LT-012.2` |
| timeout, cancellation, signals | `VJLANG-LT-012.3` |
| rejection of shell-string defaults | `VJLANG-LT-012.4` |
| VM/native implementation and fixtures | `VJLANG-LT-012.5` |
| environment get/set | existing `std.env` |
| task lifecycle | existing `std.task` |

This document freezes handle identity and ownership. It does not implement
stdio, exit codes, timeout, signals, or the public module surface.

## Explicitly rejected alternatives

- Returning a raw integer pid/handle from the public API.
- Making process completion an implicit Promise/task without an owned handle.
- Using `system()` or one shell string as the default spawn path.
- Process-global `lastProcessError` state.
- GC-only cleanup with no explicit close/wait path.
- Silently converting spawn failure into a fake successful empty handle.

## Verification

`scripts/checks/language/check_vj_process_handle_ownership_contract.py` verifies that this
contract records the opaque handle model, state machine, ownership/cleanup
rules, argv creation boundary, and deferred adjacent owners.
