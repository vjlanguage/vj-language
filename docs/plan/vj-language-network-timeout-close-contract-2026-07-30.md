# VJ Network Timeout, Cancellation, and Close Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-013.2`  
**Status:** Contract defined on top of `VJLANG-LT-013.1`. Resource/task
integration is owned by `VJLANG-LT-013.3`. Loopback fixtures, native
verification, and the HTTP library boundary remain `VJLANG-LT-013.4`–
`VJLANG-LT-013.6`.

## Scope

This contract fixes how `TcpListener`, `TcpConnection`, and `UdpSocket`
handles interact with time limits, cooperative cancellation, half-close, and
full-close. It does not redefine address or handle identity from
`VJLANG-LT-013.1`.

## Timeout

Connect, accept, read, write, send, and receive operations that take a
deadline use a portable `timeoutMs` integer:

1. `timeoutMs < 0` is invalid and fails with `invalidArgument`.
2. `timeoutMs == 0` is a nonblocking observation: if the operation can
   complete immediately, return the result; otherwise return a non-terminal
   `timeout` / would-block observation without closing the handle.
3. `timeoutMs > 0` waits up to that many milliseconds. On expiry, the call
   returns/throws `timeout` and leaves the handle in its prior live state
   (`listening`, `connected`, or UDP `ready`) unless the operation itself
   failed fatally.
4. Timeout is not a terminal socket state by itself. A later call may still
   succeed, fail, or close normally.
5. There is no implicit kill-on-timeout for sockets. Closing after timeout is
   an explicit caller decision.

Operations without an explicit timeout argument use blocking behavior only
when the public API documents that default. Product code that must stay
responsive passes an explicit deadline.

## Cancellation and task interaction

- Cancelling a `std.task` that captured a network handle does not, by default, close or abort the socket. The handle remains live and
  caller-owned.
- An in-flight I/O wait may observe cancellation as a non-success result only
  when the implementation owner wires interruptible waits; until then,
  cancellation of the task does not silently mutate socket state.
- Explicit `close(handle)` is the public abort/cleanup path for abandoned
  work. It is a single-winner transition: repeated close is idempotent once
  the handle is `closed`.
- Task-cancellation policies that force socket close belong to
  `VJLANG-LT-013.3` and must be opt-in, not the default capture behavior.

## Half-close and full-close

TCP connections distinguish write-side shutdown from full close:

| Operation | Effect | Handle state after success |
|---|---|---|
| `shutdownWrite(connection)` | Half-close: local write side is finished; peer may still send; local reads may continue. | remains `connected` with write side marked shut |
| `shutdownRead(connection)` | Optional read-side shutdown when the platform supports it; otherwise `unsupported`. | remains `connected` with read side marked shut when supported |
| `close(connection)` | Full-close: releases the OS socket and invalidates the handle. | `closed` |
| `close(listener)` | Stops accepting and releases the listener. | `closed` |
| `close(udpSocket)` | Releases the datagram endpoint. | `closed` |

Rules:

1. Half-close is TCP-only. UDP has no half-close; only full `close`.
2. After `shutdownWrite`, further writes fail with `closed` /
   `invalidHandle`. Reads may still return data or end-of-stream.
3. `close` after half-close is valid and completes full release.
4. `close` is idempotent at the public boundary after `closed`.
5. Closing a `TcpListener` does not close previously accepted
   `TcpConnection` handles; those remain independently owned.
6. Abrupt peer reset is reported as a structured I/O failure on the next
   read/write; it does not invent a second ownership model.

## Accept and connect timing

- `accept(listener, timeoutMs)` follows the timeout rules above. A timeout
  does not stop the listener.
- `connect(address, timeoutMs)` follows the same timeout rules. A timed-out
  connect fails closed: no half-open public handle is returned. Any OS socket
  created for the attempt is released before the failure is published.
- Nonblocking accept/connect that would block return the non-terminal timeout
  observation rather than a speculative live handle.

## Error codes for this boundary

Stable codes used by timeout/cancel/close paths:

- `timeout` — deadline expired without completing the I/O or admission step;
- `invalidArgument` — negative timeout or invalid close target;
- `invalidHandle` / `closed` — operation on an unknown or already-closed
  handle;
- `unsupported` — read-side shutdown or other platform-missing close mode;
- `connectionReset` — peer reset the TCP stream;
- `io` — otherwise uncategorized transport failure.

These join the network error set owned by later implementation tasks; they do
not create a second error system.

## Explicitly deferred

- task-owned automatic socket close on cancel (`VJLANG-LT-013.3`);
- loopback fixtures and failure matrices (`VJLANG-LT-013.4`);
- native target verification (`VJLANG-LT-013.5`);
- HTTP/WebSocket mapping onto these close rules (`VJLANG-LT-013.6`);
- TLS, proxy, and multipath transports.

## Verification

`scripts/checks/language/check_vj_network_timeout_close_contract.py` verifies that timeout,
default task-cancel behavior, half-close, and full-close rules are recorded.
