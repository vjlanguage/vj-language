# backendBoot HTTP application API

backendBoot exposes Express-style application composition through typed VJ APIs.
The documented package runtime runs services on the native VJ runtime. The maintained Node host adapter loads VJ source or a compiled VJP and exposes `host.createApplication(factoryFunctionName)` to turn a named VJ application factory into a callable app with stable lazy `app.router`. This is a method on a loaded host; the package does not export a zero-argument `express()` function at its root.

## Applications and routers

`createApp()` creates an application scope. `createRouter()` creates a reusable
router. Register middleware in order, mount routers or applications, and acquire
a listener separately from constructing the application.

`use()` recursively flattens direct and nested callback arrays and mounts through
typed `HandlerGroup` and `Path` overloads. `route(path)` retains one registration
position while methods and callbacks are added. `Path` also represents regular
expressions and ordered alternatives. The Router API uses VJ Tasks and explicit
`Next` actions instead of JavaScript callback arity.

`Router.get(name)` reads a setting; `Router.get(path, handler)` registers a GET
route. `settingValue(name)` is the explicit JSON-valued form. `listRoutes()`
returns route and mount registrations in order, expands path alternatives,
deduplicates methods, and reports automatic `HEAD` for GET routes.
`Route` and `Router` also provide named helpers for Node's HTTP methods,
including WebDAV, UPnP, and subscription methods. Named verbs accept variadic
callbacks and nested arrays; Router verbs also accept `Path`. `delete()`
registers DELETE, `mSearch()` registers `M-SEARCH`, and `onGroup()` accepts a
typed handler group. Registration is incremental, so valid entries before an
invalid callback remain registered. Empty or invalid callback lists throw the
exported `TypeError { name, message }` VJ value.

Applications provide `set` / `setting` and the explicit typed alias
`settingValue`, `enable` / `disable`, `enabled` /
`disabled`, JSON `locals` / `local`, `onMount`, `parent`, `path`, and
`mountPath` / `mountTarget`. `mountPath()` returns the single mounted `Path`,
or `Path::Alternatives` containing all patterns when an application is mounted
repeatedly. `mountTarget()` identifies the most recent mount operation. Parent
relationships are `ParentApplication::Root` or
`ParentApplication::Mounted(Application)`. Mount callbacks receive the parent.
Custom trust and query callbacks use `trustProxyWith` and `queryParserWith`.
JSON replacement uses `jsonReplacerWith` or `jsonReplacerFields`.
Custom response validators use `etagWith` with a typed byte callback or
`etagWithEncoding` with the Express `(body, encoding)` shape. The encoding is
`EtagEncoding::Missing` for normal generated response tags because Express
buffers a body before invoking the callback.
`settingValue(name)` returns `JsonValue?`: `null` means the setting is absent,
while `JsonValue::Null` is a present setting whose value is JSON null.

For final error responses, `ErrorResponseMetadata` and
`withErrorResponseMetadata(context, metadata)` provide typed projections for
`statusCode`, headers, and development stack text. A valid `FrameworkError.status`
takes precedence over `statusCode`; otherwise a valid `statusCode` takes precedence
over the staged response status. Metadata headers are applied only with a valid
error status. For `ErrorCause::Original`, JSON-serializable VJ records are serialized
and inspected for integer `status` or `statusCode`, header values, and a string
`stack`. Error headers are applied only when the record supplies a valid 4xx or 5xx
status. Function-valued object properties follow `JSON.stringify`: they are
omitted from objects and become `null` inside arrays, so unrelated callable
fields do not prevent valid error metadata from being read. JavaScript Error
prototypes, non-enumerable properties, and custom `toString()` methods are
outside the typed runtime surface. The exported backendBoot `TypeError` supports
typed VJ catch by name and message; it is not a native JavaScript Error object.

## Request and response views

```vj
import { createApp, Body, Context, Next, Outcome } from "backendBoot"
import body from "backendBoot/body"
import { request } from "backendBoot/contextRequest"
import { response } from "backendBoot/response"
import { JsonValue } from "std.jsonValue"

async func createItem(context: Context, _next: Next) -> Outcome {
    match request(context).body() {
        Body::Json(value) => { return response(context).status(201).json(value); },
        _ => { return response(context).status(400).json(JsonValue::String("JSON body required")); },
    }
}

async func main() -> int {
    let app = createApp().useMiddleware(body.jsonParser()).post("/items", createItem)
    let server = await app.listen(3000)
    let _ = await server.closed()
    return 0
}
```

`request(context)` provides routing context, the application, the raw request
target through `url()` and `originalUrl()`, parsed body,
structured `query()`, scalar/segment parameters, and `route()` metadata.
`httpVersion()`, `httpVersionMajor()`, and `httpVersionMinor()` expose the
received HTTP version. HTTP/1.0 requests can omit `Host`; HTTP/1.1 requests
require one valid `Host` field.
`queryPairs()` is the ordered flat query projection. Header lookup handles
case-insensitive names and Referer/Referrer aliases. Proxy-aware host, hostname,
protocol, secure state, IP chains, and subdomains read the current application's
settings. Named proxy networks and CIDRs are supported. Negotiation helpers
cover media types, charsets, encodings, and languages; range and freshness
helpers use the same request metadata. `rawHeaders()` returns Node's alternating
header-name/header-value sequence with received casing, duplicate fields, and
wire order. `headersDistinct()` returns lowercase names with arrays of received
values in duplicate order; `headers()` remains the normalized typed header view.
After a chunked request completes, `rawTrailers()` preserves the alternating
wire names and values, `trailersDistinct()` returns lowercase names with all
values, and `trailers()` applies Node's duplicate merge rules. Like the other
request metadata, these are typed `RequestView` methods rather than dynamic
properties on a JavaScript IncomingMessage.
On live requests, `Request.bodyStream` exposes `readRequestBodyChunk()` and
`readRequestBody()` as Task-based typed operations. The first yields arriving
chunks and then an empty `Bytes` EOF marker; the second collects to EOF. A
zero-length `Content-Length` request resolves immediately. Body parser middleware
consumes the stream before it calls downstream middleware, preserving Express's
dispatch order. This API does not expose Node's `Readable`, socket, or event
objects.
`accepts`, `acceptsCharsets`, `acceptsEncodings`, and `acceptsLanguages` accept
one candidate, a candidate array, multiple positional candidates, or no
arguments to return the ordered accepted value list. The positional calls keep
candidate order and use the same negotiated preference rules as Express. A
non-string dynamic positional value raises a framework error through the
application error path instead of attempting an unchecked cast.

`range(size)` preserves separate intervals by default, matching Express's
`req.range(size)` default. `range(size, combine)` controls interval combining
explicitly. The result is a `RangeResult` enum that distinguishes missing,
malformed, unsatisfiable, and successful ranges.

`response(context)` shares status, headers, and request-local values across
middleware. It provides status/header operations, `type()` and `contentType()`, cookies and
signing, redirects, links, Vary, attachments, JSON, JSONP, and content negotiation.
`redirect(url)` defaults to 302; `redirect(status, url)` selects an explicit
status while preserving Express's Location and negotiated response behavior.
`send(JsonValue)` follows Express `res.send()` dispatch: strings are text, null is
an empty response, and other JSON values use the JSON response path.
`header(name, value)` aliases `set`. The `set(name, [string])`,
`header(name, [string])`, and `append(name, [string])` overloads accept header
value arrays; `set([Header])` remains the typed field-map form. Multiple values
remain separate fields through the HTTP transport, including `Set-Cookie`.
`get(name)` returns `ResponseHeaderValue::StringValue` or
`ResponseHeaderValue::ArrayValue` to preserve the value shape supplied to
`set()` or `append()`, and returns `ResponseHeaderValue::Missing` when absent.
`hasHeader(name)` reports staged presence. `getString(name)`
returns the comma-joined field values for code that needs a textual projection;
`getAll(name)` returns each staged field value separately.
`app()` and `req()` expose the corresponding views; `req().res()` returns a view
of the same response state. Application locals and response locals have separate
lifetimes.

## Commitment and streaming

`listen(port)` starts a default listener on `0.0.0.0`. `listen(port, host)`
selects the bind host while retaining the default body limit. Both return a Server
synchronously and support a final listening callback. A synchronous main may
return with the server open. In asynchronous code, await server.ready() for
binding or use the equivalent await app.listen(port).
`listen(ServerConfig)` returns a Server immediately. `listenOn(config)` returns its readiness Task. The host may be an IP literal or a resolvable
host name such as `localhost`.

The returned `Server` exposes `listening()`, `address()`, `close()`,
`closeWithin(milliseconds)`, and `closed()`. `address()` reports the actual
bound IP address, address family (`IPv4` or `IPv6`), and TCP port, matching the
shape of Node's `server.address()` result.

A listener supplies a request-scoped native response handle. `send`, `json`,
`jsonp`, and `end` commit that exchange immediately. `headersSent()` observes
commitment; subsequent header changes fail. Errors after commitment close the
connection instead of replacing bytes already sent.

`writeHead`, `flushHeaders`, and `write` / `writeBytes` stream on live listeners.
Both write methods preserve the underlying writable boolean. When a write returns
`false`, `await waitForDrain()` waits for the next writable notification; on a
Node listener this is the original `ServerResponse` `drain` event. If the
response closes first, the request-scoped wait is cancelled and the handler
continuation does not run.
`endBody` / `endBytes` and `send(Bytes)` / `sendBytes` work in buffered and live
dispatch. `send(Bytes)` uses the same octet-stream default, length, and validator
behavior as Express `send(Buffer)`. `app.handle(Request)` returns text, optional
`bodyBytes`, or a file path; the HTTP transport frames the selected body. Buffered
binary responses are covered by the package source and VJP contract.
`writeInformation(status, headers)`
sends a 1xx response before final headers and returns `Task<void>` that completes
after the informational message is written. `writeContinue`, `writeProcessing`,
and `writeEarlyHints` return the same completion Task, with callback overloads
that run at that completion boundary. `addTrailers(headers)` replaces the pending
response trailers and writes them after the final chunk when the response uses
chunked encoding. An unfinished response
remains open after the handler returns and is still subject to client abort and
server shutdown deadlines.

`handle(Request)` dispatches without a socket and returns a buffered response
value. `write`, `writeBytes`, header commitment, and informational responses
require a live exchange. Returning
`Outcome::Respond(Response)` is the explicit buffered response path; it does not
itself represent a committed socket.

## Parsers

`backendBoot/body` exports JSON, text, raw, and URL-encoded parser factories.
`options(ParserKind)` creates editable typed options for size, media selection,
inflation, charset, verification, strict JSON, revivers, form nesting, parameter
limits, depth, charset sentinels, and numeric entities. Callback selectors use
explicit enum variants.

The parsed `Body` distinguishes unparsed input, a parsed undefined root, JSON,
text, bytes, and forms. Matching middleware parses an entity once across router
mounts. Verification receives the inflated bytes before parsing. JSON duplicate
keys and integer-key traversal are normalized before revivers run.
Inflation supports gzip, deflate, Brotli, and Zstandard. Charset decoding uses
built-in UTF profiles and the host `iconv` catalog on POSIX; Windows currently
has only the built-in profiles.

## Files and views

`backendBoot/files` provides `serveStatic`, `sendFile`, and `download` with typed
option factories. Static middleware handles roots, dotfiles, index and extension
lookup, redirects, fallthrough, cache validators, ranges, and header callbacks.
Files remain binary and transfer through the native file path.
`FileMetadata.modifiedUnixMilliseconds` retains sub-second timestamps for
Node-compatible file ETags; `modifiedUnixSeconds` remains the HTTP-date value.

Import `backendBoot/files` to add `sendFile(path[, options])`,
`download(path[, options])`, and `download(path, name[, options])` to
`ResponseDraft`. With no options, the path must be absolute; a `FileOptions.root`
permits a relative path. Forms without a name use the path's final component as
the attachment filename. These methods return the same `Outcome` as their
package functions.

`sendFileLive` and `downloadLive` return a Task that settles on the actual file
transfer result. `TransferCallback::Invoke` receives completion, failure, or abort
exactly once and may return the next middleware outcome. `TransferCallback::None`
uses the normal result/error path. Precommit failures can enter error middleware;
postcommit failures cannot start another HTTP response.

Register a VJ engine with `engine(extension, callback)`. Configure `views` or
`setViewRoots`, choose `view engine`, and render with application or response
locals. Application rendering supports `render(name[, locals])` as a
`Task<string>` and callback overloads `render(name, callback)` and
`render(name, locals, callback)`. Callback types may accept `(error, html)` or
just `error`; callback overloads return `void`, as Express does. A successful
synchronous engine queues its callback through `std.eventLoop.nextTick`; a
missing-view lookup invokes the error callback synchronously. Response rendering
has the same callback forms. When a response callback is supplied, it controls
whether and how the response is sent.
No-locals rendering uses an empty explicit-local object while preserving
application and request locals. Application locals, request locals, and
explicit render locals merge in that order. View lookup supports ordered roots
and directory indexes. Production view caching, a render's boolean `cache`
override, and `clearViewCache` control lookup caching; rendering output is not
cached. Callback overloads synchronously throw when no default engine is
configured or the selected engine is not registered, before invoking the
callback, as Express does for view construction and module-load failures. On
render errors, a two-argument callback receives `undefined` for html when
Express omits that argument. Detached callback failures scheduled through
`std.eventLoop` are delivered to listeners registered with
`std.process.onUncaughtException`, preserving the thrown VJ value and event
origin. View engines are registered as typed VJ callbacks; Node module-based
engine loading and arbitrary JavaScript callbacks are not supported.

## Coverage

The [API inventory](vj-express-api-parity.md) distinguishes implemented behavior,
qualified workloads, and remaining contracts. The [streaming contract](vj-express-streaming-contract.md)
records the native ownership and completion boundary. Passing selected tests does
not establish JavaScript prototype or complete Node HTTP implementation parity.

Application settings use `setValue`/`settingValue` for JSON values and
`set`/`setting` for strings. Numeric `json spaces` specifies indentation width;
a string supplies the indentation text. `app.locals` includes the live own
settings projection unless explicitly replaced. Request-view `fresh()` and
`stale()` read the current staged response status and validators. The default
transport body limit is 1 MiB and is independent of parser limits; configure
`ServerConfig.maxRequestBodyBytes` for larger accepted requests.
