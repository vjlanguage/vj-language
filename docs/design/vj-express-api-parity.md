# Express API parity

Checked against the VJ source on 2026-12-06. This inventory compares Express behavior with `vj_packages/backendBoot` and `std.http`. VJ exposes typed applications, routers, requests, responses, and Tasks. It does not expose callable JavaScript Express objects.

## Reference versions

| Component | Reference |
| --- | --- |
| Express | 5.3.0 |
| Router | 2.3.0 |
| path-to-regexp | 8.4.2 |
| Node.js | 26.13.0 |
| body-parser | 2.4.0 |
| iconv-lite | 0.7.3 |
| qs | 6.17.1 |
| mime-types and mime-db | 3.0.2 and 1.54.0 |

The Express documentation links below describe the rolling 5.x line. The source links pin the tested package versions. Router implementation details can differ from features listed in the Express API reference.

## Implemented and qualified behavior

| Area | VJ behavior | Current qualification |
| --- | --- | --- |
| Application and routing | Ordered `use()` middleware and mounted routers/apps, route patterns, parameter callbacks (single names and arrays), method matching, automatic HEAD and OPTIONS, route error handling, asynchronous Task rejection forwarding, setting lookup through `get(name)`, and ordered `listRoutes()` inspection | 126 TCP routing cases, 5 direct `app.handle` cases, and 22 registration cases pass in source and VJP modes. Error comparison covers 30 Express cases and 4 VJ-specific cases in both modes, including SQLite effects. |
| Request helpers | Raw request target through `url()` and `originalUrl()`, header lookup, query parsing, proxy-aware host and address values, content-type checks, negotiation, ranges, freshness, XHR projection, chunked request trailers, and HTTP protocol version fields | Request, context, and extended-query suites pass in source and VJP modes. The trailer oracle includes wire fragmentation and duplicate fields. HTTP/1.0 version projection is covered in source and VJP modes. |
| Body parsers | JSON, raw, text, and URL-encoded parsers with type selection, limits, verification, revivers, and inflation | 86 TCP parser cases pass in each mode. They include gzip, deflate, Brotli, Zstandard, GBK, Shift-JIS, Windows-1251, and malformed input. |
| Responses | Buffered and live response helpers, informational responses, response trailers, `type()` / `contentType()`, JSON and JSONP, built-in validators, custom ETag callbacks with the Express body/encoding signature, redirects, cookies, negotiation, attachments, binary writes, backpressure, transfer completion callbacks, and Latin-1 header values | All 65 response oracle cases pass in source and VJP modes. The live TCP suite emits 103, 102, 100, 110, then 200 in both modes; it also verifies chunked trailers, replacement on repeated `addTrailers()`, duplicate trailer fields, omission with fixed Content-Length and an undeclared direct `end(body)`, declared trailer framing, 205 direct `end()` bodies, and rejection of `Trailer` with fixed-length, 204, 304, or HEAD framing. It also covers Early Hints without lowercase `link` and the `Expect: 100-continue` handshake. The live header oracle confirms `café` is emitted as Latin-1 and a `雪` header follows the same 500 error-middleware path as Express. |
| File responses | Static serving, `ResponseDraft.sendFile()` / `download()` overloads, directory lookup, dotfiles, ranges, conditional requests, and callback completion | 56 Node comparison cases pass in source and VJP modes, including unnamed downloads, `download(path, options)`, and named downloads. A fixed 789 ms fixture confirms that file ETags use the same millisecond timestamp as Express. |
| Views and application state | Typed settings, locals, mount metadata, engine registration, render locals, view-root lookup, and cache controls | 39 view cases pass in each mode, including no-locals `app.render()` / `res.render()` with application/request locals. Missing settings and explicit JSON null remain distinct. |
| MIME lookup and validators | Extension and charset lookups, custom ETag callbacks, and sub-second file metadata | 1,280 lookups pass in each mode. Custom ETag tests match Express's `(body, encoding)` callback; file ETags preserve the fixture's millisecond timestamp. |
| Consumer behavior | HTTP startup, lifecycle, shutdown, and extracted package source payload | Startup cleanup, in-flight shutdown, package HTTP, and extracted payload consumer checks pass. |
| Nullable lookup compilation | Optional JSON and generic lookups preserve present values and distinguish absence from JSON null | 165 semantic commands pass on the compiler built for this continuation. |

The current differential evidence is under `docs/plan/evidence/vj-express-api-parity-2026-12-06/acceptance/full-api-acceptance-20261206/`, with prior nullable lookup and response overload evidence retained under `acceptance/final-20261206/nullable-json/` and `acceptance/response-overloads-20261206/`. The focused native request-target test is retained beside the repair evidence; it exercises the Node-target TCP listener as well as parser admission.

The latest response and file method overload checks are under `acceptance/response-overloads-20261206/` and `acceptance/response-methods-20261206/extension-methods/`.

## Remaining differences by size

The application, routing, request, response, file, parser, and view cases listed above are covered by their qualified workloads. The remaining differences below are typed API shape gaps or Node runtime contracts.

### Express application and Router API shape differences

| API | Difference |
| --- | --- |
| `app` and `Router` values | Express applications are callable functions and expose the lazily created `app.router`. VJ applications and routers are typed `Router` values with explicit `handle(Request)` and `asHandler()`. The router behavior is available directly on the application, but callable JavaScript values, the `app.router` property, and prototype extension are absent. |
| `app.listen(...args)` | Express forwards every `http.Server.listen` overload and returns the Node server. VJ exposes `listen(port)`, `listen(ServerConfig)`, and `listenOn(ServerConfig)`, returning typed `Server`; Unix-domain paths, Node overloads, the callback form, and the full Node server object are absent. |
| Named HTTP method helpers | Router and Route expose named helpers for Node HTTP methods, including WebDAV, UPnP, subscription methods, `QUERY`, and `DELETE`. `M-SEARCH` is named `mSearch`; all helpers take a typed middleware value. Multiple route handlers use `onGroup()` / `HandlerGroup`, rather than Express's variadic callback arguments and arrays on every named method. The aliases pass the source/VJP contract suite. |
| `use()` and callback groups | VJ implements `use()` for root/path middleware, mounted routers/apps, and `HandlerGroup`; string and `Path` mount forms are available. Express accepts variadic callback arguments and ordinary JavaScript callback arrays. VJ uses a typed `HandlerGroup` for the group form and `Next`/`Outcome` instead of callback arity and special string signals. This is a call-shape difference; the registered middleware and mount behavior is covered by routing and use-call-shape tests. |
| Sub-app mount metadata | Express returns `mountpath` as a string or string array. VJ's `mountPath(): Path` preserves a single pattern or `Path::Alternatives`; the type is explicit rather than JavaScript's string/array union. Parent and mount metadata expose the latest mounted relationship. |
| Application parameter registration | Express `app.param(name, callback)` accepts a string or an array. VJ supports both `param(name, callback)` and `param(names, callback)`; the plural `params()` alias also remains available. Parameter callbacks use typed VJ arguments and `Next`/`Outcome`. |
| View render call shape | Express `app.render()` and `res.render()` use callback completion and permit options/callback overloads. VJ `render(name[, locals])` returns `Task<string>` on the application and `Task<Outcome>` on the response; both now have a no-locals overload. Engine callbacks are typed and Node module auto-loading is absent. |
| Request/response call forms | Request negotiation accepts one candidate, a candidate array, or no argument for the ordered accepted list. `ResponseDraft.send(JsonValue)` follows Express string/null/JSON dispatch; `redirect(status, url)` matches the Express overload; `header(name, value)` and `set([Header])` provide typed forms. `ResponseDraft.sendFile(path[, options])` and `download(path[, name[, options]])` are available when `backendBoot/files` is imported; live transfer completion uses the typed Task callback API. Express variadic negotiation, arbitrary JS header maps, and Buffer overloading under `send()` are represented by `[string]`, `[Header]`, and `sendBytes`. |
| `req.route` and `req.params` values | Express exposes mutable JavaScript objects and the complete internal Route instance. VJ exposes typed `RouteLookup`, `PathParameter` values, named lookup, and ordered `listRoutes()`; it does not expose JavaScript object mutation or the Router's handler stack. |
| Settings, locals, and revivers | Express settings and locals may contain arbitrary JavaScript values and functions. VJ stores `JsonValue` and registers typed callbacks. JSON revivers do not receive JavaScript `this` or `context.source`. |

### Medium request, response, and error differences

| Contract | Difference |
| --- | --- |
| Request-target forms | `url()` and `originalUrl()` retain origin-form and absolute-form targets, including an empty query separator, and the received Host field remains intact. HTTP/1.0 requests expose version `1.0` and may omit Host; HTTP/1.1 requests require exactly one Host field. The Node-target parser admits exact `OPTIONS *` only for the OPTIONS method; strict mode, other methods, and asterisk targets with a query remain rejected. The Node-target TCP listener verifies `OPTIONS|*|*` dispatch. |
| Request headers and trailers | `rawHeaders()` and `rawTrailers()` preserve received spelling, duplicate fields, values, and wire order. `headersDistinct()` and `trailersDistinct()` expose lowercase names and all values. `trailers()` matches Node's duplicate merge rules, including Cookie, Set-Cookie, and first-wins fields. These are typed `RequestView` methods on the fully buffered request. |
| Error objects | Express error middleware receives the original JavaScript error, and its default handler honors `status`, `statusCode`, `headers`, and development stack output. VJ error middleware receives `FrameworkError`; the original rejected value is retained as `ErrorCause::Original`, but arbitrary fields and stack are not projected into the final response. |
| Informational response completion | Node accepts a completion callback on `writeInformation`, `writeContinue`, `writeProcessing`, and `writeEarlyHints`. VJ exposes no completion callback; the generic method reports current writable state, which does not identify when the informational bytes finish writing. The three named helpers now return no value, matching Node. |
| Charset catalog | Zstandard request inflation is implemented and covered. POSIX builds use the host `iconv` catalog after built-in UTF profiles; its aliases and complete character-set coverage differ from `iconv-lite`. Windows currently supports only the built-in profiles. |

### Large Node HTTP differences

| Contract | Difference |
| --- | --- |
| `IncomingMessage` fields and stream | Node provides `complete`, `aborted`, `socket`, `readable`, `setTimeout`, and `IncomingMessage` events (`aborted`, `close`, `data`, `end`, `error`, `pause`, `readable`, `resume`). VJ exposes `httpVersion`, `httpVersionMajor`, and `httpVersionMinor`, then buffers the request entity before dispatch. It has no readable stream, socket capability, lifecycle flags, timeout method, or Node events. |
| `ServerResponse` fields and methods | Node provides Writable/EventEmitter fields and methods including `req`, `socket`/`connection`, `statusCode`, `statusMessage`, `sendDate`, `finished`, `writableEnded`, `writableFinished`, `strictContentLength`, `assignSocket`, `detachSocket`, `setTimeout`, and `close`/`finish` events. VJ provides typed live write/flush/end/destroy, backpressure reporting, header commitment, file transfer, informational responses, and `addTrailers(headers)`. VJ does not provide Node Writable inheritance, those fields/events, socket access, or native socket timeouts. |
| `http.Server` API | Node exposes `address`, `close`, `closeAllConnections`, `closeIdleConnections`, `ref`/`unref`, `listening`, `maxHeadersCount`, `maxRequestsPerSocket`, `headersTimeout`, `requestTimeout`, `timeout`, `keepAliveTimeout`, `keepAliveTimeoutBuffer`, and `listen` overloads. Its events include `checkContinue`, `checkExpectation`, `clientError`, `close`, `connect`, `connection`, `dropRequest`, `request`, and `upgrade`. VJ currently has `address`, `close`, `closeWithin`, and `closed`; it does not expose the remaining methods, properties, events, or timeout controls. Its transport automatically sends 100 Continue for Expect requests, but application code cannot intercept `checkContinue` before buffered request-body dispatch or refuse body admission. |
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
| Medium | Align charset aliases and Windows coverage with `iconv-lite`; define typed projection for `statusCode`, error headers, and stack metadata where VJ errors can represent them. |
| Large | Add request streaming and lifecycle state, informational-write completion callbacks, socket capabilities, Node request/response events, and the remaining `http.Server` timeout/keep-alive API at `std.http`. |
| Runtime-scale | Add JavaScript function objects, Node request/response interop, arbitrary npm middleware, prototype extensions, and Node module-based view loading. This requires JavaScript runtime integration beyond backendBoot. |

## References

- [Express 5.x application API](https://expressjs.com/en/5x/api/application/)
- [Express 5.x request API](https://expressjs.com/en/5x/api/request/)
- [Express 5.x response API](https://expressjs.com/en/5x/api/response/)
- [Express 5.x built-in middleware and factories](https://expressjs.com/en/5x/api/express/)
- [Express 5.x Router API](https://expressjs.com/en/5x/api/router/)
- [Express 5.x routing guide](https://expressjs.com/en/5x/guide/routing/), [middleware guide](https://expressjs.com/en/5x/guide/using-middleware/), [error handling guide](https://expressjs.com/en/5x/guide/error-handling/), and [template engine guide](https://expressjs.com/en/5x/guide/using-template-engines/)
- [Express 5.3.0 application source](https://github.com/expressjs/express/blob/v5.3.0/lib/application.js), [request source](https://github.com/expressjs/express/blob/v5.3.0/lib/request.js), [response source](https://github.com/expressjs/express/blob/v5.3.0/lib/response.js), and [factory source](https://github.com/expressjs/express/blob/v5.3.0/lib/express.js)
- [Router 2.3.0 documentation](https://github.com/pillarjs/router/blob/v2.3.0/README.md), [Router source](https://github.com/pillarjs/router/blob/v2.3.0/index.js), and [route source](https://github.com/pillarjs/router/blob/v2.3.0/lib/route.js)
- [body-parser 2.4.0 documentation](https://github.com/expressjs/body-parser/blob/2.4.0/README.md) and [reader source](https://github.com/expressjs/body-parser/blob/2.4.0/lib/read.js)
- [Node.js 26.13.0 HTTP API](https://nodejs.org/download/release/v26.13.0/docs/api/http.html) and [`lib/_http_server.js`](https://github.com/nodejs/node/blob/v26.13.0/lib/_http_server.js)
- VJ implementation: [backendBoot API guide](vj-backend-boot-express-api.md), [streaming contract](vj-express-streaming-contract.md), [std.http types](../../engine/stdlib/std/httpTypes.vj), and [backendBoot source](../../vj_packages/backendBoot/src/)
