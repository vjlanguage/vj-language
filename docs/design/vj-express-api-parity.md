# Express API parity

Checked against the VJ source on 2026-12-07. This inventory compares Express behavior with `vj_packages/backendBoot` and `std.http`. VJ exposes typed applications, routers, requests, responses, and Tasks. It does not expose callable JavaScript Express objects.

## Reference versions

| Component | Reference |
| --- | --- |
| Express | 5.3.0 |
| Router | 2.3.0 |
| path-to-regexp | 8.4.2 |
| Node.js | 26.13.0 |
| body-parser | 2.4.0 |
| finalhandler | 2.1.1 |
| iconv-lite | 0.7.3 |
| qs | 6.17.1 |
| mime-types and mime-db | 3.0.2 and 1.54.0 |

The Express documentation links below describe the rolling 5.x line. The source links pin the tested package versions. Router implementation details can differ from features listed in the Express API reference.

## Implemented and qualified behavior

| Area | VJ behavior | Current qualification |
| --- | --- | --- |
| Application and routing | Ordered `use()` middleware and mounted routers/apps, route patterns, parameter callbacks (single names and arrays), method matching, automatic HEAD and OPTIONS, route error handling, asynchronous Task rejection forwarding, typed error metadata, JSON-compatible original error records, setting lookup through `get(name)`, and ordered `listRoutes()` inspection | 126 TCP routing cases, 5 direct `app.handle` cases, and 22 registration cases pass in source and VJP modes. Error comparison covers 30 Express cases and 6 VJ-specific cases in both modes, including SQLite effects, async Task rejection, original error metadata, and finalhandler projection. |
| Request helpers | Raw request target through `url()` and `originalUrl()`, header lookup, query parsing, proxy-aware host and address values, content-type checks, negotiation, ranges (including `range(size)` with Express's no-combine default), freshness, XHR projection, chunked request trailers, and HTTP protocol version fields | Request, context, and extended-query suites pass in source and VJP modes. The context request oracle confirms overlapping byte intervals remain separate by default. The trailer oracle includes wire fragmentation and duplicate fields. HTTP/1.0 version projection is covered in source and VJP modes. |
| Body parsers | JSON, raw, text, and URL-encoded parsers with type selection, limits, verification, revivers, and inflation | 86 TCP parser cases pass in each mode. They include gzip, deflate, Brotli, Zstandard, GBK, Shift-JIS, Windows-1251, and malformed input. |
| Responses | Buffered and live response helpers, informational-response `Task<void>` completion with callback overloads, response trailers, `type()` / `contentType()`, JSON and JSONP, built-in validators, custom ETag callbacks with the Express body/encoding signature, redirects, cookies, negotiation, attachments, binary writes and `send(Bytes)`, backpressure, transfer completion callbacks, Latin-1 header values, typed array overloads for `set`, `header`, and `append`, and string/array header lookup | The response oracle compares all 67 cases in source and VJP modes, including string-versus-array lookup shape, singleton and empty arrays, append transitions, `hasHeader()`, each raw field value for regular header arrays and `Set-Cookie`, and Express's rejection of array-valued `Content-Type`. The live TCP suite compares binary `send(Bytes)` against Express `send(Buffer)` and checks body bytes, content type, content length, and ETag. It also awaits generic 1xx, 100 Continue, 102 Processing, and 103 Early Hints completion callbacks before sending 200; both source and VJP runs match Express's callback order and raw status sequence. The suite also verifies chunked trailers, replacement on repeated `addTrailers()`, duplicate trailer fields, omission with fixed Content-Length and an undeclared direct `end(body)`, declared trailer framing, 205 direct `end()` bodies, and rejection of `Trailer` with fixed-length, 204, 304, or HEAD framing. It covers Early Hints without lowercase `link`, the `Expect: 100-continue` handshake, and exactly one `Connection: close` header on both buffered and streaming responses. The live header oracle confirms `café` is emitted as Latin-1 and a `雪` header follows the same 500 error-middleware path as Express. |
| File responses | Static serving, `ResponseDraft.sendFile()` / `download()` overloads, directory lookup, dotfiles, ranges, conditional requests, and callback completion | 56 Node comparison cases pass in source and VJP modes, including unnamed downloads, `download(path, options)`, and named downloads. A fixed 789 ms fixture confirms that file ETags use the same millisecond timestamp as Express. |
| Views and application state | Typed settings, locals, mount metadata and `onMount()` callbacks, engine registration, render locals, view-root lookup, and cache controls | 39 view cases pass in each mode, including nested and repeated mount callbacks, no-locals `app.render()` / `res.render()` with application/request locals, and distinct missing-setting versus explicit JSON null behavior. |
| MIME lookup and validators | Extension and charset lookups, custom ETag callbacks, and sub-second file metadata | 1,280 lookups pass in each mode. Custom ETag tests match Express's `(body, encoding)` callback; file ETags preserve the fixture's millisecond timestamp. |
| Consumer behavior | HTTP startup, bound host selection, Node-shaped `Server.address()` values, live `Server.listening()` state, shutdown, and extracted package source payload | Express and VJ source/VJP live TCP cases return the same `localhost` address and family (`::1`, `IPv6`), and each reported port matches its listener. Lifecycle tests cover address availability while listening and clearing after close. Startup cleanup, in-flight shutdown, package HTTP, and extracted payload consumer checks pass. |
| Nullable lookup compilation | Optional JSON and generic lookups preserve present values and distinguish absence from JSON null | 165 semantic commands pass on the compiler built for this continuation. |

The latest full differential run is under `docs/plan/evidence/vj-express-api-parity-2026-12-07/error-metadata-reflection/full-api-acceptance-json-optional-final-20261207/manifest.json`; it records 29/29 passing lanes on native ARM64 ReleaseFast+LLVM, covering source and VJP execution. This run includes both async error lanes, finalhandler metadata, all 67 response oracle cases, buffered `app.handle(Request)` and live TCP comparisons for binary `send(Bytes)` against Express `send(Buffer)`, awaited informational-response callbacks, body parsers, mounted apps, nullable lookups, and runtime lifecycle. The focused dynamic JSON serializer doctest passes 663 assertions, including JSON object projection for `std.jsonValue.JsonValue::Object`; the full ReleaseFast compiler and standard-library package build also passes. The VJBlog API and migration consumers compile against the updated `Response` type (`docs/plan/evidence/vj-express-api-parity-2026-12-07/buffered-send-bytes/vjblog-consumer-build.log`), and the C++ prepared/response adapter doctest targets pass (`docs/plan/evidence/vj-express-api-parity-2026-12-07/buffered-send-bytes/cpp-response-doctests.log`). Earlier focused source/VJP TCP, routing, mount-path, listener-address, lifecycle, nullable lookup, and request-target evidence remains under the dated directories referenced by the prior acceptance manifests.

The latest response and file method overload checks are under `acceptance/response-overloads-20261206/` and `acceptance/response-methods-20261206/extension-methods/`.

## Remaining differences by size

The application, routing, request, response, file, parser, and view cases listed above are covered by their qualified workloads. The remaining differences below are typed API shape gaps or Node runtime contracts.

### Express application and Router API shape differences

| API | Difference |
| --- | --- |
| `app` and `Router` values | Express applications are callable functions and expose the lazily created `app.router`. VJ applications and routers are typed `Router` values with explicit `handle(Request)` and `asHandler()`. The router behavior is available directly on the application, but callable JavaScript values, the `app.router` property, and prototype extension are absent. |
| Express factory exports | Express exports a callable `express()` function with `Router`, `json`, `raw`, `text`, `urlencoded`, and `static` factory properties. VJ exposes `createApp()` / `createRouter()` and typed `json()`, `raw()`, `text()`, `urlencoded()`, and `staticFiles()` package functions; the middleware behavior exists, but the callable factory object and `express.Router` property do not. |
| `app.listen(...args)` | Express forwards every `http.Server.listen` overload and returns the Node server. VJ exposes `listen(port)`, `listen(port, host)`, `listen(ServerConfig)`, and `listenOn(ServerConfig)`, returning typed `Server`. Host names such as `localhost` resolve during bind, and `Server.address()` returns the actual bound IP, `IPv4`/`IPv6` family, and port in Node's address shape. Unix-domain paths, backlog and callback forms, and the full Node server object remain absent. |
| Named HTTP method helpers | Router and Route expose named helpers for Node HTTP methods, including WebDAV, UPnP, subscription methods, `QUERY`, and `DELETE`. `M-SEARCH` is named `mSearch`; all helpers take a typed middleware value. Multiple route handlers use `onGroup()` / `HandlerGroup`, rather than Express's variadic callback arguments and arrays on every named method. The aliases pass the source/VJP contract suite. |
| `use()` and callback groups | VJ implements `use()` for root/path middleware, mounted routers/apps, and `HandlerGroup`; string and `Path` mount forms are available. Express accepts variadic callback arguments and ordinary JavaScript callback arrays. VJ uses a typed `HandlerGroup` for the group form and `Next`/`Outcome` instead of callback arity and special string signals. This is a call-shape difference; the registered middleware and mount behavior is covered by routing and use-call-shape tests. |
| Sub-app mount metadata and event | Express returns `mountpath` as a string or string array and accumulates patterns when an app is mounted more than once; it emits `mount` on the child app with the parent app when attached. VJ's `mountPath(): Path` preserves a single pattern or accumulates repeated mounts as `Path::Alternatives`, and `onMount(listener)` receives the parent when mounted, including nested and repeated mounts. These are typed equivalents rather than JavaScript's string/array union and EventEmitter call shape. `parent()` and `path()` describe the most recently attached parent relationship. The view source/VJP oracle checks callback order, parent identity, nested path projection, and remount behavior. |
| Application parameter registration | Express `app.param(name, callback)` accepts a string or an array. VJ supports both `param(name, callback)` and `param(names, callback)`; the plural `params()` alias also remains available. Parameter callbacks use typed VJ arguments and `Next`/`Outcome`. |
| View render call shape | Express `app.render()` and `res.render()` use callback completion and permit options/callback overloads. VJ `render(name[, locals])` returns `Task<string>` on the application and `Task<Outcome>` on the response; both now have a no-locals overload. Engine callbacks are typed and Node module auto-loading is absent. |
| Request negotiation calls | `req.is()` accepts one candidate or a candidate array. `req.accepts*()` accepts one candidate, an arbitrary-length candidate array, or no argument for the ordered accepted list. Express also accepts separate candidate arguments. VJ's [checked callable admission](../../engine/cpp/include/vj/checked_function_signature_admission.hpp#L83) currently rejects variadic function signatures, so the separate-argument call shape is absent; the array form covers the same candidate sets. |
| Request ranges | `req.range(size[, options])` defaults to no combining. VJ now exposes `range(size)` with that default and `range(size, combine)` for explicit control. `RangeResult` is a typed enum (`Missing`, `Malformed`, `Unsatisfiable`, `Ranges`) rather than Express's `undefined`, `-2`, `-1`, or array with a `type` property. The default and overlapping-range behavior is differentially checked. |
| Response call forms | `ResponseDraft.send(JsonValue)` follows Express string/null/JSON dispatch; `send(Bytes)` follows `send(Buffer)` through both buffered `app.handle(Request)` and a live listener, and retains `sendBytes()` as its explicit binary alias. `redirect(status, url)` matches the Express overload. `set(name, [string])`, `header(name, [string])`, and `append(name, [string])` accept Express header arrays, while `[Header]` remains the typed field-map form. `get(name)` returns `ResponseHeaderValue::StringValue` or `ResponseHeaderValue::ArrayValue`; `getString()` and `getAll()` provide explicit text and field-list projections. `ResponseDraft.sendFile(path[, options])` and `download(path[, name[, options]])` are available when `backendBoot/files` is imported; live transfer completion uses the typed Task callback API. Arbitrary JavaScript header objects remain absent. |
| `req.route` and `req.params` values | Express exposes mutable JavaScript objects and the complete internal Route instance. VJ exposes typed `RouteLookup`, `PathParameter` values, named lookup, and ordered `listRoutes()`; it does not expose JavaScript object mutation or the Router's handler stack. |
| Settings, locals, and revivers | Express settings and locals may contain arbitrary JavaScript values and functions. VJ stores `JsonValue` and registers typed callbacks. JSON revivers do not receive JavaScript `this` or `context.source`. |

### Medium request, response, and error differences

| Contract | Difference |
| --- | --- |
| Error objects | Express error middleware receives the original JavaScript error. `finalhandler` selects a valid 4xx/5xx `status`, then `statusCode`, then the staged response status or 500; it copies `err.headers` when the error supplies a valid status and uses `err.stack` outside production. VJ's `ErrorCause::Original` now projects JSON-serializable VJ records for integer `status`/`statusCode`, headers, and string `stack`; headers apply only with a valid error status. `ErrorResponseMetadata` remains the typed projection for `FrameworkError`, whose valid status takes precedence over its metadata `statusCode`. JavaScript Error prototypes, non-enumerable properties, and custom `toString()` behavior require JavaScript/Node interop and remain absent. |
| Charset catalog | Zstandard request inflation is implemented and covered. POSIX builds use the host `iconv` catalog after built-in UTF profiles; its aliases and complete character-set coverage differ from `iconv-lite`. Windows currently supports only the built-in profiles. |

### Large Node HTTP differences

| Contract | Difference |
| --- | --- |
| `IncomingMessage` fields and stream | Node provides `complete`, `aborted`, `socket`, `readable`, `setTimeout`, and `IncomingMessage` events (`aborted`, `close`, `data`, `end`, `error`, `pause`, `readable`, `resume`). VJ exposes `httpVersion`, `httpVersionMajor`, and `httpVersionMinor`, then buffers the request entity before dispatch. It has no readable stream, socket capability, lifecycle flags, timeout method, or Node events. |
| `ServerResponse` fields and methods | Node provides Writable/EventEmitter fields and methods including `req`, `socket`/`connection`, `statusCode`, `statusMessage`, `sendDate`, `finished`, `writableEnded`, `writableFinished`, `strictContentLength`, `assignSocket`, `detachSocket`, `setTimeout`, and `close`/`finish` events. VJ provides typed live write/flush/end/destroy, backpressure reporting, header commitment, file transfer, informational responses, and `addTrailers(headers)`. VJ does not provide Node Writable inheritance, those fields/events, socket access, or native socket timeouts. |
| `http.Server` API | Node exposes `address`, `close`, `closeAllConnections`, `closeIdleConnections`, `ref`/`unref`, `listening`, `maxHeadersCount`, `maxRequestsPerSocket`, `headersTimeout`, `requestTimeout`, `timeout`, `keepAliveTimeout`, `keepAliveTimeoutBuffer`, and `listen` overloads. Its events include `checkContinue`, `checkExpectation`, `clientError`, `close`, `connect`, `connection`, `dropRequest`, `request`, and `upgrade`. VJ exposes `address()`, `listening()`, `close()`, `closeWithin()`, and `closed()` on its typed `Server`; it does not expose the remaining methods, properties, events, or timeout controls. HTTP/1.1 close requests now return `Connection: close` and close the socket; keep-alive response headers and timeout policy still differ. Its transport automatically sends 100 Continue for Expect requests, but application code cannot intercept `checkContinue` before buffered request-body dispatch or refuse body admission. |
| Router tracing | Router 2.3.0 publishes request tracing through `diagnostics_channel` (`start`, `end`, `asyncStart`, `asyncEnd`, and `error`). VJ does not provide the Node diagnostics-channel integration. |

### Runtime-scale differences

| Contract | Difference |
| --- | --- |
| JavaScript and npm integration | Express middleware is an ordinary JavaScript function and can depend on Node request/response objects, prototype extensions, or module side effects. VJ cannot execute arbitrary npm middleware or automatically load Node template modules. VJ template engines are registered as typed callbacks. This requires a JavaScript/Node interop runtime; package-level wrappers would not implement the contract. |

## Features outside Express core

Express does not parse cookies or multipart bodies by itself. Applications add packages such as cookie-parser or multipart middleware. backendBoot provides cookie response helpers and multipart parsing through its native HTTP package, but it does not run arbitrary Node middleware. Sessions, compression, and CORS are also external middleware packages rather than Express core APIs.

## Next implementation stages

| Size | Work |
| --- | --- |
| Medium | Support variadic signatures in the checked callable surface; align charset aliases and Windows coverage with `iconv-lite`. |
| Large | Add request streaming and lifecycle state, socket capabilities, Node request/response events, and the remaining `http.Server` timeout/keep-alive API at `std.http`. |
| Runtime-scale | Add JavaScript function objects, Node request/response interop, arbitrary npm middleware, prototype extensions, and Node module-based view loading. This requires JavaScript runtime integration beyond backendBoot. |

## References

- [Express 5.x application API](https://expressjs.com/en/5x/api/application/)
- [Express 5.x request API](https://expressjs.com/en/5x/api/request/)
- [Express 5.x response API](https://expressjs.com/en/5x/api/response/)
- [Express 5.x built-in middleware and factories](https://expressjs.com/en/5x/api/express/)
- [Express 5.x Router API](https://expressjs.com/en/5x/api/router/)
- [Express 5.x routing guide](https://expressjs.com/en/5x/guide/routing/), [middleware guide](https://expressjs.com/en/5x/guide/using-middleware/), [error handling guide](https://expressjs.com/en/5x/guide/error-handling/), and [template engine guide](https://expressjs.com/en/5x/guide/using-template-engines/)
- [Express 5.3.0 application source](https://github.com/expressjs/express/blob/v5.3.0/lib/application.js), [request source](https://github.com/expressjs/express/blob/v5.3.0/lib/request.js), [response source](https://github.com/expressjs/express/blob/v5.3.0/lib/response.js), and [factory source](https://github.com/expressjs/express/blob/v5.3.0/lib/express.js)
- [finalhandler 2.1.1 API documentation](https://github.com/pillarjs/finalhandler/blob/v2.1.1/README.md) and [implementation](https://github.com/pillarjs/finalhandler/blob/v2.1.1/index.js)
- [Router 2.3.0 documentation](https://github.com/pillarjs/router/blob/v2.3.0/README.md), [Router source](https://github.com/pillarjs/router/blob/v2.3.0/index.js), and [route source](https://github.com/pillarjs/router/blob/v2.3.0/lib/route.js)
- [body-parser 2.4.0 documentation](https://github.com/expressjs/body-parser/blob/2.4.0/README.md) and [reader source](https://github.com/expressjs/body-parser/blob/2.4.0/lib/read.js)
- [Node.js 26.13.0 HTTP API](https://nodejs.org/download/release/v26.13.0/docs/api/http.html), [Net API](https://nodejs.org/download/release/v26.13.0/docs/api/net.html), [`lib/_http_server.js`](https://github.com/nodejs/node/blob/v26.13.0/lib/_http_server.js), and [`lib/_http_outgoing.js`](https://github.com/nodejs/node/blob/v26.13.0/lib/_http_outgoing.js)
- VJ implementation: [backendBoot API guide](vj-backend-boot-express-api.md), [streaming contract](vj-express-streaming-contract.md), [std.http types](../../engine/stdlib/std/httpTypes.vj) (unavailable), [Rust response-header validation](../../engine/rust/src/http_response_headers.rs), [C++ response-header validation](../../engine/cpp/include/vj/http_response_headers.hpp), [HTTP transport](../../engine/cpp/src/http_transport.cpp), and [backendBoot source](../../vj_packages/backendBoot/src/)
