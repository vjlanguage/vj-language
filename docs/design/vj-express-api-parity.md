# Express 5 API coverage in backendBoot

This inventory records the API gap at baseline commit `ab22042eb1ff4838c54053ab5b4a7727214418ce`, before the current Express-surface implementation batch. It compares the public Express 5 API documented for the 5.x line and the pinned Express 5.3.0 implementation with `vj_packages/backendBoot` and `std.http`. The selected routing semantics (Express 5.3.0, Router 2.3.0, path-to-regexp 8.4.2) have separate evidence in [routing qualification](../plan/evidence/vj-express-completion-2026-12-05/routing/official-research-assessment.md). That qualification does not establish whole-package API parity.

## Status meanings

- **Implemented**, **Partial**, and **Missing** describe the baseline source at the commit above. The implementation progress section records later worktree additions separately.

Names are mapped by purpose, not by spelling. VJ exposes a typed `Router`/`Context`/`Response` API rather than Express's callable JavaScript application, request, and response objects. A generic method may provide the operation even when an Express verb alias is absent; that does not provide the rest of Express's callback or object contract.

## Application API

Implementation anchors: [`application.vj`](../../vj_packages/backendBoot/src/application.vj), [`types.vj`](../../vj_packages/backendBoot/src/types.vj), [`routes.vj`](../../vj_packages/backendBoot/src/routes.vj), and [`dispatch.vj`](../../vj_packages/backendBoot/src/dispatch.vj).

| Express public API | Status | VJ surface and concrete gap |
| --- | --- | --- |
| `express()` / callable app | Partial | `createApp()` and `createAppWithOptions()` make a typed `Router` (`application.vj:145-150`). The result is not a `(req,res,next)` callable handler and has no Express `handle(req,res,next)` contract. `Router.handle(request)` instead returns a `Task<Response>`. |
| `express.Router(options)` | Partial | `createRouter()` / `createRouterWithOptions()` and `RouterOptions` cover case sensitivity, strict routing, and `mergeParams` (`application.vj:151-156`, `types.vj:18`). Router is a VJ value mounted through `mount`, not a callable Express middleware. |
| `app.METHOD(path, ...callbacks)` / `app.all()` | Partial | `get`, `post`, `put`, `patch`, `head`, `options`, `all`, and generic `on(method,path,handler)` are present (`application.vj:63-84`). There is no `delete` or `query` convenience method and no arbitrary callback array/variadic Express calling convention. Generic `on` can register a method by string; that is a registration route, not Express's complete `METHOD` reflection API. |
| `app.use([path], ...middleware)` | Partial | `at`, `atPath`, `atGroup`, `useMiddleware`, and `mount` provide ordered path-prefix middleware and nested routers (`application.vj:86-115`). Handler composition is represented by `HandlerGroup`; Express callback flattening, callable applications/routers, and Node req/res objects are not exposed. |
| `app.route(path)` | Partial | `route` / `routePath` return a `Route` with method registration (`application.vj:49-60`, `application.vj:20-45`). Its method aliases are limited to GET/POST/PUT/PATCH/HEAD/OPTIONS/ALL; it is not Express's full method surface. |
| `app.param(name, callback)` | Partial | `param` / `params` install typed parameter middleware (`application.vj:116-124`). The VJ callback receives typed `ParameterValue` and `Context`; it does not implement Express's `(req,res,next,value,name)` mutation model. The routing evidence separately qualifies selected callback/error semantics. |
| `app.set(name,value)`, `app.get(name)`, `enable`, `disable`, `enabled`, `disabled` | Partial | Baseline `set` and `setting` store string settings; boolean enable/disable helpers were absent. They are stored in `application.vj` and `routes.vj`. `get(name)` is named `setting`; `get(path, handler)` is named `get`. Only `case sensitive routing` and `strict routing` feed router options (`routes.vj:38-63`). Other Express settings such as `trust proxy`, `etag`, `query parser`, `views`, `view engine`, and `x-powered-by` can be stored but have no corresponding effect. Express defaults and boolean/object/function setting values are not represented by this string store. |
| `app.locals` | Missing | The baseline `Application` type has no locals object or accessors. |
| `app.mountpath`, `app.path()`, `req.app` / `res.app` | Partial | Baseline `Application.mountPath`, `mountTarget`, `parentName`, and `Context.application` provide mount metadata and application identity (`types.vj:21-33`, `Context` in `types.vj:31-39`; `routes.vj:3-36`). `mountPath()` returns an empty string for non-pattern targets; no Express `app.path()` composition or `res.app` property exists. |
| `app.on('mount', parent)` | Missing | Mounting attaches parent name/settings and target (`routes.vj:22-27`); there is no event emitter or mount callback. |
| `app.listen(...)` | Partial | `listen(port)` and `listenOn(ServerConfig)` return VJ `Server` (`application.vj:124-132`; `std.http.vj:8-39`). VJ provides explicit address/close lifecycle methods. It does not return Node `http.Server`, accept Express's callback/server overloads, or expose the Node server event/interface contract. |
| `app.engine`, `app.render`, view settings, `res.render` | Missing | Baseline has no engine registry, view lookup/render callback, or Express view-engine integration. |
| `app.router` | Partial | The application is backed by `RouterState` (`types.vj:79-85`, `routes.vj:38-63`), but there is no public Express `app.router` property. |

Express's application settings are individually part of the public API: `case sensitive routing`, `env`, `etag`, `jsonp callback name`, `json escape`, `json replacer`, `json spaces`, `query parser`, `strict routing`, `subdomain offset`, `trust proxy`, `views`, `view cache`, `view engine`, and `x-powered-by`. Only case-sensitive and strict route matching currently affect `backendBoot`; the remaining names do not acquire Express behavior by being accepted as stored strings.

## Request API

VJ request data is split between [`std.httpTypes.Request`](../../engine/stdlib/std/httpTypes.vj), routing [`Context`](../../vj_packages/backendBoot/src/types.vj), and per-request [`RequestState`](../../vj_packages/backendBoot/src/types.vj). Dispatch creates `originalUrl` from `path` plus the raw `query` and maintains `baseUrl` and the mount-relative path ([`dispatch.vj`](../../vj_packages/backendBoot/src/dispatch.vj#L47)).

| Express public API | Status | VJ surface and concrete gap |
| --- | --- | --- |
| `req.method`, `req.path`, `req.baseUrl`, `req.originalUrl`, `req.params` | Partial | `Request.method/path/query`, `Context.baseUrl/originalUrl/parameters` are available (`httpTypes.vj:41-53`; `types.vj:42-50`). Parameters are a typed list accessed through helpers, not Express's mutable object; query is kept raw and is not parsed into `req.query`. Path/base URL/original URL are routing context values, not one Express request object. |
| `req.body` | Partial | Raw `Request.body/bodyBytes` and `multipartParts` exist (`httpTypes.vj:41-61`), but baseline has no parsed-body state or Express-compatible parser middleware. No public `req.body` property is attached to `Request`. |
| `req.app` | Partial | `Context.application` refers to application settings/identity (`types.vj:42-50`). It is not a field on `Request` and cannot be obtained through an Express request object. |
| `req.headers`, `req.get()` / `req.header()` | Partial | `Request.headers` is an array of `{name,value}` (`httpTypes.vj:35-53`). There is no case-insensitive lookup helper, Referrer/Referer aliasing, or header object contract in `backendBoot`. |
| `req.hostname`, `req.host`, `req.protocol`, `req.ip`, `req.ips`, `req.secure`, `req.subdomains` | Partial | `remoteAddress` and `isSecure` are transport fields (`httpTypes.vj:41-53`). Host/protocol/IP-chain/subdomain derivation is absent; secure does not honor Express `trust proxy` or forwarded headers. |
| `req.cookies`, `req.signedCookies` | Missing | No cookie parser/state or signed-cookie verification exists in the baseline. A raw Cookie header can be inspected manually, but that does not provide these APIs. |
| `req.fresh`, `req.stale` | Missing | No conditional request evaluation against response ETag/Last-Modified or status semantics exists at the framework request boundary. |
| `req.route`, `req.res`, `req.xhr` | Missing | Dispatch tracks internal route layers but does not expose an Express route descriptor; Context has no response reference and no X-Requested-With convenience property. |
| `req.accepts`, `req.acceptsCharsets`, `req.acceptsEncodings`, `req.acceptsLanguages` | Missing | No Accept negotiation helpers or best-match behavior. Header access alone is not negotiation. |
| `req.is(type)` | Missing | No MIME/content-type matching helper. Raw `Content-Type` may be in `Request.headers`. |
| `req.range(size, options)` | Missing | No HTTP Range parsing, satisfiable/unsatisfiable result, or combine behavior. |

## Response API

The transport value is [`std.httpTypes.Response`](../../engine/stdlib/std/httpTypes.vj#L64): status, headers, text body, optional local file path, and temporary-file ownership. Backend handlers return this value in `Outcome.Respond` (`types.vj:51-56`; response production in `dispatch.vj:44-45`). This is a response description, not Express's mutable `ServerResponse`-derived object.

| Express public API | Status | VJ surface and concrete gap |
| --- | --- | --- |
| `res.status`, `res.set`, `res.get`, `res.append`, `res.type`, `res.vary` | Partial | A VJ handler can directly choose `Response.status` and construct `Response.headers`; baseline has no chainable mutation/read helpers, MIME extension mapping, append merge rules, or Vary token merge semantics. |
| `res.send`, `res.json`, `res.sendStatus`, `res.end` | Partial | A handler can return a string body or empty body with chosen status/headers. Baseline has no Express body-type dispatch, automatic JSON serialization/content type/length/ETag, status phrase body, or imperative end/write lifecycle. `Response.body` is a string; JSON requires explicit serialization. |
| `res.headersSent`, `res.app`, `res.req`, `res.locals` | Missing | Baseline response is a value returned from a handler, not a request-scoped mutable object; it exposes no response locals, headers-sent flag, app reference, or request reference. |
| `res.cookie`, `res.clearCookie` | Missing | No cookie serialization, signing, expiry/path defaults, or Set-Cookie helper. Callers can manually populate response headers but get no Express cookie behavior. |
| `res.redirect`, `res.location`, `res.links`, `res.format` | Missing | No redirect status/location defaults, URL encoding, Link builder, or Accept-driven format selection. |
| `res.attachment`, `res.download`, `res.sendFile` | Partial | `Response.filePath` and `removeFileAfterOpen` let the transport represent a local file (`httpTypes.vj:64-71`), but there is no Express file transfer API, download filename/content-disposition, root/options handling, range/conditional transfer, or callback/error contract. |
| `res.render` | Missing | No view engine or render pipeline. |
| `res.jsonp` | Missing | No callback-name lookup, JavaScript wrapping/escaping, or JSONP content type. |

## Express built-in middleware and factories

The public Express object exports `Router`, `json`, `raw`, `static`, `text`, and `urlencoded`; the official API describes the five middleware factories and their options. `backendBoot` has no corresponding parser/static factory exports. Existing VJ request and response structures are lower-level transport inputs/outputs, not those middleware functions.

| Express API | Status | VJ surface and concrete gap |
| --- | --- | --- |
| `express.Router(options)` | Partial | `createRouterWithOptions` supports routing option values, but the router is not a Node callback middleware and does not expose Express request/response properties. |
| `express.Route`, `express.application`, `express.request`, `express.response` | Partial | A typed VJ `Route` exists (`application.vj:20-45`), but there is no Express Route constructor or exported prototype object for application/request/response. |
| `express.json(options)` | Missing | No Content-Type-gated JSON parser middleware, size/charset/inflate/strict/reviver/verify behavior, or parser error contract. |
| `express.raw(options)` | Missing | `Request.bodyBytes` is transport-provided bytes, but no Content-Type-gated raw parser middleware, limit/inflate/type/verify behavior or Buffer-shaped `req.body` is exposed. |
| `express.text(options)` | Missing | Raw text can be read from `Request.body`, but no parser middleware or charset/type/limit/inflate/verify semantics. |
| `express.urlencoded(options)` | Missing | No URL-encoded form parser, `extended` nested parsing, parameter-count/depth limits, charset, or body middleware. |
| `express.static(root, options)` | Partial | A file response path exists in transport, but no root-relative path resolution, directory index, extension fallback, dotfile policy, cache/ETag/Last-Modified, redirect, fallthrough, range, or static middleware ordering. |

Multipart data is a transport field (`multipartParts`, `multipartError`), but Express 5 does not export a multipart parser. That field is not an Express built-in API and does not close any of the parser rows above.

## Implementation and qualification

The public modules now include `backendBoot/request`, `backendBoot/contextRequest`,
`backendBoot/response`, `backendBoot/body`, `backendBoot/files`,
`backendBoot/views`, `backendBoot/proxy`, and `backendBoot/mime`.
The typed VJ spelling is separate from the observable Express contract.

| Family | Implemented contract | Qualification |
| --- | --- | --- |
| Application | Boolean settings, JSON application locals, parent/mount metadata and callbacks, view roots, engine registration/inheritance, rendering, production caching and per-render cache override | 28 paired application/view cases in source and VJP |
| Requests | Header aliases, query projection and structured simple/extended parsing, application-aware proxy trust and named/CIDR networks, hostname/protocol/client addresses, subdomains, content-type matching, negotiation, ranges, freshness and XHR | 35 request cases, 13 application-aware request cases, and 52 extended-parser cases in source and VJP |
| Body parsing | JSON/raw/text/form factories, media predicates, bounded gzip/deflate/Brotli inflation, charset decoding, verify hooks, strict JSON, recursive revivers, nested forms and depth/parameter limits | 77 paired TCP cases in source and VJP |
| Buffered responses | Shared status/headers, send/JSON/JSONP, automatic weak/strong ETags and freshness, JSON replacer/escape/spacing, cookies and signing, redirects, content negotiation, links, Vary and attachments | 57 paired TCP cases in source and VJP, including JSONP settings |
| Static files and downloads | GET/HEAD, directory redirects/index/extension lookup, dotfile/fallthrough policies, conditional transfer, range requests, header callbacks, attachment naming and byte-exact files | 48 paired TCP cases in source and VJP |
| MIME lookup | Complete extension and charset tables from the pinned mime-types/mime-db dependency, binary-search lookup and upstream licenses | 1,280 lookup/charset cases in both execution modes |
| Live responses | Exchange-scoped writer, immediate commitment, chunked/fixed-length/binary writes, actual file completion and disconnect handling, default finalhandler | Paired live TCP source/VJP cases and 12 default-handler cases passed; final header-policy qualification follows |
| TCP target admission | backendBoot uses Node-style printable origin-form targets; std.http retains strict default admission | 123 TCP routing cases and five additional direct application cases passed |

Evidence roots are `docs/plan/evidence/vj-express-api-parity-2026-12-06`,
`docs/plan/evidence/vj-express-request-api-2026-12-06`, and the earlier
`vj-express-completion-2026-12-05/response-api` record. A previous producer's
successful lane does not qualify a subsequent native build; final acceptance
records the producer and source snapshot used.

## Open contracts

- Complete live source/VJP and lifecycle qualification, including callback delivery
  before scope retirement, committed failures, backpressure, and default responses.
- Caller-controlled HTTP framing and Date headers still need a complete public
  response policy. Buffered std.http framing remains transport-owned.
- Request bodies are collected before application dispatch. Incoming request
  streams, trailers, and the broader Node socket/event interfaces are not exposed.
- Node's optional Zstandard inflation and iconv-lite's broader legacy charset
  set are not implemented. The codec supports the documented tested UTF-8,
  UTF-16, Latin-1 and Windows-1252 profiles.
- The extended parser additionally covers 52 sparse-array and merge cases against qs 6.17.1. JavaScript
  object prototypes, reviver receiver/source arguments, and arbitrary JavaScript
  values do not have literal counterparts in the typed JsonValue API.
- Asterisk-form and non-HTTP(S) absolute request targets remain outside the
  Node-target listener. The current request value cannot retain a raw fragment,
  an empty trailing query delimiter, or the original absolute target/Host behavior.
- VJ view engines require explicit registration. Node template-module autoload
  and direct reuse of JavaScript middleware/prototypes are not provided.

## Node.js inherited API names and behavioral gaps

Express request/response objects extend Node `http.IncomingMessage` and `http.ServerResponse`; an Express application is also callable and its `listen` delegates to Node HTTP. The following mapping prevents similarly named VJ fields from being read as full Node compatibility.

| Node / Express-facing name | VJ counterpart | Unsupported behavior |
| --- | --- | --- |
| `IncomingMessage.method` | `Request.method` | Node request object lifecycle, socket, HTTP version, trailers, aborted/complete state, and stream events are not exposed. |
| `IncomingMessage.url` | `Request.path` plus `Request.query` | The incoming raw target/original URL object is not preserved as a single Node `url` field. `Context.originalUrl` is reconstructed by dispatch. |
| `IncomingMessage.headers` | `[Header]` | Node's lowercase header map and `rawHeaders`/duplicate-header interface are absent. |
| `IncomingMessage.socket.remoteAddress` | `Request.remoteAddress` | There is no socket object, proxy address chain, or `req.ips` derivation. |
| `ServerResponse.statusCode` | `Response.status` | The VJ value is returned after handler execution; it is not a mutable live server response. |
| `ServerResponse.setHeader/getHeader/writeHead/write/end` | `Response.headers/body` | No incremental header commitment, streaming body writes, flush lifecycle, or mutable Node response methods. The handler returns one response value. |
| `app.listen` / `http.Server` | `Router.listen/listenOn`, `std.http.Server` | A listener capability with address/close operations exists, but the Node server instance, events, timeout/keep-alive controls, and callback argument are not the same API. |

## Recommended implementation order

1. **Make the application settings contract explicit.** Separate settings that change routing/transport behavior from arbitrary metadata. Implement and test setting values that already have owners (`case sensitive routing`, `strict routing`, query parser and proxy trust) before expanding the setting list. This gives request-derived APIs a stable configuration boundary.
2. **Add request projections and negotiation primitives.** Derive `hostname`, `host`, `protocol`, trusted client IPs, parsed query, header lookup, content-type checks and Accept/range results from the current request plus app settings. Keep body parsing middleware as a separate concern; it must not be implied by raw/body fields.
3. **Add response construction helpers around the existing response value.** Cover header/status/type/JSON/send/redirect semantics and method/status handling first. Then add conditional validators and file-transfer behaviors where transport support is sufficient.
4. **Implement body parser factories.** Start with JSON and URL-encoded parsing because they populate the request-state body abstraction. Add raw and text parsers with matching media type, size, charset, inflation and failure behavior; only add options where the documented behavior is supported by current use.
5. **Implement static serving and view engines as separate subsystems.** Static serving owns filesystem lookup and transfer metadata. Rendering requires engine registration, lookup, locals merge and callback/error behavior. Neither should be represented as an option on the current router until those behaviors exist.

This sequence is a dependency recommendation, not a parity claim. The implementation should retain VJ's typed API; each future compatibility milestone should name the Express behavior it maps and qualify observable request/response outcomes against the pinned Node reference.

## References

- [Express 5.x API reference](https://expressjs.com/en/5x/api/), [application](https://expressjs.com/en/5x/api/application/), [request](https://expressjs.com/en/5x/api/request/), [response](https://expressjs.com/en/5x/api/response/), [Express object and built-ins](https://expressjs.com/en/5x/api/express/), and [router](https://expressjs.com/en/5x/api/router/).
- Pinned [Express 5.3.0 `lib/application.js`](https://github.com/expressjs/express/blob/v5.3.0/lib/application.js), [`lib/request.js`](https://github.com/expressjs/express/blob/v5.3.0/lib/request.js), [`lib/response.js`](https://github.com/expressjs/express/blob/v5.3.0/lib/response.js), and [`lib/express.js`](https://github.com/expressjs/express/blob/v5.3.0/lib/express.js).
- VJ boundary: [`std.httpTypes`](../../engine/stdlib/std/httpTypes.vj), [`std.http`](../../engine/stdlib/std/http.vj), and the backendBoot source files listed above.
