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
| Application and routing | Ordered middleware, mounted applications and routers, route patterns, parameter callbacks, method matching, automatic HEAD and OPTIONS, route error handling, and asynchronous Task rejection forwarding | 126 TCP routing cases, 5 direct `app.handle` cases, and 22 registration cases pass in source and VJP modes. Error comparison covers 30 Express cases and 4 VJ-specific cases, including SQLite effects. |
| Request helpers | Header lookup, query parsing, proxy-aware host and address values, content-type checks, negotiation, ranges, freshness, and XHR projection | Request, context, and extended-query suites pass in source and VJP modes. |
| Body parsers | JSON, raw, text, and URL-encoded parsers with type selection, limits, verification, revivers, and inflation | 86 TCP parser cases pass in each mode. They include gzip, deflate, Brotli, Zstandard, GBK, Shift-JIS, Windows-1251, and malformed input. |
| Responses | Buffered and live response helpers, JSON and JSONP, built-in validators, typed custom ETag callbacks, redirects, cookies, negotiation, attachments, binary writes, backpressure, and transfer completion callbacks | Response, view, live TCP, and native HTTP suites pass for the recorded ARM64 macOS build. |
| File responses | Static serving, downloads, directory lookup, dotfiles, ranges, conditional requests, and callback completion | 48 Node comparison cases pass in source and VJP modes. A fixed 789 ms fixture also confirms that file ETags use the same millisecond timestamp as Express. |
| Views and application state | Typed settings, locals, mount metadata, engine registration, render locals, view-root lookup, and cache controls | 37 view cases pass in each mode. Missing settings and explicit JSON null remain distinct. |
| MIME lookup | Extension and charset tables from the pinned dependencies | 1,280 lookups pass in each mode. |
| Consumer behavior | HTTP startup, lifecycle, shutdown, and extracted package source payload | 7 of 7 consumer checks pass in source and VJP modes. |
| Nullable lookup compilation | Optional JSON and generic lookups preserve present values and distinguish absence from JSON null | 165 semantic commands pass. |

The evidence is stored under `docs/plan/evidence/vj-express-api-parity-2026-12-06/acceptance/final-20261206`. The evidence records the binary identity and execution mode for each lane.

## Remaining differences by size

### Small API differences

| API | Difference |
| --- | --- |
| `app.get(name)` | Express reads a setting with the one-argument overload. VJ exposes `settingValue(name)` and `setting(name)`. `get(path, handler)` registers a route. |
| Method aliases | VJ provides common verb helpers and generic `on(method, path, handler)`. It does not generate a convenience method for every value in Node's `http.METHODS`. |
| Custom ETag callback | VJ `etagWith` receives one byte value. Express passes the body and encoding to its configured ETag function. |
| Router inspection | Router 2.3.0 implements `router.listRoutes()` and diagnostics-channel events. backendBoot does not expose those Router package features. They are source features, not documented Express API requirements. |

### Medium request and response differences

| Contract | Difference |
| --- | --- |
| Original request target | `Request` stores split path and query fields. `Context.originalUrl` reconstructs them. It loses an empty trailing `?`, a raw fragment, and the original absolute-form target. The Node listener replaces the received Host value with the absolute target authority. Node 26.13.0 preserves the absolute target in `req.url` and the received Host header. |
| Other request-target forms | The Node-target listener accepts origin-form and HTTP or HTTPS absolute-form targets. It rejects asterisk-form targets. |
| Request headers | VJ exposes typed header name and string values. It does not expose Node's `rawHeaders`, `headersDistinct`, raw header order, or trailer fields. |
| Header values | The VJ response API accepts scalar strings. Node's `setHeader` also accepts numbers and arrays of values. Scalar Latin-1 strings and rejection above U+00FF match the tested Node wire behavior. |
| JSON values and callbacks | VJ uses `JsonValue` and typed callbacks. It has no JavaScript object prototypes, function-valued JSON fields, reviver receiver, or reviver `context.source` argument. |
| Charset catalog | POSIX builds use the host `iconv` catalog after the built-in UTF profiles. The catalog and aliases do not exactly match iconv-lite. Windows builds currently have only the built-in profiles. |

### Large Node HTTP differences

| Contract | Difference |
| --- | --- |
| Incoming request | Node exposes an `IncomingMessage` readable stream, events, socket, HTTP version, trailers, `complete`, and `aborted` state. VJ collects the request body before dispatch and exposes a typed request value. |
| Outgoing response | Node exposes a Writable `ServerResponse` with EventEmitter events, socket access, trailers, and informational response methods. VJ provides a live response handle with write, flush, end, and destroy operations. It does not implement Node inheritance or the complete event and informational-response API. |
| Listener | Express `app.listen(...args)` delegates to `http.Server.listen` and returns a Node server. VJ accepts a port or `ServerConfig` and returns a typed server with address and close operations. It does not expose all Node listen overloads, server events, timeout controls, or keep-alive controls. |
| JavaScript integration | Express applications are callable functions with mutable prototypes. VJ handlers use typed functions and Tasks. Applications cannot execute arbitrary Node middleware, mutate Express prototypes, or load Node view modules by package name. VJ view engines require explicit registration. |

## Features outside Express core

Express does not parse cookies or multipart bodies by itself. Applications add packages such as cookie-parser or multipart middleware. backendBoot provides cookie response helpers, but it does not run arbitrary Node middleware.

## Next implementation stages

| Size | Work |
| --- | --- |
| Small | Add the missing Router inspection and method conveniences where the VJ type system can represent them. Keep `settingValue` as the explicit settings getter unless method overloading can preserve `get(path, handler)` without weakening package admission. |
| Medium | Preserve the exact request target through transport and dispatch. Then add the missing Node header projections and response header value forms. |
| Large | Add request streaming, Node-style request and response events, and server lifecycle controls at the std.http boundary. |
| Runtime-scale | Support callable JavaScript apps, Node middleware, mutable Express prototypes, and automatic Node view-module loading. This requires JavaScript runtime integration beyond backendBoot. |

## References

- [Express 5.x application API](https://expressjs.com/en/5x/api/application/)
- [Express 5.x request API](https://expressjs.com/en/5x/api/request/)
- [Express 5.x response API](https://expressjs.com/en/5x/api/response/)
- [Express 5.x built-in middleware and factories](https://expressjs.com/en/5x/api/express/)
- [Express 5.x Router API](https://expressjs.com/en/5x/api/router/)
- [Express 5.3.0 application source](https://github.com/expressjs/express/blob/v5.3.0/lib/application.js), [request source](https://github.com/expressjs/express/blob/v5.3.0/lib/request.js), [response source](https://github.com/expressjs/express/blob/v5.3.0/lib/response.js), and [factory source](https://github.com/expressjs/express/blob/v5.3.0/lib/express.js)
- [Router 2.3.0 documentation](https://github.com/pillarjs/router/blob/v2.3.0/README.md), [Router source](https://github.com/pillarjs/router/blob/v2.3.0/index.js), and [route source](https://github.com/pillarjs/router/blob/v2.3.0/lib/route.js)
- [body-parser 2.4.0 documentation](https://github.com/expressjs/body-parser/blob/2.4.0/README.md) and [reader source](https://github.com/expressjs/body-parser/blob/2.4.0/lib/read.js)
- [Node.js 26.13.0 HTTP API](https://nodejs.org/api/http.html)
- VJ implementation: [backendBoot API guide](vj-backend-boot-express-api.md), [streaming contract](vj-express-streaming-contract.md), [std.http types](../../engine/stdlib/std/httpTypes.vj), and [backendBoot source](../../vj_packages/backendBoot/src/)
