# VJ Network Resource and Task Integration Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-013.3`  
**Status:** Contract defined on top of `VJLANG-LT-013.1` and
`VJLANG-LT-013.2`. Loopback/failure VM fixtures are owned by
`VJLANG-LT-013.4`. Native verification and the HTTP library boundary remain
`VJLANG-LT-013.5`–`VJLANG-LT-013.6`.

## Scope

This contract fixes how opaque network foundation handles
(`TcpListener`, `TcpConnection`, `UdpSocket`) interact with `defer`, GC,
`std.task` capture, and runtime shutdown. It does not redefine address types
or timeout/half-close rules.

## Primary ownership protocol

1. Successful creation returns a caller-owned opaque handle.
2. Normal cleanup is explicit `close(handle)`, usually with `defer`.
3. `defer` is ordinary VJ control flow. It does not invent a second resource
   system and does not replace structured errors.
4. GC timing is not a product cleanup protocol for sockets. Finalizers may
   close a leaked handle as safety fallback only.
5. Closing is idempotent after `closed`, matching `VJLANG-LT-013.2`.

## Typed capture into tasks

When a network foundation handle is passed into `std.task` work, the task
bridge must use a typed capture record, not a raw integer reinterpretation.

| Captured value | Record contents | Retain effect | Close effect |
|---|---|---|---|
| `TcpListener` | wrapper value + listener owner token | keeps the listener registration alive for the task lifetime | does not invent close |
| `TcpConnection` | wrapper value + connection owner token | keeps the connection registration alive for the task lifetime | does not invent close |
| `UdpSocket` | wrapper value + UDP owner token | keeps the datagram endpoint alive for the task lifetime | does not invent close |
| HTTP server `int` id from today's `std.net` | not a foundation capture | unsupported as typed transport capture | remains owned by HTTP server lifecycle until `VJLANG-LT-013.6` |

Rules:

1. Capture retains the owner registration exactly once for the admitted call.
2. Capture metadata never closes the socket on task completion, rejection, or
   default cancellation.
3. The ordinary VJ wrapper / returned-root ownership still owns the handle;
   the capture record is retain metadata, matching the file-wrapper pattern
   from `VJLANG-LT-005.3.4.2`.
4. Raw OS descriptors and untyped integers remain outside task capture until
   they are wrapped by the opaque foundation types.

## Cancellation policies

Default policy (required):

- Task cancel does not close or abort a captured network handle.
- The caller remains responsible for `close`, usually via `defer` in the
  owning scope.

Opt-in policy (allowed later as an explicit API, not the default):

- Opt-in `std.task.spawnOpts(work, closeOnCancel, closeFiles)`
  (`VJLANG-CWAVE-002`) may request that cancel also closes **registered**
  closable file handles. Default `spawn` / cancel still does not invent close.
- That policy is named in the public API; it must not become an implicit side
  effect of ordinary capture or of bare integer handles.
- When selected, close still follows the idempotent full-close rules from
  `VJLANG-LT-013.2`.

## Runtime shutdown

1. Runtime/VM teardown stops admitting new network work after task shutdown
   has closed new task admission.
2. Abandoned foundation handles are closed exactly once through owner
   registries, then invalidated.
3. Previously accepted `TcpConnection` handles are not closed merely because
   their originating `TcpListener` is closed during shutdown; each connection
   has independent ownership and must be released by its own close path or
   abandoned-handle sweep.
4. HTTP integer server ids remain on the HTTP backend cleanup path until the
   HTTP library boundary owner maps them onto foundation types.

## Interaction with errors and defer

- Failed create/connect/accept publishes one structured failure and leaves no
  live public handle.
- A thrown exception unwinds `defer` so explicit close still runs.
- Task failure that surfaces through `wait` does not auto-close captured
  sockets under the default policy.
- `invalidHandle` / `closed` operations after release never reopen another
  socket.

## Rejected alternatives

1. Reinterpreting HTTP `listen` integer ids as `TcpListener` captures.
2. Closing sockets automatically whenever a capturing task completes
   successfully.
3. Closing sockets automatically on default task cancel.
4. Relying on GC finalizers as the documented product cleanup path.
5. Copying raw descriptors into task argument arrays without an owner token.

## Relationship to adjacent owners

- Types and address model: `VJLANG-LT-013.1`
- Timeout, half-close, full-close: `VJLANG-LT-013.2`
- Loopback/failure fixtures: `VJLANG-LT-013.4`
- Native verification: `VJLANG-LT-013.5`
- HTTP as library layer: `VJLANG-LT-013.6`
- File capture precedent: `VJLANG-LT-005.3.4.2`
- Error/`defer` policy: foundation error-resource contract

## Verification

`scripts/checks/language/check_vj_network_resource_task_contract.py` verifies that typed
capture, default no-auto-close cancel behavior, defer-first ownership, and
shutdown rules are recorded.
