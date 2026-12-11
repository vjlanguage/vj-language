# backendBoot live response contract

`backendBoot` uses `std.http.listenLiveNodeTargets` on the C++ component runtime.
The existing buffered `std.http.Handler` and `Response` remain available to
consumers that return a complete response descriptor.

## Ownership and lifetime

`std.httpTypes.ResponseHandle` is a process-local capability containing one
exchange token. `LiveHandler` is `func(Request, ResponseHandle) -> Task<void>`.
The transport owns the native connection on its reactor thread. The component
coordinator retains request roots and pending transfers until the handler,
transport, and transfer callbacks settle. A disconnect delivers an aborted file
transfer result before retiring the request scope.

For live listeners, `Request.bodyStream` is admitted with the request headers and
the handler starts before the entity ends. `readRequestBodyChunk()` returns each
available chunk and an empty `Bytes` value at EOF; `readRequestBody()` consumes
the remaining entity into one value. Zero-length `Content-Length` requests also
resolve as EOF. The ordinary buffered `Handler` path continues to dispatch with
a completed body snapshot. `backendBoot` body parsers collect the live stream
before invoking downstream middleware, matching Express parser ordering.

These are typed Task operations, not Node `IncomingMessage` objects. Node
`Readable` methods and events, socket access, completion/abort fields, and
request timeout methods remain outside this contract.

## Public operations

`std.http` exposes `liveWriteHead`, `liveWrite`, `liveWaitDrain`, `liveEnd`, `liveHeadersSent`,
`liveDestroy`, `liveSendFile`, known-length `liveSend`, and
`liveWriteInformation` and `liveAddTrailers`. Informational responses do not commit
final response headers or prevent a later final response. Response trailers are
written in the terminal chunk when the response uses chunked encoding; repeated
calls replace the pending trailer fields. A direct `end(body)` infers
`Content-Length` and omits pending trailers unless a `Trailer` header is
present; the declared header selects chunked framing. An explicit
`Content-Length` keeps fixed framing and omits pending trailers. A declared
`Trailer` header cannot be combined with an explicit `Content-Length`, status
204/304, or a HEAD response without explicit chunked framing. Node leaves 205
body-capable for direct `end()` calls; Express `send()` applies its 205 empty-body
rule before reaching the transport. A false write result indicates
backpressure and does not mean queued bytes were discarded. `waitForDrain()`
returns a `Task<void>` for the next writable notification after that false
result. A premature response close cancels the request-scoped wait; the handler
does not continue after the await. Bytes carry binary
payloads. Invalid host input returns an error so uncommitted failures reach error
middleware.

`ResponseDraft` provides staged status and headers, immediate send helpers,
`writeInformation`, `writeContinue`, `writeProcessing`, `writeEarlyHints`,
`writeHead`, `flushHeaders`, `write`, `writeBytes`, `waitForDrain`, `endBody`, `endBytes`,
`sendBytes`, `headersSent`, and `destroy`. After commitment an error closes the
response instead of replacing its status or headers. An explicit
`Outcome::Respond(Response)` remains a buffered descriptor.

File completion returns `TransferResult { status, httpStatus, error,
headersSent }`: status 0 means completion, 1 failure, and 2 abort.
`sendFileLive` and `downloadLive` adapt that result to a typed optional callback.
Callbacks observe actual transfer completion rather than descriptor creation.

## Host boundary

Host operation 127 is the live listener; 128–133 cover header commitment,
write/end, commitment state, destruction, and file transfer. Operation 134 sends
a known-length byte response. Operation 135 computes byte-oriented SHA1 base64
for entity tags. Operation 136 sends an informational response, and operation
190 waits for the next live-response writable notification. Typed nominal contracts are declared in
`include/vj/compiler_host_contract.hpp` and implemented by the component HTTP
coordinator and transport. Operations 182 and 183 read one body chunk or collect
the remaining request body.

## Wire behavior and qualification

The live listener accepts Node-style printable origin-form and HTTP or HTTPS
absolute-form request targets.
The ordinary std.http listener retains its strict target admission policy.
Live responses support chunked and fixed-length framing, HEAD/bodyless status
handling, explicit Date, repeated Set-Cookie, Latin-1 header bytes, backpressure,
file ranges, connection closure, and disconnect completion.

The paired Node reference and native transport evidence is retained in
`docs/plan/evidence/vj-express-api-parity-2026-12-06/acceptance`.
The tested scalar Latin-1 string header matches Node over TCP. Both reject a
string header value above U+00FF. The typed VJ header API does not accept Node's
numeric or array header values.
Node socket events and stream lifecycle, trailers, and all http.Server overloads
remain outside this interface. See the [API inventory](vj-express-api-parity.md)
for the complete remaining differences.
