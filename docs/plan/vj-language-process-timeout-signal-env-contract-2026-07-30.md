# VJ Process Timeout, Cancellation, Signal, and Environment Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-012.3`  
**Status:** Contract defined on top of `VJLANG-LT-012.1` and
`VJLANG-LT-012.2`. Shell-string rejection and VM/native implementation remain
`VJLANG-LT-012.4` and `VJLANG-LT-012.5`.

## Scope

This contract fixes how a child process interacts with time limits,
cooperative parent cancellation, OS signals, and environment inheritance. It
does not redefine handle identity or stdio/exit-status shapes.

## Timeout

`wait(process, timeoutMs)` and convenience `run(..., timeoutMs)` observe these
rules:

1. `timeoutMs < 0` is invalid and fails with `invalidArgument`.
2. `timeoutMs == 0` is a nonblocking observation: if the child has already
   terminated, return the portable exit status; otherwise return a non-terminal
   timeout observation without killing the child.
3. `timeoutMs > 0` waits up to that many milliseconds. On expiry, the call
   returns/throws `timeout` and leaves the process handle `running` unless the
   caller requested a kill-on-timeout option.
4. Timeout is not a terminal process state by itself. A later wait may still
   collect the real exit status.
5. Kill-on-timeout is an explicit spawn/wait option. When selected, the owner
   delivers the configured termination signal/request, then reaps through the
   normal exit-status path. The status `kind` becomes `signaled` or `exited`
   according to the OS outcome, and the wait error/result still reports that
   timeout caused the termination attempt.

## Cancellation and task interaction

- Cancelling a `std.task` that captured a `Process` handle does not, by default, kill the child. The handle remains live and caller-owned.
- An explicit `cancel(process)` / `terminate(process)` API requests child
  termination. It is a single-winner transition: repeated terminate calls are
  idempotent once termination has been requested.
- Default terminate uses a cooperative request where the platform provides one
  (`SIGTERM` on POSIX; a cooperative Control-C/break or terminate request on
  Windows). Forced kill is a separate explicit API (`kill`) using
  `SIGKILL`/forced terminate.
- After terminate/kill has been requested, wait still reaps exactly once and
  publishes one portable status record.
- Abandoned process handles are still owned by process-handle cleanup: close,
  finalizer safety, and runtime shutdown must not leave zombies.

## Signals

| Portable request | POSIX mapping | Windows mapping | VJ rule |
|---|---|---|---|
| terminate | `SIGTERM` | cooperative terminate request | Default cancel/timeout-kill request |
| kill | `SIGKILL` | forced terminate | Last-resort; may be uncatchable by the child |
| interrupt | `SIGINT` | Ctrl-C event when supported | Explicit only; not implied by task cancel |
| hangup | `SIGHUP` | unsupported or mapped to terminate | Unsupported platforms return `unsupported` |

Rules:

- VJ exposes stable request names, never raw signal numbers, as the portable
  API.
- Unsupported mappings return `unsupported` rather than pretending success.
- Signal delivery does not bypass handle ownership: the process must still be
  waited/closed.
- Process-group and job-object control are deferred. The first contract sends
  requests to the single child represented by the handle.

## Environment behavior

- With no environment overlay, the child inherits the parent environment at
  spawn time as a copied snapshot for the OS spawn call.
- An explicit environment overlay replaces or extends that snapshot according
  to a documented map/list API in the implementation task. It does not mutate
  the parent's environment.
- `std.env.set` remains process-global for the VJ process. It is not
  task-local and is not an implicit per-child sandbox.
- Concurrent tasks that call `std.env.set` while another task spawns children
  can observe races at the parent-process boundary. Product code that needs
  isolation must pass an explicit overlay to spawn rather than relying on
  temporary global mutation.
- Environment names/values reject embedded NUL characters.

## Error codes added for this boundary

Stable codes used by timeout/cancel/signal/environment paths:

- `timeout` — wait deadline expired without a terminal child state, or
  kill-on-timeout was requested and reported through the wait path;
- `unsupported` — signal or environment feature unavailable on the host;
- `invalidArgument` — negative timeout or invalid overlay entry;
- `permissionDenied` — OS refused the signal/terminate request;
- `io` — otherwise uncategorized process-control failure.

These join the process error set from `012.2`; they do not create a second
error system.

## Explicitly deferred

- process groups, sessions, and Windows job objects;
- sending arbitrary numeric signals;
- cgroup/rlimit controllers;
- shell-string environment expansion;
- making task cancellation imply child kill by default.

## Verification

`scripts/checks/language/check_vj_process_timeout_signal_env_contract.py` verifies timeout,
cancellation, signal mapping, environment snapshot/overlay rules, and deferred
boundaries.
