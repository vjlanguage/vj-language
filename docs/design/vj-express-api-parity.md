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
| Application and routing | Ordered middleware, mounted applications and routers, route patterns, parameter callbacks, method matching, automatic HEAD and OPTIONS, route error handling, asynchronous Task rejection forwarding, setting lookup through `get(name)`, and ordered `listRoutes()` inspection | 126 TCP routing cases, 5 direct `app.handle` cases, and 22 registration cases pass in source and VJP modes. Error comparison covers 30 Express cases and 4 VJ-specific cases, including SQLite effects. |
| Request helpers | Raw request target through `url()` and `originalUrl()`, header lookup, query parsing, proxy-aware host and address values, content-type checks, negotiation, ranges, freshness, and XHR projection | Request, context, and extended-query suites pass in source and VJP modes. |
| Body parsers | JSON, raw, text, and URL-encoded parsers with type selection, limits, verification, revivers, and inflation | 86 TCP parser cases pass in each mode. They include gzip, deflate, Brotli, Zstandard, GBK, Shift-JIS, Windows-1251, and malformed input. |
| Responses | Buffered and live response helpers, `type()` / `contentType()`, JSON and JSONP, built-in validators, custom ETag callbacks with the Express body/encoding signature, redirects, cookies, negotiation, attachments, binary writes, backpressure, and transfer completion callbacks | 62 TCP response cases pass in source and VJP modes; live response and header comparisons also pass in both modes. |
| File responses | Static serving, downloads, directory lookup, dotfiles, ranges, conditional requests, and callback completion | 48 Node comparison cases pass in source and VJP modes. A fixed 789 ms fixture also confirms that file ETags use the same millisecond timestamp as Express. |
| Views and application state | Typed settings, locals, mount metadata, engine registration, render locals, view-root lookup, and cache controls | 37 view cases pass in each mode. Missing settings and explicit JSON null remain distinct. |
| MIME lookup | Extension and charset tables from the pinned dependencies | 1,280 lookups pass in each mode. |
| Consumer behavior | HTTP startup, lifecycle, shutdown, and extracted package source payload | Startup cleanup, in-flight shutdown, package HTTP, and extracted payload consumer checks pass. |
| Nullable lookup compilation | Optional JSON and generic lookups preserve present values and distinguish absence from JSON null | 165 semantic commands pass on the compiler built for this continuation. |

The current continuation evidence is stored under `docs/plan/evidence/vj-express-api-parity-2026-12-06/acceptance/continued-api-full-20261206`. The earlier native transport suites remain under `acceptance/final-20261206`; they were not rerun after the parser-only keyword identifier change.

## Remaining differences by size

The documented Express application, routing, request, response, file, parser, and view behaviors used by the typed VJ package are covered by the qualified suites above. The remaining differences below are API shape gaps or Node runtime contracts.

### Small API shape differences

| API | Difference |
| --- | --- |
| Method aliases | Express Router generates a named method helper for every method in the pinned Node `http.METHODS` list. VJ exposes common helpers and generic `on(method, path, handler)`, which registers the other methods with the same dispatch behavior. |
| `req.route` and `req.params` shapes | Express exposes JavaScript objects with the complete Route instance and parameter map. VJ exposes typed `RouteLookup`, `PathParameter` values, and named parameter lookup; it does not expose mutable JS objects or the Router's internal handler stack. |
| Settings, locals, and revivers | `get(name)` overload is implemented, but VJ settings and locals are `JsonValue`/string values with explicit typed callback registries. They cannot hold arbitrary JavaScript values or functions. JSON revivers also do not receive JavaScript `this` or `context.source`. |
| Application object surface | Express applications are callable functions, and `app.router` exposes the lazily created Router instance. VJ uses one typed `Router` value for app and router operations, with explicit `handle(Request)` and `asHandler()` calls. |

### Medium request, response, and error differences

| Contract | Difference |
| --- | --- |
| Request-target forms | `url()` and `originalUrl()` retain the raw origin-form or absolute-form target, including an empty query separator; the received Host field remains intact. Asterisk-form targets are still rejected by the Node-target listener. |
| Request headers and trailers | `RequestView.rawHeaders()` preserves the received header spelling, duplicate fields, values, and wire order. VJ does not yet expose Node `headersDistinct` or request trailers. |
| Error objects | Express error middleware receives the original JavaScript error, and its default handler honors `status`, `statusCode`, `headers`, and development stack output. VJ error middleware receives `FrameworkError`; the original rejected value is retained as `ErrorCause::Original`, but arbitrary fields and stack are not projected into the final response. |
| Charset catalog | POSIX builds use the host `iconv` catalog after built-in UTF profiles. Its aliases and coverage differ from `iconv-lite`; Windows currently supports only the built-in profiles. |

### Large Node HTTP differences

| Contract | Difference |
| --- | --- |
| Incoming request stream | Node exposes an `IncomingMessage` readable stream, socket, HTTP version, request events, trailers, `complete`, and `aborted` state. VJ collects the body before dispatch and passes a typed request value. |
| Outgoing response stream | Node exposes a Writable `ServerResponse` with EventEmitter events, socket access, trailers, informational responses, and writable lifecycle methods. VJ has live write/flush/end/destroy operations and backpressure reporting, but not Node inheritance, events, socket access, trailers, or informational responses. |
| HTTP server | Express `app.listen(...args)` delegates to `http.Server.listen` and returns a Node server. VJ accepts a port or `ServerConfig` and returns a typed server with address, close, deadline close, and closed operations. Node listen overloads, server events, timeout configuration, keep-alive controls, and the rest of `http.Server` remain absent. |
| Router tracing | Router 2.3.0 publishes request tracing through `diagnostics_channel` (`start`, `end`, `asyncStart`, `asyncEnd`, and `error`). VJ does not provide the Node diagnostics-channel integration. |

### Runtime-scale differences

| Contract | Difference |
| --- | --- |
| JavaScript integration | Express applications and middleware are JavaScript functions with mutable prototypes and Node request/response objects. VJ cannot execute arbitrary npm middleware or prototype extensions. Express can load template engines through Node modules; VJ engines are registered as typed callbacks. |

## Features outside Express core

Express does not parse cookies or multipart bodies by itself. Applications add packages such as cookie-parser or multipart middleware. backendBoot provides cookie response helpers and multipart parsing through its native HTTP package, but it does not run arbitrary Node middleware. Sessions, compression, and CORS are also external middleware packages rather than Express core APIs.

## Next implementation stages

| Size | Work |
| --- | --- |
| Small | Add named method aliases when source compatibility benefits application code; generic method registration already covers their routing behavior. |
| Medium | Decide whether applications need a structured error status/header/stack projection and add raw request metadata where Node compatibility requires it. |
| Large | Implement request streaming, Node-style request and response events, and the complete server API at the `std.http` boundary. |
| Runtime-scale | Add JavaScript function objects, Node request/response interop, arbitrary npm middleware, and Node module-based view loading. This requires JavaScript runtime integration beyond backendBoot. |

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
- [Node.js 26.13.0 HTTP API](https://nodejs.org/api/http.html)
- VJ implementation: [backendBoot API guide](vj-backend-boot-express-api.md), [streaming contract](vj-express-streaming-contract.md), [std.http types](../../engine/stdlib/std/httpTypes.vj), and [backendBoot source](../../vj_packages/backendBoot/src/)
