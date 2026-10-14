# VJ Network Foundation Types Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-013.1`  
**Status:** Contract defined. Timeout/cancellation/close behavior is owned by
`VJLANG-LT-013.2`. Resource/task integration, loopback fixtures, native
verification, and the HTTP-as-library boundary remain `VJLANG-LT-013.3`–
`VJLANG-LT-013.6`.

## Product problem

Server, game, and tool products need portable byte-stream and datagram
networking without:

- treating a raw OS socket descriptor / `SOCKET` integer as a VJ value;
- making HTTP, WebSocket, or Express the language-level network identity;
- inventing a second ownership model beside `throw`/`catch`, `defer`, and
  explicit close;
- conflating listener accept sockets with already-connected peer sockets.

The existing `std.net` HTTP/WebSocket helpers remain a higher library layer.
This contract defines the first public transport foundation types only.

## Public type set

The first public network foundation exposes five opaque / value types owned by
a future `std.socket` (or equivalently named transport module). Names below are
normative for the contract; the implementation module name is chosen in later
013 owners without changing these type meanings.

| Type | Kind | Meaning |
|---|---|---|
| `SocketAddress` | value | Host and port identity for bind/connect/sendto/recvfrom. |
| `TcpListener` | opaque handle | Bound TCP listening socket that can accept connections. |
| `TcpConnection` | opaque handle | Connected TCP byte stream to one peer. |
| `UdpSocket` | opaque handle | Bound or connected UDP datagram endpoint. |
| `SocketFamily` | enum-like | Address family discriminator: `ipv4` or `ipv6`. |

Rules:

1. Handles are not platform file descriptors, Winsock `SOCKET` values, or
   interchangeable with `std.process` / `std.task` / HTTP server integer ids.
2. `SocketAddress` is a portable value. Callers may construct, compare, and
   format it; they never receive a raw `sockaddr` blob as a public VJ type.
3. A successful `accept` yields a new owned `TcpConnection`. The listener
   remains independently owned.
4. TCP and UDP are separate types. There is no public "generic Socket" that
   silently changes protocol after creation.
5. HTTP `listen` / `serverPoll` integer server ids from today's `std.net` are
   not these foundation types and must not be cast into them.

## Address model

`SocketAddress` carries:

- `family`: `ipv4` or `ipv6`;
- `host`: textual or resolved host representation owned by the address value;
- `port`: integer in `0..65535`.

Construction shapes allowed by this contract:

```text
SocketAddress.ipv4(host, port)
SocketAddress.ipv6(host, port)
SocketAddress.parse(text)   # "127.0.0.1:8080" / "[::1]:8080"
```

Rejected as the default public surface:

- raw `sockaddr_in` / `sockaddr_in6` memory views;
- unspecified "any string the OS accepts" without family/port validation;
- Unix-domain path sockets in the first foundation wave;
- implicit DNS resolution inside every send/receive call without an explicit
  resolve step owned by a later API.

Loopback product fixtures use `127.0.0.1` and `::1`. Wildcard bind uses the
explicit any-address forms defined by the implementation owner, not an empty
string.

## Listener and connection model

```text
TcpListener:
  new -> binding -> listening -> closed
                 \-> failed -> closed

TcpConnection:
  new -> connecting -> connected -> closing -> closed
                    \-> failed --------------> closed
```

| State | Meaning |
|---|---|
| `binding` / `connecting` | OS bind or connect is in progress. |
| `listening` | The listener can accept new `TcpConnection` handles. |
| `connected` | The TCP stream can read/write bytes. |
| `closing` | Shutdown/close is draining or releasing OS resources. |
| `failed` | Creation failed before a usable OS socket existed. |
| `closed` | The handle is invalid for further I/O. |

Rules:

1. `listen(address)` returns an owned `TcpListener` or fails closed.
2. `accept(listener)` returns an owned `TcpConnection` or a non-fatal
   would-block / timeout observation defined by `VJLANG-LT-013.2`.
3. `connect(address)` returns an owned `TcpConnection` or fails closed.
4. Operations on unknown or already-closed handles return `invalidHandle` /
   `closed`; they never reopen another socket.
5. Half-close and full-close semantics are owned by `VJLANG-LT-013.2`; this
   contract only requires that close is explicit and idempotent after
   `closed`.

## UDP model

```text
UdpSocket:
  new -> binding -> ready -> closed
                 \-> failed -> closed
```

- `bind(address)` produces an owned `UdpSocket`.
- Datagram send/receive use `SocketAddress` peer identities.
- A connected UDP mode, if exposed later, remains a `UdpSocket` with an
  explicit connect API; it does not become a `TcpConnection`.

## Ownership and cleanup

- The caller owns every successfully returned listener, connection, or UDP
  socket.
- Normal cleanup is explicit `close`, usually with `defer`.
- VM GC roots and native registries retain a live handle exactly once.
- A finalizer may close a leaked handle as safety fallback. Finalization is
  not the normal product cleanup protocol.
- Capturing a network handle into a `std.task` retains the owner registration;
  it does not copy a raw descriptor. Task cancellation behavior against sockets
  is owned by `VJLANG-LT-013.3`.

## Rejected alternatives

1. Exposing raw `fd` / `SOCKET` integers as the public API.
2. Making HTTP request polling the only networking abstraction.
3. A single mutable "socket" object that switches between TCP and UDP.
4. Silent conversion between HTTP server ids and transport handles.
5. Shelling out to `nc`/`curl` as the process-local network foundation.

## Relationship to adjacent owners

- Timeout, cancellation, half-close, full-close: `VJLANG-LT-013.2`
- Resource and task integration: `VJLANG-LT-013.3`
- Loopback and failure fixtures: `VJLANG-LT-013.4`
- Native target verification: `VJLANG-LT-013.5`
- HTTP remains a library layer: `VJLANG-LT-013.6`
- Process handle ownership pattern: `VJLANG-LT-012.1`

## Verification

`scripts/checks/language/check_vj_network_types_contract.py` verifies that this contract
records the opaque TCP/UDP/listener/address type set and rejects raw-descriptor
and HTTP-as-identity alternatives.
