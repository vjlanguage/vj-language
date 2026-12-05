# Express response streaming contract for backendBoot

## Decision

Add a component-runtime streaming listener contract for `backendBoot`. Keep
the existing `std.http.Handler = func(Request) -> Task<Response>` and its
buffered response behavior unchanged. The new contract is a separate host
operation because it has a different handler signature, response lifetime, and
completion boundary. The implementation target is the selected C++
`component-runtime` product; this design does not introduce a Node.js runtime.

The feature streams response bodies and files. Request bodies remain fully
collected by the current transport before dispatch.

## Current path and boundary

`std.httpTypes` defines `Handler` as `func(Request) -> Task<Response>` and
`Response` as status, headers, body, and optional file path
([httpTypes.vj](../../engine/stdlib/std/httpTypes.vj#L64)). The host contract
exposes `HttpListenNodeTargets` as a listener taking `HttpHandler`
([compiler_host_contract.hpp](../../include/vj/compiler_host_contract.hpp#L256)).
The component HTTP coordinator reads the listener's handler signature and
registers it with the transport ([component_http_job_coordinator.hpp](../../engine/cpp/include/vj/component_http_job_coordinator.hpp#L566)).

For each request, `submit` decodes an owned request value, roots it during
scheduler admission, and stores the resulting scheduler task and request
identity ([component_http_job_coordinator.hpp](../../engine/cpp/include/vj/component_http_job_coordinator.hpp#L667)).
`settle_request` waits for the task, reads one complete response value, calls
`HttpTransport::respond`, and marks the request complete
([component_http_job_coordinator.hpp](../../engine/cpp/include/vj/component_http_job_coordinator.hpp#L800)).
The coordinator enumerates task and input roots while entries are live
([component_http_job_coordinator.hpp](../../engine/cpp/include/vj/component_http_job_coordinator.hpp#L244)); completed entries are later reaped
([component_http_job_coordinator.hpp](../../engine/cpp/include/vj/component_http_job_coordinator.hpp#L301)).

`HttpTransport` owns the uWS response pointer and the connection's body/file
state on its owner thread ([http_transport.hpp](../../engine/cpp/include/vj/http_transport.hpp#L44), [http_transport.cpp](../../engine/cpp/src/http_transport.cpp#L278)).
It dispatches after collecting the request body. Its abort callback discards
the connection and notifies the coordinator, which cancels the request scope
([http_transport.cpp](../../engine/cpp/src/http_transport.cpp#L492), [component_http_job_coordinator.hpp](../../engine/cpp/include/vj/component_http_job_coordinator.hpp#L757)).
Buffered `respond` validates headers, opens files, and writes the final
representation with `tryEnd` ([http_transport.cpp](../../engine/cpp/src/http_transport.cpp#L894), [same file](../../engine/cpp/src/http_transport.cpp#L1023)).

The current `backendBoot` response helpers produce `Outcome::Respond(Response)`;
file helpers return `Response.filePath` metadata
([response.vj](../../vj_packages/backendBoot/src/response.vj#L390), [files.vj](../../vj_packages/backendBoot/src/files.vj#L236)).
That model has no incremental commit or transfer completion callback. The
legacy `VjHttpResponseSink` is an exactly-once buffered commit abstraction and
is not the component coordinator's response path
([vj_http_execution_frame.hpp](../../include/vj/runtime/vj_http_execution_frame.hpp#L274)).

## Public VJ contract

Add VJ types in the shared HTTP type module and expose a distinct listener
function from `std.http`:

```vj
export struct Exchange {
    request: ExpressRequest,
    response: ExpressResponse,
}

export struct ExpressRequest {
    raw: Request,
    exchangeToken: int,
}

export struct ExpressResponse {
    exchangeToken: int,
}

export type StreamingHandler = func(Exchange) -> Task<void>

export func listenExpress(config: ServerConfig, handler: StreamingHandler) -> Task<Server>

impl ExpressRequest {
    func res() -> ExpressResponse
}

impl ExpressResponse {
    func req() -> ExpressRequest
    func status(code: int) -> ExpressResponse
    func setHeader(name: string, value: string) -> ExpressResponse
    func getHeader(name: string) -> string?
    func writeHead(code: int, headers: [Header]) -> ExpressResponse
    func write(chunk: string) -> bool
    func end(body: string) -> bool
    func end() -> bool
    func headersSent() -> bool
    func destroy() -> void
    func sendFile(path: string, options: FileOptions,
                  callback: func(FileTransferResult) -> void) -> bool
    func download(path: string, name: string, options: FileOptions,
                  callback: func(FileTransferResult) -> void) -> bool
}

export enum FileTransferResult {
    Completed,
    Failed(int, string),
    Aborted,
}
```

These are proposed VJ signatures, not existing APIs. The exchange token is an
opaque, per-request capability in practice: callers obtain it from an admitted
exchange and must not construct or retain it outside that exchange. Both
backreferences use the same token; no global current-request state is used.
The token is validated against the live coordinator entry, including its
listener and transport request identity. Recycled request-table slots must not
make a stale token valid again; use a monotonically assigned exchange ID (or a
slot plus generation) rather than exposing a C++ pointer.

`backendBoot` should expose an explicit streaming entry point and adapt its
dispatch context to carry this exchange. Existing `ResponseDraft` helpers keep
their buffered return behavior. Streaming response helpers should be methods
on the live response façade; they stage header/status changes until commitment
and perform body operations through the new host calls. This keeps
`Outcome::Respond(Response)` callers source-compatible.

## Host contract additions

The highest currently assigned host identity is
`HttpListenNodeTargets = 126` ([compiler_host_identity.hpp](../../include/vj/compiler_host_identity.hpp#L133)).
Reserve IDs from 127 upward; do not renumber existing identities.

| ID | Proposed identity | Host signature shape | Purpose |
| ---: | --- | --- | --- |
| 127 | `HttpListenExpress` | `(HttpServerConfig, HttpStreamingHandler) -> Task<HttpServerHandle>` | Start the streaming listener using the existing request-target mode and server lifecycle. |
| 128 | `HttpResponseWriteHead` | `(HttpExchangeToken, Int, HttpHeaders) -> Bool` | Validate and commit status plus final headers. |
| 129 | `HttpResponseWrite` | `(HttpExchangeToken, String) -> Bool` | Queue/write one response chunk; false means the exchange is no longer writable or the transport rejected the operation. |
| 130 | `HttpResponseEnd` | `(HttpExchangeToken, String) -> Bool` | End once, optionally with a final body chunk. |
| 131 | `HttpResponseHeadersSent` | `(HttpExchangeToken) -> Bool` | Read actual commitment state. |
| 132 | `HttpResponseDestroy` | `(HttpExchangeToken) -> Void` | Close the connection without attempting another HTTP response. |
| 133 | `HttpResponseSendFile` | `(HttpExchangeToken, String, String, HttpFileCallback) -> Bool` | Stream a file; empty download name means sendFile, nonempty name sets attachment disposition; invoke callback once at transfer terminal. |

Add `HttpStreamingHandler`, `HttpExchangeToken`, and `HttpFileCallback` to the
compiler host type contract, with structural shapes matching the VJ types
above. `HttpStreamingHandler` is `func(Exchange) -> Task<void>`;
`HttpFileCallback` is `func(FileTransferResult) -> void`. These host identities
are component-runtime source intrinsics, admitted only on the current checked
component path. The coordinator must bind them in its lifecycle dispatch and
`ComponentHttpValues` must construct the `Exchange` value with the request and
its exchange token. Existing `HttpListenNodeTargets` continues to accept only
`HttpHandler` and continues producing buffered `Response` values.

The host operations execute on the component scheduler owner. For a listener
using the reactor, transport commands are sent to the transport owner; the
transport must publish transfer completion back onto the coordinator's
`HostLoop` before invoking a VJ callback. No uWS response pointer or borrowed
VJ string crosses the owner boundary. Strings/headers/chunks are copied or
moved into transport-owned command records before host calls return.

## Transport behavior

Extend `HttpTransport` with stream operations keyed by the existing transport
request ID. A connection record gains staged status/headers, `headers_sent`,
`ended`, `aborted`, `destroyed`, an owned pending-chunk queue, an optional file
stream and slice, and one transfer completion callback. All uWS operations run
on the owning loop. The reactor command variant must carry owned data and
preserve command order per request.

- `setHeader` and `status` update staged state only. `writeHead` validates
status/headers, emits them once, and changes `headersSent` to true.
- The first nonempty `write` commits staged headers and sends chunked output;
  later writes append ordered chunks. `end(body)` commits if needed, writes the
  optional final chunk, and terminates the response exactly once. Empty `write`
  does not terminate the response.
- Use uWS `write` for unknown-length chunks and resume queued output through
  `onWritable`; it automatically selects chunked transfer encoding on first
  write ([HttpResponse.h](../../src/vendor/uWebSockets/src/HttpResponse.h#L459)).
  Use the existing `tryEnd`/known-length path for files where length is known.
- Preserve current HEAD and no-body status policy: suppress bytes but complete
  the response with correct bodyless framing. Existing request parsing already
  records HEAD and buffers the request body ([http_transport.cpp](../../engine/cpp/src/http_transport.cpp#L501)).
- A file open/stat failure before headers commit reports `Failed` to the VJ
  callback, allowing backendBoot error middleware/final handling to choose a
  response. Once headers or file bytes are committed, any read/write failure
  closes the connection; it cannot be replaced by a second status/body.
- The sendFile/download callback fires once after all file bytes have been
  accepted and the response has ended, or once with a failure/abort result.
  Callback execution is scheduled on the component owner, never called from a
  socket callback on a foreign thread.

## Scheduler and resource lifetime

Do not equate handler Task settlement with response completion. Today
`settle_request` marks the request complete immediately after `respond` accepts
the buffered result. The stream path needs separate state on the coordinator
request record:

```text
handler_state: pending | fulfilled | rejected | cancelled
response_state: uncommitted | committed | ended | destroyed
transport_state: active | completed | aborted
pending_file_callbacks: count
```

Keep the request record and its `ComponentOwnedValue` root while any handler
task, response operation, file transfer, or file callback remains active. Keep
the handler task root through its settlement; retain each `HttpFileCallback`
VJ function value in the coordinator request record until callback invocation
has been scheduled and its callback task has settled. Include those callback
values in `enumerate_collection_roots`. Once callback and handler tasks settle,
the response is ended/destroyed, and transport reports terminal completion or
abort, mark the request completed and reap it at the existing safe collection
boundary. This preserves the current delayed reap behavior around GC snapshots.

When the client aborts, mark the exchange aborted before cancelling the
scheduler scope. Cancel the handler and outstanding file transfer, deliver
`Aborted` once to each registered file callback where the API contract requires
it, and ignore later writes/end calls. Do not retire the coordinator record
until cancellation cleanup and callback scheduling have released its roots.
Use the existing `onAborted` notification and `cancel_scope` path as the
starting point; it already handles aborts during scheduler admission
([component_http_job_coordinator.hpp](../../engine/cpp/include/vj/component_http_job_coordinator.hpp#L757)).

During listener drain, stop admission as today. Graceful drain retains active
stream output and callbacks until they complete. At the configured deadline,
cancel remaining exchange scopes, destroy open connections, settle callbacks
as aborted, and only then release their roots and listener resources.

## Dispatch and finalhandler semantics

The new adapter should reuse `backendBoot`'s ordered normal/error middleware
dispatch. It must retain the current continuation rules (`Continue`, route
skip, router exit, and `Fail`) and async Task scheduling; it must not translate
middleware completion into an implicit response before the dispatch chain has
had its normal final step. Current dispatch collapses fallthrough to a buffered
404 and errors to buffered response values ([dispatch.vj](../../vj_packages/backendBoot/src/dispatch.vj#L603)); the streaming adapter replaces only that final materialization.

- A normal fallthrough with no committed response runs default final handling
  and returns 404.
- A rejected handler or `next(error)` enters registered error middleware. If
  the chain finishes with an error and headers are not sent, write the selected
  error status/body. Unhandled internal errors use the existing generic 500
  response policy.
- If an error reaches final handling after `headersSent`, destroy the
  connection. Never attempt a second response.
- If the dispatch chain completes normally after `headersSent` but before
  `end`, final handling destroys the connection rather than fabricating a
  second terminal response. If a live handler remains pending, retain the
  exchange until it ends, aborts, or the listener's drain deadline expires.
- `next()` remains meaningful after a response write, as in Express middleware
  flow; later attempts to mutate committed headers or write after end fail as
  response operations. A late `next(error)` after commitment follows the
  destroy rule above.

## Qualification plan

Use paired Node/Express reference cases and VJ source cases on the real
component-runtime HTTP listener. Drive both with a raw TCP client so the checks
observe commitment, chunk framing, completion ordering, and connection close,
not just method return values. Put fixtures beside the existing
`tests/express/*Reference.cjs` and `.vj` suites; no Node runtime is added to the
VJ product.

The decisive cases are:

1. `status`/`setHeader` leave `headersSent` false; `writeHead` makes it true;
   multiple writes preserve byte order; `end` emits the final chunk once.
2. `req.res().req()` and `res.req().res()` identify the same exchange across
   mounted middleware and an async suspension.
3. Fallthrough without commitment gets a 404 final response; a thrown/rejected
   handler reaches error middleware and produces one response.
4. Existing file transfers stream exact bytes; sendFile and download callbacks
   run once, after final bytes, with success. Missing file reports a precommit
   error and reaches error middleware/callback.
5. A file/read failure after commitment closes the TCP connection without a
   second status line. Calling `next(error)` after a chunk has the same
   connection-destroy result.
6. Disconnect while a handler or transfer is pending cancels the scope, does
   not write to the dead socket, and releases request, callback, and exchange
   roots only after cleanup. Drain deadline closes a deliberately unfinished
   response and settles its retained callbacks.

Run existing buffered `std.http` and backendBoot response/file tests unchanged
as regression coverage for API preservation. Record each result against the
C++ product, listener mode, and test workload; this design is not a Node.js
runtime or a claim of whole-Express API parity.
