# VJ Network HTTP Library Boundary Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-013.6`  
**Status:** Contract defined after transport foundation
`VJLANG-LT-013.1`–`VJLANG-LT-013.5`. Completes the LT-013 network foundation
wave by fixing HTTP/WebSocket/Express as library layers, not language identity.

## Product problem

Products need HTTP, WebSocket, and Express without:

- treating `std.http` / `std.net` / Express as the only networking abstraction;
- casting HTTP server integer ids into `std.socket` transport handles;
- teaching the language that "network" means request/response polling;
- forcing game, tool, and raw TCP/UDP products through an HTTP stack.

Transport ownership stays in `std.socket`. Application protocols stay above it.

## Layering

| Layer | Module / surface | Owns | Does not own |
|---|---|---|---|
| Transport foundation | `std.socket` | opaque TCP/UDP listen, accept, connect, read, write, close | HTTP methods, routes, Express middleware |
| Protocol library | `std.net`, `std.http` | HTTP client/server helpers, WebSocket helpers, JSON event polling | opaque transport handle identity |
| Application framework | Express (`express/*`) | routing, middleware, request/response models | language-level socket semantics |

Rules:

1. `std.socket` is the public transport foundation for byte streams and
   datagrams. It is not an HTTP API.
2. `std.http` is a thin library facade over `std.net`. It remains optional for
   products that do not need HTTP.
3. `std.net` HTTP server ids (`int` from `listen` / `http.listen`) are
   protocol-library lifecycle tokens, not `TcpListener` / `TcpConnection` /
   `UdpSocket` values.
4. Express may use `std.net` / `std.http` internals. It must not redefine
   transport handle types or claim to be the language network identity.
5. Future HTTP-over-`std.socket` remapping, if any, is a separate owner task.
   This contract forbids silent conversion and forbids deleting `std.socket`
   in favor of HTTP-only networking.

## Non-interchangeability

The following conversions are rejected:

- `http.listen(...)` / `net.listen(...)` integer server id →
  `socket.isListener` / `socket.acceptTcp` / `socket.close` as if it were a
  transport handle;
- `socket.listenTcp(...)` handle → `http.poll` / `http.reply` / `http.stop`
  server id;
- raw OS `fd` / `SOCKET` integers as either HTTP ids or socket handles;
- teaching diagnostics, docs, or tutorials that "VJ networking" equals HTTP.

Negative product evidence must keep fail-closed behavior: an HTTP server `int`
is not a listener, connection, or UDP socket under `std.socket` predicates.

## Ownership and cleanup remain layer-local

1. Transport handles follow `VJLANG-LT-013.2` / `013.3` close, timeout, and
   task-capture rules.
2. HTTP server ids follow the existing `std.net` / `std.http` stop/poll
   lifecycle. Closing a socket handle must not invent HTTP server stop, and
   stopping an HTTP server must not invent `std.socket.close`.
3. Task capture of HTTP server ids as typed transport sockets remains
   unsupported.

## Documentation and product framing

Public language framing must:

- describe VJ as a general-purpose language with a transport foundation;
- present HTTP as one library option for servers and tools;
- avoid Web-first identity language that erases game, desktop, and compiler
  tool networking needs.

## Rejected alternatives

1. Making HTTP request polling the only networking abstraction.
2. Collapsing `std.socket` into `std.http`.
3. Silent cast between HTTP server ids and transport handles.
4. Declaring Express the language network surface.
5. Shelling out to `curl`/`nc` as the HTTP or transport foundation.

## Relationship to adjacent owners

- Transport types: `VJLANG-LT-013.1`
- Timeout and close: `VJLANG-LT-013.2`
- Resource/task integration: `VJLANG-LT-013.3`
- Loopback fixtures: `VJLANG-LT-013.4`
- Native verification: `VJLANG-LT-013.5`
- Database boundary (next stdlib wave): `VJLANG-LT-014`

## Verification

`scripts/checks/language/check_vj_network_http_library_boundary.py` verifies this contract,
the module-layer comments, and the HTTP-id-vs-socket negative fixture
`tests/misc/testSocketHttpBoundary.vj`.
`scripts/checks/language/check_vj_socket_http_boundary_vm_native.sh` runs the fixture on VM and
native.
