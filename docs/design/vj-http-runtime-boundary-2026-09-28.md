# HTTP Runtime Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Minimal HTTP/1 transport and VJ-owned compiled route-pattern table pass ordinary CLI process tests; request DTO now includes socket peer address and TLS state; lifecycle, protocol limits, workload parity, and performance validation remain incomplete
Scope: HTTP listener, request dispatch, VJ handler execution, cancellation, and server shutdown

## Problem

The VJBlog entrypoint imports the legacy `vj-express/appServer` implementation.
That implementation combines socket operations, HTTP state, route dispatch,
VJ callbacks, task/promise handling, and response bookkeeping through a large
set of legacy `std.net`, `std.dispatch`, `std.promise`, and `std.task`
operations. The replacement CLI originally had no HTTP service, and pointing it
at the legacy standard library exposes those missing operations rather than a
small transport interface.

The legacy server is behavioral evidence for VJBlog's HTTP contract. Its
internal operations, object model, caches, and dispatch shortcuts are not the
replacement design.

## Decision

The replacement `std.http` service has two owners:

1. A process-wide Rust host-service owner supervises Tokio service tasks and
   owns the single bounded completion bridge. HTTP service tasks own TCP
   listeners, HTTP parsing and writing, connection limits, deadlines,
   keep-alive state, and socket shutdown. They use asynchronous I/O rather
   than blocking one operating-system thread per connection.
2. One VJ execution owner per interpreter owns all VJ values, closures, route
   state, and handler execution. Tokio tasks send owned request events to this
   owner and receive owned response results. They never access the interpreter,
   managed heap, task arena, or VJ closure directly from an I/O worker.

Each accepted request receives a request-scoped context and a single response
completion capability. The context becomes cancelled when the peer disconnects,
the server shuts down, or a configured deadline expires. The response
capability is valid only until the handler task completes; a late or duplicate
completion is rejected. Request and response bodies are owned values at the
host boundary. Streaming bodies and large responses must use explicit
back-pressured body streams rather than forcing full buffering.

The public source API is `std.http`; it does not expose the transport reactor.
The initial API shape is:

```vj
export func serve(config: ServerConfig, handler: Handler) -> Task<void>

export type Handler = func(Request) -> Task<Response>
```

The handler is an ordinary typed VJ callable. Exact method/path routing is
implemented in `std.httpRouter`; router construction remains VJ library code.
The host owns only transport and lifecycle. `Request` separates the path from
the raw query string and includes the accepted socket peer address and whether
the transport itself is TLS. The current TCP listener is plaintext, so
`isSecure` is always false. Deployments behind a proxy need an explicit trusted-
proxy contract before forwarded headers can affect security or rate-limit
policy. `Response`, `ServerConfig`, headers, and body types
must have explicit ownership and lifetime rules. The exact declarations will
be finalized with the VJ type/trait and error contracts before implementation;
this API sketch does not authorize `any`-typed transport objects or borrowed
VM references crossing threads.

The ordinary executable entry owns the root scheduler. It must support an
asynchronous `main` that remains alive while its `Task<void>` is pending. Host
I/O completion wakes that scheduler through an owned event queue. VJ handler
tasks run on the interpreter owner and may suspend; socket reads and writes
remain asynchronous on Tokio. No host call may block the scheduler while it
waits for a VJ handler.

The engine event boundary uses a session-independent `HostValue` tree for
callback arguments and task completions. It contains primitives, arrays,
objects, and nominal values named by stable ABI key, variant, and field names;
it cannot carry `TypeId`, `DeclarationId`, heap handles, closures, or task
handles across threads. The interpreter owner materializes each value against
the linked layout and callback/task signature, rejecting unknown, duplicate,
missing, or mistyped fields before user code runs. Host services register a
callback through the owner and retain only an opaque callback ID. The driver
resolves that ID on the interpreter owner, invokes the closure, roots any
returned task, and sends its eventual result or failure through a completion
hook. A release event drops the closure root after the host has completed all
in-flight invocations for that registration. Callback-created tasks inherit
the executable root's cancellation scope.

A reusable bounded host-event queue is implemented. Tokio producers await
semaphore permits before enqueueing; the interpreter owner receives with a
blocking timeout outside the executor, so it can process cancellation. Each
queued event retains its permit until dequeue. Closing rejects waiting
producers, wakes the owner, and lets buffered events drain. A minimal Hyper
HTTP/1 transport adapter now binds a configured IP literal and port, reads
requests up to a fixed 1 MiB body limit, converts UTF-8 request data into owned
DTOs, invokes a VJ top-level function or closure on the interpreter owner, and
writes a structured VJ response. Per-connection admission limits, protocol
deadlines, request cancellation, streaming, and graceful shutdown remain
unimplemented.

Shutdown first stops accepting connections, then cancels request contexts,
allows active handlers to finish until a configured deadline, closes remaining
connections, and settles the server task. Transport and handler failures remain
failures; they cannot be converted into a successful empty response.

## Mature implementation evidence

- **Node.js:** the event loop executes JavaScript callbacks and coordinates
  non-blocking network I/O; expensive work must not monopolize that loop. VJ
  adopts short serialized VM callbacks and keeps socket readiness off the VM
  owner. It does not assume that one VJ interpreter can execute on arbitrary
  worker threads. See the official [event-loop and worker-pool guidance](https://nodejs.org/en/learn/asynchronous-work/dont-block-the-event-loop).
- **Go:** `net/http` makes handler/request lifetime explicit: a handler must
  finish using its response writer before returning, and `Server.Shutdown`
  closes listeners and idle connections before waiting for active work. VJ
  adopts request-scoped completion and staged graceful shutdown, but not Go's
  goroutine-per-connection execution model. See the official
  [`net/http` server implementation](https://go.dev/src/net/http/server.go)
  and [`Server.Shutdown`](https://go.dev/src/net/http/server.go?s=79801%3A84098).
  Go 1.22 routing resolves overlapping method/path patterns by strict
  set-inclusion specificity and uses a routing decision tree to avoid scanning
  every registered pattern. VJ adopts the literal-over-parameter rule for
  strict specificity in its current fixed-segment pattern subset. It compiles
  patterns once, splits each request path once, and scans the small route table;
  this is simpler and preserves registration order for ambiguous overlaps, but
  does not inherit Go's tree complexity or conflict rejection. The route-count
  cost must be measured on the migrated application before choosing a trie.
  See the Go team's [routing design](https://go.dev/blog/routing-enhancements)
  and [routing tree source](https://go.dev/src/net/http/routing_tree.go).
- **Tokio:** asynchronous `TcpListener::accept` yields instead of blocking,
  and connection tasks can be scheduled independently. Tokio tasks may move
  between runtime threads, so their captured state must be owned and `Send`.
  VJ adopts async socket ownership and owned messages, while keeping the
  non-thread-safe interpreter behind one actor-like owner. See
  [Tokio TCP listener](https://docs.rs/tokio/latest/tokio/net/struct.TcpListener.html),
  [Tokio task spawning](https://tokio.rs/tokio/tutorial/spawning), and
  [Tokio shared-state guidance](https://tokio.rs/tokio/tutorial/shared-state).
  Tokio's bounded `mpsc` queue blocks producers when capacity is full, which
  provides the backpressure needed between connection tasks and the single VJ
  owner. Tokio's bounded `mpsc` and fair asynchronous
  [`Semaphore`](https://docs.rs/tokio/latest/tokio/sync/struct.Semaphore.html)
  provide capacity-based backpressure. Hyper 1's server guide uses
  per-connection HTTP/1 services and
  leaves connection scheduling to the application; this fits the selected
  separation between protocol handling and VJ callback ownership. See
  [Hyper's HTTP/1 server guide](https://hyper.rs/guides/1/server/hello-world/)
  and [Tokio bounded channels](https://docs.rs/tokio/latest/tokio/sync/mpsc/fn.channel.html).
  Hyper documents that HTTP/1 builder defaults can change between releases,
  so keep-alive, header limits, and timeouts must become explicit VJ-owned
  configuration and contract tests rather than implicit dependencies. See the
  [Hyper HTTP/1 builder reference](https://docs.rs/hyper/latest/hyper/server/conn/http1/struct.Builder.html).
- **Tower and Axum:** Tower models request handling as an owned request
  transformed into a future, while layers construct composable wrappers around
  services. Axum applies this model to async handlers and response conversion.
  VJ's `Handler` and `Middleware` use the same composition shape at the
  language-library boundary; the chain is constructed once before serving, so
  each request only traverses the wrappers. This supports request IDs, logging,
  and security policy without mutable response-writer state. Each middleware
  adds one wrapper call per request, a cost that must be measured in the real
  workload. See Tower's [`Service`](https://docs.rs/tower/latest/tower/trait.Service.html)
  and [`Layer`](https://docs.rs/tower/latest/tower/layer/trait.Layer.html),
  and Axum's [`Handler`](https://docs.rs/axum/latest/axum/handler/trait.Handler.html).

This choice avoids calling a mutable VM from an I/O worker and avoids blocking
one thread for every idle socket. It adds event-queue traffic, request/response
ownership transfers, and a single-owner VM scheduling ceiling. Those costs
must be measured on the fixed VJBlog/Node workload; this design makes no
startup or throughput claim. If profiling later proves the VM owner is the
limiting cost, independent interpreter isolates may be evaluated with explicit
state-partitioning semantics.

## Boundaries and invariants

- Tokio owns listeners and connection tasks; the VJ runtime owns VJ objects,
  closures, globals, and task state.
- Cross-thread messages contain owned transport data and stable request/task
  identifiers, never pointers into the interpreter or managed heap.
- A request handler runs on exactly one interpreter owner at a time. A
  response completes at most once and cannot outlive its request context.
- Every accepted request reaches one terminal outcome: a validated HTTP
  response, a protocol/transport failure, or cancellation. Failures remain
  distinguishable from successful responses.
- The host applies explicit header/body limits, read/write deadlines,
  connection limits, and keep-alive rules. Defaults are part of the public
  server contract and must be tested.
- Shutdown is idempotent and bounded. Listener closure precedes draining;
  active requests receive cancellation before forced connection closure.
- Streaming transfers apply backpressure. Buffering is bounded and cannot
  grow without relation to configured limits.
- User code is statically checked before the listener binds or any request is
  accepted.

## Rejected designs

- **Port each `_net_*` operation:** this preserves the legacy primitive ABI and
  its hidden coupling instead of defining a stable service boundary.
- **Move the interpreter into Tokio worker tasks:** the current interpreter,
  heap, globals, and task arena have one owner and are not `Send`; adding locks
  around them would not define safe VJ concurrency semantics.
- **Block one native thread per connection:** idle connections would consume
  native thread resources, and this does not match the Node comparison target.
- **Keep the old Express server as an adapter:** it would retain the legacy
  transport/runtime interface as a permanent second owner.
- **Buffer every request and response without limits:** VJBlog includes media
  transfer paths, so unbounded buffering changes memory behavior and can make
  resource use unsafe.

## Replacement sequence

1. **Partially implemented prerequisites:** the replacement engine now
   supports nominal struct construction and read access through static
   checking, HIR, CFG, and runtime values. The [struct value contract](vj-struct-value-semantics-decision-2026-09-28.md)
   records its current restrictions. The first `Handler`, `Request`,
   `Response`, header, and server configuration types are declared in
   `std.http` and checked at the host ABI. Request contexts, cancellation,
   streaming bodies, and configurable transport policy still need design.
2. **Implemented scheduler boundary:** the executable driver runs async
   `main`, waits for typed host-task completions, invokes owner-retained VJ
   callbacks, roots callback tasks until completion, and returns callback
   values or failures to the host. Callback work inherits the root cancellation
   scope. Callback arguments and task results cross the boundary as
   session-independent host DTOs and are materialized against linked types on
   the interpreter owner. Callback events carry opaque registration IDs, and
   release events drop retained closure roots. Integration tests exercise an
   async callback that suspends on a host task, returns through the host, and
   releases its registration. Cold-source and validated artifact tests cover
   async entry execution. The default process host now has an HTTP event
   producer; other asynchronous I/O services remain unimplemented.
3. **Implemented event bridge and initial HTTP path:** async producers and the blocking interpreter
   owner share a bounded queue with backpressure, timed receive, draining
   close, and rejection after close. Tests cover capacity blocking/release,
   close with a blocked producer, draining, and invalid capacity. A CLI
  integration test sends a real TCP request through ordinary `vj run` and
  validates status, content type, and body. This smoke test does not prove
  protocol parity or lifecycle behavior. A second ordinary-process test
  executes HTTP → VJ callback → awaited SQLite query → HTTP response, proving
  the shared host-service owner can wake the single VJ interpreter owner after
  an async database operation while the route closure retains its database
  capability. Explicit deadlines, admission
   limits, disconnect cancellation, streaming, and graceful shutdown remain.
4. **Pattern router implemented:** `std.httpRouter` owns method/path dispatch
   in VJ and supports named single-segment `:parameter` patterns. `serve`
   compiles each route into path segments before accepting requests; request
   dispatch splits the path once and compares against the compiled route list.
   A pattern that is strictly more specific because it has a literal where
   another has a parameter wins. Overlapping patterns that are incomparable
   retain registration order, matching the selected Express migration rule.
   A handler receives extracted parameters as an owned typed array. The
  ordinary CLI process test verifies query preservation, parameter extraction,
  literal-over-parameter precedence, registration-order resolution for
  ambiguous patterns, and 404 behavior. `serveWithMiddleware` composes typed
  wrappers once before serving; declarations are outermost-first and wrap
  matched routes and router-generated 404 responses. The ordinary CLI process
  test verifies wrapper order and 404 coverage. Multi-segment wildcards,
  percent decoding, method-not-allowed responses, and VJBlog migration remain.
5. Add differential Node/VJ contract tests for readiness, health, JSON reads,
   errors, concurrent requests, keep-alive, cancellation, body limits, file
   streaming, and shutdown. Count only responses whose status, headers, and
   body pass the shared oracle.
6. Run the fixed ordinary `vj run vjblog/api.vj` cold-source and validated
   artifact benchmarks only after equivalent behavior passes. Retain the
   design only while the measured runtime satisfies the per-metric gate; if
   the single-owner queue is the bottleneck, re-evaluate the scheduler and
   isolation model from profiles.
7. Delete the legacy Express server and its transport owners after the
   replacement path passes behavioral and performance acceptance.

## Current status

The HTTP/1 transport and VJ-owned compiled route-pattern table now run through the
ordinary executable path. The
reusable bounded event bridge uses Tokio semaphore permits for async producer
backpressure and a condition variable for timeout-capable receives on the
interpreter owner. One lazily started process-wide Tokio runtime supervises
HTTP server tasks; HTTP no longer creates a private thread, runtime, or event
queue per server. A CLI process test proves a captured VJ handler can receive
an owned request DTO, match a path separately from its query, return a
structured response, and produce a 404 on an unmatched path. It does not prove
protocol parity, failure-path lifecycle, workload equivalence, or performance.
The executable driver keeps an async root task alive,
dispatches host callback events on the interpreter owner,
drives async callback tasks that suspend, and reports their outcomes to the
host. Callback arguments and host-task results cross threads as `HostValue`
DTOs and are materialized against linked ABI layouts and expected types on the
interpreter owner. Callback events carry only opaque registration IDs; release
events balance retained closure roots, while top-level function callbacks
require no heap root. Tests cover nominal struct conversion, wrong-type
rejection, callback success after suspension, callback release, propagated
host failure, unavailable event sources, cancellation during wait,
cold-source/validated artifact async entries, and ordinary CLI HTTP requests
for exact routes, dynamic parameters, literal precedence, ambiguous registration
order, and 404. Middleware composition is covered through ordinary `vj run`:
outermost-first wrappers affect both successful routes and generated 404s. The
HTTP server has no graceful-shutdown or cancellation
contract yet. The default replacement standard library is missing 11 modules
directly imported by VJBlog/Express; using the legacy standard library exposes
465 unresolved names. Neither
observation is an HTTP performance profile. VJBlog startup, request
correctness, and all replacement performance metrics remain `Unknown`.
