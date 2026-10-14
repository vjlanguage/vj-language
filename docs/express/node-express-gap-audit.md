# VJ Express vs Node Express Gap Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Created**: 2026-06-19  
**Status**: Living audit for Stage 9C; several original P0 blockers below are now historical and need to be read as gap-shape notes, not untouched current state  
**Scope**: Commercial readiness gaps between VJ Express and Node Express 5-style product expectations

## Baseline

Primary comparison source:

- Express 5 API reference: https://expressjs.com/en/5x/api/
- Express routing guide: https://expressjs.com/en/guide/routing/
- Express middleware guide: https://expressjs.com/en/guide/using-middleware/
- Express error handling guide: https://expressjs.com/en/guide/error-handling/
- Express static files guide: https://expressjs.com/en/starter/static-files/

Local VJ surfaces inspected:

- `stdlib/express/*.vj`
- `tests/express/*.vj`
- `examples/express/*.vj`
- `docs/express/*.md`
- `docs/stages/stage9c-express-commercial-readiness.md`

## Executive Verdict

VJ Express is still not commercially comparable to Node Express yet, but the diagnosis has changed.

The biggest problem is no longer that the core product shape is fundamentally wrong. Stage 9C has already corrected several of the original architectural blockers:

- canonical route registration now supports direct handlers, with string names pushed down to explicit legacy compatibility paths
- middleware, router-local middleware, mounted error middleware, param handlers, and mounted-router dispatch now run through the real request pipeline instead of JSON route-table demos
- app-level, route-level, and router-level middleware now share the explicit `next()` callback shape on the mainstream API names; the old two-argument auto-continue middleware lane has been removed from the active typed chain
- routers now behave much more like real mini-apps: mounted prefixes, flattened runtime dispatch, typed mount metadata, parent+child param visibility, and mounted error flow are all covered by regression tests
- mounted router request context now also carries an Express-like cumulative `base_url` on the canonical runtime path
- the public surface now also has Express-style route builders via `appRoute(app, path)` and `routerRoute(router, path)`, so multiple method registrations can stay grouped under one route object instead of remaining split across one-off helpers
- compatibility JSON is being demoted toward ingress/mirror state rather than execution truth
- public param-handler registration is now function-only; named param-handler registration has been removed from the source surface

The remaining gap to Node Express is now more product-boundary and semantics-bound:

- route semantics are not yet honestly frozen at the Express 5 compatibility boundary
- built-in middleware surfaces are not yet classified and packaged as a coherent GA tier
- request/response lifecycle is improved but still not yet fully Express-grade
- release documentation, API tiering, and support promises still lag implementation reality

This is still useful compiler/runtime dogfood, but it is not yet a sellable Express-class backend framework.

## Node Express Product Shape

The current Node/Express 5 docs reinforce a very specific architecture and philosophy:

- the default onboarding surface is tiny: `express()` creates an app, and users immediately work through `app.use(...)`, `app.METHOD(...)`, and `app.listen(...)`
- Express describes itself as a routing and middleware framework with minimal built-in functionality; the application is fundamentally a middleware stack, not a large opinionated object model
- middleware is the core execution model, not an add-on: application middleware, router middleware, error middleware, built-in middleware, and third-party middleware all plug into the same request-response chain
- mounted routers are not metadata bags; they are modular middleware-bearing mini-apps that can own routes and local middleware under a mount path
- request/response objects are lifecycle objects in that chain, not passive DTOs or debug payloads

The official docs also lock a few concrete contracts that matter for our next steps:

- the routing guide describes `Router` as a mountable "mini-app"
- the routing guide states parent route params are not visible in sub-routes unless `mergeParams` is enabled
- router param hooks are function registration points, not string-name indirection layers
- the request API exposes a richer `req.route` object than just matched-path text
- the response API defines `res.links(...)` as `Record<String, String | String[]>`, not a string-only helper

Implication for VJ Stage 9C:

- keep `express/mod` thin and onboarding-first
- keep structured runtime truth below that facade
- keep compatibility JSON as a boundary concern, never as the canonical execution model
- keep pushing repeated JSON/string/object contracts into `std/json` instead of teaching each Express subsystem its own mini-rules
- keep environment/bootstrap concerns off the default facade too; Node Express users create an app and compose middleware/routes first, while environment policy remains app configuration rather than aggregate onboarding API clutter
- keep the error lane composable too: one failing error middleware should not automatically collapse the whole pipeline to an opaque generic fallback if later error middleware can still handle the failure
- keep middleware continuation explicit: direct two-argument functions are terminal route handlers, while middleware must participate in the request-response chain with `next()`

## Current Direction Lock

The next commercial-closure steps should follow Node Express philosophy, not cargo-cult its internal implementation.

- Express is product-minimal but contract-strict: the user sees a tiny API, while HTTP semantics such as method dispatch, `OPTIONS`, router mounting, and middleware ordering are still stable and unsurprising
- VJ Express should copy that philosophy exactly: keep `express/mod` small, but move semantics down into the language/runtime/framework core until the public contract is trustworthy
- Internal algorithm parity is not required: VJ may use flattened route tables, typed mount metadata, or a structured route index where useful, as long as the externally visible routing and middleware behavior is coherent
- Router internals should also have one canonical source of truth, just like Express's real stack/layer model has one execution truth:
  - no parallel route shells
  - no dead named-route placeholders
  - no compatibility JSON or debug payload pretending to be runtime state
- This means the next highest-value work is not more metadata plumbing; it is freezing real HTTP/app semantics such as explicit-vs-implicit `OPTIONS`, `HEAD` policy, route API completeness, and honest GA/Beta boundaries
- It also means transport/backend fidelity matters as much as facade shape: if runtime HTTP write paths do not preserve headers, body rules, or method semantics, then even a clean Express-looking API is still not a sellable Express product
- It also means VJ cannot tolerate split read/write semantics in the language layer itself: if handler parameters read from a raw argument path while assignment writes into a different local slot, then Express-style request/response mutation becomes non-deterministic even when the framework API looks correct. Node/Express can assume ordinary JavaScript variable rebinding semantics; VJ Express must earn the same trust by fixing those language/runtime seams directly.
- That point is no longer theoretical: the Stage 9C parameter-rebind fix proved that a language-layer storage split was enough to hide custom HTTP headers from real Express responses until parameter reads/writes were unified again.
- The same rule now explicitly covers array helper semantics too: if `arr[0]` and `_array_get_at(arr, 0)` do not preserve the same typed element/member contract, then Router-as-mini-app state will drift back toward wrappers and compatibility metadata. Node/Express gets helper-vs-direct access consistency "for free" from JavaScript; VJ has to guarantee it in lowering and runtime contracts.
- The same rule also covers module-import semantics now: if `import x from "mod"` parses but default-import alias reads do not preserve the same exported variable/constant truth as named imports or same-module access, then `express/mod` can never be a trustworthy product facade. Node/Express assumes module/member access is boring and deterministic; VJ Stage 9C has to earn that same boringness in the compiler, semantic analyzer, IR builder, and VM.

## Severity Legend

- **P0**: Blocks any honest Express GA/commercial claim
- **P1**: Blocks production support for common web apps
- **P2**: Important parity/quality gap; can ship only if explicitly documented
- **P3**: Nice-to-have or ecosystem parity gap

## P0 Commercial Blockers

### P0-1. Route handlers are strings, not functions

**Express baseline**: route callbacks are real functions; Express supports one callback, multiple callbacks, arrays of callbacks, and mixed callback stacks for a route.

**VJ evidence**:

- `stdlib/express/appRoutes.vj`: canonical `getRoute` stores direct handlers, and app-level string route registration has now been removed from that public surface
- `stdlib/express/router.vj`: routes carry typed route metadata centered on direct handler identity
- `stdlib/express/appServer.vj`: canonical dispatch uses direct handler tables only; the old named route execution fallback has been removed from the Express runtime path
- `stdlib/express/routerCore.vj`: route-core state no longer keeps the old `RouteEntry` compatibility shell or route-level named-handler placeholder fields
- legacy string-handler route registration has been removed from the active Express source and examples

**Why this is bad**:

This is not Express-like. It removes type checking, refactor safety, IDE discoverability, closure capture, local functions, middleware arrays, and direct composition.

**Required fix**:

Canonical API must accept direct handlers:

```vj
app = getRoute(app, "/users/:id", handleUser);
```

String names are no longer a compatibility promise for route registration; the product contract is direct functions only.

### P0-2. Middleware control model is still incomplete relative to Node Express

**Express baseline**: middleware can run code, modify request/response, end the response, or call `next()` to pass control; without ending or calling `next()`, the request hangs.

**VJ evidence**:

- `stdlib/express/middlewareChainCore.vj` now stores direct `next()` middleware handlers as the canonical typed middleware lane
- `stdlib/express/appRoutes.vj::useMiddleware()`, route-level `*WithMiddleware(...)`, and router-level `routerUseMiddleware(...)` now require the explicit `next()` callback shape on the canonical path
- the old two-argument auto-continue middleware storage has been removed rather than kept as a compatibility promise
- main `appServer` request path executes matching middleware before route dispatch
- public onboarding examples now exercise canonical middleware flows through `express/mod` and `listen()`

**Why this is still bad**:

Canonical middleware composition now exists, and the mainstream middleware entrypoints now enforce explicit continuation. The remaining missing piece is not "middleware exists at all"; it is that the final GA contract around built-in middleware composition, middleware arrays, and async/promise-style failure surfaces is not yet frozen and documented.

**Required fix**:

Middleware must be function values with a control primitive equivalent to `next()` and must be executed by the app/router pipeline, not by example-local hand code.

### P0-3. Error pipeline is integrated, but not yet fully Express-grade

**Express baseline**: synchronous handler errors are caught; async/promise errors are routed to `next(err)` in Express 5; error middleware participates in the pipeline.

**VJ evidence**:

- `stdlib/express/appServer.vj` defines `run_error_middleware()`
- `dispatchRequest()` now calls `run_error_middleware()` for not-found, missing route-handler, and missing middleware-handler failures
- `stdlib/express/appRoutes.vj` now exposes typed direct error-handler registration around `HttpError`, `Request`, and `Response`
- route and middleware invocation now expose typed error middleware plus an error-continuation lane, but not the full Express-style `(err, req, res, next)` callback shape
- synchronous explicit `throw` inside direct routes and direct middleware now enters the canonical typed error path, with preserved dispatch diagnostics from the VM boundary
- named dispatch now stays on exported handler globals, so the product story is now cleaner than the earlier module-scan fallback path

**Why this is still bad**:

The main request path now has real error integration, including mounted router error flow, preserved synchronous `throw` classification, continued escalation when one error middleware fails, and a middleware error-continuation lane, but the product contract is still weaker than Express 5. The remaining issue is not absence; it is incomplete semantics around async/promise-style failure surfaces, response-already-sent safety, and final public error-middleware guarantees.

**Required fix**:

Route/middleware invocation must continue to route every synchronous failure into canonical error middleware, and the remaining closure work should focus on response lifecycle safety and eventual async-story honesty.

### P0-4. Historical blocker: Router as mini-app

**Express baseline**: `express.Router()` creates modular mountable handlers; routers support middleware and routes and can be mounted with `app.use()`.

**Current status**:

This was an accurate P0 blocker earlier in Stage 9C, but it is no longer the best description of current reality.

**Current VJ evidence**:

- mounted routers now participate in canonical request dispatch
- router-local middleware, router-local error middleware, and param handlers are regression-covered
- flattened runtime dispatch no longer depends on `sub_routers` compatibility metadata
- typed mount metadata is available through structured app/router helpers
- parent+child params reach mounted handlers and param handlers in the active contract

**Residual gap vs Node Express**:

The remaining router gap is now semantic/product-level rather than architectural: `mergeParams` is intentionally absent, duplicate param-name shadowing now has a deterministic inner-most-wins rule, wildcard/path compatibility promises, and final public mini-app wording still need to be frozen honestly.

### P0-5. Canonical API is split across awkward modules

**Express baseline**: users start with `const app = express()` and call `app.get`, `app.use`, `app.listen`, etc.

**VJ evidence**:

- app creation is in `express/app`
- route registration is in `express/appRoutes`
- listen is in `express/appServer`
- route matching is in `express/router`
- response send helpers are in `express/response`

**Why this is bad**:

This feels like internal architecture leaking into userland. It is not a polished framework API.

**Required fix**:

Provide one coherent public import surface. Internal split is fine, but the user-facing API should not force users to understand it.

### P0-6. Public docs still teach the broken string-handler shape

**VJ evidence**:

- `stdlib/express/README.md` now labels string handlers as a blocker, but still shows them because the implementation has no final API
- Public onboarding examples now use `express/mod`, direct handlers, and `listen()`. Remaining manual-dispatch paths are legacy/prototype or perf-lab scripts, while explicit blocking loops live on `express/appServer`, rather than the default example track.

**Why this is bad**:

Examples are the product. If examples teach string handlers, users will copy a non-product API.

**Required fix**:

Do not call onboarding complete until examples use direct function handlers.

### P0-7. Runtime response lifecycle still needs final Express-grade closure

**Express baseline**: `res.headersSent`, `res.locals`, `res.req`, response termination, and response chaining are part of the response object model.

**VJ evidence**:

- `headersSent(res)` now reads terminal sent-state from the lower runtime/transport reply path instead of a helper-local mirror
- the canonical `Response` struct no longer exposes a stale `sent` value field
- canonical response dispatch now carries minimal request linkage (`request_method`, `request_path`, `request_original_url`, mounted `request_base_url`, matched `request_route_path`)
- `send*` functions still return `bool` send success rather than a richer lifecycle object, but `Response` now carries a nested `req` link in addition to the flat request-context fields

**Why this is bad**:

The worst earlier bug shape is closed, but the response model is still not fully Express-grade. Commercial users need a clearly frozen lifecycle contract, not just an implementation fix for double-send detection.

**Required fix**:

Keep `headersSent(...)` runtime-backed, and finish defining the remaining public lifecycle contract around response linkage, post-send behavior, and any properties VJ deliberately does not promise relative to Node Express. The new response-side request context is a real step forward, and the new nested `res.req` link is the next clean move toward a more object-shaped lifecycle contract.

## P1 Production Web Framework Gaps

### P1-1. Body parsing is not Express-grade middleware

**Express baseline**: built-ins include `express.json()`, `express.raw()`, `express.text()`, and `express.urlencoded()`.

**VJ evidence**:

- request body is a raw string in `Request.body`
- request creation now also exposes parsed native structured bodies as `Request.body_value`
- `getBody()` is the raw-body accessor, `getBodyValue()` is the typed structured-body accessor, and `getJsonBodyValue()` is the JSON-specific convenience accessor
- `jsonBodyParser` is now a canonical middleware that rejects malformed JSON through error middleware
- `urlencodedBodyParser` is now a canonical middleware for flat `application/x-www-form-urlencoded` bodies and rejects malformed percent escapes through error middleware
- `textBodyParser` is now a canonical middleware for `text/plain` bodies
- `rawBodyParser` is now a canonical middleware for `application/octet-stream` bodies using VJ's binary-safe string substrate
- buffered `multipart/form-data` parsing and typed request accessors are GA in `express/request`; Node-style streaming upload middleware, storage adapters, retention policy, and upload validation remain an ecosystem/application boundary

**Required fix**:

VJ Express GA intentionally keeps the smaller flat `application/x-www-form-urlencoded` contract. Bracketed keys stay literal and nested qs-style parsing is deferred to ecosystem middleware. Buffered multipart parsing is GA only for request extraction; streaming uploads, storage, and policy middleware remain outside the core promise.

### P1-2. Static files need cache/range production hardening

**Express baseline**: static files are served by `express.static(root, options)` mounted through `app.use()`.

**VJ evidence**:

- `serveStatic()` / `serveStaticFile()` exist as helper functions
- `staticMiddleware(root)` is now a canonical middleware factory mounted through `useMiddleware(...)`
- app-level path-scoped middleware receives the matched base URL, so `useMiddleware(app, "/assets", staticMiddleware("public"))` serves files relative to `/assets`
- static serving now rejects traversal attempts before reading files and preserves root-boundary checks
- file responses now emit `Content-Length` and weak `ETag` validators, and `If-None-Match` can short-circuit to `304 Not Modified` through the real dispatch path

**Required fix**:

Finish production static-file options such as range requests, `Last-Modified`/mtime validators, streaming, and explicit directory-index policy before calling the static stack fully Express-grade.

### P1-3. Request object is missing many important properties/methods

**Express baseline** includes request properties such as `app`, `baseUrl`, `cookies`, `fresh`, `host`, `ips`, `route`, `signedCookies`, `stale`, `subdomains`, `xhr`, and methods such as `acceptsLanguages()` and `range()`.

**VJ evidence**:

- `Request` has method/path/query/body/headers/params/ip/hostname/protocol/secure/original_url
- missing cookies as first-class request state
- mounted-router `base_url` now exists on the canonical request path
- minimal route linkage now exists as both matched `route_path` and a typed minimal `route` object (`method`, `path`, `direct`) on the canonical request path
- still missing full app/route/res linkage comparable to Express `req.route` + `res.req`
- missing trust-proxy-aware `ips`
- missing language negotiation and range support
- query parsing is manual string scanning and not URL-decoding robustly

**Required fix**:

Define a GA request contract and implement the minimum production subset with tests.

### P1-4. Response object is missing common Express behavior

**Express baseline** includes methods such as `append`, `attachment`, `links`, `sendStatus`, `set`, `status`, `type`, `vary`, plus properties such as `headersSent` and `locals`.

**VJ evidence**:

- VJ has `setStatus`, `setHeader`, `sendText`, `sendJson`, `sendHtml`, `redirect`, `sendFile`, `downloadFile`, `formatResponse`, etc.
- no chaining-style response API
- `Response.locals` now exists as a typed JSON-backed state bag
- `headersSent` is now reliable in the direct helper path
- `links(...)` now exists and supports both single-string and `String[]` relation values
- `sendJson()` now accepts native VJ/JSON values and owns serialization

**Required fix**:

Continue tightening response ergonomics around lifecycle state and chainable helpers if language style allows; structured JSON output is now on the canonical path.

### P1-5. App settings are not Express-compatible enough

**Express baseline** has `app.set`, `app.get(name)`, `app.enable`, `app.disable`, `app.enabled`, `app.disabled`, locals, mountpath, route methods, and app events.

**VJ evidence**:

- `setSetting` / `getSetting` exist on `express/app` and stay off the aggregate facade
- `enable(app, key)` / `disable(app, key)` / `enabled(app, key)` / `disabled(app, key)` now exist on the canonical app surface in `express/app` and sit directly on the native typed settings bag
- `App.locals` now exists as a typed JSON-backed shared state bag
- `enableLogger` / `enableCors` remain feature-specific convenience knobs
- no mount event/path behavior

**Required fix**:

Define supported app settings, keep general boolean settings on the typed settings contract, and document any remaining versioned compatibility behavior.

### P1-6. Route matching is incomplete and partially incompatible

**Express baseline** supports route params, named wildcards, optional segments, regular-expression route paths, route-handler arrays, and `app.route()`.

**VJ evidence**:

- supports `:param`, catch-all `*`, named catch-all `*name`, and some regex-like param handling
- canonical handlers are direct functions, with string-name paths retained only as compatibility lanes
- `appRoute(app, path)` and `routerRoute(router, path)` now expose route-builder objects on the GA facade, so basic multi-method route grouping is no longer missing entirely
- the same route-builder surface now also carries route-local middleware variants, which keeps grouped route registration closer to Node Express's callback-chain philosophy without forcing users back onto legacy compatibility helpers
- route-level middleware arrays are now supported on the typed builder path, so grouped route registration can carry an ordered callback chain without falling back to compatibility JSON
- no direct handler arrays on one route yet
- direct handler arrays and broader `app.route()` / `router.route()`-style callback-array parity are still only partially productized at the public compatibility boundary
- wildcard semantics are now materially more explicit than before: VJ supports both `*` and `*name` tail capture
- brace optional segments are now supported on the canonical matcher path, including whole-segment optionals and mixed suffix forms like `/files/:file{.:ext}`
- route-specificity behavior is now also explicit on the radix path: static > param > wildcard
- broader Express 5 path-syntax parity is still open for the remaining edge semantics beyond that concrete path-syntax contract

**Required fix**:

Keep the supported path syntax table honest, document the remaining Express differences, and finish the remaining direct-handler array parity gaps with tests.

### P1-7. Sub-router params/baseUrl policy is only partially productized

**Express baseline**: routers mounted at a path behave like mini-apps; parent params require `mergeParams` if needed.

**VJ evidence**:

- mounted router params now reach handlers and param handlers through the canonical runtime path
- typed mount metadata and flattened route dispatch are in place
- mounted handlers now observe cumulative `base_url` (`""` at app root, mount prefix on child routers, cumulative prefix on nested routers)
- no standalone `mergeParams` switch; current contract is that parent+child params with different names are exposed together
- duplicate param-name shadowing now has an explicit inner-most-wins rule on `getParam(...)`
- this is an intentional product difference from Node Express's default `mergeParams = false` behavior: VJ chooses a flattened visible-param contract instead of making parent visibility opt-in

**Required fix**:

Freeze and document the actual mounted-router param/baseUrl contract, including what is intentionally different from Node Express and what is deferred from the first GA tier.

### P1-8. CORS/security/compression are helper islands

**VJ evidence**:

- CORS/security/CSP helpers exist in middleware/support modules
- `enableCors(app)` now writes canonical app-level CORS headers instead of only toggling a boolean flag
- `enableSecurityHeaders(app)` and `setContentSecurityPolicy(app, ...)` now feed the same app-level default response-header contract
- `appServer` initializes `Response.headers` from app-level default headers before middleware and route handlers run, so normal route responses, error responses, and CORS preflight responses share the same source of truth
- the VM net layer now exposes latest response headers for framework lifecycle diagnostics, which lets Express tests verify actual `serverReply` headers instead of only inspecting settings metadata
- gzip now has a real opt-in send path: `_net_server_reply_gzip` compresses through zlib and writes through a bytes-aware HTTP backend reply, with `sendGzipResponse(...)` exposed on the response facade
- gzip is still an opt-in response helper, not transparent compression middleware

**Required fix**:

Keep CORS/security/CSP on the app-level default header contract for GA, and do not fake middleware mutation on top of VJ's immutable response value model. Compression now has a real gzip response primitive, but transparent middleware compression still needs a response-body interception/encoding design before it can be promoted beyond opt-in/Beta behavior.

### P1-9. Server lifecycle is too primitive

**Express baseline**: `app.listen()` returns a server object, and Node/Express production guidance depends on graceful shutdown/health checks.

**VJ evidence**:

- `listen()` now returns a `ServerHandle` from `startServer` without forcing a blocking loop
- `express/appServer` now exposes a typed `ServerHandle` with `startServer()`, `pollServer()`, and `stopServer()`
- lifecycle ownership is now possible without dropping below Express into `std/net`
- `run()` remains available on `express/appServer` for explicit in-process blocking execution when desired
- there is still no integrated signal/shutdown hook policy at the framework level
- logs debug router data on startup
- startup failures now surface backend diagnostics through `ServerHandle.error_message`, including occupied-port failures

**Required fix**:

Expose lifecycle operations: start, stop, close, health readiness, and production-safe logging.

### P1-10. Error response and handler diagnostics are underpowered

**VJ evidence**:

- no route handler not-found diagnostics beyond generic response
- `_call_handler()` result is ignored
- no distinction between missing handler, handler exception, route not found, method not allowed, malformed body
- no production/development error policy integrated into runtime

**Required fix**:

Add structured error types and consistent diagnostics.

## P2 Feature/Parity Gaps

### P2-1. HTTP method coverage is incomplete

VJ now exposes GET/POST/PUT/DELETE/PATCH/HEAD/OPTIONS/ALL in the canonical app routes, and the core Express `HEAD` ordering rule is now implemented: `GET` auto-serves `HEAD` only when no earlier explicit `HEAD` route exists for the path. Automatic `OPTIONS` negotiation is also present for otherwise routable paths. The remaining gap is broader HTTP method coverage and final GA policy for methods such as TRACE and CONNECT.

### P2-2. `app.use()` semantics are not right

VJ has `useMiddleware(app, path, handler)` for direct function middleware. It still does not match Express `app.use()` because Express accepts routers, arrays, pathless middleware, mounted sub-apps, and explicit `next()` flow control.

### P2-3. Param middleware is not real Express param middleware

VJ now stores param handlers as structured records containing the param key, diagnostic handler name, and typed callable. Canonical runtime executes the typed callback before the route handler; remaining parity work is about whether VJ should add an Express-style `next`-accepting param middleware shape in addition to the current callback contract.

### P2-4. URL/query parsing is too naive

Request creation now parses `req.query_params` as a native JSON object while preserving raw `req.query` text. `getQueryValue(req, name)` exposes the structured value, repeated keys are preserved as arrays, empty values are kept, and encoded keys/separators are decoded before storage. `getQuery(req, name)` remains the string convenience accessor and returns the last value for repeated keys.

The remaining gap is higher-level query strategy: VJ still needs to decide whether to support Node/qs-style nested objects and richer array conventions in core, or keep the smaller native query-object contract and leave deep query parsing to an ecosystem middleware.

### P2-5. Headers are still JSON-backed, but lookup is now case-insensitive

Request and response headers stay JSON-backed, but the canonical request/response helpers now resolve header names case-insensitively and response writes de-duplicate headers by name before storing the latest value.

### P2-6. Cookie contract is integrated, signed/session cookies remain open

VJ intentionally keeps parsed request cookies as first-class `Request` state instead of requiring a Node-style `cookie-parser` middleware for the baseline product path. Response cookie handling now has a typed `CookieOptions` contract, appends multiple `Set-Cookie` header lines instead of overwriting earlier cookies, and rejects control-character / separator injection in cookie names, values, and attributes. Signed cookies remain deferred with sessions/auth.

### P2-7. Sessions/auth are not product-grade

VJ now has a canonical minimal Basic Auth middleware factory, `basicAuthMiddleware(username, password)`, and it runs through the real explicit-`next()` middleware pipeline. That closes the small "protect this route with Basic Auth" helper shape without pretending that all authentication/session semantics are core Express.

Full sessions and broader auth remain Beta/ecosystem scope for Stage 9C: there is still no production session store, rotation policy, signed-cookie session contract, JWT/passport-style strategy layer, or credential-store integration. This mirrors Node Express's product philosophy more honestly: the framework core owns the middleware stack, while production-grade session/auth packages sit at a clear middleware boundary.

### P2-8. Template rendering is not Express-grade

VJ now has a minimum app-aware view contract for views directory, extension, cache flag, locals integration, and structured render diagnostics. It still does not have `app.engine`, a broader view lookup policy surface, or full Express view-engine parity.

### P2-9. Content negotiation is simplistic

`accepts`, `acceptsEncoding`, `acceptsCharset`, and `acceptsLanguages` now share a basic negotiation implementation: q-values are weighted, `q=0` explicitly excludes a candidate, wildcards work, and language negotiation keeps primary/region fallback. This is no longer substring matching.

Remaining gap: VJ still does not claim full Node `accepts` package parity for MIME parameters, extension aliases beyond the small built-in shorthand table, or every edge of RFC negotiation behavior.

### P2-10. File sending/download is unsafe/incomplete

`sendFile` and `downloadFile` now emit `Content-Length` and weak `ETag` validators, and they honor `If-None-Match` with `304 Not Modified` using the request context carried on `Response`. Static middleware also rejects traversal and preserves root-boundary checks before reading files.

Remaining gap: there is still no range request support, `Last-Modified`/mtime validator, streaming path, or Express-style `sendFile(..., { root })` option contract for arbitrary handler-level file sends.

### P2-11. Response JSON is canonical typed output

`sendJson(res, data)` now accepts native VJ/JSON values and serializes inside the framework, matching Express's object-first product shape more closely. Serialized-string JSON response helpers have been removed from the public Express API instead of being retained as compatibility variants.

### P2-12. Testing mostly validates components, not web behavior

Tests often inspect route JSON, request structs, or helper return values. There is limited end-to-end proof of a server receiving requests, executing middleware, invoking handlers, and returning correct HTTP behavior.

### P2-13. Performance claims are not grounded enough

Radix/keep-alive benchmarks exist, but they are examples/perf-lab scripts, not reproducible release evidence with hardware/build/commit metadata and thresholds.

### P2-14. Docs still overclaim maturity

Older docs claim high feature parity and completed phases. Stage 9C now contradicts that, but old docs remain and can mislead readers.

### P2-15. Import paths are inconsistent

Some examples use `express/...`, some use `stdlib/express/...`, some old docs mention snake_case module names. This undermines onboarding and package identity.

## P3 Ecosystem/Polish Gaps

### P3-1. No generator/scaffolding story

Express has a common generator/onboarding ecosystem. VJ has examples but no product-grade project scaffold for Express apps.

### P3-2. No plugin ecosystem boundary

Express is valuable partly because middleware is ecosystem-shaped. VJ needs to define whether third-party middleware is possible, how it is packaged, and what ABI/API it targets.

### P3-3. No observability story

There is no canonical request ID, access log format, metrics hook, tracing hook, or production log policy.

### P3-4. No deployment recipe

There is no clear process supervision, reverse proxy, TLS termination, graceful restart, or health check guide for VJ Express apps.

### P3-5. No compatibility/version policy for Express APIs

The framework needs API stability guarantees and deprecation rules separate from the language/compiler.

## Test Coverage Gaps To Add

Minimum tests before calling this product-grade:

- direct route handler functions compile and run through canonical `appRoutes` / `appServer`
- multiple handlers on one route with explicit next behavior
- middleware before/after route, path-scoped middleware, router-scoped middleware
- error middleware for thrown handler error, missing handler, malformed body, and explicit next(error)
- mounted router with params, nested router, and base URL semantics
- body parsing middleware: JSON, urlencoded, text, raw, malformed payload
- static middleware with mount path, missing file, directory traversal, cache headers
- request object: cookies, ips, query decoding, content negotiation, range
- response lifecycle: headersSent, double send, status/send/json/redirect/sendFile/download
- HEAD and OPTIONS behavior
- production/development error output differences
- repeated-run stress for all canonical app flows

## Recommended Fix Order

1. Function handler support in canonical route registration
2. Middleware pipeline with real `next()`
3. Error pipeline wired into route/middleware execution
4. Router as mini-app with route + middleware + params
5. Request/response lifecycle state
6. Body/static/security/compression as canonical middleware
7. Production server lifecycle and diagnostics
8. Documentation cleanup and example migration
9. Performance evidence
10. Ecosystem/package/deployment story

## Stage 9C Mapping

- C1 is closed for canonical examples after `examples/demos/expressDemo.vj` migration; residual string-handler material is explicitly marked legacy.
- C2 must treat string handler dispatch, JSON route state, and middleware string registries as root-cause implementation blockers.
- C3 must add repeated-run gates for direct function handlers and middleware/error pipelines.
- C4 must redefine the GA API tier around real handler functions and middleware.
- C6 must remove or explicitly label every string-handler onboarding example.
- C7 must add diagnostics for handler lookup, route mismatch, body parse failure, and double-send.
- C8 must not sell Node Express parity until the P0 and P1 sections above are closed.
