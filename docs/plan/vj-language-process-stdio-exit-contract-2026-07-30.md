# VJ Process Stdio and Exit Status Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-012.2`  
**Status:** Contract defined on top of the opaque `Process` handle from
`VJLANG-LT-012.1`. Timeout/signal, shell rejection, and VM/native evidence
remain later `VJLANG-LT-012.3`–`VJLANG-LT-012.5` work.

## Design boundary

A process handle owns three byte streams and one terminal wait result:

1. `stdin` — bytes the parent may write to the child;
2. `stdout` — bytes the child writes for normal output;
3. `stderr` — bytes the child writes for diagnostic output;
4. exit status — the portable terminal outcome collected by wait/close.

Streams are VJ-owned resources attached to the process handle. They are not raw
file descriptors, `FILE*` values, Windows `HANDLE`s, or integers exposed to VJ
code. Exit status is a portable record, not a platform wait-status word.

## Stream modes

Each of stdin/stdout/stderr is configured at spawn time with exactly one mode:

| Mode | Meaning |
|---|---|
| `inherit` | The child uses the parent's corresponding stream. No parent-side pipe handle is created. |
| `pipe` | The owner creates an anonymous pipe and exposes a parent-side stream handle. |
| `null` | The child stream is connected to an immediate discard/empty source. |
| `capture` | Convenience for stdout/stderr only: pipe plus owner-buffered collection for `run`/`wait` helpers. |

Rules:

- Default for `spawn` is `inherit` for all three streams unless the caller
  requests otherwise.
- `capture` is invalid for stdin.
- A parent may not both inherit and pipe the same stream.
- binary mode is required. VJ does not translate newlines or assume UTF-8
  validity for process bytes.
- Pipe buffers are bounded by the implementation; a full pipe may block the
  writer. Product code that both writes large stdin and reads large stdout must
  use the documented pumping/`run` helper rather than deadlocking on one
  thread.

## Stream ownership

```text
open with process -> live -> closing -> closed
```

- Stream handles are valid only while the owning `Process` is `running` or
  `exiting`, and only for the configured `pipe`/`capture` mode.
- Writing stdin after the child has exited, or after stdin was closed, returns
  `closed`/`brokenPipe`.
- Reading stdout/stderr after the child exits returns remaining buffered bytes
  and then end-of-stream; it does not invent content.
- Closing stdin signals end-of-input to the child when the platform pipe
  semantics provide that. Closing stdout/stderr discards further parent reads.
- Closing the `Process` closes every live stream exactly once before the
  process handle becomes `closed`.
- Stream objects cannot outlive their process owner. Retaining a stream after
  process close returns `invalidHandle`.

## Exit status

Waiting for a process produces one portable status record:

| Field | Type | Meaning |
|---|---|---|
| `kind` | string | One of `exited`, `signaled`, `failed`, or `unknown`. |
| `code` | int | Exit code when `kind == "exited"`; otherwise `0`. |
| `signal` | string | Stable signal name when `kind == "signaled"`; otherwise empty. |
| `success` | bool | `true` only when `kind == "exited"` and `code == 0`. |

Rules:

1. `wait` reaps the child at most once and transitions the handle through
   `exiting` to a wait-complete state that still requires `close`, or combines
   wait+close in a documented helper.
2. Repeated `wait` after a completed wait returns the same status record and
   does not re-query the OS.
3. `failed` covers spawn-time failure published through the process error
   path; there is no child to reap.
4. Platform-specific wait status words may be retained only as diagnostics.
   Portable branching uses `kind`, `code`, `signal`, and `success`.
5. A convenience `run(program, args)` returns captured output plus the status
   record and always closes the internal process handle before returning or
   throwing.

## Captured output

When stdout/stderr use `capture`:

- the owner accumulates exact bytes;
- empty output is `""`, not null;
- oversized capture beyond the documented bound fails with `tooLarge` rather
  than truncating silently;
- stdout and stderr remain separate unless the caller explicitly requests a
  merged stream at spawn time through a later documented option.

## Error transport

Process stream and wait failures use the same owned-error direction as other
system libraries:

- convenience helpers may keep sentinel results only where an existing public
  surface already requires them;
- checked/wait APIs throw or return one owned error/status object with stable
  codes such as `invalidHandle`, `closed`, `brokenPipe`, `notFound`,
  `permissionDenied`, `timeout`, `tooLarge`, and `io`;
- there is no process-global `lastProcessError`.

Exact timeout and signal delivery semantics are owned by `VJLANG-LT-012.3`.

## Explicitly deferred

- interactive PTY/TTY allocation;
- redirected file paths as first-class spawn options beyond inherit/pipe/null/capture;
- merging stdout into stderr by default;
- Windows job-object or POSIX process-group controllers beyond the signal
  contract in `012.3`;
- shell-string execution.

## Verification

`scripts/checks/language/check_vj_process_stdio_exit_contract.py` verifies that this contract
records stream modes, ownership, portable exit status fields, capture rules,
and deferred boundaries.
