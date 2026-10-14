# VJ Runtime network poll `Option` boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the P3-01 network poll slice

## Policy

`std.net.serverPoll(serverId, timeoutMs)` returns the canonical `Option<string>`
type. `Option::Some(event)` means the listener produced one serialized network
event, including the existing `shutdown` control event. `Option::None` means
that the timeout elapsed without an event, the server ID is invalid or stopped,
or the backend cannot poll that server.

The public network module converts the existing empty-string sentinel at the
listener boundary. The private `_net_server_poll` builtin remains an internal
raw transport and is not exposed as a second public API. The `std.http.poll`
and `std.ws.poll` modules preserve this same typed boundary; no empty-string
compatibility alias is added.

## Ownership

Polling borrows the server identity and never stops or transfers the listener.
The caller retains explicit server lifecycle ownership through
`std.net.serverStop`; `Option::None` never releases or replaces the server.

This slice intentionally does not classify timeout, stopped server, invalid
server, and backend errors separately. A later network `Result` slice must add
that distinction at the owning transport implementation rather than infer it
from `Option::None`.

## Evidence

`tests/misc/testNetServerPollOption.vj` starts a real HTTP listener, launches
`curl`, matches `Some(event)`, sends the response, waits for the client, then
checks invalid-server `None`. The fixture passed as bytecode VM and as a
separately built native executable. The existing generated HTTP stack-leak
fixture was migrated to match the same `Option` boundary.

This closes only the network poll `Option` conversion slice. HTTP client,
server-result, WebSocket, network error classification, and the aggregate
P3-01 evidence gate remain open.
