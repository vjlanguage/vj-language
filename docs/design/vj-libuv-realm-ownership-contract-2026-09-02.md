# VJ libuv Realm Ownership Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Active migration contract

**Owner:** VJ runtime event loop

**Applies to:** `NET-LOOP-01` and `NET-LOOP-02`

## Realm owner

Each `UvRealm` has exactly one immutable owner thread, captured when the realm
is created. A VM realm may only be created by the VM task owner thread. The
host realm is owned by its creating thread. The realm owns its `uv_loop_t`,
internal `uv_async_t`, timers, requests, stream handles, callback records, and
close callbacks.

Only the realm owner may initialize or run the loop, create or mutate handles,
dispatch callbacks, cancel operations, or start and finish cleanup. Entering a
VM context on another thread does not transfer either VM or libuv ownership.

## Cross-thread boundary

`uv_async_send` is the sole operation permitted from a non-owner thread. It
signals work already placed in an owner-consumed queue; it does not run VJ,
Promise, timer, network, or close callbacks. The owner pump performs every
callback after it regains control of the realm.

## Close and shutdown

Every realm follows one owner-thread state machine:

```text
Open -> Closing -> Closed
```

Only `Open` admits timers, worker requests, transport probes, callback timers,
immediates, public loop pumping, or wakeups. VM destruction moves the realm to
`Closing` before unregistering the VM owner, so teardown cannot race a new
admission through a still-valid VM context. Cleanup may cancel and detach work
that was admitted while `Open`; its private drain is the only loop execution
allowed while `Closing`. A successful `uv_loop_close` moves the realm to
`Closed`, after which the registry erases it. Beginning shutdown is idempotent.

The registry and every operation that leaves the registry lock hold a shared
realm lifetime lease. Erasing a `Closed` realm removes admission and lookup,
but object destruction waits for already-acquired leases to leave. Therefore a
cross-thread wakeup that acquired its lease before owner shutdown may safely
resume after registry erasure, lock the still-live realm, observe `Closed`, and
return failure. The registry mutex is never held while taking the realm mutex;
the design does not depend on a lock-order workaround.

Close remains owner-thread work. Non-owner cleanup requests cannot run
`uv_close`, `uv_run`, or erase a realm.

Every successful `uv_*_init` registers its handle in the realm ledger before
the handle can be started or exposed to another operation. `uv_close` is
entered only through the ledger's exactly-once close transition; the close
callback removes the handle and records completion. This also applies to the
internal async wakeup. Partially initialized timer, immediate, TCP, and UDP
records close only the handles that reached registration and remain alive
until those close callbacks finish.

Worker, TCP connect, and UDP send requests have a parallel request ledger.
Their records cannot be deleted while a request callback is outstanding, even
if every related handle has already closed. Cleanup may close the loop only
after both live ledgers are empty. Process-lifetime counters expose registered,
completed, and duplicate-close totals without exposing any `uv_*` object
through the VJ ABI.

Deterministic VM and native-host race fixtures pause wakeup after lease
acquisition, let the owner close and erase the realm, then release wakeup and
require a safe `false` result with no callback dispatch.

## Transport extension ownership

Network transport extends the existing realm; it never creates or runs a
second `uv_loop_t`. An internal resource registry lets one subsystem resource
attach to an `Open` realm. Registration and removal are owner-thread-only,
duplicate resource registration fails, and `Closing` rejects new admission.

At shutdown the realm removes all resource registrations while holding its
mutex, then invokes each subsystem shutdown function exactly once on the owner
thread after releasing that mutex. This ordering lets the transport adapter
close its libuv handles through the same realm ledger without lock inversion.
The transport registry itself uses shared lifetime leases and is erased by
that callback for both VM and native-host realms. No `uv_*` type or OS socket
descriptor crosses the VJ-facing ABI.

Transport code visits the shared loop through an internal owner-only access
object while the realm mutex is held. The access object can register an
initialized handle or submitted request, or enter the central close
transition; it cannot run the loop or retain the loop pointer after the visit.
Handle-close and request-completion callbacks return to their realm ledgers
before the transport record is erased. Open visits reject non-owner and
`Closing` callers. The registered shutdown callback receives a `Closing` visit
to close remaining handles, and already-admitted callbacks receive a callback
visit while the realm is `Open` or `Closing`, before the owner drain completes.

TCP listeners are represented outside the adapter by monotonically allocated
opaque IDs, never `uv_tcp_t*` or OS descriptors. Bind, listen, bound-port query,
explicit close, duplicate close, and shutdown close all use the shared loop
and ledger. Closed IDs remain tombstones until realm teardown so repeated
close is idempotent without issuing another `uv_close`.

TCP client connections use the same opaque-ID registry and shared `uv_tcp_t`
handle ledger. A successful `uv_tcp_connect` submission makes its embedded
`uv_connect_t` request outstanding before any later failure path can release
the record. The record survives until both the request callback and handle
close callback have retired from their ledgers. Connection state is explicit:
`Pending`, `Connected`, `Failed`, or `Closed`; refused connections close their
handle and retain a terminal tombstone, while close-before-connect and realm
shutdown mark `Closed`, enter the same exactly-once close transition, and wait
for the outstanding connect callback. VM and native-host owners follow the
same state machine.

Listener callbacks expose an owner-loop accept-readiness hint; they are not
treated as either a count or a one-connection permit. Once armed, the owner may
accept queued peers until `uv_accept` reports that the queue is empty, which
clears readiness. If another peer arrives, a later callback re-arms it. Every
accepted `uv_tcp_t` receives a fresh opaque ID, enters the same connection map
and handle ledger as client connections, starts in `Connected`, and follows
the same explicit-close, duplicate-close, and realm-shutdown path. Empty,
unknown-ID, wrong-handle-kind, and non-owner accepts fail without exposing a
connection or transferring ownership.

Each connected TCP record owns at most one read lifecycle. Only the realm
owner may start it, and `Pending`, listener, unknown, duplicate-start, and
non-owner requests fail closed. Libuv reads into a record-owned 4 KiB scratch
buffer and appends bytes to an opaque receive buffer capped by a 64 KiB high-
water mark. The public internal seam exposes only read state, available byte
count, and bounded copy-out; it never exposes `uv_buf_t`, scratch storage, or
borrowed pointers. Prefix copies preserve unread suffix bytes and byte order.

Read state distinguishes `Idle`, `Reading`, buffered `Data`, orderly `Eof`,
transport `Failed`, and explicit `Closed`. EOF stops reading but leaves the
connection owner in control of final close. Other read errors stop reading,
mark the connection failed, and enter the central close path. Bytes delivered
before an error keep the record alive until copied; shutdown discards such
unconsumed bytes and finalizes retained records only after connection-map
iteration, so teardown cannot invalidate its own traversal. Explicit close or
realm shutdown stops an active read before exactly-once handle close.

Each connected TCP record also owns its pending write requests and queued-byte
accounting. A write copies the caller payload into a request-owned buffer
before `uv_write`; borrowed payload pointers never outlive admission. The
connection admits at most 64 KiB of queued payload, rejects an individual or
aggregate write that would exceed that high-water mark, and releases capacity
only from the completion callback. Accepted and client connections use the
same write path and preserve libuv's per-stream submission order.

Every submitted `uv_write_t` enters the shared realm request ledger and keeps
both its payload and connection record alive until callback completion. Write
state is explicit: `Pending`, `Completed`, `Failed`, or `Cancelled`. A
synchronous or asynchronous transport failure marks the connection failed and
enters the central handle-close path. Explicit close and realm shutdown mark
still-outstanding writes cancelled; their callbacks retire queued bytes and
the request ledger before the connection can be finalized. Wrong-kind,
unknown, pending, closed, empty, over-limit, and non-owner submissions fail
without creating a request.

UDP endpoints begin with the same owner-only handle discipline. Each successful
IPv4 bind creates one `uv_udp_t` behind a monotonically allocated opaque
transport ID, registers the initialized handle in the shared realm ledger,
and exposes only its bound port and kind. Bind failure closes the initialized
handle through the same ledger without exposing its ID. Explicit close,
duplicate close, VM shutdown, and native-host shutdown share the exactly-once
close callback and retain no independent loop or OS descriptor ABI.

Each UDP send copies its caller payload into a request-owned buffer and admits
at most 8 KiB of queued datagram data per endpoint, a portable boundary below
the macOS IPv4 UDP `maxdgram` limit. Destination parsing and size rejection
happen before request exposure. Every accepted `uv_udp_send_t` enters the
shared request ledger and keeps the endpoint alive until its callback retires
queued bytes and records `Completed`, `Failed`, or `Cancelled`. Explicit close
and realm shutdown mark outstanding sends cancelled and wait for both request
and handle callbacks before erasing the endpoint.

UDP receive is one owner-controlled lifecycle per endpoint. Libuv receives
into an endpoint-owned 8 KiB scratch buffer and moves complete datagrams into
a boundary-preserving queue capped at 64 KiB. Each queued record owns its
payload plus normalized IPv4 sender address and port. Copy-out consumes only a
whole datagram; insufficient payload or sender-metadata capacity returns zero
and leaves the front record intact. Filling the queue pauses receive, and
consuming enough capacity re-arms it on the same owner loop.

Receive state distinguishes `Idle`, `Receiving`, queued `Data`, `Failed`, and
`Closed`. `UV_UDP_PARTIAL`, receive errors, or invalid sender metadata fail
closed without exposing truncated bytes. Explicit close and realm shutdown
stop active receive before central handle close, discard queued datagrams, and
retain the terminal state tombstone until realm teardown.

DNS resolution is an owner-only asynchronous request lifecycle on the same
realm. Each request copies and bounds its hostname, receives a monotonically
allocated opaque ID, and enters the shared request ledger after successful
`uv_getaddrinfo` admission. The callback normalizes unique IPv4/IPv6 addresses,
calls `uv_freeaddrinfo` exactly once, retires the ledger request, and stores an
explicit `Completed`, `Failed`, or `Cancelled` tombstone. Explicit cancellation
and realm shutdown use `uv_cancel`, retain the request record through callback
completion, and prevent realm finalization while DNS work remains live.

## Rejected designs

- A mutex does not make `uv_run` or handle mutation transferable.
- A thread-local current VM does not establish ownership.
- I/O or worker callbacks must not call VJ code directly.
- A second implicit loop, nested pump, compatibility shim, or vendor handle in
  the public VJ ABI is forbidden.
