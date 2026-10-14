# VJ Express Framework: Current State

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Last Updated: 2026-06-27
Status: Stage 9C commercial-readiness contract in progress

VJ itself is not yet public GA. Treat the current release line as Alpha / early Beta, with prerelease identity `v1.0.0-beta.1`.
Use [docs/project/RELEASE.md#release-identity-consistency](../project/RELEASE.md#release-identity-consistency) as the canonical owner for release status, version identity, supported platforms, and prerelease/GA wording.
Stages 1-8 describe implementation breadth and historical completion, not public release certification.
Stage 9 is the active release-readiness and GA-closing stage for the current public line.
Use [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owner for public maturity-model wording.

## Purpose

This document defines the current VJ Express product contract. It separates the GA candidate surface from internal support modules so docs, tests, examples, and release notes do not accidentally sell implementation paths as the framework.

Commercial readiness is tracked in [../stages/stage9c-express-commercial-readiness.md](../stages/stage9c-express-commercial-readiness.md). If this document and older implementation-status notes disagree, this document owns the Express API boundary, while `docs/project/RELEASE.md` owns product-wide maturity/version wording.
Treat [../project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary](../project/RELEASE.md#public-nodego-class-competitiveness-claim-boundary) as the canonical owner for public Node/Go-class competitiveness wording, including broad Express/web performance positioning.

## Canonical API Decision

The public product surface is `vj-express/mod`.

Everything else in `stdlib/express` is internal support or lower-level framework plumbing. Those modules remain useful for tests, implementation work, and focused regressions, but they are not the public product story we want users to learn first.

Express ships with the VJ core stdlib and follows the VJ release line; it is not a separately versioned package.

Product-facing rule:

- Default onboarding uses `vj-express/mod`
- User-facing examples should stay on the aggregate path unless a doc section explicitly says it is a lower-level implementation note
- Internal modules may still exist and remain stable, but they should not read like parallel product entrypoints in public docs

## Node Express Philosophy Alignment

VJ Express is not trying to clone Node Express internals line by line. It is trying to match the product philosophy that makes Express successful:

- the public onboarding surface is small
- app and router are composable middleware containers
- routing semantics are strict and predictable underneath that small surface
- request and response are the hot-path lifecycle objects, not compatibility transport bags
- low-level runtime ownership exists, but it is intentionally off the first-path facade

Using the current official Express 5.x docs as reference:

- Express presents the application instance created by `express()` as the main entrypoint for routes, middleware, and `listen()` ([API reference](https://expressjs.com/en/api/))
- Express documents router-level middleware as behaving like application-level middleware, bound to `express.Router()` via `router.use()` and `router.METHOD()` ([Using middleware](https://expressjs.com/en/5x/guide/using-middleware/))
- Express documents the app's built-in router as something you can add middleware and HTTP method routes to just like an application ([Application Object](https://expressjs.com/en/5x/api/application/))

Current VJ alignment decision:

- `vj-express/mod` owns the product story
- `vj-express/mod` should teach app creation, router composition, route-builder registration, middleware, and non-blocking `listen(...)`
- the public contract stays intentionally small; if VJ diverges from Node Express, the divergence should stay explicit in docs and tests instead of being hidden behind compatibility helpers
- lower-level helpers such as raw method-string route registration, request/response fabrication, mount bookkeeping inspection, and explicit server-handle lifecycle stay in split modules unless the user imports them intentionally
- `vj-express/mod` does not re-export `ServerHandle`; explicit lifecycle ownership stays on `vj-express/appServer`
- The public support-tier names are fixed to `GA`, `Beta`, and `experimental`. `perf-lab` and `internal` are qualifiers used within the experimental tier, not extra customer-facing support tiers.
- The first paid/supportable tier is the GA subset defined in Stage 9C: app creation, direct-function routes, mounted routers, `listen(...)`, typed `Request` / `Response`, request/response helpers, `vj-express/appRoutes` route-builder helpers, and the middleware/server support needed by the public onboarding examples.
- Stage 9 keeps Express/web performance positioning below the public GA contract for now: router/keep-alive/profile scripts and manifests are perf-lab or maintainer-only until one exact release lane is promoted with archived evidence, so public docs must not imply throughput, latency, or capacity claims from those artifacts alone.
- The first paid/supportable tier does not include high-scale public gateway work, advanced streaming, clustering, plugin ecosystem parity, or other unproven workloads; those stay explicitly out of scope until a later tier table promotes them with evidence.
- Known Not Included:
  - high-scale public gateway or edge-proxy capacity commitments
  - advanced streaming or long-lived transport workflows
  - multi-process clustering or worker orchestration
  - plugin ecosystem parity with Node Express
  - unproven scaling, resilience, or failover guarantees
- These are not part of the first GA Express sale unless a later release note or tier table explicitly promotes a narrower surface with evidence.
- middleware-domain factories also stay below the first-path facade: `jsonBodyParser(...)`, `urlencodedBodyParser(...)`, `textBodyParser(...)`, `rawBodyParser(...)`, `basicAuthMiddleware(...)`, and `staticMiddleware(...)` belong to `vj-express/middleware`, not `vj-express/mod`
- compression negotiation/transport helpers also stay below the first-path facade: `clientAcceptsGzip(...)` and `sendGzipResponse(...)` belong to `vj-express/response`, not `vj-express/mod`
- environment/bootstrap helpers also stay below the first-path facade: `setEnv(...)`, `createAppWithEnv(...)`, `getEnvFromSystem(...)`, `setProduction(...)`, `setDevelopment(...)`, `setTest(...)`, `getEnv(...)`, `isDevelopment(...)`, `isProduction(...)`, and `isTest(...)` belong to `vj-express/app`, not `vj-express/mod`
- this is why `addRouteFn(...)` remains valid on `vj-express/router` but is no longer part of the default aggregate facade
- Middleware is now part of the same explicit request-response chain across app, route, and router scopes: `useMiddleware(...)`, `routerUseMiddleware(...)`, and `*WithMiddleware(...)` all accept `func(Request, Response, func() -> void) -> void`; direct two-argument handlers remain route handlers, not middleware.
- The old two-argument middleware lane and its `legacy_middleware_handlers` storage are not GA compatibility promises. A middleware either ends/escalates the response path or calls `next()` explicitly, matching Node Express's middleware-first philosophy more closely than the earlier auto-continue shortcut.
- Response sending now also follows one stricter lifecycle rule across the canonical helper surface: `HEAD` requests suppress the transport body on the shared response path instead of relying on per-handler discipline. The same lower test substrate now exposes `std/net::responseHeaders(...)`, `responseBody(...)`, and `responseStatus(...)` so HTTP contract regressions can assert observable reply behavior directly.
- The current Stage 9C priority is also explicit now: when Router-as-mini-app or aggregate-facade work exposes a substrate defect, the preferred repair order is language layer first, then VM/runtime, then framework source, and only after that API-level cleanup. That is closer to Node Express philosophy in the way that matters: the facade stays thin because the substrate is trustworthy, not because compatibility glue keeps papering over compiler/runtime drift.
- Concretely, `import defaultName from "module"` is already a first-class VJ import form; the real gap was not syntax support, but incomplete default-import module-alias semantics for exported variables/constants. Stage 9C now treats that as a language/runtime product issue, not as an Express-local quirk.

## Versioning And Deprecation Policy

Express API stability follows the project versioning policy in [`docs/project/VERSIONING.md`](../project/VERSIONING.md), but only the GA surfaces in the API matrix receive the stable minor/patch compatibility promise.

- GA APIs are expected to remain backward compatible within a major version unless a release note explicitly calls out a breaking change.
- Beta APIs may evolve as the product contract stabilizes, but breaking changes must be documented before they are promoted to GA.
- Experimental, perf-lab, and internal modules can change without deprecation promises; those surfaces must be labeled as such at the point of use.
- Deprecated Express APIs must be announced in release notes, kept working for at least one minor release, and removed only in the next major release.
- If a surface is downgraded or removed, docs and examples must stop presenting it as GA in the same release cycle.

## Module Classification

### Internal support modules

These modules define the implementation contract behind the public surface:

| Import path | File | Product role |
| --- | --- | --- |
| `vj-express/app` | `stdlib/express/app.vj` | App model, environment, settings |
| `vj-express/appRoutes` | `stdlib/express/appRoutes.vj` | App route and middleware registration |
| `vj-express/appServer` | `stdlib/express/appServer.vj` | Non-blocking `listen()` plus typed server lifecycle (`startServer` / `pollServer` / `stopServer` / `run`) |
| `vj-express/router` | `stdlib/express/router.vj` | Route matching, params, nested router matching |
| `vj-express/request` | `stdlib/express/request.vj` | Request model and request helpers |
| `vj-express/response` | `stdlib/express/response.vj` | Response model and response helpers |
| `vj-express/middleware` | `stdlib/express/middleware.vj` | Middleware, body parsing, CORS, static files, security helpers |
| `vj-express/template` | `stdlib/express/template.vj` | Beta template rendering helpers |
| `vj-express/testing` | `stdlib/express/testing.vj` | Experimental/perf-lab Express test utilities |

### Public aggregation module

The default product story has one aggregate entrypoint:

| Import path | File | Decision |
| --- | --- | --- |
| `vj-express/mod` | `stdlib/express/mod.vj` | Product onboarding surface for typical app flows; keeps app/router composition, handler-facing helpers, and non-blocking `listen()` |

The old `vj-express/express` function-router variant has been removed. It was a fixed-slot experimental router and did not match the Node Express app/router/layer philosophy.

Current aggregate note:
- `vj-express/mod` now exposes the main app, router, request, response, and error types together with aggregate function flows such as app creation, mounted-router assembly, and direct handler registration.
- `RouterRoute` itself stays owned by `vj-express/router`; the aggregate facade keeps the builder functions, but if a caller needs the named route-builder record type they import it from the router module directly.
- `vj-express/app` owns the canonical boolean app-settings helpers (`enable`, `disable`, `enabled`, `disabled`) so the aggregate facade stays thinner; `setSetting(...)` / `getSetting(...)` stay on `vj-express/app` as lower-level settings access.
- `vj-express/mod` no longer re-exports environment/bootstrap helpers. If a caller wants environment-derived app setup or environment inspection, they now import those helpers from `vj-express/app` explicitly.
- `vj-express/mod` keeps the app/router composition contract for GA onboarding, while request helper access stays on `vj-express/request`, raw body access and cookie access stay on `vj-express/request`, and request/response header reads stay split as `getHeader(req, ...)` on `vj-express/request` and `getHeader(res, ...)` on `vj-express/response` so the aggregate facade does not absorb lower-level helpers. The dedicated regression `tests/vj-express/testModRequestAccessors.vj` keeps both owning modules on that same focused surface.
- `vj-express/mod` no longer re-exports `routeOptions(...)`; that grouped OPTIONS builder stays on `vj-express/appRoutes` so the aggregate facade keeps the smaller first-path shape.
- `vj-express/mod` no longer re-exports `CookieOptions`; typed cookie policy stays on `vj-express/response` with the rest of the response cookie contract.
- Request and response header lookup are now both case-insensitive on the canonical path, and response header writes de-duplicate by header name before storing the latest value.
- The aggregate onboarding surface keeps app/router/request/response/error-first composition only; CORS/static probing helpers stay on `vj-express/middleware` rather than expanding `vj-express/mod` into a generic utility namespace.
- `vj-express/mod` is now being kept as a true facade: app/router assembly delegates back to canonical runtime helpers, and response helpers are expected to delegate to `vj-express/response` rather than carrying a second drifting implementation.
- `vj-express/mod` does not re-export `allRoutes(...)`; that broader app-level helper stays on `vj-express/appRoutes` so the aggregate surface keeps the smaller first-path shape.
- Request/response/server plumbing now follows a stricter boundary too: event/request construction, direct runtime dispatch, and explicit server-handle lifecycle stay on split modules such as `vj-express/request`, `vj-express/response`, and `vj-express/appServer` rather than living on the default aggregate facade.
- Mounted-router request context now follows that same structured boundary: `req.base_url` is produced from canonical route-record ancestry during runtime dispatch, not from compatibility mount JSON.
- Matched-route request context now follows the same rule: `req.route_path` and the typed minimal `req.route` object are produced from canonical route records during runtime dispatch, not by reparsing compatibility/debug metadata in handlers.
- Response-side lifecycle context now follows that same rule: `Response` carries the nested `res.req` request object injected by runtime dispatch, and the request context no longer lives in a separate flat mirror on `Response`.

Non-GA visibility index:

| Surface | Status | Public doc anchor |
| --- | --- | --- |
| `vj-express/template` | Beta | this file, `stdlib/express/README.md` |
| `vj-express/testing` | Experimental (perf-lab) | this file, `stdlib/express/README.md` |
| `radixRouter` | Experimental (perf-lab) | this file, `stdlib/express/README.md`, `examples/express/README.md` |
| Transparent compression middleware | Beta/deferred | this file, `stdlib/express/README.md` |
| Sessions / JWT / passport-style auth | Beta/ecosystem | this file, `stdlib/express/README.md` |
- The same boundary now applies to response fabrication itself: `createResponse(...)` stays on `vj-express/response`, not `vj-express/mod`, so the onboarding facade does not turn into a low-level object-factory bag.
- Compatibility-cleanup helpers were removed from the app surface; the GA onboarding surface now sticks to direct app/router composition, typed request/response helpers, and structured mount metadata only.
- The same rule now applies to naming duplication: `vj-express/mod` keeps the canonical helper names and does not carry redundant alternate aliases when the main API name is already product-safe.
- The same rule also applies to middleware-domain helpers more broadly: static probing and CORS header assembly remain on `vj-express/middleware`, while lower-level static internals such as `buildStaticPath(...)` stay outside the GA facade entirely.
- Route/middleware runtime-diagnostic error constructors and error-response assembly helpers also stay below the GA facade; `vj-express/mod` keeps only the generic application-facing error constructors.
- Lower-level response-format dispatch helpers stay below the GA facade too; aggregate users should not need to assemble handler maps by hand, whether as typed maps or transport JSON.
- JSON response sending now has one product contract: `sendJson(res, data)` accepts native VJ/JSON values and owns serialization. Serialized-JSON string helpers have been removed from the Express public surface instead of being kept as compatibility variants.
- Raw template-config JSON hooks have been removed: aggregate users stay on the app-aware view contract and structured render-result helpers, and lower-level template helpers accept native config values.
- GA onboarding uses `appUseRouter` as the structured mount entrypoint.
- App/runtime ownership is now intentionally split more like Node/Express:
  - `App` is the route/middleware/settings container
  - explicit live server ownership sits on `vj-express/appServer::ServerHandle`, not on `App`
  - `vj-express/mod` keeps non-blocking `listen(...)` as the default first-path runtime entry; explicit blocking `run(...)` lives on `vj-express/appServer` for in-process loops, and `startServer(...)` / `pollServer(...)` / `stopServer(...)` stay off the aggregate facade
- `vj-express/mod` is intentionally stricter than lower-level modules: it does not re-export legacy string-registration helpers or compatibility mount helpers. A dedicated regression (`tests/vj-express/testModCanonicalRouterExports.vj`) locks the aggregate mounted-router path to the canonical direct-function contract.
- `vj-express/mod` is intentionally strict about middleware too: route/app/router middleware helpers use the explicit `next()` callback shape on the public facade, while direct two-argument callbacks are reserved for terminal route handlers.
- Route-local middleware helpers such as `routeGetWithMiddleware(...)` and `routePostWithMiddleware(...)` stay on `vj-express/appRoutes`, which keeps the aggregate facade smaller and leaves the owning-module boundary explicit. The same owning-module rule also applies to `routeOptions(...)`.
- `vj-express/mod` no longer re-exports `routerRoutePutWithMiddleware(...)`; put-specific router middleware stays on `vj-express/router`, which keeps the aggregate facade thinner and leaves the owning-module helper boundary explicit.
- Aggregate public type imports from `vj-express/mod` now support direct field access (`tests/vj-express/testModTypeExports.vj`), while route identity records stay on `vj-express/request`.
- Canonical alias exposure is now closed for the current aggregate surface:
  - `App`, `Request`, `Response`, `HttpError`, and `Router` use canonical aliases
  - `RequestRoute` and `RequestParam` stay on `vj-express/request`
  - imported public struct aliases now also support local literal construction and field reads (`tests/vj-express/testModRequestAliasLiteral.vj`)
- The lower language contract now also resolves re-exported public aliases on demand when they appear inside imported function signatures, which keeps aggregate handler params and typed return structs stable on the `vj-express/mod` surface (`tests/vj-express/testModDirectRoute.vj`, `tests/vj-express/testModCanonicalRouterExports.vj`, `tests/vj-express/testModAggregateSurface.vj`, `tests/vj-express/testModReexportIdentity.vj`).
- That import-side rebuild is tighter now for Router-as-mini-app too:
  - imported type aliases and imported symbol shadows now rehydrate from the source module's `module_path + link_name` truth instead of trusting a partially imported local copy
  - imported struct reconstruction also keeps composite field types in the source module's context for function/array/union shapes, not only for plain named fields
- The imported-function contract is now stricter in one more product-critical way:
  - compiler-side imported wrapper signatures are no longer allowed to reuse stale module-semantic function types when those cached types do not still match the exported declaration shape
  - practical consequence: aggregate wrappers such as `createApp()`, `getRoute(...)`, `appUseRouter(...)`, and similar `vj-express/mod` onboarding helpers keep their real typed params/returns instead of silently degrading to mismatched or `void`-like signatures on some import paths
- The same lower-layer closure now also protects direct-handler field reads on re-exported router structs:
  - re-exported imported structs that contain function-array fields with imported struct-typed callback signatures now keep those field types intact for callers
  - practical consequence: `vj-express/router` values preserve `direct_handlers: [func(Request, Response) -> void]` as a real typed field on the caller side, which closes the exact class behind `tests/vj-express/testAppRebuildWithMergedDirectFields.vj`
- The same language-layer closure now also covers direct named handler onboarding on the aggregate surface:
  - semantic analysis performs a narrow pre-body call-site inference pass for named functions with omitted param types when the expected callable type is already concrete
  - function-body analysis and validation now resync reused function scopes with those inferred param types instead of keeping stale `unknown` symbols
  - practical consequence: canonical onboarding such as `func handle(req, res) { ... }` registered through `vj-express/mod` direct route helpers now works without forcing first-path users to annotate `Request` / `Response` manually
- The same lower-layer JSON access contract is now materially more symmetric too:
  - `std/json::objectGetString(...)`, `objectGetInt(...)`, and `objectGetBool(...)` are runtime-backed typed getters instead of VJ-level `any` narrowing wrappers
  - `std/json::objectGetObject(...)` now follows the same runtime-backed contract and returns an empty native object handle when the field is missing or not an object
  - `std/json::objectGetArray(...)` now also follows that lower-layer contract, returns an empty VJ array when the field is missing or not an array, and is exposed at the VJ surface as `[any]` so ordinary indexing works without an extra `any` cast layer
  - JSON array elements now have the same typed recovery ladder too: `arrayGetString(...)`, `arrayGetInt(...)`, `arrayGetBool(...)`, `arrayGetObject(...)`, and `arrayGetArray(...)` are runtime-backed and accept both native JSON array handles and ordinary VJ arrays
  - JSON path traversal now has the same typed recovery ladder: `getValueAtString(...)`, `getValueAtInt(...)`, `getValueAtBool(...)`, `getValueAtObject(...)`, and `getValueAtArray(...)` are runtime-backed instead of forcing framework code back through generic `any`
  - caller-default symmetry now exists across those lanes too: direct object, array, and path getters each expose `*Default(...)` variants, so upper layers can stay on shared typed reads even when they need explicit fallback values
  - lower-layer JSON shape detection is tighter too: `std/json::hasObjectAnyField(...)` lets framework code test structured ingress shapes without scattering repeated `hasObjectField(...)` chains
  - `std/json::isNullValue(...)` and `hasObjectEntries(...)` now also cover common null/object-presence checks, so Express error/template/format flows can use shared substrate semantics instead of open-coding `valueType(...) == "null"` or `objectKeyCount(...) > 0`
  - raw JSON ingress now has a shared emptiness rule too: `std/json::isEmptyJsonInput(...)` defines the active `""` / `"null"` behavior underneath `parseObject(...)` and `parseArray(...)`, so Express no longer needs private sentinel branches before delegating into typed JSON helpers
  - legacy text sentinel handling is now shared too: `std/string::isEmptyOrNullLiteral(...)` covers the still-existing `""` / `"null"` string contract used by a few compatibility paths, so Express does not need to scatter that check through cookie, router, and dispatch helpers
  - the narrower `"null"`-only text contract is now explicit too: `std/string::isNullLiteral(...)` gives remaining compatibility paths a named standard-library rule instead of open-coded string comparisons
  - the canonical serialized/plain null texts are now shared as well: `std/json::nullString()` owns the JSON-text `null` representation and `std/string::nullLiteral()` owns the plain legacy sentinel text, so compatibility seams no longer duplicate that literal ad hoc
  - serialized JSON text shape heuristics are shrinking too: `std/json::stringJsonObjectHasEntries(...)` and `stringJsonArrayHasEntries(...)` now own the “does this serialized compat object/array actually contain data?” rule, so router/app compatibility paths do not need ad hoc `len(...) > 2` style checks
  - the canonical serialized empty-container texts are also shared now: `std/json::emptyObjectString()` and `emptyArrayString()` own the active `"{}"` / `"[]"` compatibility representation so cache/testing/middleware/router helpers no longer each hardcode those literals independently
  - the same lower layer now also owns the canonical serialized native-container values themselves: `std/json::objectString()` and `arrayString()` remove the need for upper layers to rebuild those texts by hand from `stringifyValue(object())` / `stringifyValue(array())`
  - that path lane now also accepts ordinary VJ array roots produced by `parseValue("[...]")` or earlier typed JSON helpers, so callers no longer need to branch on root representation before doing array-index path access
  - the source-level `std/array` facade now also matches that runtime reality: generic helpers such as `len(...)`, `push(...)`, `pop(...)`, `getAt(...)`, `set(...)`, `contains(...)`, `sort(...)`, and `reverse(...)` operate on `[any]` arrays directly instead of pretending the public contract is int-only or collapsing the array shape back to raw `any`
  - `std/array::pop(...)` now follows one consistent language contract across VM and native lanes: it returns the removed element while still mutating the source array in place
  - empty array literals now default to `[any]`, so callers can build JSON-like sequences through ordinary `std/array` helpers without first seeding a fake element type or dropping to `_array_push(...)`
  - heterogeneous array literals now widen to `[any]` instead of hard-failing semantic analysis, so first-path VJ code can write natural mixed JSON-ish arrays without `_array_push(...)` scaffolding just to appease the type checker
- The native lane now also preserves `any` through ordinary wrapper-function signatures instead of only through direct builtins:
  - `std/json::objectSet(obj: any, key: string, value: any)` and similar wrappers no longer degrade `any` params to raw `i64` during IR type-name resolution
  - semantic builtin registration now keeps typed parameter contracts for JSON/net/fs/dispatch builtins instead of registering them as return-type-plus-arity placeholders only
  - practical consequence: native executables now box wrapper-passed strings/numbers/bools correctly when those wrappers forward into JSON/native-value builtins
- The same lower-layer contract now covers typed JSON object getters too:
  - module/global function declarations can now legally shadow builtin names at semantic collection time, which is required for canonical `std/json::array()`
  - multi-module native compilation now prefers explicit function declaration signatures when placeholder semantic symbol types are incomplete
  - `std/json::objectGetString(...)`, `objectGetInt(...)`, and `objectGetBool(...)` are now runtime-backed typed getters instead of VJ-level `any` narrowing wrappers
  - `std/json::objectGetObject(...)` now follows the same runtime-backed contract and returns an empty native object handle when the field is missing or not an object
  - `std/json::objectGetArray(...)` now also follows that lower-layer contract, returns an empty VJ array when the field is missing or not an array, and is exposed at the VJ surface as `[any]` so ordinary indexing works without an extra `any` cast layer
  - practical consequence: Express-facing JSON-backed request/response/router helpers no longer need to rely on framework-local `any` narrowing to recover typed strings/ints/bools on the native path
  - the CLI native executable path now also follows VJ's real import-closure model for single-entry builds: the root IR is treated as the canonical native compilation unit instead of recompiling loader-discovered imports as separate translation units
  - practical consequence: canonical Express apps that build through `$VJ_ARTIFACT_ROOT/bin/vj build app.vj --emit exe ...` no longer reopen duplicate-symbol linker failures just because helper modules and `std/json` are imported transitively

### Internal support modules

These support the GA candidate modules, but should not be the default customer-facing API unless docs explicitly say why:

- `vj-express/appSupport`
- `vj-express/basicAuthSupport`
- `vj-express/cookieSupport`
- `vj-express/errorCore`
- `vj-express/middlewareCore`
- `vj-express/middlewareChainCore`
- `vj-express/responseCore`
- `vj-express/responseModelCore`
- `vj-express/routerCore`
- `vj-express/routerRegisterCore`

### Internal performance index module

The old experimental router variants (`mini`, `microRouter`, `simpleRouter`, `tinyRouter`, `lambdaRouter`, `oneRoute`, `multiRouter`, `indexed`, and `twofn`) have been removed. They were parallel toy implementations, not product-grade Express surfaces.

`stdlib/express/radixRouter.vj` remains as a specialized internal performance-oriented route index module, not as a replacement public framework API.

Current internal contract note for `radixRouter`:
- Its public state is a native JSON object with `routes` and `route_count`, not a mutable serialized blob.
- Matching is deterministic and Express-style: static routes win over param routes, param routes win over wildcard routes, and insertion order breaks ties within the same specificity class.
- `radixSearch(...)` now returns a native result object rather than serialized JSON text, so even the perf-lab route-index surface follows the structured-state rule.

Guidance:
- New framework features should target GA candidate modules first.
- Variant modules should not redefine framework behavior expected by canonical APIs.
- Public examples should use the product-facing aggregate surface unless the example is explicitly labeled perf-lab.
- Public guides must not use internal, compatibility, or experimental modules unless the section title or nearby note labels the API tier.
- Perf-lab benchmark numbers describe the measured benchmark surface only; they are not a default performance promise for `vj-express/mod` or any other GA path.

## Handler Registration Contract

Commercial GA target:

- Routes must accept real handler functions, not string handler names.
- The canonical API should be shaped like `app = getRoute(app, "/users/:id", handleUser)` or an equivalent method form.
- Handler functions should receive `Request` and `Response` values directly.
- Param handlers should also be registered as real functions, not string handler names.
- String handler names are no longer part of the Express route-registration API surface.
- Route-handler arrays (multiple terminal callbacks on the same method/path) are intentionally deferred in Stage 9C. GA requires one route handler per registration; use route-level middleware arrays for per-route pre/post behavior and compose handler composition explicitly in user code.

Current implementation gap:

- Canonical GA registration is now function-first in `vj-express/appRoutes` and `vj-express/appServer` dispatch.
- Canonical direct route execution is now function-first too: when a route carries a direct handler index, `vj-express/appServer` executes the stored function value through `_call_fn(...)` and no longer replays the same route through named `_call_handler(...)` fallback afterward.
- Route registration is now fully callable-first on the Express side; any remaining by-name callback behavior is below the framework line and no longer part of router/app route definition.
- Error middleware is stricter now: canonical error handling is typed-function-only; named and 2-argument direct compatibility registrations have been removed.
- Middleware now supports explicit `next()` for GA-style global/path middleware, and route-handler short-circuit behavior is enforced when `next()` is not called and no response was sent.
- The explicit `next()` contract now owns the mainstream middleware API names as well: `WithMiddleware` is no longer a two-argument auto-continue alias, and typed middleware records no longer carry a separate legacy-handler array.
- Router-local middleware is now mounted through explicit router-prefixed APIs such as `routerUseMiddleware(...)` and `routerUseMiddleware(...)`, then scoped to the router mount prefix during app attach.
- Remaining GA gaps now focus on release evidence, continued reduction of compatibility-only transport details from the router/app contract, and higher-level conveniences beyond the now-explicit minimum response contract.
- The canonical app mount surface now reuses the shared typed middleware merge contract in `vj-express/middlewareChainCore` instead of keeping a second app-local merge implementation.
- The old namespace-import mini-app crash root cause has now been repaired in the compiler: nested imported-function compilation preserves outer `IRBuilder` state, so `routerLib.useRouter(...)` direct-return regressions and typed mount-metadata regressions no longer fail at the old aggregate-return crash point.
- A later helper-only crash tail was traced below Express into `src/codegen/bytecode_emitter.cpp`: several operand payload paths still appended raw bytes without guaranteed code-buffer growth after opcode contract changes. Those emitter paths are now hardened, which restores the named-import `useRouter(...)` helper path as well as the `app.router` parent-router regression shape.
- `vj-express/routerRegisterCore` now owns the canonical param-handler mutator directly (`setParamHandlerFn`) instead of relying on a missing core export surface.
- Param handlers are now stored as structured router records instead of parallel key/name/function arrays: each record carries the param key, diagnostic handler name, and typed callable together, so mounted-router merges preserve one coherent callback unit.
- Route-table matching now uses `_json_array_get(...)` again for route-object reads; the old handwritten route-array parser was not safe enough for the GA contract.
- The old mini-app behavior blockers have now been closed: direct route dispatch and direct param-handler execution were fixed in the VM call path, mounted route handlers now observe flattened params reliably after the imported-function duplication fix in `src/ir/ir_builder.cpp`, and mounted app-level `METHOD_NOT_ALLOWED` now reaches app error middleware after the metadata-merge fix in `stdlib/express/middlewareChainCore.vj`.
- The direct-dispatch fallback issue is now root-caused and repaired in the VM: re-entrant `_call_fn(...)` / `_call_handler(...)` closure calls preserve interpreter call-stack shape and snapshot args before stack growth.
- The callable contract under that same dispatch lane is now stronger too: variadic function signatures survive semantic typing, IR lowering, bytecode emission, bytecode-to-VM reconstruction, and re-entrant VM calls. Direct `func x(a: any, rest: any...)` invocation and public `std.dispatch` named dispatch now preserve vararg packaging instead of collapsing back to fixed-arity behavior.
- `vj-express/response` is now the stable public response facade. Its exported contract is intentionally thin and delegates to `responseModelCore`, `responseCore`, and `template` internally so the GA-facing module does not drift into a second implementation of send/template behavior.
- `vj-express/mod` is now also aligned with that product split: router route-builder composition (`routerRoute(...)`, `routerRouteGet(...)`, typed route-local middleware variants), typed router middleware/error middleware, and `appUseRouter(...)` form the canonical mini-app aggregate surface, while lower-level router mutators such as `useRouter(...)`, `routerUseMiddleware(...)`, `setParamHandler(...)`, and method-string helpers such as `addRouteFn(...)` stay on `vj-express/router` rather than on the default facade.
- Router-as-mini-app is no longer the front-line Stage 9C blocker. The remaining Express commercialization work has shifted to public API surface consolidation and further reduction of compatibility-only JSON transport.
- That priority order is intentional and matches Node/Express philosophy more closely:
  - first-path users should feel a small `express()` / router / middleware / `listen()` surface
  - explicit request/response fabrication, runtime handles, and compatibility transport stay below that layer unless intentionally imported
  - internal progress should now be judged less by "can we mount another router?" and more by "is the public contract unsurprising, frozen, and supportable like Node Express?"
  - if a new regression appears, prefer fixing compiler/runtime/source-layer truth again rather than adding another aggregate wrapper or compatibility mirror in Express
- The app runtime error path has now also tightened: `stdlib/express/appServer.vj` carries `HttpError` through the main middleware/route/error-middleware pipeline directly, and middleware-raised errors now use typed native field transport (`_mw_error_raise_parts`, `_mw_error_status`, `_mw_error_message`, `_mw_error_code`, `_mw_error_details`) end-to-end. The older serialized `_mw_error_raise(...)` form is no longer part of the registered runtime contract.
- That transport is now backed by a real VM lifetime contract too:
  - VM stdlib net request-state storage can hold middleware-error `details` as native `any` values without losing them to GC
  - `src/vm/vm.cpp` now marks `vm_stdlib_net`-held middleware-error values during GC root traversal
  - practical consequence: app/router typed error middleware can reliably observe structured `err.details` objects on the VM lane, not only strings or transient values
- The same runtime lane now preserves direct-dispatch failure diagnostics too: `_call_handler(...)` / `_call_fn(...)` failures no longer disappear into a bare boolean. The VM dispatch layer snapshots `kind`, result-code name, and message for the latest failed direct call, and `vj-express/appServer` attaches that snapshot under `details.dispatch_failure` on route/middleware/param runtime errors.
- That boundary now preserves explicit user `throw` correctly as well:
  - `src/vm/vm.cpp::vj_vm_call_value(...)` keeps a newly produced uncaught exception alive for its external caller when no prior exception was active
  - practical consequence: direct route/middleware `throw "..."` now reaches typed Express error middleware as `dispatch_failure.kind == "exception"` with the original thrown message, instead of degrading to a generic runtime-error fallback
- The same error lane is now more composable too:
  - if one direct error middleware fails, `vj-express/appServer` continues to the next matching error middleware entry with a new typed `MIDDLEWARE_RUNTIME_ERROR` instead of collapsing straight to a generic fallback 500
  - practical consequence: broken recovery code in one layer does not automatically erase the rest of the app's typed error recovery path
- The error-details assembly path is also less text-centric now:
  - `errorCore` exposes native-value detail builders for request/handler/param/method-not-allowed contexts
  - `HttpError.details` now carries native VJ/JSON values (`any`) as the canonical contract rather than forcing serialized JSON text
  - active `appServer` runtime-error paths now keep those details as native values end-to-end, and stringify only at the final middleware-error transport boundary that still crosses `_mw_error_raise_parts`
  - default error-body rendering now also rebuilds from native JSON objects instead of manually concatenating error/detail strings
- The same cleanup direction now also covers template/view data assembly:
  - `vj-express/template` keeps native merged render data through `templateMergeDataValue(...)` and `templateComposeDataValue(...)`
  - active `vj-express/response`, `vj-express/viewSupport`, and aggregate `vj-express/mod` render flows now merge locals/data as native values first and only keep the older string helpers as thin wrappers
  - layout rendering no longer depends on `_json_set(...)` against serialized JSON text just to inject `body`
- The native/LLVM lane has now crossed the same boundary for both direct and named callback dispatch: first-class function values are lowered as pointer-like callable carriers instead of unsized bare LLVM function types, native `_call_fn(...)` now packs callback args into machine-word slots before dispatching them through the runtime callback trampoline, and native top-level handler symbols are preserved through `llvm.used` so release/LTO/dead-strip builds do not erase `_call_handler(...)` targets that are reachable only by name.
- Product consequence: native executables can now run both the direct callback lane and the named handler lane that Express still depends on for typed route handlers and typed middleware callbacks, instead of failing immediately with `UNAVAILABLE_NATIVE_DISPATCH` or release-only missing-handler behavior.
- That evidence still matters one layer below Express too: named dispatch on the runtime lane carries structured payloads through exported handler globals, and native `_call_handler(...)` is regression-covered for struct payload transport rather than only flat string arguments.
- That native callable-value lane is now broader too: zero-capture closure/function references survive native executable builds as first-class values, including typed struct-field storage and later invocation. The parser boundary beneath that contract is also shared now, so typed lambda params use the same `parse_type_expr(...)` path as declarations instead of an identifier-only special case.
- Typed middleware dispatch has now tightened one step further too: executable middleware lanes are now typed integer `kind_tag` values with helper predicates, and `vj-express/appServer` now executes typed middleware/error-middleware directly from structured handler indexes instead of first re-deriving those paths from handler-name strings or branching on string tags.
- Product consequence: direct function middleware and direct typed error middleware no longer depend on `_handler_exists(...)`, handler-name reverse lookup, or by-name middleware registration in the hot path. Handler names remain only as diagnostics and derived debug-view labels.
- The lower runtime builtin contract for this lane is now intentionally single-sourced too: the active `_net_*` and `_mw_*` surface is defined in `src/semantic/net_mw_builtin_contracts.hpp`, and semantic analysis, LLVM native lowering, and VM builtin registration all consume that same contract. VM-only `_mw_chain_*` registrations are no longer treated as part of the product surface.
- `raiseMiddlewareError(res, err)` remains the public Express-side wrapper for the explicit error-raise edge, and middleware helpers now also support an error-continuation lane for `next(err)`-style escalation without leaving the typed error middleware contract.
- The language contract directly below that work was already strong enough:
  - function-type syntax now preserves variadicity, including callback shapes such as `func(rest: any...) -> void`
  - parser, semantic analysis, and runtime execution all now agree on that variadic callback type path
  - practical consequence: a Node-Express-like continuation shape for `next()` and `next(err)` can be modeled in VJ without adding a language-level workaround
- VJ now has initial native JSON value groundwork below Express: `std/json` exposes `parseValue(...)`, `stringifyValue(...)`, native object/array builders, and structured field/path access on first-class JSON wrapper values. This is the enabling layer for removing more remaining Express compatibility JSON metadata over time.
- That lower layer now also includes native object merge semantics: `std/json` exposes `mergeValue(...)`, backed by the shared `yyjson` object-merge helper in `src/stdlib/json.cpp`, so Express no longer needs to route template-local merges back through string `_json_merge(...)`.
- The same lower layer now exposes direct native node inspection too: `std/json::nodeType(any)` reports the effective JSON node kind (`object`, `array`, `string`, `number`, `boolean`, `null`) without forcing a `stringifyValue(...) -> typeOf(...)` round-trip first.
- Product consequence: `stdlib/express/template.vj` can now validate native object locals directly, so app/response/template data composition is one step less dependent on compatibility string transport.
- The same lower layer now exposes typed native object-key enumeration too: `std/json::objectKeys(any) -> [string]` is backed by yyjson object iteration in both the VM and native runtime lanes.
- The lower JSON ingress contract is also less ad hoc now: `std/json` exposes `parseObject(...)` and `parseArray(...)` as safe coercion helpers, so request bootstrapping, compat-summary parsing, response-format parsing, and template-data normalization no longer need to each carry their own local “parse or empty object/array” helper.
- The same standard-library cleanup now covers typed string-array recovery too: `std/json::stringArray(...)` gives framework code one shared way to rebuild `[string]` views from native/JSON array state, so template cache restore and similar paths do not invent their own array-to-string coercion contracts.
- Object normalization now follows the same rule: `std/json::normalizeObject(...)` is the shared lower-layer contract for “value/string ingress that must become an object or safe empty object”, so template data composition no longer depends on a framework-private version of that rule.
- Safe maybe-object field reads now follow the same rule too: `std/json` provides shared read helpers (`readObjectString(...)`, `readObjectInt(...)`, `readObjectBool(...)`, and related helpers) so framework code does not have to keep re-implementing `nodeType == "object"` guard logic before every optional field read.
- Default-preserving config reads now follow that same shared contract: `std/json` also exposes `readObject(...)`, `readObjectStringDefault(...)`, `readObjectIntDefault(...)`, and `readObjectBoolDefault(...)`, so template/app/response/server code no longer needs bespoke `objectHas(...) + objectGet* (...)` branches just to keep default values stable.
- The app-side mount lane is now fully structured: the raw `sub_routers` mirror and compat-mount record layer are gone from `App`, and mount inspection stays on typed records and mounted-router slices only.
- Shared object-string projection now follows that same lower-layer rule too: `std/json` exposes `StringField` plus `objectStringFields(...)`, so request-param recovery and response-header emission no longer each own their own `objectKeys(...) + objectGetString(...)` loop.
- Guaranteed object merge now follows the same lower-layer rule too: `std/json::mergeObject(...)` owns the “normalize both sides, merge, still return an object” contract, so template data composition no longer needs a framework-local post-merge object guard.
- Loose JSON string ingress now follows that same lower-layer rule too: `std/json` exposes canonical `canParse(...)` and `parseLoose(...)`, so framework error-detail normalization no longer keeps its own invalid-vs-null parsing behavior in Express code.
- The same lower layer now also owns canonical document-text normalization: `std/json::normalizeJsonText(...)` validates and compacts JSON document strings for true parsing/coercion call sites, not for a separate response string-send API.
- Error-detail ingress now rides the same lower layer too: `std/json::normalizeLooseValue(...)` owns the “JSON string vs plain string vs native JSON handle vs plain VJ value” normalization rule that `errorCore` consumes before applying Express-specific empty-details policy.
- Text projection now follows that same lower-layer rule too: `std/json` exposes `text(...)` plus `readObjectText(...)`, so template interpolation no longer drops non-string values or needs a framework-private fallback rule for numbers, booleans, and nested JSON values.
- Native-kind predicates are tightening too: `std/json` now exposes direct predicates such as `isNativeJson(...)`, `isStringValue(...)`, `isObjectValue(...)`, and `isArrayValue(...)`, so Express error/template code does not need to keep switching on raw `valueType(...)` / `nodeType(...)` strings for common branches.
- Presence checks are tightening too: `std/json` now exposes `hasValue(...)` and `hasTextValue(...)`, so Express error/format code does not need to mix `!isNullValue(...)` with ad hoc `string.len(...) > 0` checks just to answer “is there a meaningful value here?”
- Non-empty container checks are tightening too: `std/json` now exposes `hasObjectValue(...)` and `hasArrayValue(...)`, so template-cache and radix-router code can ask container-level semantic questions directly instead of carrying lower-level `hasObjectEntries(...)` style checks through framework code.
- Plain-text presence is tightening too: `std/string` now exposes `hasText(...)`, so active Express error/response flows do not need to keep spelling “non-empty string” as raw `string.len(...) > 0` checks in user-facing branches.
- That same lower string contract is now active on the request/server hot path too: `vj-express/request`, `vj-express/appServer`, and the active app-route helpers now use `string.hasText(...)` for query/original-url assembly, forwarded-IP extraction, content negotiation, cookie parsing, direct-handler fallback guards, and server error-message fallback, instead of each module carrying its own raw `string.len(...)` dialect.
- Query parsing has moved in the same direction: `createRequest(...)` now builds native `req.query_params` once at request creation, `getQueryValue(...)` exposes structured values, repeated query keys stay as arrays, and `getQuery(...)` reads from structured state instead of rescanning raw query text.
- The same contract is now active one layer deeper across the stack substrate too: middleware mount-path matching, CSP/security/gzip checks, response header append/vary helpers, cookie header scanning, and app env/view defaulting all use `string.hasText(...)`, so the middleware stack and response lifecycle stop depending on several slightly different local definitions of “present text”.
- That cleanup is now effectively complete across `stdlib/express`: router prefix/path/param matching, radix-router insert/search, response-core accept/etag/gzip checks, template missing-view/layout checks, and even testing helpers now all route plain-text presence through `std/string::hasText(...)`, while stale aggregate tests were adjusted to keep low-level factories like `createResponse(...)` off the thin `vj-express/mod` surface.
- That text-projection lane is now symmetric for arrays too: `std/json::arrayGetText(...)` gives the same unquoted-string / stringify-other behavior for JSON array items, so upper layers do not need a second family of display rules for array-shaped data.
- That same lane now also reaches path traversal: `std/json::getValueAtText(...)` applies the same display contract to nested path reads, so callers do not need to manually compose `getValueAt(...)` with text conversion or invent their own missing-path fallback semantics.
- That symmetry now also covers caller-provided fallbacks: array/path text projection has `arrayGetTextDefault(...)` and `getValueAtTextDefault(...)`, so upper layers do not need to wrap stdlib helpers just to swap empty-string behavior for product-specific default text.
- The same completeness now applies to structured fallbacks too: object/array/path reads have explicit `*ObjectDefault(...)` / `*ArrayDefault(...)` variants, so callers can supply product-specific fallback containers instead of being locked to empty object/array behavior.
- The same completeness now reaches generic values too: `readObjectDefault(...)`, `arrayGetValueDefault(...)`, and `getValueAtDefault(...)` cover the raw `any` layer, so callers do not have to rebuild the most basic fallback behavior above `std/json`.
- The same safe-read contract now also owns the remaining request/response edges: `createRequest(...)` reads native event fields through `std/json` maybe-object readers, and `response_format_handlers_from_value(...)` now depends only on those shared readers for default-filling instead of a framework-local object guard.
- Product consequence: `Response.headers` now stores a native JSON object instead of a serialized JSON string, and response header emission iterates typed keys directly rather than calling `_json_keys(...)` / `_json_get(...)` on compatibility text.
- The same request-side cleanup is now in place too: `createRequest(...)` accepts a native event object, reads inbound `headers` as a native JSON object, and normalizes parsed `cookies` into native object state, so request helpers no longer read serialized JSON bags on the hot path.
- The request/server ingress boundary is tighter too:
  - `vj-express/request` now exposes `createRequest(...)` for already-parsed native event objects
  - the old raw event JSON-string request constructor has been removed
  - `vj-express/appServer::dispatchRequest(...)` now parses the inbound event once, checks `type` from the native object, and reuses that same object for request construction instead of mixing one raw `_json_get(...)` read into the hot path
- The same native-ingress direction now also reaches the testing support layer:
  - `vj-express/testing::mockRequestToRequest(...)` now constructs a native event object and delegates to `createRequest(...)` instead of hand-assembling JSON text
  - mock route params now stay as native JSON object state through `mockRequestParams(...)` before being rebuilt into typed `RequestParam[]`
- The request param ingress path is tighter too: `withParamsValue(req, native_object)` and `withParamPairs(req, RequestParam[])` are the active request-param rebuild APIs. The old raw JSON-string param helper has been removed instead of kept as a compatibility lane.
- The template/view lane is tighter too: compiled template parts/variables now live as typed `[string]` arrays inside `ParsedTemplate`, and config ingress is normalized through `templateConfigFromValue(...)` instead of raw `config_json` strings.
- The typed path is now explicit:
  - native object config values are a first-class contract for template/response rendering helpers
  - serialized `config_json` strings are no longer a template config API
  - canonical lower-level naming now follows that rule too: `templateRenderFileWithConfig(...)` / `templateRenderFileWithConfigResult(...)` are the product-facing config entrypoints, and the old `*Json` aliases are removed
- The same public-contract correction now applies to template data itself:
  - aggregate app-aware render helpers and response-level render helpers accept native object locals/data on the canonical path
  - serialized JSON text for render data remains compatibility ingress only, not the semantic center of the API
- Response content negotiation is tighter too: the lower response core now has typed `ResponseFormatHandlers`, canonical `formatResponse(..., handlers_value)`, and typed `formatResponseHandlers(...)`; the old `formatResponseJson(..., handlers_json)` string ingress has been removed.
- That typed response-negotiation contract is now less string-centric internally too:
  - `ResponseFormatHandlers.json` carries a native VJ/JSON payload (`any`), not an already-serialized JSON string
  - `formatResponseHandlers(...)` sends that payload through the same native JSON send lane as `sendJson(...)`
  - content negotiation no longer exposes a transport-JSON text ingress

The public onboarding examples now use `vj-express/mod` with direct handlers and `listen()`. Remaining manual dispatch loops are confined to perf-lab scripts, while explicit blocking loops live on `vj-express/appServer`, not the GA onboarding path.

## Verified Feature Status

### Core runtime and routing
- Middleware chain execution is implemented.
- Error middleware path is partially implemented for not-found, method-not-allowed, and missing-handler lookup failures.
- Sub-router mount and nested sub-router matching are implemented.
- Mounted-router middleware now executes with mounted-prefix scoping, and mounted routers can register scoped error middleware that runs before app-level fallback. Router mini-app behavior now covers routes, middleware, param handlers, and router-local error handling. Runtime route matching now uses the flattened route table rather than any serialized mount metadata, and both `Router` and `App` expose typed mount records with prefix, flattened route slice, param-handler slice metadata, and nested-child mount count. Mounted-router introspection now lives on lower-level app/router modules rather than on the aggregate onboarding facade, so the default surface stays centered on composition instead of mount bookkeeping.
- Mounted-router request context now also includes Express-like `base_url` semantics on the canonical path: root routes keep `req.base_url == ""`, directly mounted child routes observe their mount prefix, and deeper nested routers observe the cumulative mounted prefix. This comes from typed route-record ancestry, not from parsing compatibility mount metadata at request time.
- The canonical request path now also exposes minimal matched-route identity as both `req.route_path` and `req.route`. The current typed `req.route` object includes `method`, `path`, and `direct`. This is intentionally narrower than Node Express `req.route`: VJ currently commits to a typed minimal route object first, while fuller route/app/res lifecycle linkage remains open Stage 9C work.
- The current semantic comparison to Node Express is for boundary-setting only, not a product parity claim:
  - Node Express documents `Router` as a mountable mini-app, keeps parent params hidden unless `mergeParams` is enabled, exposes a richer `req.route`, and treats `res.links(...)` values as `Record<String, String | String[]>`.
  - VJ Express now matches the mini-app direction and the `res.links(...)` relation-array contract, but still diverges on two deliberate points: mounted parent/child params with distinct names are flattened together by default with no separate `mergeParams` switch, and `req.route` is still a typed minimal object rather than a clone of Express internals.
  - Product consequence: sales/support copy must only describe a Node Express parity claim when a specific surface is listed in the GA/Beta table below and backed by current evidence. Otherwise the comparison stays descriptive, not promotional.
  - Architecture consequence: this keeps the framework surface thin and pushes missing expressiveness down into the language/runtime layer first, which is the right direction for a product-grade VJ instead of preserving compatibility-shaped shims.
- A fresh example of that philosophy is now closed below the framework surface:
  - explicit imported `App` typing used to destabilize nested middleware-chain fields because lower-layer struct rebuild heuristics treated legitimate `any` fields as corruption
  - the fix landed in semantic/type reconstruction, not in `vj-express/app`: imported owner-module types now stay hydrated, and typed app/router contracts behave the same through inference and explicit annotation
  - this is closer to Node Express's real product shape: the framework contract should not depend on whether callers wrote an explicit type name around `app`
- The canonical response path now also exposes request linkage directly on `res.req`. This is still narrower than a full Node Express lifecycle mirror, but it is now carried by the request object rather than a separate `Response` mirror.
- The app-side mount path is now fully structured: `vj-express/app` exposes only `mountedRouterCount(...)`, `mountedRouterAt(...)`, and focused field helpers over canonical router records. There is no app-side compat-mount accessor lane anymore.
- The typed mount path now stands on its own: structured mount flows keep all runtime inspection on typed router records, and no raw JSON mount mirror or compat record layer is part of the app model anymore.
- The request bootstrap path is also less string-centric now: `createRequest(...)` starts from native JSON object state and reads method, URI, body, IDs, and headers from that object instead of routing through raw event-string `_json_get(...)` lookups.
- Route registration and mounted child-route rewrites no longer treat `Router.routes` as the runtime source of truth. The runtime route table is now stored as canonical `[RouteRecordInfo]` on `Router`, and lower-level inspection now stays on typed helpers such as `routeRecords(...)`, `paramHandlers(...)`, and `mountedRouters(...)`; the old bulk router JSON dump helper has been removed instead of being carried as a debug-shaped shadow contract.
- Canonical app-level method registration now includes explicit `headRoute(...)` and `optionsRoute(...)` wrappers on top of the same direct-handler route contract used by `getRoute(...)`, `postRoute(...)`, and the other verb helpers.
- The public GA facade now also exposes `appRoute(app, path)` and `routerRoute(router, path)` as route-builder objects so multi-method registrations can stay grouped by path without needing a separate compatibility shell. Those builders now also carry route-local middleware variants and typed middleware arrays, so method-specific callback chains stay attached to the grouped route contract instead of leaking back into ad-hoc top-level helpers.
- The public GA facade keeps `routerRouteHead(...)` on `vj-express/router`, so the Router mini-app surface stays complete on the owning module without widening `vj-express/mod` for one extra HEAD convenience helper.
- The current method-semantics contract is now:
  - `HEAD` now follows the core Express ordering rule: `GET` is automatically used for `HEAD` only when no earlier explicit `HEAD` route was registered for that same path
  - `allowedMethodsList(...)` exposes the public method surface for a matched path, including synthetic `HEAD` when `GET` exists and synthetic `OPTIONS` when the path is routable
  - runtime `OPTIONS` requests use explicit `OPTIONS` routes first, then fall back to an automatic `204` + `Allow` response when the path is otherwise routable
  - transport-level `HEAD` no-body handling is already enforced below the facade; the remaining gap versus Node Express is richer lifecycle parity, not the core GET-to-HEAD dispatch rule
- Those remaining compatibility/debug views are now also built directly from typed router state at the boundary instead of maintaining hand-spliced JSON assembly or stringify-then-parse detours through intermediate helper state.
- The same rule now applies to middleware debug views too: router debug output prefers middleware entries rebuilt from canonical `MiddlewareEntryRecord[]` metadata rather than trusting the mutable `middlewares` mirror string.
- `vj-express/errorCore` is now the canonical `HttpError` and error-construction layer. `vj-express/middlewareCore` stays supported, but it now fronts `errorCore` and the typed middleware chain core instead of owning a second error model.
- The middleware chain itself is now on the same product trajectory:
- `MiddlewareChain.entry_records` now keeps the single typed `MiddlewareEntryRecord[]` stack as the internal truth; the old duplicate `middlewares` alias has been removed
- `MiddlewareEntryRecord.handler_name` is now the only middleware diagnostic-name source; the old parallel `*_handler_names` arrays have been removed so handler names cannot drift away from their layer records
- The older simplified `Middleware { name, path, handler_name }` shell and `middlewareEntryAt(...)` accessor have been removed; middleware layer inspection now uses the full typed entry-record contract.
- serialized middleware JSON inspection has been removed from the public middleware surface; `middlewareEntriesValue(...)` is the remaining structured inspection boundary
  - practical consequence: mounted middleware/runtime behavior and router debug views do not depend on a mutable mirror string staying in sync
- The same product-shape cleanup is also continuing in the lower JSON stdlib:
  - `std/json` now exposes canonical `arrayLength(...)` for native JSON/VJ arrays
  - `std/json` now also exposes canonical `objectKeys(...)` for typed key enumeration
  - the same cleanup now covers typed field and string-array projection helpers too: `objectStringFields(...)` and `stringArray(...)` are the canonical names
  - the same cleanup now also covers the core native-value verbs: `parseObject(...)`, `parseArray(...)`, `normalizeObject(...)`, `mergeObject(...)`, `clone(...)`, and `text(...)` are the canonical names, while the older `*Value` forms remain only as compatibility naming
  - the same cleanup now also covers parseability checks: `std/json::canParse(...)` is the canonical product-grade name
- The public middleware facades have also been tightened at the export-signature level: wrapper functions in `vj-express/middleware` and `vj-express/middlewareCore` now expose the canonical imported underlying types directly in their function signatures, so the public helper path stays bound to canonical types instead of another alias layer.
- `vj-express/middleware` no longer carries its own independent public middleware-chain implementation either; its chain helpers now delegate to `middlewareChainCore`, so the public helper module does not drift into a second middleware state model.
- Namespace-imported helper paths are green again on the rebuilt compiler/runtime too: `tests/vj-express/testMiddlewareExtended.vj` now covers `middlewareCore`, `cookieSupport`, `basicAuthSupport`, and related helper calls together, and the last remaining failure in that regression was fixed in `cookieSupport.lookupCookieValue(...)` rather than by another compatibility detour.
- Middleware registration and mounted middleware merges now follow the same pattern: compatibility middleware JSON is assembled through native `std/json` object builders and array append helpers rather than manual bracket-splice string assembly, so router mini-app middleware state is materially less fragile even before the full typed-contract endgame lands.
- The same “fix it below Express” rule also now covers the broader string substrate, not only view comparisons:
  - the VM string paths used by rendered HTML comparisons and file-backed template bodies read `VjString.length` and raw bytes directly instead of assuming C-string `strcmp(...)` / `strlen(...)` semantics
  - the active source-level `std/string` implementation in `src/stdlib/string_lib.cpp` now also treats string length as first-class runtime data across `split`, `join`, `substring`, `indexOf`, `startsWith`, `endsWith`, `replace`, `repeat`, `reverse`, `charAt`, and `format`
  - string stdlib search/replace flows, JSON native-value conversion, array string sorting, and collections string storage now also preserve explicit VJ string lengths instead of truncating through C-string helpers
  - `stdlib/std/string.vj` snake_case compatibility exports no longer add a second VJ-level forwarding hop before reaching the native builtin, which keeps existing Express helper code stable while Work Package 5 continues narrowing the public surface
  - Express now carries explicit lower-layer regressions for that contract through `tests/vj-express/testModInlineViewRegression.vj`, `tests/vj-express/testModWideInlineViewRegression.vj`, `tests/vj-express/testStringJsonBinarySafetyRegression.vj`, `tests/vj-express/testCollectionsBinaryStringRegression.vj`, and `tests/vj-express/testStringStdlibBinarySafetyRegression.vj`
- The same rule now also applies to file-handle transport beneath file-backed framework features:
  - `src/stdlib/io_lib.cpp` no longer forges `VjFile*` into fake object values
  - VJ runtime values now include a first-class `VJ_OBJ_FILE` wrapper, so stdlib file handles cross the value system as real runtime objects
  - byte-safe file reads/writes now preserve explicit string lengths through `io.read(...)`, `io.readAll(...)`, `io.write(...)`, and `io.writeLine(...)`
  - this matters to Express even though the repair is below the framework, because template/view loading and other file-backed paths cannot be treated as product-grade if the language-level file object model is undefined behavior
- `vj-express/appRoutes` is also moving onto that same contract: route/middleware/error-middleware mutators now rebuild apps primarily through shared `appWithRouteRuntime(...)`-style helpers, instead of hand-copying `App` fields and separately mirroring direct-handler tables in each mutator.
- Route matching has now completed the same migration: `vj-express/router` exposes structured `RouteMatchResult` plus `matchRouteInfo(...)` for typed consumers, while the runtime derives params and direct-handler routing from the canonical `RouteRecordInfo` and `pathExtractParams(...)`. The legacy JSON route-match wrapper has been removed from the product surface.
- The same boundary now exists one layer deeper too: runtime route scanning no longer reconstructs each route through compatibility JSON before matching it. `routerCore::RouteRecordInfo` and `routeRecordAt(...)` are the canonical internal read path, and the old route JSON view has been removed.
- Even the remaining compatibility/debug views are now less text-centric than before:
  - middleware summaries still have a native JSON value builder underneath (`middlewareEntriesValue(...)`) where a JSON-shaped diagnostic really is useful
  - param-handler summaries are derived from structured records, not from synchronized compatibility arrays
  - router debug/result assembly no longer has to stringify those summaries and parse them back immediately just to attach them to a larger JSON payload
- The same tightening now covers route-param and app-compat summary assembly too: typed route params are built from native values first rather than `stringify -> parse` round-trips, and app-side compat mount mirroring now has an explicit native summary-value helper underneath the final legacy string mirror.
- Method-not-allowed lookup is now on the same trajectory: route decoding/scanning is shared instead of duplicated, and `allowedMethodsList(...)` exposes the typed route-method set used by runtime and tests.
- That typed method set now stays typed through the main app-server error path too: method-mismatch handling no longer stringifies `allowedMethodsList(...)` just to parse it back into `HttpError.details.allowed_methods`, and lower-level error helpers expose direct list-based constructors for callers that already have `[string]`.
- Public-surface consequence: `vj-express/mod` no longer carries route-introspection helpers at all. Typed diagnostics such as `RouteMatchResult`, `matchRouteInfo(...)`, and `allowedMethodsList(...)` now stay on `vj-express/router`, while the aggregate facade keeps only app/router composition plus handler-facing request/response helpers.
- `RouteMatchResult` is now intentionally scalar-only: it keeps route metadata (`matched`, `direct_handler_name`, `base_url`, `route_method`, `route_path`, `direct`) while param arrays and direct-route indices stay anchored to canonical route-record helpers. `appServer` rebuilds request params via `pathExtractParams(...)` and `RouteRecordInfo` instead of trusting a bulk route-match payload.
- Local bindings now preserve the same precise struct shape when the initializer is an imported route/record helper result, so `let record = routeRecordAt(...); record.direct_handler_name` stays on the typed route-record contract instead of falling back to a looser shell value.
- Request param transport has now crossed the same line: the runtime path uses typed `RequestParam[]` records on `Request`, and the public `pathExtractParams(...)` helper now returns typed params directly too.
- The same philosophy now applies to transport truth too: once parameter rebinding was repaired in `src/ir/ir_builder.cpp`, live HTTP custom headers started appearing on wire again, which is exactly the kind of below-Express semantic coherence Node/Express gets for free from JavaScript and VJ has to guarantee deliberately.
- One lower-level caveat was surfaced during this push and is now partially repaired at root cause instead of only worked around in Express:
  - active array builtins now preserve typed array contracts through semantic checking and IR semantic-type recovery instead of collapsing back to `any`
  - for `[T]`, `_array_get(...)`, `_array_get_at(...)`, and `_array_pop(...)` now preserve `T`, while `_array_push(...)`, `_array_set(...)`, `_array_reverse(...)`, and `_array_sort(...)` preserve `[T]`
  - `_array_get(...)` / `_array_get_at(...)` now also lower through the same `IR_ARRAY_GET` lane as direct `arr[index]`, so helper-based reads and direct index reads no longer diverge on struct member access or local rebinding
- `tests/vj-express/testMountedRouterStructArrayAccess.vj` and `tests/vj-express/testModMountedRouterInfoAlias.vj` lock that repair for lower-level `MountedRouterInfo` access
  - direct index expressions now follow the same rule through aliases too: semantic index typing and IR semantic-type recovery both resolve array aliases before extracting element types, so canonical facade aliases do not reintroduce typed-array field-access loss (`tests/vj-express/testMountedRouterStructArrayAliasAccess.vj`)
  - regex builtin producers are now expected to follow that same contract too: `_regex_split(...)` and `_regex_find_all(...)` must return real runtime arrays, not `VjList*` disguised as generic objects
  - native JSON values can now also live safely in struct fields and immutable rebuild flows: `any` is resolved consistently for struct-field types, `std/json` now exposes `clone(...)` / `objectRemove(...)`, and the app/response local-settings bags now use native JSON object state instead of string-only bags
  - the old “keep the route table in parallel arrays for safety” rationale has now been retired for the active canonical route-record lane: mounted metadata moved first, then route records themselves moved onto typed struct-array storage without reopening the old field-access/runtime regressions
- Runtime mutations on `Router` (`addRoute*`, `routerUse*`, `setParamHandler*`) no longer carry raw compatibility mount JSON as mutable router state; legacy compatibility summaries are maintained only through explicit app-level compatibility paths (`App.mountRouter`) or on-demand derivation helpers.
- Router-side mounted-router metadata is now also stored as canonical `[MountedRouterInfo]` rather than five synchronized mount arrays, so the framework is exercising typed struct-array storage in a real runtime contract instead of only at helper-return boundaries.
- App-level structured mount helpers still cover full mount slice metadata at the lower level (`vj-express/app`), including `mountedRouterAt(...)`, `mountedRouters(...)`, `mountedRouterRouteStartAt(...)`, and `mountedRouterParamHandlerStartAt(...)`, while the aggregate facade keeps only the higher-level count/prefix helpers.
- `appUseRouter(app, ...)` mounts a child router into an app using the typed structured contract, and app rebuilds keep only typed mount state.
- The structured mount rebuild path is centralized back in `vj-express/app`: `appWithRouteRuntime(...)` owns runtime rebuilds, while `appRoutes` no longer hand-assembles any mount metadata shim at all.
- The general app rebuild path is split from that mount lane more explicitly too: ordinary app state changes route through `vj-express/app::appWithCoreState(...)`, which preserves typed mount state without carrying legacy mirror fields forward.
- Mounted parent and child params with distinct names are now part of the verified contract: a mount such as `useRouter(router, "/orgs/:orgId", child)` combined with a child route like `/users/:userId` exposes both `orgId` and `userId` to param handlers and the final route handler. This is the fixed mounted-router behavior on the canonical path, not an opt-in `mergeParams` compatibility mode. Duplicate param-name shadowing is now frozen as an explicit contract instead of remaining an edge case.
- Duplicate param-name shadowing is now also part of the contract:
  - when the same param name appears multiple times in a flattened mounted route, `getParam(req, ...)` resolves the most specific occurrence, so inner mounted routes shadow outer mount params by default
  - param handlers still execute in path order, but reads now have an explicit, deterministic shadowing rule instead of an undefined edge case
- Request contract note versus Node Express:
  - VJ now commits to `req.base_url` on the mounted-router canonical path.
  - VJ now also commits to `req.route_path` plus a typed minimal `req.route` object as the matched-route linkage contract on the canonical path.
  - VJ does not currently expose a separate `mergeParams` switch; the fixed mounted-router scope is that distinct parent/child params flatten together by default.
  - Duplicate param-name shadowing is now frozen as "inner-most wins" on `getParam(...)`.
- Param middleware and wildcard support are implemented.
- The active wildcard contract is now explicit:
  - legacy catch-all `*` is supported and captures the tail under the `"*"` param key
  - named catch-all `*name` is also supported and captures the remaining tail under that named param key on both the linear matcher/runtime dispatch path and the radix-router path
  - brace optional segments are now also supported on the canonical matcher path, including whole-segment optionals such as `/users{/:id}` and mixed suffix forms such as `/files/:file{.:ext}`
  - this gives Stage 9C a concrete path-syntax contract without yet claiming full Express 5 parity for every historical path-parser edge
- The active route-specificity rule is now explicit too:
  - for competing matches on the radix path, static routes win over param routes, and param routes win over wildcard fallback
  - this keeps routing behavior predictable and closer to the practical expectations Express users bring, instead of letting insertion order silently decide which broad route steals a more specific one

### Routing support matrix (GA boundary)

GA contract for route registration and path matching is now explicit:

- Supported now:
  - Function route registration via `getRoute`, `postRoute`, `routeGet`, `routePost`, etc.
  - Route-builder helpers via `appRoute(path)` and `routerRoute(path)`, including route-local middleware variants.
  - Path tokens: literals, `:param`, regex-like params, `*`/`*name` wildcard tails, brace optional segments.
  - Methods: `GET`/`POST`/`PUT`/`PATCH`/`DELETE`/`HEAD`/`OPTIONS` with explicit `HEAD`/`OPTIONS` policy.
  - Direct route-handler middleware ordering and `next()`-style control (`*WithMiddleware(...)` family).
- Deferred / not in first GA:
  - route-handler arrays on a single method/path (use route-local middleware arrays instead)
  - `app.route()`/`router.route()` parity for callback arrays
  - `mergeParams` mode, and advanced Express 5 route edge syntax beyond the above
- Explicit behavior for this boundary:
  - when a path/method has no match, result is `404`/`405` decision by canonical method-path resolution, not compatibility fallback
  - wildcard and optional-segment behavior is now tested and the same contract is enforced on linear and radix matcher paths

### Route syntax compatibility table

Compared with Node Express behavior, this table is intentionally explicit:

| Syntax / Feature | Node Express baseline | VJ GA contract | Decision |
| --- | --- | --- | --- |
| `:param` path params | supported | supported | GA |
| regex-like params (e.g. `/:id(\\d+)`) | partially supported | supported as implemented regex-like segments | GA (implemented) |
| wildcard `*` | supported (catch-all) | supported | GA |
| named wildcard `*name` | supported | supported | GA |
| brace optional segments (`/users{/:id}`) | supported in Express path parser | supported for major common forms | GA |
| callback array on one route | supported | deferred | **GA: not guaranteed** |
| `app.route()` / `router.route()` callback-chain parity | supported | deferred | **GA: not guaranteed** |
| `mergeParams` flag behavior | supported when requested | no separate opt-in/opt-out flag; distinct names flatten by default and duplicate names shadow inner-most | **GA: unsupported as a separate compatibility switch (explicitly deferred)** |
| async/promise route rejection -> `next(err)` | supported | language/runtime work ongoing | **GA: explicitly deferred** |

- Regex-based route matching is implemented.

### Request and response APIs
- Request helpers include path/query/header content negotiation utilities.
- The minimum GA request contract now includes parsed cookie state plus `acceptsLanguages(...)` on top of the earlier method/path/query/header/ip/protocol/original-url surface.
- Response cookie output now has a typed `CookieOptions` contract, supports multiple `Set-Cookie` header lines on one response, and rejects header-injection characters in cookie names, values, and attributes.
- `accepts(...)`, `acceptsEncoding(...)`, `acceptsCharset(...)`, and `acceptsLanguages(...)` now share a basic HTTP negotiation path with q-value weighting, `q=0` exclusion, wildcard matching, and language primary/region fallback. Full MIME parameter negotiation and broader `accepts` package parity remain outside the current minimum GA promise.
- Multi-hop trust-proxy-aware `ips` is still deferred. The current GA promise is first-hop `ip` only.
- `App.settings` is now part of the typed app contract as a native JSON-backed settings bag, with `setSetting(...)` accepting native values, `getSettingValue(...)` exposing them directly, and `getSetting(...)` remaining as a convenience string projection on `vj-express/app`.
  - this now includes first-path app/view settings too: `setViewCacheEnabled(...)` stores a real boolean and `enableGzip(...)` stores a real numeric level instead of string sentinels
- Canonical boolean settings now sit on that same typed settings substrate: `enable(...)`, `disable(...)`, `enabled(...)`, and `disabled(...)` are part of the app contract and do not rely on a second feature-flag store.
- `App.locals` is now part of the typed app contract as a native JSON-backed shared state bag, with `setAppLocal(...)` accepting native values, `getAppLocalValue(...)` staying on `vj-express/app` for direct native reads, and `getAppLocal(...)` staying on `vj-express/app` for the convenience string projection instead of living on `vj-express/mod`.
- Response helpers include status, set/append header, type, `attachment`, `links`, `sendText`, `sendStatus`, json/jsonp, redirect, location, vary, download, cache helpers, end semantics, and reliable `headersSent(...)` / double-send blocking in the direct helper path.
- That `headersSent(...)` contract is now cleaner internally too:
  - response helpers no longer perform a second helper-local sent-state mutation after `net.serverReply(...)`
  - the terminal sent-state transition is owned by the lower `std/net` reply primitive itself on both VM and native lanes
  - `Response` no longer carries a stale public `sent` field, so handler-facing lifecycle truth is more clearly runtime-owned instead of split across transport code, helper-local bookkeeping, and copied struct state
- The response JSONP lane is now typed-first too:
  - `sendJsonp(res, callback, data)` accepts native VJ/JSON payloads and serializes them through the same lower JSON substrate as `sendJson(...)`
  - serialized JSON text is not a JSONP response contract; callers should pass native values and let the framework serialize
  - the lower substrate owns payload serialization through `std/json::canonicalText(...)` instead of leaving it as a response-local heuristic
- Public request/response helper docs should continue to treat `vj-express/request` and `vj-express/response` as the canonical contract. Internal split helpers such as `responseCore` / `responseModelCore` are implementation detail only and should not be used directly in customer-facing guides.
- The aggregate onboarding surface should mirror the mainstream request/response helper set closely enough that a first small app does not need to know where `request.vj` stops and `response.vj` starts.
- `Response.locals` is now part of the minimum typed response contract as a native JSON-backed per-response state bag, with `setLocal(...)` accepting native values, `getLocalValue(...)` exposing them directly, and `getLocal(...)` remaining as a convenience string projection.
- JSON response sending is now consolidated:
  - canonical `sendJson(...)` sends native JSON data and performs serialization itself
  - serialized JSON text is no longer a response-helper contract; callers should parse/construct native values before sending
  - `sendJsonp(...)` remains the separate JSONP capability because it represents a different response format, not an alternate JSON serialization entrypoint
  - `vj-express/mod` and `vj-express/response` now teach the same canonical JSON response shape instead of exposing overlapping names
- Template rendering now has an explicit locals merge contract:
  - `vj-express/response` render helpers merge `Response.locals` with explicit render data
  - `vj-express/mod` render helpers merge `App.locals`, then `Response.locals`, then explicit render data
  - explicit render data has highest precedence
  - the merge now happens on native JSON object state first, and only stringifies once at the final template-render boundary
- The minimum app-aware view contract now includes:
  - `views` directory
  - view file extension
  - view cache enabled/disabled flag
- Template file/layout rendering now has a structured diagnostic path via `TemplateRenderResult`, including stable error codes such as `VIEW_NOT_FOUND`, `LAYOUT_NOT_FOUND`, `RESPONSE_ALREADY_SENT`, and `RESPONSE_SEND_FAILED`.
- One lower-layer string caveat still remains outside the interpreter/VM path:
  - native/LLVM compiled executable string entrypoints have now started the same convergence:
    - `src/runtime/vj_native_runtime.*` now use a first-class native string object with explicit byte length
    - `src/codegen/llvm_backend.cpp` now materializes string literals through `vj_string_from_bytes(...)` so native constants do not bypass that contract
    - upstream IR now carries explicit string constant length too, and `ir_builder` string pooling plus backend codegen consume that metadata directly instead of rebuilding length via `strlen(...)`
    - `tests/codegen/test_native_pipeline.cpp` now verifies compile-and-run byte preservation on the real native executable path for embedded-NUL literal print and concat flows
    - native `any` transport is no longer a hard blocker for the first `std/json` value lane on host builds:
      `IR_TYPE_ANY` now survives lowering, native strings are boxed before crossing an `any` boundary, and `_json_*` builtins now lower into a dedicated `vj_builtin_json_*` runtime namespace
    - `tests/codegen/test_native_pipeline.cpp` now also covers a real host-native JSON value flow (`json.object()` + `json.objectSet(...)` + `json.stringifyValue(...)`)
    - the same compile-and-run lane now also covers active `std/fs` flows (`exists`, `write`, `append`, `isFile`, `fileSize`, `readDir`, `read`) after lower-layer repairs to:
      - single-source the `_fs_*` builtin contract
      - preserve structured aggregate returns such as `[string]` through monomorphization and IR building
      - lower `IR_TYPE_ARRAY` as the runtime dynamic-array handle instead of a fixed LLVM aggregate
      - return real native array handles from host-native `vj_fs_read_dir(...)`
  - Express GA should still treat native-path string closure as in-progress rather than fully proven everywhere, but the old “all native strings are raw `const char*`” blocker is no longer the current state

### Body parsing
- Request creation preserves raw `req.body` text and now exposes parsed native structured bodies through `req.body_value` / `getBodyValue(req)`.
- `getBody(req)` is the explicit raw-body accessor; the older misleading `getJsonBody(req) -> string` surface has been removed.
- `jsonBodyParser` is the canonical JSON body middleware; malformed JSON raises `BAD_REQUEST` through the error-middleware pipeline.
- `urlencodedBodyParser` is the canonical flat form body middleware; malformed percent escapes raise `BAD_REQUEST` through the error-middleware pipeline.
- `textBodyParser` exposes `text/plain` bodies through the same structured body slot as strings.
- `rawBodyParser` exposes `application/octet-stream` bodies as binary-safe strings, matching VJ's runtime string substrate instead of pretending Node's Buffer type exists.
- `getJsonBodyValue(req)` remains the JSON-specific convenience accessor over the same structured body slot.
- Node Express delegates multipart handling to its ecosystem, but VJ Express's buffered `multipart/form-data` parser and typed request accessors are a GA request-parsing contract. Streaming uploads, storage adapters, retention policy, and upload validation remain application/ecosystem responsibilities rather than implicit framework promises.

### Security and reliability
- CORS helper path is implemented in `vj-express/appRoutes`, and `vj-express/mod` keeps it off the default facade so the aggregate entrypoint stays small.
- Security headers and CSP helper paths are implemented through `enableSecurityHeaders(app)` / `setContentSecurityPolicy(app, ...)`; `appServer` initializes `Response.headers` from those app-level defaults before middleware and route handlers execute.
- This intentionally differs from Node Express's mutable `res` object mechanics: VJ Express keeps the value-style `Response` model and applies cross-cutting default headers at dispatch response creation, so normal route responses, error responses, and CORS preflight responses share one source of truth.
- `staticMiddleware(root)` is the canonical static file middleware factory; mounted app middleware receives a base URL so static serving can strip the mount prefix, reject traversal, and fall through on misses.
- File responses now use `Response.req` for conditional request semantics: `sendFile(...)` and `downloadFile(...)` emit `Content-Length`, weak `ETag`, and `Last-Modified`, while both `If-None-Match` and `If-Modified-Since` can produce `304 Not Modified` on the real dispatch path. This now follows the Node/Express philosophy more honestly: HTTP validator behavior is built on shared stdlib/runtime time and filesystem truth, not on framework-local string heuristics. Range requests and streaming still remain future hardening work.
- `basicAuthMiddleware(username, password)` is the canonical minimal Basic Auth middleware factory. It uses the same explicit `next()` pipeline as other middleware, challenges invalid requests with `401` plus `WWW-Authenticate`, and continues only on valid credentials.
- CSP helper path is implemented.
- Per-IP rate-limit state is implemented via C-level net builtins and VJ wrappers.
- ETag and cache helpers are implemented.
- Gzip response path is implemented through C builtin and VJ wrapper.
- Full sessions, JWT/passport-style auth, production credential stores, rotation policy, and signed session cookies are Beta/ecosystem scope rather than Stage 9C core GA.

### Performance and infrastructure
- Radix router integration exists, but its public status is perf-lab until Stage 9C performance evidence promotes it.
- Keep-alive and pool controls exist, but their public status depends on release evidence.
- TLS/HTTPS API path exists, but its public status depends on release evidence.

## Known Limits

1. Session middleware backing store
- Session structs and helpers are present.
- Full production-grade session middleware wiring still depends on a C-level session store strategy.
- Basic Auth is intentionally smaller: `basicAuthMiddleware(...)` is supported as a simple middleware helper, not as evidence that the whole auth/session product area is GA.

2. Transparent compression middleware
- Gzip support is implemented and usable through `sendGzipResponse(...)`, backed by the VM `_net_server_reply_gzip` builtin and bytes-aware HTTP backend replies.
- The current response pipeline is opt-in for compression flows.
- Fully transparent middleware interception for compression is not the default path yet.

3. Debug output volume during tests
- Some runs can emit very large debug streams.
- Use timeout-guarded test commands to prevent terminal/editor lockups.

## Validation Snapshot

These checks were validated during the latest review cycle:
- zig build succeeds.
- tests/vj-express/testRouter.vj succeeds.
- tests/vj-express/testMiddleware.vj succeeds.
- tests/vj-express/testNewFeatures.vj succeeds.
- Old variant-router tests have been removed with their source modules; product coverage now sits on the canonical app/router/mod route-builder and middleware regressions.

## Safe Test Execution Pattern

Use bounded runs for long or noisy test outputs:
- perl -e 'alarm shift @ARGV; exec @ARGV' 20 $VJ_ARTIFACT_ROOT/bin/vj run tests/vj-express/testRouter.vj
- perl -e 'alarm shift @ARGV; exec @ARGV' 20 $VJ_ARTIFACT_ROOT/bin/vj run tests/vj-express/testMiddleware.vj
- perl -e 'alarm shift @ARGV; exec @ARGV' 20 $VJ_ARTIFACT_ROOT/bin/vj run tests/vj-express/testNewFeatures.vj

## Development Policy

For framework evolution:
- Treat the GA candidate modules above as the canonical API contract.
- Do not reintroduce parallel toy router modules beside the canonical app/router stack.
- Record any status change in docs/plan/vj-express-implementation-status.md and this file together.
- Do not move a compiler/runtime workaround into Express to close a commercial readiness task.
- When documenting non-GA modules, label them as internal, compatibility, experimental, legacy, or perf-lab at the point of use.
- Do not call string-based route registration product-grade; direct function handlers are required for Express GA.

## Related Documents

- docs/stages/stage9c-express-commercial-readiness.md
- docs/plan/vj-express-implementation-status.md
- docs/express/KNOWN_ISSUES.md
- docs/guides/modules.md
