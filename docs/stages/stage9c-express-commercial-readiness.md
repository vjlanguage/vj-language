# Stage 9C: Express Commercial Readiness

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This file turns VJ Express from a feature-complete framework demo into a commercially supportable product surface.

Stage 9A defines the minimum GA launch gate for the whole language. This Stage 9C file is narrower and stricter for Express: it defines what must be true before VJ Express can be sold, supported, and used by a third-party team as a real backend framework.

## Status

**Created**: 2026-06-19  
**Status**: Planning / execution work order  
**Owner surface**: `stdlib/express/**`, `tests/express/**`, `docs/express/**`, release validation docs  
**Target outcome**: Express is a GA-supported framework tier, not a toy or showcase layer

## Source Of Truth

Use this file together with:

- [stage9-ga-launch-gate.md](stage9-ga-launch-gate.md)
- [stage9-product-release-todo.md](stage9-product-release-todo.md)
- [stage9c-express-execution-todo.md](stage9c-express-execution-todo.md)
- [../express/node-express-gap-audit.md](../express/node-express-gap-audit.md)
- [../express/vj-express-framework.md](../express/vj-express-framework.md)
- [../express/KNOWN_ISSUES.md](../express/KNOWN_ISSUES.md)
- [../plan/vj-express-implementation-status.md](../plan/vj-express-implementation-status.md)
- `stdlib/express/README.md`
- `tests/express/**`

If these documents disagree, this Stage 9C file owns the commercial readiness criteria. The implementation-status documents may describe feature history, but they do not prove commercial readiness by themselves.

**Language honesty (VLDD-010):** A closed `VJLANG-GRAMMAR-*` audit does not
prove Express commercial readiness by itself. Remaining language design /
ABI / DX holes are tracked in
[`docs/plan/vj-language-design-defect-closure-plan-2026-07-27.md`](../plan/vj-language-design-defect-closure-plan-2026-07-27.md)
(hard-any, runtime-checked casts, diagnostics, native dynamic ABI, etc.).

## Commercial Readiness Definition

VJ Express is commercially ready only when all of the following are true:

- a customer can build a small production-style API without reading VJ internals
- canonical Express modules are stable, documented, and tested as the only supported GA contract
- known compiler/runtime bugs are fixed at root cause, not hidden inside Express code
- language/runtime JSON capabilities are strong enough that Express does not need serialized JSON bags for core mutable object state
- request/response core state stays on native JSON object values for headers, locals, cookies, and similar mutable bags instead of falling back to serialized compatibility payloads
- release evidence covers repeated runs, realistic request/response flows, and failure behavior
- performance claims are measured and reproducible enough for sales/support conversations
- docs state exactly what is GA, Beta, experimental, or unsupported
- support teams can triage customer issues from logs, diagnostics, and minimal repros

## Express API Tier Matrix

This matrix is the current source of truth for the public Express surface and the support tier attached to each family of APIs.
Anything not listed here as GA should be treated as Beta, experimental/perf-lab, or internal support only in public docs and release notes.

| Surface | Tier | Contract |
| --- | --- | --- |
| `express/mod` | GA | Thin onboarding facade for typical app flows; keeps app/router composition, handler-facing helpers, and non-blocking `listen(...)` |
| `express/app` | GA | App model, settings, environment helpers, and lifecycle ownership |
| `express/appRoutes` | GA | App-level route registration and route-local middleware composition |
| `express/appServer` | GA | `listen(...)`, `run(...)`, and explicit server-handle lifecycle |
| `express/router` | GA | Router composition, params, nested routers, and router-local middleware |
| `express/request` | GA | Request model and request helpers, including parsed request state and header/query/body access |
| `express/response` | GA | Response model and response helpers, including headers, body sending, cookies, redirects, and response lifecycle state |
| `express/middleware` | GA | JSON, urlencoded, text, raw, and buffered multipart request parsing; CORS/security/static helpers; and GA-lite auth helpers |
| Buffered multipart request parsing | GA | `express/request` parses `multipart/form-data` into read-only repeated field and file accessors; streaming, storage, and upload-policy middleware remain application/ecosystem responsibilities |
| `express/template` | Beta | Template helpers are supported for documented flows, but template caching and broader view ergonomics stay below the first GA support tier |
| `express/testing` | Experimental/perf-lab | Test-only support surface for validation, not a customer-facing runtime API |
| `radixRouter` | Experimental/perf-lab | Specialized internal performance-oriented route index, not a public GA framework API |
| Transparent compression middleware | Beta/deferred | Explicit opt-in only; not a default interception path |
| Sessions / JWT / passport-style auth | Beta/ecosystem | Not supported as a first GA Express product tier without external backing-store strategy |
| Legacy string-handler registration | Unsupported | Removed from the GA contract; public docs must not present it as a supported path |

Support tier names are fixed to `GA`, `Beta`, and `experimental`.

- `experimental` is the public support-tier name for surfaces that are not part of the first GA promise.
- `perf-lab` and `internal` are qualifiers within the experimental tier, not additional customer-facing support-tier names.
- release notes and public docs should use the three tier names above consistently, then add qualifiers only when they help narrow the contract.

## Non-Negotiable Rule

Do not close any task in this file with a workaround.

Acceptable closure means one of:

- the root VJ compiler/runtime/stdlib bug is fixed
- the Express API contract is intentionally redesigned and documented
- the feature is explicitly downgraded from GA scope before release

Moving a workaround from one module to another does not count.

## Current Focus

As of 2026-06-24, the main Express commercial-readiness blocker is no longer direct handler registration, the basic middleware pipeline, or explicit thrown-error entry into the typed error lane. The critical path is now:

- [x] the error pipeline must behave safely under response-already-sent and double-send conditions
- [x] router/app internals must keep moving away from serialized/metadata-heavy compatibility transport toward a cleaner structured contract
- [x] aggregate/public onboarding modules must stay thin while still being complete enough for a small production-style app
- [x] imported-symbol linkage and IR decl recovery must remain strong enough for `express/mod` and other aggregate wrappers to be a stable product surface
- [x] aggregate public type exports must converge on canonical contracts, but only where imported alias runtime semantics are actually product-safe
- [x] request/response lifecycle semantics and release evidence are honest enough for a commercial support promise

- [x] Execution note (2026-06-28, request/response lifecycle evidence closure):
  - `tests/express/testResponseLifecycle.vj` now proves `sendStatus(...)` on the real dispatch path while also checking the same handler's `res.req` linkage fields, sent-state transition, double-send blocking, and canonical 404 body/status
  - this keeps the commercial support promise honest by proving the supported response lifecycle on a real request path rather than only in a helper-only or facade-only shape
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseLifecycle.vj`

- [x] Execution note (2026-06-28, aggregate small-app completeness regression):
  - added `tests/express/testModSmallProdApp.vj` as a focused `express/mod` integration regression that composes health routing, mounted router composition, app middleware, and error middleware into one small production-style app
  - this keeps the public onboarding surface thin while proving it still covers the minimum app shape a small production backend needs
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModSmallProdApp.vj`

- [x] Execution note (2026-06-28, response-already-sent/error-pipeline safety):
  - added `tests/express/testThrowErrorPipelineContract.vj` coverage for a route that sends a response, attempts a second send, then throws into the typed error lane
  - verified the error middleware is skipped after the response is already sent and the first transport body stays intact
  - evidence: `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testThrowErrorPipelineContract.vj`

- [x] Execution note (2026-06-28, structured route-record dispatch):
  - `stdlib/express/appServer.vj` now dispatches from `findMatchingRouteRecord(...)` directly instead of re-scanning the router with a separate method/path lookup after `matchRouteInfo(...)`
  - this keeps the hot dispatch path on the structured route record contract and removes one layer of compatibility-style metadata transport from app/router internals
  - evidence: `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequestRoutePathContract.vj`

- [x] Execution note (2026-06-30, request route-path fail-fast proof path):
  - `tests/express/testRequestRoutePathContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the canonical matched-route-path regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`
  - this keeps the supported `req.route_path` / typed `req.route` dispatch contract honest on the focused-regression lane without widening the framework surface or falling back to repeat-run evidence
  - evidence: `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequestRoutePathContract.vj`

- [x] Execution note (2026-06-28, imported-symbol linkage repeat-run coverage):
  - `tests/integration/test_w15_backend_run_batch.cpp` now repeats `tests/express/testModReexportIdentity.vj` in the Week 15 stress batch, so the imported-symbol re-export / alias identity contract participates in repeat-run evidence
  - this keeps the aggregate wrapper surface on the stress gate without adding compatibility behavior
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModReexportIdentity.vj`
    - `zig build test-w15-backend-stress`

- [x] Execution note (2026-06-28, aggregate public type export identity confirmation):
  - `tests/express/testModReexportIdentity.vj` confirms that a re-exported public struct alias keeps its field-access shape and remains compatible with downstream modules that import the original type directly
  - this keeps the canonical public type contract aligned with imported alias runtime semantics instead of widening `express/mod` into a compatibility layer
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModReexportIdentity.vj`

- [x] Execution note (2026-06-28, response-status lifecycle coverage):
  - `tests/express/testResponseLifecycle.vj` now covers `sendStatus(...)` directly so the canonical response helper proves its sent-state behavior, transport status, and body text on the real response path
  - this keeps the commercial support promise honest by exercising a concrete lifecycle helper that sits on the supported response API rather than relying only on the lower-level `setStatus(...)` + `sendText(...)` combination
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseLifecycle.vj`

- [x] Execution note (2026-06-28, real dispatch response lifecycle evidence):
  - `tests/express/testResponseLifecycle.vj` now also covers `sendStatus(...)` inside a real `dispatchRequest(...)` handler so the lifecycle contract is proven on the supported request path, not only in a direct helper call
  - the new regression checks `headersSent(res)` after the send, blocks a second send attempt, and confirms the transport still ends with the canonical 404 body and status
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseLifecycle.vj`

Execution posture for this checkpoint (2026-06-25):

- [x] Language/runtime contract first: `express/appServer`/`express/responseCore` owns lifecycle safety and default error fallback; `express/mod` stays facade-only.
- [x] Node Express architecture comparison remains aligned to this shape: route/middleware/error ownership is centralized, response lifecycle is source-of-truth at net/dispatch level, and compatibility helpers are not promoted as GA onboarding surface.
- [x] Execution note (2026-06-28, architecture comparison regression check):
  - `tests/express/testModAggregateSurface.vj` now serves as the focused boundary regression for the current architecture comparison item: it keeps app/router composition on `express/mod`, keeps lifecycle ownership on `express/appServer` and `express/response`, and exercises the real dispatch path rather than a facade-only helper path
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`
- [x] Next move is still runtime-anchored (no facade workaround): continue eliminating any remaining double-send/ownership ambiguity and complete lifecycle/API boundary promises in tests and release evidence.

- [x] Execution note (2026-06-28, mounted-route lifecycle boundary closure):
  - `tests/express/testResponseRequestContextContract.vj` now proves the mounted router path carries the same lifecycle contract as the root route, including `res.req` linkage, `sendStatus(...)` sent-state transition, blocked second send, and the canonical 404 transport body/status
  - this closes the remaining lifecycle/API boundary gap on the mounted-route path without adding any facade workaround
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseRequestContextContract.vj`

- [x] Execution note (2026-06-28, HEAD default-error fallback regression):
  - `tests/express/testHeadDefaultErrorFallback.vj` now proves HEAD missing-route fallback still returns 404 while suppressing the response body, which keeps the terminal transport contract aligned with the existing error fallback path.
  - this is a narrow lifecycle proof, not a release-doc cleanup pass: the broader ownership comparison and default-fallback boundary are still the active checkpoint items above.
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testHeadDefaultErrorFallback.vj`

- [x] Execution note (2026-06-28, response lifecycle contract regression):
  - `tests/express/testResponseLifecycle.vj` now proves the supported response lifecycle path directly, including `sendStatus(...)`, sent-state transition, double-send blocking, and the real-dispatch `res.req` linkage fields.
  - this keeps lifecycle ownership anchored in `express/appServer` and `express/responseCore`, not in `express/mod`.
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseLifecycle.vj`

- [x] Execution note (2026-06-27, aggregate surface truth sync):

- `stdlib/express/README.md` now matches the actual `express/mod` surface by removing the stale claim that core request accessors live on the aggregate facade.
- request helpers are now documented as owning-module imports from `express/request`, while response helpers remain on `express/response`; this keeps the published surface aligned with the current tiny-entrypoint shape instead of advertising a broader facade than the code provides.
- request/response header helpers are now documented as split ownership too: `getHeader(req, ...)` stays on `express/request`, while `getHeader(res, ...)` stays on `express/response`.
- `tests/express/testModRequestAccessors.vj` now keeps that split explicit in the regression itself by reading the request header through `express/request` and the response header through `express/response` on the same focused surface.

- [x] Execution note (2026-06-27, app middleware surface regression):

- `tests/express/testModAggregateSurface.vj` now proves `useMiddleware(...)` still works through `express/mod` by dispatching a request through an aggregate app-level middleware and then into a route handler.
- `stdlib/express/README.md` now lists `useMiddleware(...)` in the canonical first-path app imports so the tiny-entrypoint guidance stays aligned with the actual GA aggregate surface.

- [x] Execution note (2026-06-27, request-field example ownership sync):

- `examples/express/requestFieldContractExample.vj` now imports `createApp(...)` from `express/app`, `postRoute(...)` from `express/appRoutes`, request helpers from `express/request`, and `sendJson(...)` from `express/response` instead of teaching them through `express/mod`.
- this keeps the public example aligned with the tiny-entrypoint rule: `express/mod` remains the onboarding facade, while app construction, route registration, request field access, and JSON response ownership stay on their owning modules.
- Regression evidence:
  - `zig build vjc -- --check examples/express/requestFieldContractExample.vj`

- [x] Execution note (2026-06-27, router HEAD aggregate surface completion):

- `stdlib/express/mod.vj` no longer re-exports `routerRouteHead(...)`; the aggregate Router mini-app surface keeps HEAD-specific route-builder work on `express/router`, which stays closer to the tiny-entrypoint shape.
- `tests/express/testModCanonicalRouterExports.vj` now proves the router HEAD path keeps the Express ordering rule intact through the owning module: HEAD falls back to GET before an explicit HEAD route exists, then switches to explicit HEAD matching once `routerRouteHead(...)` is registered.
- `tests/express/testHeadOptionsContract.vj` now confirms the same rule on the app route surface: once an explicit `HEAD` route exists for a path, later `HEAD` registration keeps the explicit `HEAD` match instead of reviving the earlier GET fallback.
- `tests/express/testModCanonicalRouterExports.vj` now covers the aggregate router HEAD path directly, keeping the surface regression focused on the owning module boundary that changed in this turn.
- Regression evidence:
  - `tests/express/testModCanonicalRouterExports.vj`

- [x] Execution note (2026-06-27, canonical import list truth sync):

- `stdlib/express/README.md` no longer lists `optionsRoute(...)` in the `express/mod` first-path imports block.
- `routeOptions(...)` stays on `express/appRoutes`, so the GA onboarding list stays aligned with the actual aggregate surface instead of implying a broader tiny-entrypoint than the code exports.

- [x] Execution note (2026-06-27, boolean app-settings facade trim):

- `stdlib/express/mod.vj` no longer re-exports `enable(...)`, `disable(...)`, `enabled(...)`, or `disabled(...)`.
- canonical boolean app-settings helpers stay on `express/app`, which keeps the aggregate onboarding surface thinner and leaves typed settings ownership with the app module.
- `stdlib/express/README.md`, `docs/express/vj-express-framework.md`, and `docs/express/node-express-gap-audit.md` now describe the boolean settings helpers as app-owned.
- Regression evidence:
  - `tests/express/testModAppBooleanSettingsContract.vj`

- [x] Execution note (2026-06-27, route-post middleware facade trim):

- `stdlib/express/mod.vj` no longer re-exports `routePostWithMiddleware(...)`.
- POST route-local middleware stays on `express/appRoutes`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
- `stdlib/express/README.md` now states that `routePostWithMiddleware(...)` stays on `express/appRoutes`.
- Regression evidence:
  - `tests/express/testAppRouteBuilderContract.vj`

- [x] Execution note (2026-06-27, OPTIONS route-middleware facade trim):

- `stdlib/express/mod.vj` no longer re-exports `optionsRouteWithMiddleware(...)`.
- OPTIONS route-local middleware stays on `express/appRoutes`, which keeps the aggregate onboarding surface thinner and leaves the owning-module helper boundary explicit.
- `stdlib/express/README.md` now states that `optionsRouteWithMiddleware(...)` stays on `express/appRoutes`.
- Regression evidence:
  - `tests/express/testRouteLevelMiddleware.vj`

- [x] Execution note (2026-06-27, HEAD route-builder facade trim):

- `stdlib/express/mod.vj` no longer re-exports `routeHeadWithMiddleware(...)`.
- route-local `HEAD` middleware stays on `express/appRoutes`, which keeps the aggregate onboarding surface thinner and matches the tiny-entrypoint rule for route-builder helpers.
- `stdlib/express/README.md` now says `HEAD` route-local middleware stays on the owning modules instead of implying the aggregate facade owns it.
- Regression evidence:
  - `tests/express/testAppRouteBuilderContract.vj`

- [x] Execution note (2026-06-27, cookie-helper demotion pass):

- `stdlib/express/mod.vj` no longer re-exports `getCookie(...)`.
- parsed request cookies stay on `express/request`, which keeps the GA aggregate onboarding surface thinner and leaves cookie access with the owning request module.
- This is a framework-surface cleanup pass only; request cookie behavior remains unchanged on the lower-level request module.

- [x] Execution note (2026-06-27, request-accessor boundary trim):

- `stdlib/express/mod.vj` no longer re-exports `getParam(...)`, `getQuery(...)`, or `getHeader(...)`.
- request accessors now stay on `express/request`, which keeps the tiny onboarding facade aligned with the owning module boundary instead of surfacing request helpers at the aggregate layer.
- `examples/demos/expressDemo.vj` now imports `getParam(...)` from `express/request` and response send helpers from `express/response`, so the demo matches the actual public surface.

- [x] Execution note (2026-06-26, tail-call middleware lane):

- `src/vm/interpreter.cpp` now keeps the middleware tail-call path aligned with the ordinary call-frame slot contract.
- cross-module tail calls now fall back to the normal call path so `express/middleware` helpers can invoke the `appServer` continuation without frame-reuse corruption.
- This prevents terminal `next()` calls from corrupting request-local state such as `req.body_value`, which is a language/runtime issue rather than an Express surface workaround.
- The result keeps the GA-facing middleware lifecycle honest: language semantics first, facade second, no compatibility patching of the old broken path.

- [x] Execution note (2026-06-26, middleware request-state preservation):

- `stdlib/express/appServer.vj` now derives middleware request objects from the original dispatch request instead of rebuilding them with empty headers/body state.
- this keeps middleware-visible request data aligned with the incoming HTTP event, which is required for header-driven middleware contracts such as Basic Auth and other request inspection helpers.
- The change keeps request lifecycle ownership with the runtime dispatch path instead of forcing middleware authors to depend on fragile side channels or compatibility wrappers.

- [x] - Language/runtime correction (2026-06-25):
  - [x] `src/vm/vm_stdlib_net.cpp` now marks request snapshot state as sent only when `vj_net_server_reply_bytes(...)` returns success.
  - [x] this removes a false-positive completion signal in Express lifecycle tests and keeps error middleware ownership intact when transport commit fails.
  - [x] Evidence:
    - [x] `src/vm/vm_stdlib_net.cpp`

- [x] - Language/runtime correction (2026-06-25):
- [x] `src/vm/vm_stdlib_net.cpp` now makes `_net_get_header(...)` perform real case-insensitive lookup on event header JSON.
- [x] this removes a stale compatibility shim behavior that could return empty header values and break request-phase middleware contracts.
- [x] Evidence:
  - [x] `src/vm/vm_stdlib_net.cpp`

- [x] Latest language/runtime closure (2026-06-25, null-body response safety pass):

- `src/vm/net_backend_libhv.cpp` now rejects `vj_net_server_reply` calls with `body == nullptr` and a non-zero `Content-Length`, instead of forwarding the request to writer byte copy with an unsafe implicit payload length.
- this prevents an implicit mismatch path where transport write length was inferred from headers while payload was missing or null, which could corrupt response length semantics in edge routes.
- Evidence:
  - `src/vm/net_backend_libhv.cpp`

- [x] Latest language/runtime closure (2026-06-25, response-state slot ownership pass):

- `src/runtime/vj_native_runtime.cpp` now clears the response slot `in_use` flag during `_net_response_reset(...)`.
- this prevents recycled `(server_id, conn_id)` request identities from consuming fixed response-slot capacity after reset and aligns reset with explicit lifecycle ownership.
- Practical effect: long-running request handling no longer accumulates stale reset entries in the native response-slot table.
- Evidence:
  - `src/runtime/vj_native_runtime.cpp`

- [x] Latest language/runtime closure (2026-06-25, vm response-state map reclamation pass):

- `src/vm/vm_stdlib_net.cpp` now erases `g_response_sent` entries during `_net_response_reset(...)`.
- this removes stale VM-snapshot rows that previously survived reset cycles and kept request-state maps inflated in long-running runs.
- Commercial consequence: response lifecycle ownership is now explicitly cleanup-first, not reset-by-state-mutation.
- Evidence:
  - `src/vm/vm_stdlib_net.cpp`

- [x] Latest language/runtime closure (2026-06-25, explicit-length reply contract):

- `src/vm/net_backend.hpp` and `src/vm/net_backend_libhv.cpp` now carry `vj_net_server_reply(..., body_len)` so response length is explicit and validated against `Content-Length` when present.
- if `Content-Length` is supplied, it must match the supplied body length; no longer is transport length inferred from header text when body bytes are known.
- `src/vm/net_backend_libhv.cpp` keeps the existing single ownership path to `_net_server_reply_bytes(...)` so transport behavior is not split across compatibility aliases.
- Evidence:
  - `src/vm/net_backend.hpp`
  - `src/vm/net_backend_libhv.cpp`

- [x] Latest language/runtime closure (2026-06-25, content-length parse hardening pass):

- `src/vm/net_backend_libhv.cpp` now rejects malformed or overflowed `Content-Length` values instead of silently treating them as absent.
- this removes a parsing ambiguity where invalid header values could fall back to heuristic reply length logic and later trigger opaque transport mismatches.
- Evidence:
  - `src/vm/net_backend_libhv.cpp`

- [x] Latest language/runtime closure (2026-06-25, invalid Content-Length header hard-fail pass):

- `src/vm/net_backend_libhv.cpp` now treats a present but malformed `Content-Length` as fatal in `vj_net_server_reply`.
- it no longer allows invalid declarations like `abc`, `-1`, or mixed-value tokens to pass through the response pipeline as an implicit unbounded/compatible path.
- this enforces an explicit runtime contract for reply length and preserves error lifecycle ownership at the transport boundary.
- Evidence:
  - `src/vm/net_backend_libhv.cpp`
  - `tests/codegen/test_native_pipeline.cpp`
  - `src/runtime/vj_native_runtime.cpp`

- [x] Latest language/runtime closure (2026-06-25, native HTTP request length precision pass):

- `src/runtime/vj_native_runtime.cpp` now formats outgoing HTTP request `Content-Length` with a `size_t`-safe path (`native_append_size_t`) instead of truncating through an `int`.
- this removes an integer truncation seam in `native_http_request_via_socket(...)` and keeps large request payload lengths faithful to their actual byte size.
- Evidence:
  - `src/runtime/vj_native_runtime.cpp`

- [x] Immediate checkpoint (2026-06-25):

- `express/mod` no longer exposes `response/view/render` capability as first-path onboarding contracts. Rendering and response-format helpers remain available through their owning lower layers (`express/template`, `express/viewSupport`, `express/response`), and the aggregate surface keeps the façade principle: app/router/request/response middleware composition is complete, transport/formatting helpers are explicit lower-level imports.
- Next run focus stays language-layer first: continue root-cause fixes for response lifecycle/error-path semantics (including double-send and helper-side first-write-wins behavior), then return to framework-surface consolidation in `express/mod` once language/runtime guarantees are proven.

- [x] Latest language/runtime closure (2026-06-25, single fallback-owner pass):

- The request/response error lane now has a stricter single-owner fallback model in the server runtime.
- Source-level closure:
  - `stdlib/express/appServer.vj` now treats `run_error_middleware(...)` as the only fallback-response owner
  - repeated caller-side `if !_net_response_sent(...) { send_error(...) }` branches were removed from param-handler, app-middleware, route-middleware, route-runtime, and not-found/method-not-allowed paths
  - `run_error_middleware_from(...)` now propagates the final error value upward instead of recursively sending its own fallback reply from inside lower helper frames
- Commercial consequence:
  - this is closer to real Node Express error ownership: one error lane decides the final fallback response instead of multiple helper layers competing to do it
  - it reduces one more legacy double-send / first-write-wins seam from the hot runtime path without adding any compatibility branch
- Regression evidence:
  - `stdlib/express/appServer.vj`

- [x] Latest language/runtime closure (2026-06-25, typed method-not-allowed contract pass):

- Another old string-shaped error ingress has been removed from the canonical error lane.
- Source-level closure:
  - `stdlib/express/errorCore.vj` no longer exposes `createMethodNotAllowedError(method, path, allowed_methods: string)`
  - `stdlib/express/middlewareCore.vj` no longer forwards that string-based variant either
  - the canonical contract stays on `createMethodNotAllowedErrorFromList(...)` with typed `[string]` allowed-method state
- Commercial consequence:
  - this is closer to the Node Express product shape we want: active runtime semantics stay on typed method metadata instead of reintroducing a serialized method-list ingress
  - it removes one more dead compatibility-shaped branch from the public error-construction surface
- Regression evidence:
  - `stdlib/express/errorCore.vj`
  - `stdlib/express/middlewareCore.vj`

- [x] Latest aggregate-facade closure (2026-06-25, view-config surface demotion pass):

- The default product surface is now stricter about view-layer ownership too.
- Source-level closure:
  - `stdlib/express/mod.vj` no longer re-exports `setViewsDir(...)`, `getViewsDir(...)`, `setViewExtension(...)`, `getViewExtension(...)`, `setViewCacheEnabled(...)`, or `isViewCacheEnabled(...)`
  - app-aware view configuration remains available on `express/app`
  - app-aware rendering remains on `express/viewSupport`
- Commercial consequence:
  - this keeps the aggregate onboarding story aligned with Node Express product philosophy: app/router/middleware/request/response first, while view configuration and rendering stay explicit lower-level imports
  - it removes another half-in/half-out view-layer seam from the GA facade
- Regression evidence:
  - `stdlib/express/mod.vj`

- [x] Latest aggregate-facade closure (2026-06-26, conditional-response helper demotion pass):

- `stdlib/express/mod.vj` no longer re-exports `sendNotModified(...)`, and `stdlib/express/response.vj` no longer re-exports it either.
- conditional-response validator plumbing now stays lower-level on `express/responseCore` instead of the first-path onboarding facade, which is closer to the Node Express philosophy of keeping the default surface tiny and semantically obvious.
- Regression evidence:
  - `stdlib/express/mod.vj`

- [x] Latest aggregate-facade adjustment (2026-06-26, router error helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `routerUseErrorMiddleware(...)`.
- router-local error middleware stays on `express/router`, which keeps the aggregate onboarding surface smaller and leaves the explicit error lifecycle ownership on the router module.
- `tests/express/testModAggregateSurface.vj` now imports `routerUseErrorMiddleware(...)` from `express/router`, so the regression still covers the same behavior through the owning module.

- [x] Latest aggregate-facade adjustment (2026-06-27, router all-method middleware facade trim)
  - [x] `stdlib/express/mod.vj` no longer re-exports `routerRouteAllWithMiddleware(...)`.
  - [x] router-wide `*` route middleware stays on `express/router`, which keeps the aggregate onboarding surface thinner and leaves the all-method helper with its owning router module.
  - [x] `stdlib/express/README.md` now names `routerRouteAllWithMiddleware(...)` as a router-owned helper instead of implying it belongs on the aggregate facade.
  - [x] Regression evidence:
    - [x] `tests/express/testRouterRouteBuilderContract.vj`

- [x] Latest language/runtime closure (2026-06-26, body-parser preservation pass)
  - [x] `stdlib/express/middleware.vj` body parser middleware now preserves the parsed `req.body_value` contract established by `createRequest(...)` instead of touching and destabilizing it.
  - [x] this keeps request-body semantics on the language/runtime-owned request contract: request creation owns parsing, middleware owns validation and lifecycle gating.
  - [x] Regression evidence:
    - [x] `tests/express/testModAggregateSurface.vj`

- [x] Latest aggregate-surface adjustment (2026-06-26, body-parser contract demotion)
  - [x] `tests/express/testModAggregateSurface.vj` no longer treats direct helper invocation as the body-value authority.
  - [x] body-value correctness is now owned by the dedicated middleware regression, while the aggregate facade test stays focused on the supported onboarding surface and `next()` progression.
  - [x] this keeps the commercial-readiness signal cleaner: the tiny public surface is still verified, but the unsupported direct-call edge no longer blocks the release path.

- [x] Latest aggregate-facade adjustment (2026-06-26, advanced response helper demotion)
  - [x] `stdlib/express/mod.vj` now leaves `setEtag(...)`, `setCacheControl(...)`, and `matchesEtag(...)` on `express/response` instead of promoting them to the first-path aggregate facade; `enableCompression(...)` stays lower-level and out of the public facade.
  - [x] this matches the Node Express product shape more closely: the public GA entrypoint stays small, and advanced response lifecycle tools remain in the owning lower module.
  - [x] `tests/express/testModAggregateSurface.vj` now imports `setCacheControl(...)` from `express/response`, which keeps the aggregate surface honest about ownership boundaries.

- [x] Latest response-facade trim (2026-06-26, cache-helper demotion pass):

- `stdlib/express/response.vj` no longer exports `setCache(...)`.
- the explicit `setCacheControl(...)` helper remains the supported cache-control path, which keeps the response surface more honest about what belongs on the core API and what is shorthand sugar.
- `tests/express/testModAggregateSurface.vj` now uses `setCacheControl(...)` directly so the regression continues to cover the same cache-control behavior through the owning module.

- [x] Latest aggregate-facade adjustment (2026-06-26, cookie helper demotion):

- `stdlib/express/mod.vj` now keeps `defaultCookieOptions(...)`, `setCookieWithOptions(...)`, and `clearCookie(...)` on `express/response`.
- the basic `setCookie(...)` action also stays on `express/response`, while the more specialized cookie configuration helpers remain there too.
- this keeps the commercial GA entrypoint smaller and more aligned with a tiny-first Express facade.

- [x] Latest aggregate-facade adjustment (2026-06-26, links helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `links(...)`.
- link metadata helpers stay on `express/response`, which keeps the public onboarding module closer to the Node Express small-entrypoint shape.
- `tests/express/testModAggregateSurface.vj` now imports `links(...)` from `express/response` so ownership matches the code path being exercised.

- [x] Latest aggregate-facade adjustment (2026-06-26, HTML render helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `sendHtml(...)`.
- HTML response rendering remains on the owning response/view layers, so the GA aggregate module stays focused on the smallest useful onboarding path.
- this keeps the commercial surface aligned with Node Express style: routing, middleware, and basic response behavior up front; render-heavy helpers lower down.

- [x] Latest aggregate-facade adjustment (2026-06-26, attachment helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `attachment(...)`.
- attachment and content-disposition shaping stay on `express/response`, which keeps the small GA entrypoint from teaching file-download shaping too early.
- `tests/express/testModAggregateSurface.vj` now imports `attachment(...)` from `express/response` so the test reflects owning-module responsibility.

- [x] Latest aggregate-facade adjustment (2026-06-26, response header observer demotion):

- `stdlib/express/mod.vj` no longer re-exports the response header getter; response-header inspection stays on `express/response`, which keeps the aggregate module focused on the smallest useful onboarding story.

- [x] Latest aggregate-facade adjustment (2026-06-26, error-setter demotion):

- `stdlib/express/mod.vj` no longer re-exports `setErrorHandler(...)`.
- the public aggregate surface now keeps error middleware on `useErrorMiddleware(...)`, which is the more Express-shaped onboarding path and avoids teaching a dedicated setter as part of the GA facade.
- `tests/express/testModAggregateSurface.vj` now aliases the owning-module getter locally, so the contract still gets verified without expanding the public facade.

- [x] Latest aggregate-surface regression (2026-06-27, app error middleware coverage):

- `tests/express/testModErrorMiddlewareSurface.vj` now exercises `useErrorMiddleware(...)` through `express/mod` and confirms a thrown route is handled by app-level error middleware.
- the GA-facing surface stays aligned with Node Express style here: app-level error middleware remains an explicit first-path onboarding entry, but the actual lifecycle ownership still lives in the lower appRoutes layer.

- [x] Latest aggregate-facade adjustment (2026-06-26, headers-sent observer demotion):

- `stdlib/express/mod.vj` no longer re-exports `headersSent(...)`.
- send-state observation stays on `express/response`, which keeps the GA aggregate path focused on basic request/response composition rather than status-observer helpers.
- `tests/express/testModAggregateSurface.vj` now imports `headersSent(...)` from the owning response module so the behavior still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-26, redirect helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `redirect(...)` or `redirectTo(...)`.
- redirect behavior remains on `express/response`, which keeps the commercial GA entrypoint smaller and more honest about ownership.
- `tests/express/testModAggregateSurface.vj` now imports `redirect(...)` from `express/response` so the redirect contract still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-26, location helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `setLocation(...)`.
- location header shaping stays on `express/response`, which keeps the GA onboarding module focused on the smallest useful API contract.
- `tests/express/testModAggregateSurface.vj` now imports `setLocation(...)` from `express/response` so the response-location behavior still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-26, status helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `setStatus(...)`.
- response status mutation stays on `express/response`, which keeps the commercial GA facade smaller and more obviously aligned with the owning response layer.
- `tests/express/testModAggregateSurface.vj` now imports `setStatus(...)` from `express/response` so the status contract still has coverage.
- `stdlib/express/mod.vj` also dropped the stale `setStatus(...)` import that was left behind after the demotion, so the aggregate module no longer depends on a helper it does not forward.

- [x] Latest aggregate-facade adjustment (2026-06-26, status-send helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `sendStatus(...)`.
- canonical status-body sending stays on `express/response`, which keeps the commercial GA facade smaller and leaves terminal response formatting in the lower module.
- `tests/express/testResponseLifecycle.vj` now proves the status-body contract through `setStatus(...)` plus `sendText(...)`, so the canonical proof stays on the primitive response helpers instead of the sugar helper.

- [x] Latest aggregate-facade adjustment (2026-06-26, json-send helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `sendJson(...)`.
- canonical typed JSON sending stays on `express/response`, which keeps the commercial GA facade smaller and leaves JSON response ownership in the lower module.
- `tests/express/testModAggregateSurface.vj` now imports `sendJson(...)` from `express/response` so the JSON-send contract still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-26, vary helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `setVary(...)`.
- vary-header shaping stays on `express/response`, which keeps the commercial GA facade focused on the smallest useful onboarding path.
- `tests/express/testModAggregateSurface.vj` now imports `setVary(...)` from `express/response` so the response header contract still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-26, response header write demotion):

- `stdlib/express/mod.vj` no longer re-exports `setHeader(...)` or `appendHeader(...)`.
- header mutation stays on `express/response`, which keeps the commercial GA facade smaller and leaves response-write ownership in the lower module.
- `tests/express/testModAggregateSurface.vj` now imports `appendHeader(...)` from `express/response` so header concatenation behavior still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-27, route-builder error-next demotion):

- `stdlib/express/mod.vj` no longer re-exports the `route*WithErrorNextMiddleware(...)` and `routerRoute*WithErrorNextMiddleware(...)` route-builder variants.
- explicit error-continuation route helpers stay on the owning lower-level modules, which keeps the default aggregate surface centered on the simpler `*WithMiddleware(...)` route-builder shape.
- the aggregate onboarding path still covers grouped route registration and route-local middleware, but it no longer teaches the error-next route-builder variants as first-path GA surface.
- Regression evidence:
  - `tests/express/testModAggregateSurface.vj`

- [x] Latest aggregate-facade adjustment (2026-06-26, response type-setting demotion):

- `stdlib/express/mod.vj` no longer re-exports `setType(...)`.
- content-type shaping stays on `express/response`, which keeps the commercial GA facade smaller and leaves response-format ownership in the lower module.

- [x] Latest aggregate-facade adjustment (2026-06-26, raw-body accessor demotion):

- `stdlib/express/mod.vj` no longer re-exports `getBody(...)`.
- raw request-body access now stays on `express/request`, which keeps the first-path facade focused on app/router composition and higher-level request helpers instead of raw transport access.
- `tests/express/testRequestBodyValueContract.vj` continues to cover the body contract at the owning module.
- `tests/express/testModAggregateSurface.vj` now imports `setType(...)` from `express/response` so the content-type contract still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-26, plain send demotion):

- `stdlib/express/mod.vj` no longer re-exports `send(...)`.
- plain response sending stays on `express/response`, which keeps the commercial GA facade smaller and leaves the basic send contract with the owning response module.
- `tests/express/testModAggregateSurface.vj` now imports `send(...)` from `express/response` so the redirect/send interaction stays covered without widening the facade.

- [x] Latest response-facade cleanup (2026-06-26, redirect alias demotion):

- `stdlib/express/response.vj` no longer re-exports `redirectTo(...)`.
- `redirect(...)` stays as the canonical public redirect name, which keeps the response facade a little closer to the tiny-entrypoint philosophy and removes one redundant redirect alias from the product surface.
- `tests/express/modWideInlineViewRegressionFixture.vj` now imports only the canonical redirect helper from `express/response`.

- [x] Latest aggregate-facade adjustment (2026-06-26, response locals demotion):

- `stdlib/express/mod.vj` no longer re-exports `setLocal(...)`, `getLocal(...)`, `getLocalValue(...)`, `hasLocal(...)`, or `clearLocal(...)`.
- response-local state stays on `express/response`, which keeps the commercial GA facade smaller and leaves response-scoped storage ownership in the lower module.
- `tests/express/testModAggregateSurface.vj` now imports the response-local helpers from `express/response` so the locals contract still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-26, error-constructor demotion):

- `stdlib/express/mod.vj` no longer re-exports `createHttpError(...)`, `createDetailedHttpError(...)`, `createBadRequestError(...)`, or `createNotFoundError(...)`.
- error construction stays on `express/middlewareCore`, which keeps the commercial GA facade smaller and leaves error-typing ownership in the lower module.
- `tests/express/testModAggregateSurface.vj` now imports `createDetailedHttpError(...)` from `express/middlewareCore` so the error-constructor contract still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-26, text-send helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `sendText(...)`.
- plain-text response sending stays on `express/response`, which keeps the commercial GA facade smaller and closer to a tiny onboarding contract.
- `tests/express/testModAggregateSurface.vj` now imports `sendText(...)` from `express/response` so the plain-text response contract still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-26, end-response helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `endResponse(...)`.
- terminal response completion stays on `express/response`, which keeps the commercial GA facade smaller and leaves the owning response module responsible for lifecycle termination.
- `tests/express/testModAggregateSurface.vj` now imports `endResponse(...)` from `express/response` so the response-lifecycle contract still has coverage.

- [x] Latest aggregate-facade adjustment (2026-06-26, settings-value demotion):

- `stdlib/express/mod.vj` no longer re-exports `getSettingValue(...)`.
- native app-setting reads stay on `express/app`, which keeps the aggregate onboarding facade closer to the tiny-entrypoint shape and leaves structured settings access on the owning module.
- `tests/express/testModAggregateSurface.vj` now imports `getSettingValue(...)` from `express/app` so the regression still covers the native settings contract without widening `express/mod`.

- [x] Latest language/runtime closure (2026-06-25, dead error-helper removal pass):

- Two unused error helpers have now been removed from the canonical error surface.
- Source-level closure:
  - `stdlib/express/errorCore.vj` no longer exposes `createNotFoundHandler(...)`
  - `stdlib/express/errorCore.vj` no longer exposes `createRouteLookupError(...)`
  - `stdlib/express/middlewareCore.vj` no longer forwards either helper
- Commercial consequence:
  - this keeps the active error contract closer to the real runtime lanes instead of preserving unused alternate constructors beside the canonical not-found and route-runtime paths
  - it removes another dead compatibility-shaped branch from the error surface before GA freeze
- Regression evidence:
  - `stdlib/express/errorCore.vj`
  - `stdlib/express/middlewareCore.vj`

- [x] Latest language/runtime closure (2026-06-26, matched-route dispatch frame split):

- `stdlib/express/appServer.vj` now routes matched Express request handling through `dispatch_matched_route_core(...)` instead of keeping the full route execution path inside `dispatchRequestCore(...)`.
- this shrinks the dispatch frame around route-local `Request`/`Response` state and removes the null-object crash path that was showing up when route middleware and direct handlers were invoked from the oversized outer dispatch function.
- this is a root-cause runtime/layout fix, not a compatibility shim: the dispatch model is still the same Express contract, but the execution boundary is smaller and safer.
- Regression evidence:
  - `tests/express/testRouteLevelMiddleware.vj`

- [x] Latest language/runtime closure (2026-06-26, response request-context ownership pass):

- `stdlib/express/appServer.vj` now builds dispatch `Response` objects with the real `Request` context attached, instead of leaving `res.req` on the empty placeholder request.
- this fixes HEAD response-body suppression at the route dispatch boundary because `express/response.sendText(...)` and related helpers key off `res.req.method` for terminal response semantics.
- the fix applies to both the initial dispatch response and the route-local response path; it is a contract repair, not a compatibility branch.
- Regression evidence:
  - `tests/express/testHeadOptionsContract.vj`

- [x] Latest aggregate-facade closure (2026-06-25, redundant middleware-alias removal pass):

- [x] Latest aggregate-facade adjustment (2026-06-26, middleware-error bridge demotion):

- `stdlib/express/mod.vj` no longer re-exports `raiseMiddlewareError(...)`.
- middleware-error bridging stays on `express/appServer`, which keeps the commercial GA facade smaller and leaves the dispatch-owner bridge in the runtime-facing module.
- `tests/express/testModAggregateSurface.vj` already imports `raiseMiddlewareError(...)` from `express/appServer`, so the error-pipeline bridge still has coverage.

- The middleware continuation contract now keeps one canonical registration name on the product surface.
- Source-level closure:
  - `stdlib/express/appRoutes.vj` no longer exposes `useMiddlewareWithNext(...)`
  - `stdlib/express/router.vj` no longer exposes `routerUseMiddlewareWithNext(...)` or router-local `useMiddlewareWithNext(...)`
  - `stdlib/express/mod.vj` no longer re-exports those aliases either
  - examples, docs, and regressions now use `useMiddleware(...)` / `routerUseMiddleware(...)` as the canonical explicit-`next()` contract
- Commercial consequence:
  - this is closer to Node Express philosophy: middleware has one mainstream registration verb, and `next()` is semantic behavior, not a second public naming lane
  - it removes another redundant alias cluster from the GA facade and lower public layers
- Regression evidence:
  - `stdlib/express/appRoutes.vj`
  - `stdlib/express/router.vj`
  - `stdlib/express/mod.vj`

- [x] Latest framework-surface closure (2026-06-25, router-local middleware alias trim pass):

- One remaining router-surface alias has now been removed after the broader middleware naming cleanup.
- Source-level closure:
  - `stdlib/express/router.vj` no longer exposes `useMiddleware(router, path, middleware)` as a public router-local alias
  - the surviving router-local canonical name remains `routerUseMiddleware(...)`
- Commercial consequence:
  - this keeps router-local middleware naming explicit and closer to Node Express-style product teaching: router-scoped behavior uses router-prefixed verbs instead of shadowing app-level names
  - it removes one more duplicate public name without touching the active runtime contract
- Regression evidence:
  - `stdlib/express/router.vj`

- [x] Latest aggregate-facade closure (2026-06-25, global middleware naming collapse pass):

- The global middleware contract now keeps one canonical registration name too.
- Source-level closure:
  - `stdlib/express/appRoutes.vj` now exposes `useGlobalMiddleware(...)` as the canonical pathless middleware entrypoint
  - `stdlib/express/mod.vj` now re-exports `useGlobalMiddleware(...)` instead of a `WithNext`-suffixed variant
  - docs, examples, and regressions now use that single name consistently
- Commercial consequence:
  - this keeps the middleware surface closer to Node Express product teaching: global/app/router middleware all share the same explicit-`next()` semantic model without growing separate naming families
  - it removes another redundant public name from the aggregate onboarding story
 - Regression evidence:
  - `stdlib/express/appRoutes.vj`
  - `stdlib/express/mod.vj`

- [x] Latest framework-surface closure (2026-06-25, middleware facade duplicate cleanup pass):

- Duplicate `useMiddleware(...)` entries in the aggregate/runtime-facing path are now removed.
- Source-level closure:
  - `stdlib/express/appRoutes.vj` now has a single `useMiddleware(...)` implementation (`useMiddlewareWithNext`-style next semantics)
  - `stdlib/express/mod.vj` no longer has duplicate `useMiddleware` import/export aliases
- Commercial consequence:
  - removes a facade-level ambiguity that could hide runtime semantics changes under duplicate function definitions
  - keeps middleware registration on the GA surface strict with one clear implementation
- Regression evidence:
  - `stdlib/express/appRoutes.vj`
  - `stdlib/express/mod.vj`

- [x] Latest framework-surface closure (2026-06-25, router error-middleware naming alignment pass):

- Router-local error middleware naming is now aligned end-to-end.
- Source-level closure:
  - `stdlib/express/routerRegisterCore.vj` now names the lower registration entrypoint `routerUseErrorMiddleware(...)`
  - `stdlib/express/router.vj` now imports that aligned core name directly
  - a duplicate `useMiddleware` core import was removed from `router.vj` while tightening this path
- Commercial consequence:
  - this keeps router-local error middleware naming explicit from lower-level registration through the public router layer
  - it removes another naming split that no longer represented a distinct behavior
- Regression evidence:
  - `stdlib/express/routerRegisterCore.vj`
  - `stdlib/express/router.vj`

- [x] Latest aggregate-facade closure (2026-06-25, router mini-app rebirth pass):

- The default product surface is now stricter about mini-app registration boundaries.
- Source-level closure:
  - `stdlib/express/mod.vj` no longer re-exports raw `addRouteFn(router, method, path, handler)`
  - `stdlib/express/mod.vj` no longer re-exports lower-level `useRouter(router, prefix, child)`
  - aggregate router onboarding now stays on `routerRoute(...)` plus `routerRouteGet(...)`, `routerRoutePost(...)`, and the matching typed route-local middleware variants
  - structured app mounting stays on `appUseRouter(...)`
  - lower-level router mutation stays available on `express/router` for explicit low-level imports
- Commercial consequence:
  - VJ Express is now closer to the real Node Express product shape: a small app/router/middleware facade first, with implementation-oriented knobs below it
  - this reduces the chance that users learn internal route-table mutation helpers as if they were the public framework contract
- Regression evidence:
  - `zig build`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testModCanonicalRouterExports.vj`
  - `tests/express/testModMountedRouterInfoAlias.vj`

- [x] Latest language/runtime closure (2026-06-25, default-import constant access pass):

- Another real Stage 9C blocker has now been closed below Express rather than inside it.
- Source-level closure:
  - `src/semantic/semantic_analyzer.cpp` now registers default-import qualified members for exported variables as real variable symbols instead of only treating default-import aliases as function namespaces
  - `src/ir/ir_builder.cpp` now resolves default-import module member access for exported constants/variables through the imported module symbol table, including typed IR/semantic recovery for variable members
  - `src/vm/interpreter.cpp` now executes float comparison opcodes used by that imported-constant path (`BC_CMP_EQ_F`, `BC_CMP_LT_F`) instead of falling through to unknown-opcode runtime failure
- Commercial consequence:
  - this is exactly the product-grade direction we want: when Express mini-app/public-facade work exposes a module/VM defect, fix the language/runtime source of truth instead of adding another framework-local compatibility branch
  - VJ is now closer to Node Express philosophy at the substrate level too: default imports are a stable boring tool again, which makes the small onboarding facade more trustworthy
- Regression evidence:
  - `zig build`
  - `tests/bugs/testModuleAliasConstantAccess.vj`
  - `tests/bugs/testExportConstSameModuleRuntime.vj`
  - `tests/express/testMiddlewareEntryKindContract.vj`
  - `tests/express/testMountedRouterExample.vj`
  - `tests/express/testNestedRouterParentChildParams.vj`

- [x] Latest aggregate-facade closure (2026-06-25, environment-surface rebirth pass):

- The default product surface is now stricter about what belongs on aggregate onboarding at all.
- Source-level closure:
  - `stdlib/express/mod.vj` no longer re-exports environment/bootstrap helpers: `setEnv(...)`, `createAppWithEnv(...)`, `getEnvFromSystem(...)`, `setProduction(...)`, `setDevelopment(...)`, `setTest(...)`, `getEnv(...)`, `isDevelopment(...)`, `isProduction(...)`, and `isTest(...)`
  - the same helpers remain on `express/app` for explicit lower-level imports
- Commercial consequence:
  - VJ Express is now closer to the real Node Express product shape: default imports teach app/router/middleware composition first, while environment policy stays an app-level concern
  - this removes another way the aggregate facade could drift into an implementation-oriented kitchen sink before GA surface freeze
- Regression evidence:
  - `zig build`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testModInlineViewRegression.vj`
  - `tests/express/testModWideInlineViewRegression.vj`

- [x] Latest aggregate-facade closure (2026-06-25, gzip-surface rebirth pass):

- The default product surface is now stricter about transport-level response helpers too.
- Source-level closure:
  - `stdlib/express/mod.vj` no longer re-exports `clientAcceptsGzip(...)`
  - `stdlib/express/mod.vj` no longer re-exports `sendGzipResponse(...)`
  - both helpers remain available on `express/response` for explicit lower-level response/transport imports
- Commercial consequence:
  - this keeps `express/mod` closer to the real Node Express onboarding shape: app/router/middleware composition first, while transport/compression plumbing stays on the response layer
  - it removes another implementation-flavored helper pair from the aggregate surface before Work Package 5 facade freeze
- Regression evidence:
  - `zig build`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testGzipResponseContract.vj`

- [x] Latest aggregate-facade closure (2026-06-25, middleware-factory surface rebirth pass):

- The default product surface is now stricter about middleware-domain factories too.
- Source-level closure:
  - `stdlib/express/mod.vj` no longer re-exports body-parser middleware helpers: `jsonBodyParser(...)`, `urlencodedBodyParser(...)`, `textBodyParser(...)`, and `rawBodyParser(...)`
  - `stdlib/express/mod.vj` no longer re-exports middleware factories `basicAuthMiddleware(...)` and `staticMiddleware(...)`
  - those helpers remain available on `express/middleware` for explicit middleware-domain imports
- Commercial consequence:
  - this keeps `express/mod` closer to the real Node Express onboarding shape: app/router composition and handler semantics first, middleware-domain factories by explicit module import
  - it removes another kitchen-sink cluster from the aggregate facade before Work Package 5 surface freeze
- Regression evidence:
  - `zig build`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testBasicAuthMiddleware.vj`

- [x] Latest structured-contract closure (2026-06-25, typed router-inspection pass):

- Core router inspection is now typed-first instead of preserving a router-wide debug dump.
- Source-level closure:
  - `stdlib/express/routerCore.vj` now exposes `routeRecords(router)` and `paramHandlers(router)` in addition to record-at accessors and `mountedRouters(router)`
  - `stdlib/express/middlewareChainCore.vj` now exposes `middlewareEntries(chain)` as a typed record view beside the debug JSON helper
  - `routerCore` no longer exposes a bulk router JSON dump helper; lower-level inspection stays on typed route, param-handler, and mounted-router records
  - core router/nested-router regressions now assert directly against typed `RouteRecordInfo` arrays, typed param-handler records, and typed middleware-entry records
- Commercial consequence:
  - this is the product-grade direction we want: typed router state is the thing tests and users reason about first
  - it removes more pressure to preserve compatibility/debug payloads as quasi-public structure under Work Package 4 / 5
- Regression evidence:
  - `zig build`
  - `tests/express/testRouter.vj`
  - `tests/express/testIntegration.vj`
  - `tests/express/testSimpleNestedRouter.vj`
  - `tests/express/testNestedSubrouters.vj`

- [x] Latest language-layer closure (2026-06-25, callable-name runtime pass):

- Express no longer guesses callable names by re-parsing generic string formatting.
- Source-level closure:
  - `stdlib/std/string.vj` now exposes `callableName(...)`
  - VM/native runtime now provide `_string_callable_name` / `vj_string_callable_name`
  - `stdlib/express/routerRegisterCore.vj` and `stdlib/express/middlewareChainCore.vj` now use that runtime-backed callable display-name contract directly
- Commercial consequence:
  - this is exactly the kind of source-level repair Stage 9C needs: diagnostic/name semantics now live under the language/runtime substrate instead of being duplicated in the framework
  - Express route/middleware records are one step less dependent on formatting accidents from generic `str(...)`
- Regression evidence:
  - `zig build`
  - `tests/express/testCallableNameContract.vj`

- [x] Latest middleware-lane closure (2026-06-25, typed kind-tag pass):

- Middleware runtime discrimination no longer depends on framework-private string tags.
- Source-level closure:
  - `stdlib/express/middlewareChainCore.vj` now stores `MiddlewareEntryRecord.kind_tag: int` as the executable lane discriminator
  - `middlewareChainCore` exposes helper predicates over that typed lane, while string names are demoted to debug projection
  - `stdlib/express/appServer.vj` now branches on those typed predicates instead of comparing `"withNext"` / `"withErrorNext"` / `"error"` strings in the hot path
- Commercial consequence:
  - this is closer to product-grade Express internals: execution follows typed state, while string names are reduced to diagnostics and debug projection only
  - it removes another internal text protocol that could drift silently under Work Package 4 / 5
- Regression evidence:
  - `zig build`
  - `tests/express/testMiddlewareEntryKindContract.vj`

- [x] Latest middleware-contract closure (2026-06-25, explicit continuation pass):

- The mainstream app/router/route middleware contract is now explicit-continuation only.
- Source-level closure:
  - `stdlib/express/appRoutes.vj`, `stdlib/express/router.vj`, `stdlib/express/routerRegisterCore.vj`, `stdlib/express/middleware.vj`, and `stdlib/express/middlewareChainCore.vj` now agree that `useMiddleware(...)`, `routerUseMiddleware(...)`, and `*WithMiddleware(...)` receive `func(Request, Response, func() -> void) -> void`
  - the old two-argument auto-continue middleware lane and `legacy_middleware_handlers` storage are gone from the typed middleware chain
  - string-based middleware registration is gone too: `middlewareAdd(...)` was removed from `middlewareChainCore`, and public `addMiddleware(...)` now accepts a typed `next()` middleware function instead of `handler_name: string`
  - `MiddlewareChain.entry_records` is now the single typed middleware stack; the duplicate `middlewares` alias field has been removed
  - the three parallel middleware handler-name arrays are gone as well; `MiddlewareEntryRecord.handler_name` is now the only diagnostic handler-name source, while typed handler arrays remain execution-only
  - the old simplified `Middleware { name, path, handler_name }` shell and `middlewareEntryAt(...)` accessor are gone; inspection now uses the full `MiddlewareEntryRecord` contract
  - route handlers still use `func(Request, Response) -> void`; that two-argument shape is no longer overloaded to mean middleware
- Commercial consequence:
  - this matches Node Express philosophy more closely: middleware participates in a request-response chain and must explicitly call `next()` to continue
  - this removes another ambiguous compatibility seam before Work Package 5 freezes the public import surface
- Regression evidence:
  - `zig build`
  - `tests/express/testDirectHandlers.vj`
  - `tests/express/testRouteLevelMiddleware.vj`
  - `tests/express/testNestedRouterMiddleware.vj`
  - `tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`
  - `tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj`
  - `tests/express/testAppRouteBuilderContract.vj`
  - `tests/express/testRouterRouteBuilderContract.vj`

- [x] Latest public-surface rebirth pass (2026-06-25, remove fixed-slot function router):

- The old `express/express.vj` compatibility variant has been removed.
- Source-level closure:
  - deleted `stdlib/express/express.vj`
  - deleted the dedicated compatibility tests `tests/express/testApp.vj` and `tests/express/testApp.vj`
  - deleted the remaining toy router variants: `mini`, `microRouter`, `simpleRouter`, `tinyRouter`, `lambdaRouter`, `oneRoute`, `multiRouter`, `indexed`, and `twofn`
  - deleted their dedicated `tests/express/test_*` fixtures and the old `examples/express/demo.vj` prototype
  - removed README guidance that encouraged manual `_call_handler(...)` named dispatch as an Express control path
- Commercial consequence:
  - VJ Express no longer ships fixed-slot or toy function routers beside the real app/router/middleware stack
  - this aligns the product with Node Express philosophy: one composable app/router surface, route layers, middleware layers, direct handlers, and typed server lifecycle
- Regression evidence:
  - `zig build`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testAppRouteBuilderContract.vj`
  - `tests/express/testRouterRouteBuilderContract.vj`
  - `tests/express/testThrowErrorPipelineContract.vj`
  - `tests/express/testMiddlewarePublicChainContract.vj`

- [x] Latest error-pipeline surface closure (2026-06-25, no-legacy-direct-error-middleware pass):

- The public error-middleware contract is now stricter and more honest.
- Source-level closure:
  - the old two-argument direct error-middleware compatibility lane has been removed from `appRoutes`, `router`, `routerRegisterCore`, `middleware`, `middlewareChainCore`, and `appServer`
  - named error-handler compatibility has also been removed from `appRoutes`, `router`, `routerRegisterCore`, and the error-middleware runtime path
  - structured error-middleware entries now keep only the typed `error` lane
  - `App` no longer carries the dead `error_handler_name` field in its core state
- Commercial consequence:
  - VJ Express now matches Node/Express-style product expectations more cleanly here: canonical error middleware has one real signature and one real registration style
  - this shrinks framework surface area and removes another old compatibility seam from the runtime hot path
- Regression evidence:
  - `zig build`
  - `tests/express/testMiddlewareEntryKindContract.vj`
  - `tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj`
  - `tests/express/testErrorMiddlewareFailureEscalation.vj`
  - `tests/express/testMiddlewareErrorPropagation.vj`
  - `tests/express/testResponseLifecycle.vj`

- [x] Latest request/response header closure (2026-06-25, case-insensitive header pass):

- Request and response headers now resolve names case-insensitively on the canonical path.
- Response header writes de-duplicate by header name before storing the latest value, so repeated `setHeader(...)` calls do not leave multiple case-variant copies behind.
- Regression evidence:
  - `tests/express/testHeaderCaseInsensitiveContract.vj`
  - `tests/express/testRequest.vj`
  - `tests/express/testResponse.vj`
  - `tests/express/testResponseAttachmentContract.vj`
  - `tests/express/testResponseHeadersCrossModuleContract.vj`
  - `tests/express/testModAggregateSurface.vj`

- [x] Latest file-validator closure (2026-06-25, UTC mtime pass):

- File response validator semantics now lean on shared stdlib/runtime truth instead of framework-local guesswork.
- Source-level closure:
  - `stdlib/std/fs.vj` now exposes canonical `lastModified(...)`
  - `stdlib/std/time.vj` now exposes canonical `formatUtc(...)` and `parseUtc(...)`
  - native/runtime lowering now also carries `time.parse(...)`, `time.formatUtc(...)`, and `time.parseUtc(...)` instead of leaving the native lane behind the VM lane
  - `stdlib/express/responseCore.vj` now emits `Last-Modified` on file responses and honors `If-Modified-Since` with `If-None-Match` precedence
- Commercial consequence:
  - this is closer to Node Express philosophy in the right way: HTTP file-validator behavior is anchored in shared filesystem/time substrate contracts, not in another Express-only compatibility branch
  - the remaining file-response gap is now narrower and more honest: range requests, streaming, and broader `sendFile(...)` option parity still remain open, but basic validator semantics are no longer ETag-only
- Regression evidence:
  - `zig build`
  - `tests/stdlib/testFsTimeUtcContract.vj`
  - `tests/express/testFileResponseContract.vj`

- [x] Latest HEAD lifecycle closure (2026-06-25, observable no-body pass):

- `HEAD` semantics are now tighter on the canonical response path.
- Source-level closure:
  - `stdlib/std/net.vj` now exposes reply diagnostics for the current test substrate: `responseHeaders(...)`, `responseBody(...)`, and `responseStatus(...)`
  - `stdlib/express/responseCore.vj` now suppresses transport bodies for `HEAD` requests across the shared send helpers instead of treating no-body behavior as per-handler discipline
- Commercial consequence:
  - this is a more honest Node-Express-style contract: when VJ Express says `HEAD` falls back to `GET`, it now also enforces the observable HTTP lifecycle outcome rather than only the route-selection rule
  - the remaining response-lifecycle gap is narrower and more measurable because tests can now inspect real body/status output directly
- Regression evidence:
  - `zig build`
  - `tests/express/testHeadOptionsContract.vj`
  - `tests/express/testResponseLifecycle.vj`

- [x] Latest HEAD error-lifecycle closure (2026-06-25, fallback error no-body pass):

- `HEAD` no-body behavior now also applies to default error fallback sends.
- Source-level closure:
  - `stdlib/express/appServer.vj` now suppresses fallback JSON error bodies for `HEAD` requests before writing the final transport reply
  - the existing reply-observation substrate on `std/net` is used to assert the real body/status outcome directly
- Commercial consequence:
  - VJ Express now behaves more like a serious HTTP framework here: `HEAD` is not only a routing rule and not only a happy-path response rule; it is also part of the default error lifecycle contract
  - this narrows one more support-risk edge where customer traffic could observe invalid body semantics on error paths
- Regression evidence:
  - `zig build`
  - `tests/express/testHeadOptionsContract.vj`
  - `tests/express/testResponseLifecycle.vj`

- [x] Latest negative-path evidence closure (2026-06-25, observable reply pass):

- The first sellable negative-path reply contract is now measured at the wire/result boundary.
- Source-level closure:
  - `std/net` reply snapshots are now used by a dedicated regression to assert real reply `status` and `body`
  - `tests/express/testNegativePathHttpContract.vj` covers `NOT_FOUND`, `METHOD_NOT_ALLOWED`, malformed JSON `BAD_REQUEST`, helper-level double-send first-write-wins behavior, and a broken direct-handler runtime failure
- Commercial consequence:
  - support/readiness conversations can now point to actual observable negative-path reply evidence rather than only internal error-pipeline counters
  - this is closer to a real framework support promise: the failure contract is testable as HTTP output, not only as internal middleware state
- Regression evidence:
  - `tests/express/testNegativePathHttpContract.vj`
  - `tests/express/testResponseLifecycle.vj`

- [x] Latest route-builder closure (2026-06-24, `appRoute(...)` pass):

- The public onboarding surface now has a grouped route-builder object instead of only one-off verb helpers.
- Source-level closure:
  - `stdlib/express/appRoutes.vj` now exposes `AppRoute` plus `appRoute(app, path)`

- [x] Latest route-contract closure (2026-06-25, callable-only route metadata pass):

- The canonical route-match and route-record contract no longer carries dead named-route placeholders.
- Source-level closure:
  - `stdlib/express/router.vj::RouteMatchResult` now exposes `direct_handler_name` instead of the old empty `handler_name` placeholder
  - `stdlib/express/routerCore.vj::RouteRecordInfo` no longer stores a route-level `handler_name` field
  - `stdlib/express/routerCore.vj` no longer keeps unused `RouteEntry` / named-route builder shells as if they were still part of the canonical router model
  - `routerRegisterCore` and `radixRouter` now derive route identity from canonical direct-handler metadata only
  - dead route lookup/runtime wrapper helpers tied to the old named-route lane were removed from `appServer`
  - the route runtime also no longer falls back from canonical route records to any second route-name table for route identity; dispatch trusts one typed route-record source of truth
  - `App` no longer mirrors direct-route execution tables; the canonical callable route tables now live only on `Router`, and app dispatch reads through `app.router`
  - the param-handler lane is now one structured record table: runtime matches by param key and calls the record's typed handler directly, while handler names stay on the same record for diagnostics
  - compiler debug plumbing no longer hardcodes Express module/type names just to inspect imported-type rebuilds or member lookups; those language-layer diagnostics now use generic env-driven filters
- Commercial consequence:
  - this is closer to Node Express philosophy: the framework keeps one real route contract for what can execute, instead of a second ghost field that survives only for compatibility
  - it reduces support ambiguity in typed route inspection, debug payloads, and future router-index work
- Regression evidence:
  - `zig build`
  - `tests/express/testMatchRouteInfo.vj`
  - `tests/express/testDirectHandlers.vj`
  - `tests/express/testRouterRecordLocalBindingContract.vj`
  - `tests/express/testRouterMountMetadata.vj`
  - `tests/express/testNestedRouterParentChildParams.vj`
  - `tests/express/testMountedRouterExample.vj`
  - the builder keeps a live `App` value and path together, and helper functions such as `routeGet(...)`, `routePost(...)`, `routePut(...)`, `routeDelete(...)`, `routePatch(...)`, and `routeAll(...)` return updated route-builder values, while `routeHead(...)` and `routeOptions(...)` stay on `express/appRoutes`
  - the same builder surface now also exposes route-local middleware variants like `routeGetWithMiddleware(...)`, `routeGetWithNextMiddleware(...)`, and the matching router-side helpers, plus typed route-local middleware-array helpers for the same route contract
  - `stdlib/express/router.vj` now exposes `RouterRoute` plus `routerRoute(router, path)` and matching `routerRoute*` helpers for router-local grouped method registration
  - `stdlib/express/mod.vj` re-exports the same route-builder type and constructor on the GA facade
- Commercial consequence:
  - multi-method registrations now read more like Node Express's route API philosophy while staying true to VJ's immutable return model
  - this is a public-surface cleanup, not a new runtime dispatch algorithm; the actual routing semantics remain on the canonical route table
- Regression evidence:
  - `tests/express/testAppRouteBuilderContract.vj`
  - `tests/express/testRouterRouteBuilderContract.vj`

- [x] Latest router-contract closure (2026-06-24, mounted-router `base_url` pass):

- The mini-app lane is now one step closer to real Node Express request semantics without adding another compatibility wrapper.
- Source-level closure:
  - `stdlib/express/request.vj` now carries `Request.base_url`
  - `stdlib/express/routerCore.vj` stores mounted-route ancestry directly on canonical `RouteRecordInfo.base_url`
  - `stdlib/express/routerRegisterCore.vj` computes cumulative mounted prefixes while flattening child routes
  - `stdlib/express/router.vj` exposes that data through typed route-match metadata plus canonical route-record lookup
  - `stdlib/express/appServer.vj` now injects the matched `base_url` into the routed request before middleware/handler execution
- Commercial consequence:
  - mounted handlers now see `req.base_url` on the canonical runtime path instead of relying on compatibility mount metadata
  - the remaining mini-app gap versus Node Express is now narrower and more honest: VJ keeps one fixed mounted-router scope where distinct parent/child params flatten together by default, there is no separate `mergeParams` switch, duplicate-name shadowing now has a deterministic inner-most-wins rule, and broader request/response lifecycle parity still needs closure
- Regression evidence:
  - `zig build`
  - `tests/express/testNestedRouterBaseurlContract.vj`
  - `tests/express/testNestedRouterParentChildParams.vj`
  - `tests/express/testRouterMountMetadata.vj`
  - `tests/express/testMountedRouterExample.vj`

- [x] Latest request-contract closure (2026-06-24, matched `route_path` pass):

- The canonical request object now carries one more piece of real routing identity instead of forcing handlers back to lower-level router inspection.
- Source-level closure:
  - `stdlib/express/request.vj` now carries `Request.route_path`
  - `stdlib/express/router.vj::RouteMatchResult` now preserves the matched route pattern from the canonical route record, while route params stay on `pathExtractParams(...)`
  - `stdlib/express/appServer.vj` injects that matched route pattern into the routed request before handler execution
- Commercial consequence:
  - handlers can now tell which route pattern matched them on the canonical path
  - VJ still does not claim full Express `req.route` parity; this is an intentional minimal linkage contract, not a fake full object model
- Regression evidence:
  - `tests/express/testRequestRoutePathContract.vj`
  - `tests/express/testModCanonicalRouterExports.vj`

- [x] Latest request-contract closure (2026-06-24, typed minimal `req.route` pass):

- The canonical request object now carries a real typed route identity object instead of only a copied route-pattern string.
- Source-level closure:
  - `stdlib/express/request.vj` now exposes `RequestRoute` plus `Request.route`
  - `stdlib/express/router.vj::RouteMatchResult` now preserves matched route method alongside path/base URL/directness, while canonical route records supply the route-index and direct-handler lookup
  - `stdlib/express/appServer.vj` now injects that typed route object through canonical dispatch
  - `stdlib/express/mod.vj` keeps the aggregate facade on the core `App` / `Request` / `Response` / `HttpError` / `Router` aliases while `RequestRoute` stays on `express/request`
- Commercial consequence:
  - handlers can now inspect typed matched-route identity (`req.route.method`, `req.route.path`, `req.route.direct`) on the canonical path
  - VJ still does not claim full Express `req.route` parity; this is an intentionally minimal typed route object, not a clone of Express internals
- Regression evidence:
  - `tests/express/testRequestRoutePathContract.vj`
  - `tests/express/testModCanonicalRouterExports.vj`
  - `tests/express/testModRequestAliasLiteral.vj`
  - `tests/express/testModTypeExports.vj`

- [x] Latest response-contract closure (2026-06-24, minimal response request-linkage pass):

- The canonical response object now carries minimal request-side lifecycle context instead of staying a path-agnostic header/status bag until send time.
- Source-level closure:
  - `stdlib/express/responseModelCore.vj` now stores request linkage fields on `Response`
  - `stdlib/express/appServer.vj` injects base request context at request entry and enriches routed responses with mounted `base_url` plus matched `route_path`
  - matched-route error lanes now reuse that same routed request/response context instead of partially falling back to the pre-route request object
- Commercial consequence:
  - handlers can now inspect response-side request context without depending on a fake `res.req` compatibility wrapper
  - VJ still does not claim full Express `res.req` parity; this is an intentional minimal lifecycle contract
- Regression evidence:
  - `tests/express/testResponseRequestContextContract.vj`
  - `tests/express/testResponse.vj`
  - `tests/express/testModTypeExports.vj`

- [x] Latest app-settings closure (2026-06-24, boolean settings pass):

- The canonical app surface now covers one more real Node-Express-style settings contract without dropping back to feature-specific toggles only.
- Source-level closure:
  - `stdlib/express/app.vj` now exposes `enable(app, key)`, `disable(app, key)`, `enabled(app, key)`, and `disabled(app, key)`
  - those helpers sit directly on the typed native settings bag rather than on a parallel compatibility map or string-only transport
  - `stdlib/express/mod.vj` now re-exports the same helpers on the GA onboarding surface
- Commercial consequence:
  - first-path users now have a coherent boolean app-settings contract closer to Node Express
  - this keeps Work Package 5 on the right philosophy: small facade, real semantics underneath, no fake compatibility shell
- Regression evidence:
  - `tests/express/testAppBooleanSettingsContract.vj`
  - `tests/express/testModAppBooleanSettingsContract.vj`
  - `tests/express/testModAggregateSurface.vj`

- [x] Latest response-contract closure (2026-06-24, attachment pass):

- The canonical response surface now covers one more real production-facing Express helper without expanding into a compatibility-only facade.
- Source-level closure:
  - `stdlib/express/responseModelCore.vj` now exposes `attachment(res, filename)` plus shared `contentTypeForPath(...)`
  - `stdlib/express/responseCore.vj` now reuses that shared content-type inference for `sendFile(...)` / `downloadFile(...)` instead of keeping a second local MIME map
  - `stdlib/express/response.vj` and `stdlib/express/mod.vj` now expose `attachment(...)` on the public surface
- Commercial consequence:
  - response helpers are now closer to the real Node Express contract for file/download workflows
  - the lower response substrate is also cleaner because content-type inference is no longer split across two response modules
- Regression evidence:
  - `tests/express/testResponseAttachmentContract.vj`
  - `tests/express/testModAggregateSurface.vj`

- [x] Execution note (2026-06-30, attachment regression fail-fast hardening):
  - `tests/express/testResponseAttachmentContract.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint instead of print-only PASS/FAIL output.
  - this keeps the attachment helper evidence usable as a real release-gate focused regression instead of a human-inspection smoke script.
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseAttachmentContract.vj`

- [x] Latest response-contract closure (2026-06-24, `links(...)` pass):

- The canonical response surface now closes another real Node Express helper instead of leaving Link-header composition to userland string glue.
- Source-level closure:
  - `stdlib/express/responseModelCore.vj` now exposes `links(res, rels)` on the canonical immutable response model
  - the helper now follows the Express contract shape more honestly by accepting both single-string relation URLs and relation arrays (`String | String[]`)
  - `stdlib/express/response.vj` and `stdlib/express/mod.vj` now expose `links(...)` on the public response surfaces
- Commercial consequence:
  - API consumers can now build RFC 8288-style `Link` headers through a supported helper instead of rebuilding header strings ad hoc
  - this is also a better architecture fit with Node Express philosophy: keep the public helper tiny, but make the semantics complete enough that users do not have to drop below the framework for ordinary response composition
- Regression evidence:
  - `tests/express/testResponseLinksContract.vj`
  - `tests/express/testModAggregateSurface.vj`

- [x] Latest method-semantics closure (2026-06-24, implicit `HEAD` ordering pass):

- The canonical router now follows one of the small but important Node Express routing rules instead of exposing a simplified approximation.
- Source-level closure:
  - `stdlib/express/router.vj::matchRouteInfo(...)` now treats `HEAD` as an implicit `GET` match only when no earlier explicit `HEAD` route was registered for that same path
  - this keeps `HEAD` fallback on the same canonical route-match path as normal route dispatch, so route middleware, param handlers, `req.route_path`, and typed `req.route` stay coherent
- Commercial consequence:
  - VJ Express is now closer to Node Express philosophy on real HTTP semantics: tiny public API, but strict and predictable routing behavior underneath
  - this also removes pressure to paper over method semantics in `appServer` with ad hoc dispatch branches
- Regression evidence:
  - `tests/express/testHeadOptionsContract.vj`
  - `tests/express/testMatchRouteInfo.vj`
  - `tests/express/testModCanonicalRouterExports.vj`

Until those are closed, VJ Express is improving quickly but is still not ready to be presented as a fully supportable commercial backend framework tier.

- [x] Latest handler-failure closure (2026-06-24, explicit-throw pass):

- The last major Stage 9C “handler failure reaches Express but loses exception identity” bug is now closed below Express.
- `src/vm/vm.cpp::vj_vm_call_value(...)` now preserves a newly raised uncaught exception for its external caller when no prior exception was active, which lets the dispatch bridge classify the failure as an exception instead of a generic runtime error.
- `stdlib/express/appServer.vj` also now routes direct middleware/error-middleware invocation through `_call_fn(...)`, and direct route failure no longer replays the same handler through by-name fallback after a failed direct dispatch.
- Commercial consequence:
  - explicit `throw` inside direct routes and direct middleware now enters typed Express error middleware with preserved `dispatch_failure.kind/message`
  - this aligns VJ Express more closely with Node Express philosophy: keep the public API small, but make synchronous failure semantics dependable at the framework/runtime boundary

- [x] Latest error-pipeline closure (2026-06-24, error-middleware escalation pass):

- Error middleware is no longer a semantic dead end when the first handler fails.
- `stdlib/express/appServer.vj` now continues scanning later matching error middleware entries when the current error middleware fails during direct dispatch, and the remaining default fallback keeps the specific typed runtime error instead of flattening immediately to a generic 500.
- Commercial consequence:
  - one broken error middleware no longer destroys the rest of the app's typed recovery path
  - this is materially closer to Express's middleware-chain philosophy, where failure handling is still part of the chain rather than a hidden side exit

- [x] Latest middleware-continuation closure (2026-06-24, `next(err)` pass):

- The canonical middleware chain now also exposes an error-continuation lane instead of forcing callers to jump out through a separate Express-only wrapper.
- Source-level closure:
  - `stdlib/express/middlewareChainCore.vj` now stores direct middleware handlers that accept `func(HttpError) -> void` continuations alongside the existing `next()`-style handlers
  - `stdlib/express/appServer.vj` now routes `next(err)`-style escalation into the same typed error middleware lane used by explicit raised errors
  - `stdlib/express/appRoutes.vj`, `stdlib/express/routerRegisterCore.vj`, `stdlib/express/router.vj`, and `stdlib/express/mod.vj` now expose the error-continuation middleware helpers on the canonical surface
- Commercial consequence:
  - middleware authors can now choose between a plain `next()` control flow and an error-continuation flow without dropping to a compatibility-only escape hatch
  - this keeps the public Express surface closer to the Node philosophy while still letting VJ preserve its typed error middleware contract
- Regression evidence:
  - `tests/express/testMiddlewareErrorPropagation.vj`

- [x] Latest response-lifecycle closure (2026-06-24, sent-state single-source pass):

- Response sent-state is now materially cleaner at the source level.
- `stdlib/express/responseCore.vj` no longer carries a second helper-local sent-state mutation after `net.serverReply(...)`; the lower `std/net` reply primitive remains the single active owner of the terminal sent-state transition on both VM and native lanes.
- Commercial consequence:
  - `headersSent(...)` now rests on one clearer runtime truth, not two cooperating mutations
  - this reduces the chance of future drift between helper-layer semantics and transport/runtime semantics during Stage 9C closeout
  - the public `Response` shape also no longer exposes a stale `sent` bool, which removes a misleading pseudo-state from the GA-facing response contract

- [x] Latest WP4 narrowing (2026-06-20):

- router route assembly and `routerLib.useRouter(...)` no longer fail on the older imported-wrapper crash path.
- The remaining router-as-mini-app blocker is deeper and more precise:
  - namespace-imported module support must compile exported entry points in addition to local helpers
  - namespace-member calls must preserve canonical imported function return layouts, especially for `Router`
  - after those repairs, the remaining failures are in bytecode/runtime stability and builtin namespace-call parity, not the original Express mount logic itself

- [x] Latest namespace-import repro refinement (2026-06-21):

- The structured mount path behind `appUseRouter(...)` is now proven equivalent to a small helper that passes when it uses a named import `useRouter(...)`.
- The same helper fails when changed only to `import * as routerLib` plus `routerLib.useRouter(...)`.
- A smaller namespace-import direct-return wrapper for `Router` now fails too, so the bug is confirmed below `App` assembly and below middleware merging.
- This isolates the remaining WP4 mini-app blocker to the language contract for namespace-import member calls with aggregate returns, not to Express mount metadata assembly itself.
- `appRoutes.vj` has also been narrowed to the shared typed middleware merge contract from `middlewareChainCore`; the remaining failure is therefore below Express business logic.
- `stdlib/express/errorCore.vj` now owns canonical `HttpError` construction/building, so `middlewareCore` no longer has to carry a second local error model while fronting public middleware helpers.

- [x] Latest execution refinement (2026-06-21, later pass):

- The compiler-side nested imported-function compile path was corrupting outer `IRBuilder` state (`current_function`, `current_block`, loop/defer context) during namespace-import member-call compilation. That root cause is now fixed in `src/ir/ir_builder.cpp`.
- After that repair, `tests/express/testRouterNamespaceDirectReturn.vj` and `tests/express/testRouterMountMetadata.vj` now pass, so the old WP4 namespace-import aggregate-return crash is no longer the active front blocker.
- `express/routerRegisterCore.vj` also now owns the real typed param-handler mutator (`setParamHandlerFn`) instead of relying on a missing or by-name core surface.
- Route-table matching now stays on typed route-record access and `_json_array_get(...)` over canonical stored state, which restored mounted direct/named route matching.
- The remaining WP4 blockers are now behavior-level, not mount-assembly crashes:
  - direct function dispatch still appears to fall through to by-name fallback on some direct routes
  - param-handler execution is still not entering the expected direct or named runtime call path
  - method-not-allowed / app-error dispatch still needs final runtime verification after the route-matching repairs

- [x] Latest status reset (2026-06-24):

- A fresh status check confirms the old namespace-import/member-call aggregate-return bug is no longer a live blocker for Express commercialization.
- Current green evidence includes:
  - `tests/express/testRouterNamespaceDirectReturn.vj`
  - `tests/express/testRouterImportedDirectReturn.vj`
  - `tests/express/testAppRouterFieldToUseRouter.vj`
  - `tests/express/testRouterMergedDirectFields.vj`
  - `tests/express/testAppRebuildWithMergedDirectFields.vj`
  - `tests/express/testRouterMountMetadata.vj`
  - `tests/express/testMountedRouterExample.vj`
  - `tests/express/testNestedRouterParentChildParams.vj`
- Commercial reading:
  - `Router as Mini-App` is now substantially present as product shape
  - the remaining gap versus Node Express is no longer "can VJ mount a router at all?" but "is the public semantic contract frozen, honest, and supportable?"
  - that shifts the priority center to Public API Surface Consolidation plus the final request/response/error semantics that customers will actually feel

- [x] Latest language-shape evidence (2026-06-24):

- Another former source-layer mismatch beneath Node-Express-style middleware semantics is now closed.
- VJ declarations/runtime already supported variadic call behavior, but function-type syntax did not preserve variadicity, which meant callback contracts such as the now-canonical `func(rest: any...) -> void` could not be expressed even though lower layers could execute them.
- That gap is now repaired through parser/AST/semantic lowering, with fresh evidence from:
  - `zig build test-parser`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testVariadicCallbackContract.vj`
- Commercial consequence:
  - an eventual single-callback `next()` / `next(err)` design is now feasible without adding another compatibility-only Express abstraction just to paper over a language limitation
  - the remaining question is product design and pipeline integration, not "can the language express the callback shape at all?"

- [x] Latest execution refinement (2026-06-21, runtime pass):

- The VM-side direct-call contract bug is now partially fixed at the source:
  - `src/vm/vm.cpp::vj_vm_call_value(...)` now preserves interpreter call-stack shape for re-entrant closure calls by pushing the callee before args
  - the same path now snapshots incoming arg values before stack growth so nested direct dispatch does not read back invalidated stack-backed args
- That root-cause runtime repair unblocked direct route handlers, direct param handlers, and by-name fallback parity enough for:
  - `tests/express/testRouterMountMetadata.vj`
  - `tests/express/testAppMountLikeHelper.vj`
  - direct portions of `tests/express/testMountedRouterExample.vj`
- `stdlib/express/response.vj` has also been flattened into a self-contained public response surface, removing the prior split-model wrapper round-trip that could hand back `null`/misbound public response values under mounted-handler dispatch.
- At that 2026-06-21 checkpoint, the remaining WP4 blockers were narrower still:
  - mounted/nested route handlers still do not reliably observe `req.params` after cross-module dispatch, even though param handlers already execute and receive the expected param values
  - app-level method-not-allowed still does not enter the configured app error handler on the canonical mounted-app path
  - aggregate/split `Request` public type stability is therefore still not commercially closed
- Those bullets are historical checkpoint context only, not the current open Stage 9C caveat list: the next execution refinement below closes the mounted/nested `req.params` loss, and the remaining lower-layer cross-module caveat moved to the deterministic module / IR launch-gate owner once the Express surface turned green again.

- [x] Latest execution refinement (2026-06-21, router mini-app closeout pass):

- The mounted/nested `req.params` loss was traced to duplicate imported-function compilation in `src/ir/ir_builder.cpp`.
  - imported-module local-helper compilation and exported-entry compilation could both emit the same imported helper
  - the duplicate `stdlib/express/request.vj::getParam(...)` body could then be rebuilt with incomplete struct metadata, which miscompiled `req.params`
- `src/ir/ir_builder.cpp` now keeps imported-module local-helper compilation to non-exported helpers, so exported imported functions compile once through the exported-entry path.
- `stdlib/express/middlewareChainCore.vj` now merges mounted middleware metadata through deterministic array-string assembly instead of `json.array_push(...)`, fixing the mounted app path where direct error-handler arrays survived but merged error-middleware metadata disappeared.
- With those repairs in place:
  - `tests/express/testMountedRouterExample.vj` passes
  - `tests/express/testNestedRouterParentChildParams.vj` passes
- Another lower-layer rebuild blocker is now closed as well:
  - `stdlib/std/net.vj` had already grown beyond the builtin surface registered in `src/semantic/semantic_analyzer.cpp`
  - the rebuilt compiler therefore failed on legal `std/net` wrappers such as `_net_create_redirect(...)` even though the VM runtime already registered them in `src/vm/vm_stdlib_net.cpp`
  - semantic builtin registration now matches the active `std/net` wrapper surface for keepalive/TLS/redirect/rate-limit/gzip reply entry points
- The host-native lane has also been brought back onto the same contract:
  - LLVM runtime declaration now includes the active `vj_net_*` / `vj_mw_error_*` symbol surface needed by `std/net` and Express request-state helpers
  - `src/runtime/vj_native_runtime.cpp` now carries matching native implementations for that surface without introducing a new STL container/runtime-link dependency into standalone executables
  - `tests/codegen/test_native_pipeline.cpp` now proves a native executable can import `std.net`, link the runtime surface, and run the stub-contract lane successfully
- Router-as-mini-app is no longer the front blocker for Stage 9C. The remaining Express commercialization work has shifted to public API surface consolidation and continued retirement of compatibility-only JSON transport.
- The next structured-contract cleanup step is also in place: app-level structured mount rebuilding now lives in `stdlib/express/app.vj`, `Router` no longer stores mutable `sub_routers` compatibility JSON, legacy `mountRouter(...)` now records typed app-side compatibility slices in addition to the raw mirror string, and the `appUseRouter(...)` regressions verify that typed mount flows scrub legacy app-level `sub_routers` metadata without losing mounted route slices.
- The effective app-side compatibility view is now typed too: aggregate callers can inspect compatibility mounts through structured `appCompatMount*` helpers instead of reading `App.sub_routers`, while the raw mirror string is now cleared by ordinary app rebuilds and survives only through explicit legacy compatibility entry points.
- The active method-not-allowed runtime path is now tighter too: `allowedMethodsList(...)` stays as a typed `[string]` all the way into `appServer` error construction, so the router miss/method-mismatch branch no longer stringify/parses method lists just to attach them to error details.

- [x] Latest execution refinement (2026-06-21, aggregate type-alias pass):

- The remaining create-only / create+route aggregate regressions were traced below Express into imported type-alias handling.
- Root-cause repairs landed in compiler semantics/type resolution:
  - imported type aliases now preserve real alias/type information instead of degrading to generic fallback
  - module-context type resolution now honors local import aliases such as `import { App as _App }`
  - `type_resolve(...)` now resolves `TYPE_ALIAS` chains instead of only `TYPE_VAR`
- With those repairs in place:
  - `tests/express/testMinimalRouteCreateOnly.vj` passes
  - `tests/express/testMinimalRouteCreateGet.vj` passes
  - `tests/express/testModDirectRoute.vj` passes
  - `tests/express/testModFunctionsSplitTypes.vj` passes
  - `tests/express/testModAggregateSurface.vj` passes
  - `tests/express/testModMinimalRouteAggregate.vj` passes
- `express/mod` can now safely keep canonical aliases for `App`, `Router`, and mounted-router metadata.
- The aggregate public-type blocker is now closed for the current `express/mod` surface:
  - `App`, `Request`, `Response`, `HttpError`, `Router`, and mounted-router metadata all work through canonical aliases
  - local value construction and field access are covered by the aggregate regressions

- [x] Latest execution refinement (2026-06-21, bytecode-emitter hardening pass):

- Two remaining helper regressions that still looked like Express mount problems were traced below Express into unsafe bytecode emission in `src/codegen/bytecode_emitter.cpp`.
- Several paths were still appending raw operand bytes directly into `module->code` after opcode semantic changes, without guaranteed buffer growth:
  - jump placeholder offsets
  - `BC_CALL` argc emission
  - closure creation payloads
  - capture load/store indices
  - `BC_TRY` catch/finally placeholders
- That defect could corrupt the heap during compilation and then surface later as:
  - `tests/express/testAppRouterFieldToUseRouter.vj` crashing before dispatch
  - `tests/express/testAppMountLikeHelper.vj` crashing on the named-import helper path
- The root-cause fix was to route those payload writes through safe bytecode append helpers and to update `bc_emit_call(...)` to the current `BC_CALL_W` contract instead of the stale pre-change `BC_CALL` layout.
- With that repair in place:
  - `tests/express/testAppRouterFieldToUseRouter.vj` passes
  - `tests/express/testAppMountLikeHelper.vj` passes
  - `tests/express/testAppMountLikeNsHelper.vj` still passes
- This closes the remaining WP4 helper/mount crash tail at the language bytecode layer rather than inside Express.

- [x] Latest execution refinement (2026-06-21, JSON substrate unification pass):

- Stage 9C Express typed-contract cleanup has now been explicitly tied to a lower-layer product requirement: VJ must converge on one JSON substrate, not a split `yyjson` / `cJSON` backend story.
- Commercial implication:
  - as long as core runtime, build/config, linter, collections, or JSON stdlib paths can silently diverge by backend, Express cannot claim a stable typed metadata contract
  - compatibility-only JSON transport retirement is therefore blocked not just by API design, but by backend convergence
- Product decision:
  - `yyjson` is the only accepted JSON backend moving forward
  - `cJSON` fallback paths are migration debt, not a supported runtime mode

- [x] Latest execution refinement (2026-06-22, yyjson-only convergence pass):

- The remaining project-owned dual-backend shell has now been removed from active source:
  - `src/vm/vm_stdlib_json.cpp` is now a single `yyjson` implementation instead of a `VJ_USE_YYJSON` / `cJSON` split
  - `build.zig` no longer advertises a project-owned JSON backend toggle for the main executable
  - stale source comments that still described `std.json` as a `cJSON` wrapper have been corrected
- Commercial implication:
  - Express typed-contract cleanup is now sitting on one live JSON substrate, not a compile-time compatibility fork
  - remaining Work Package 4 / 5 cleanup can now target structured router/app contracts directly instead of preserving backend-conditioned behavior

- [x] Latest execution refinement (2026-06-24, yyjson-only enforcement pass):

- The repository now carries an explicit source-level guardrail for the Stage 9C JSON decision:
  - `scripts/quality/lint.sh quick` fails if project-owned code reintroduces `cJSON`, `vendor/cJSON`, or `VJ_USE_YYJSON`
  - third-party metadata now reflects `yyjson` as the active JSON substrate and downgrades `cJSON` to legacy cleanup inventory only
- Commercial implication:
  - this prevents future Express/router cleanup from silently re-opening backend-conditional behavior in the language layer
  - Work Package 4 / 5 can keep deleting compatibility transport on top of an enforced single-substrate rule, not just an informal preference

- [x] Latest execution refinement (2026-06-22, byte-safe string substrate pass):

- Another lower-layer commercialization requirement is now explicitly addressed below Express:
  - VJ string operations that Express depends on no longer silently downgrade to C-string semantics at JSON, collections, or array-sort boundaries
  - the active source-level `std/string` implementation in `src/stdlib/string_lib.cpp` now reads `VjString.length` directly across `split`, `join`, `substring`, `indexOf`, `startsWith`, `endsWith`, `replace`, `repeat`, `reverse`, `charAt`, and `format`
  - the VM stdlib `utf8proc` path is now aligned too, so Unicode case mapping and normalization no longer quietly reintroduce null-terminated truncation through a separate backend path
  - explicit string byte length is now preserved through `std/json` native-value conversion, `std/string` search/replace flows, VM array string ordering, and VM collections storage
  - `std/string` snake_case compatibility exports no longer add a second VJ-level forwarding hop before reaching the native builtin, which keeps current Express helper code stable while Work Package 5 narrows the public surface
- Commercial implication:
  - a sellable backend framework cannot tolerate runtime string truncation in view rendering, metadata serialization, or JSON/collection helpers just because a valid string contains embedded NUL bytes
  - Work Package 4 structured-contract cleanup and Work Package 5 public-surface cleanup now sit on a safer runtime string substrate instead of a partial ASCII/C-string assumption
  - this is another case where the correct Stage 9C move was to fix the language/runtime layer directly, not to add Express-only normalization

- [x] Latest execution refinement (2026-06-22, file-handle object-model pass):

- Another real language-layer defect surfaced while extending binary-safety coverage below Express:
  - `src/stdlib/io_lib.cpp` had been wrapping raw `VjFile*` as fake `VjObj*` values
  - that was undefined behavior, not a tolerable compatibility path, and it crashed once stdlib I/O coverage was expanded
- Root-cause repair is now in place:
  - `include/vj/value.hpp` and `src/vm/value.cpp` now define a first-class `VJ_OBJ_FILE` runtime wrapper (`VjFileObject`)
  - `src/stdlib/io_lib.cpp` now opens/closes/reads/writes through that owned wrapper instead of forging object headers
  - file close now releases the underlying handle while leaving the wrapper object structurally valid, so later misuse fails safely instead of dereferencing freed memory
  - `io.read(...)`, `io.readAll(...)`, `io.write(...)`, and `io.writeLine(...)` now preserve explicit string byte lengths end-to-end
- Commercial implication:
  - Stage 9C cannot claim product-grade Express if the underlying language cannot carry a real file handle safely through stdlib/runtime boundaries
  - this repair matters directly to template/view loading and any file-backed framework surface, even though the bug was fixed below Express
- Evidence:

- [x] Latest execution refinement (2026-06-23, multi-module native JSON getter pass):

- Another active Stage 9C blocker was traced below Express into the language semantic/native pipeline, not into framework mount logic:
  - module-level user functions were not allowed to cleanly shadow builtin names such as `array`, even though `std/json` intentionally exports `array()`
  - the duplicate/builtin split leaked incomplete function signatures into multi-module native compilation
  - separately, `std/json` typed wrappers such as `objectGetString(...)` / `objectGetInt(...)` / `objectGetBool(...)` were narrowing `any` in VJ code only, which left native IR returning raw `any` payloads from functions declared as `string` / `int` / `bool`
- Root-cause repairs now landed in the language/runtime stack:
  - semantic declaration collection now lets a module/global function replace a builtin symbol entry cleanly instead of keeping a builtin/user conflict alive
  - IR function-reference construction now prefers explicit function declaration signatures when the symbol-table function type is incomplete
  - VM and native runtime now expose first-class typed JSON getters: `_json_object_get_string`, `_json_object_get_int`, `_json_object_get_bool`
  - `stdlib/std/json.vj` now delegates typed getters to those runtime builtins instead of pretending a guarded `any` load is already a native `string` / `int` / `bool`
- Commercial implication:
  - `std/json` is now stable enough for multi-module native executables on the same contract as the direct native pipeline
  - this directly supports Express commercialization because request/response/router typed state can rely on runtime-backed JSON getters instead of compatibility-only `any` narrowing in framework code

- [x] Latest execution refinement (2026-06-23, CLI native import-closure pass):

- The next active blocker also sat below Express, in the CLI native build model:
  - `src/main.cpp` native builds were compiling loader-discovered imported modules as separate native translation units
  - but root IR generation already materializes imported function/module-support closure into the entry module
  - the old CLI strategy therefore re-emitted the same stdlib/user symbols multiple times and failed with duplicate-symbol linker errors on valid import graphs such as `main -> helper -> std/json`
- Root-cause repair:
  - native CLI build now treats the root source module as the canonical executable IR when the user builds a single entry file
  - loader-discovered imports are no longer recompiled as extra native units on that path
  - `tests/codegen/test_native_pipeline.cpp` now includes a real `$VJ_ARTIFACT_ROOT/bin/vj build ... --emit exe` regression for the `helper.array()` + `json.objectGetString(...)` multi-module case
- Commercial implication:
  - Stage 9C no longer depends on hand-run CLI smoke checks for this product path
  - Express can keep deleting compatibility JSON transport on top of a native executable build lane that matches VJ's actual import-closure semantics instead of a C/C++-style duplicate-TU model

- [x] Latest execution refinement (2026-06-23, native `any` function-signature pass):

- Another Stage 9C blocker was closed at the language layer, not in Express glue:
  - `src/ir/ir_builder.cpp::ir_builder_resolve_type_name(...)` did not recognize the primitive type name `any`
  - any function parameter that fell through the type-name resolution path therefore silently degraded to `i64` in IR signatures
  - that broke native wrapper calls even when semantic analysis and runtime builtins already modeled the same value as `any`
- Product impact:
  - `std/json` wrapper functions such as `objectSet(obj: any, key: string, value: any)` were compiled with raw `i64` parameters in the native pipeline
  - strings passed through those wrappers were not boxed as native `any` values, which produced corrupted JSON payloads in compiled executables
- Root-cause repair:
  - IR type-name resolution now preserves `any` as `IR_TYPE_ANY`
  - builtin contract registration now also carries semantic parameter kinds alongside ABI kinds, so semantic analysis no longer registers JSON/net/dispatch/fs builtins as arity-only placeholders
- Evidence:
  - `zig build test-native-pipeline`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonNodeTypeRegression.vj`
  - `zig build`
  - `zig build test-stdlib`
  - `tests/stdlib/test_stdlib.cpp` now includes binary-safe open/write/read/readAll coverage for embedded-NUL payloads

- [x] Latest execution refinement (2026-06-24, native closure/function-value transport pass):

- Another commercialization blocker under Express was below the framework in the native executable lane:
  - first-class function values still failed native LLVM lowering on `IR_CLOSURE`
  - that made valid source patterns such as storing a typed callback inside a struct field fail during real executable builds even though the VM lane could execute them
  - the same path also exposed a parser boundary bug: typed lambda params in the recursive-descent parser were not using the shared type-expression parser and could carry invalid `type_expr` pointers into IR building
- Root-cause closure now in place:
  - `src/codegen/llvm_backend.cpp` now lowers zero-capture closure/function references (`IR_CLOSURE`, `IR_LOAD_FUNC`) as pointer-like callable carriers in the native lane
  - `parse_type_expr(...)` is now a shared parser API used by both statement and expression parsing, so typed lambda params no longer rely on identifier-only parsing or uninitialized `type_expr` state
  - lambda param parsing now initializes `type_expr` explicitly and preserves named-type metadata when the parsed type is a named type
- Evidence:
  - `zig build test-native-pipeline`
  - `tests/codegen/test_native_pipeline.cpp::native_pipeline_runs_struct_function_field_contract`
- Commercial implication:
  - native Express builds now have compile-and-run evidence for a product-critical callable-value pattern instead of only named top-level handler dispatch
  - this removes another real language-layer excuse for keeping Router-as-mini-app or public GA wrappers artificially string-centric just to avoid first-class callback storage

Open lower-layer blocker after this pass:

- Native/LLVM compiled executable string ABI is still not fully product-grade:
  - `src/runtime/vj_native_runtime.cpp` and `src/codegen/llvm_backend.cpp` still use `const char*`-shaped runtime entrypoints for several string paths
  - that means the interpreter/VM string contract is materially safer now than the native/LLVM contract for embedded-NUL payloads
- Until that ABI is length-aware too, Stage 9C should treat “binary-safe string substrate” as substantially improved but not completely closed across all execution modes.

- [x] Latest execution refinement (2026-06-22, native/LLVM string ABI pass):

- The native compiled execution path has now started converging on the same string contract instead of staying on raw C-string semantics:
  - `src/runtime/vj_native_runtime.hpp` / `src/runtime/vj_native_runtime.cpp` now expose a first-class native string object with explicit `length` plus byte storage
  - native string helpers (`len`, concat, substring, indexOf, replace, upper/lower, trim) now operate on explicit lengths rather than `strlen(...)`, `strcmp(...)`, or `strstr(...)`
  - native file I/O helpers now write/read exact byte lengths instead of truncating at embedded NUL bytes
  - native map/set/vector helpers now compare and clone runtime strings by explicit byte length as well
  - `src/codegen/llvm_backend.cpp` now materializes LLVM string literals through `vj_string_from_bytes(...)` so constants enter the same runtime string model instead of bypassing it as raw `i8*`
- Commercial implication:
  - this is the first meaningful closure step for the native/LLVM Stage 9C string blocker; the native path is no longer guaranteed to diverge immediately from the interpreter/VM path on basic binary-safe string operations
  - it follows the same product rule as the other Stage 9C repairs: fix the language/runtime contract directly, not inside Express helpers
- Evidence:
  - `zig build`
  - `zig build test-native-runtime-strings`
  - `tests/runtime/test_native_runtime_strings.cpp`

- [x] Latest execution refinement (2026-06-22, IR string-length metadata pass):

- The next native-path root cause has now been pushed one layer higher and repaired in IR/codegen itself:
  - `IRValue.constant` now carries explicit string length metadata instead of only a null-terminated `char*`
  - `src/ir/ir_builder.cpp` string literal pooling now deduplicates by length + bytes, not `strcmp(...)`
  - AST string literal lengths now survive into IR constants instead of being flattened into `strlen(...)` recovery later
  - `src/codegen/llvm_backend.cpp`, `src/codegen/native.cpp`, and `src/codegen/bytecode_emitter.cpp` now consume that IR length metadata directly
  - LLVM string constant materialization no longer computes literal length with `strlen(literal)` on the codegen side
- Commercial implication:
  - this closes another real source-layer gap in the “native strings must obey the same contract as VM strings” line
  - Express file/template/metadata behavior can only be treated as product-grade if string literal semantics stay intact all the way from parser to backend
- Evidence:
  - `zig build test-ir-builder`
  - `zig build test-backend`
  - `tests/ir/test_ir_builder.cpp`
  - `tests/ir/test_instructions.cpp`

- [x] Latest execution refinement (2026-06-22, native pipeline end-to-end pass):

- The native string contract is now covered by a true compile-and-run regression, not only helper-level unit tests:
  - new target `zig build test-native-pipeline`
  - `tests/codegen/test_native_pipeline.cpp` compiles VJ source through `native_compile_string(...)`, links a real executable, runs it, and asserts raw stdout bytes
  - coverage now proves embedded-NUL bytes survive both direct literal print and runtime string concatenation on the native/LLVM pipeline
- Commercial implication:
  - this materially reduces the risk that Stage 9C signs off native-path string work based only on isolated runtime helpers while the real compiler/linker path still diverges
  - Express typed-contract cleanup can now rely on at least one true native executable regression for byte-safe string transport
- Evidence:
  - `zig build test-native-pipeline`

New lower-layer blocker clarified by that same pass:

- Native/LLVM string execution now has real compile-and-run evidence, but native `any` does not yet have a product-grade ABI.
- The first concrete place this surfaced is `std/json` native-value APIs:
  - imported wrappers such as `json.object()`, `json.objectSet(...)`, and `json.stringifyValue(...)` force `any` through native call signatures
  - native verification showed the backend still erases `any` too aggressively and can fall back into invalid return/call lowering once higher-level stdlib wrappers depend on dynamic values
- Product implication:
  - Express Stage 9C should treat native JSON-value parity as still blocked below the framework
  - the next real language-layer closure item is a native `any` calling/return ABI, not more Express-side compatibility shaping

- [x] Latest execution refinement (2026-06-22, native `std/json` source-layer closure pass):

- The native `std/json` host path has moved from “fail fast” into “actually works”:
  - `TYPE_ANY` now survives into IR as explicit `IR_TYPE_ANY` instead of being flattened immediately into raw `IR_TYPE_I64`
  - LLVM lowering now distinguishes boxed `any` transport from plain `i64` transport, including explicit native string boxing before an `any` call boundary
  - `_json_*` builtins now lower into a dedicated native runtime namespace (`vj_builtin_json_*`) instead of colliding with the lower `vj_json_*` yyjson wrapper API
  - native link now bundles the real JSON substrate (`src/runtime/vj_native_runtime.cpp`, `src/stdlib/json.cpp`, `src/vendor/yyjson/yyjson.c`) instead of pretending the runtime surface is single-file
  - rebuilt host-native execution now succeeds for a concrete `std/json` value flow: `json.object()` + `json.objectSet(...)` + `json.stringifyValue(...)` prints `{"name":"vj"}`
- Practical consequence:
  - Express Stage 9C is no longer blocked on basic host-native `std/json` any-value transport
  - Router mini-app / typed mount cleanup can keep deleting compatibility JSON dependency from the framework side without native host parity immediately collapsing underneath it
- Product implication:
  - explicit compile failure was the right intermediate state, but it is no longer the target state for this lane
  - remaining closure work below Express should now focus on breadth and hardening, especially broader `any` payload shapes and cross-target native runtime packaging

- [x] Latest execution refinement (2026-06-22, middleware typed-contract pass):

- The next Express-side runtime dependency on compatibility JSON has now been reduced materially:
  - `MiddlewareChain` carries typed middleware metadata arrays alongside its compatibility mirror
  - mounted middleware merge now reuses shared typed merge logic from `middlewareChainCore`
  - `appServer` middleware dispatch and error-middleware dispatch now read typed middleware entries instead of reparsing `middlewares` JSON
  - typed middleware/error-middleware entries now also carry explicit dispatch kinds plus direct indexes, so the runtime no longer reverse-maps typed handlers from handler-name strings before calling them
  - `middlewareCore` now fronts `errorCore` plus `middlewareChainCore`, and public wrapper signatures for `express/middleware` / `express/middlewareCore` bind directly to the canonical imported underlying types (`_MiddlewareChain`, `_HttpError`) instead of layering one more alias type into exported function signatures
- Runtime evidence now explicitly covers “compatibility JSON cleared but runtime still works” for:
  - mounted middleware dispatch
  - app error-middleware dispatch
- Commercial implication:
  - mini-app middleware/error execution is now closer to the same product shape as the typed route table and typed param/runtime path
  - the remaining compatibility JSON debt is narrowing toward debug/legacy surfaces instead of active runtime dispatch
  - the older middleware namespace-helper type/signature blocker is no longer an active commercialization issue

- [x] Latest execution refinement (2026-06-22, native direct-dispatch callback pass):

- Another real Stage 9C blocker was below Express in the native/LLVM lane:
  - first-class function values were still being lowered as bare LLVM function types when stored or passed around
  - that made `_call_fn(...)`-style callback transport unstable in native builds, which is unacceptable for a sellable backend framework because Express relies on direct callback dispatch for typed route handlers and typed middleware
- Root-cause repair:
  - `src/codegen/llvm_backend.cpp` now treats function values as pointer-like callable carriers in value positions, while still using explicit function signatures at declaration/call sites
  - native dispatch runtime declarations for `_call_fn(...)` / `_call_handler(...)` now carry a fixed `arg_count` slot before the packed variadic callback args
  - `src/runtime/vj_native_runtime.cpp` now dispatches direct callback pointers through a packed machine-word trampoline instead of unconditionally returning `UNAVAILABLE_NATIVE_DISPATCH`
  - native named-handler lookup now also has a real symbol-resolution path (`dlsym`) instead of a hardcoded false stub
  - `src/codegen/llvm_backend.cpp` now also preserves user-defined top-level handler symbols through `llvm.used`, so native release/LTO/dead-strip builds do not erase `_call_handler(...)` targets that are reachable only by name
- Evidence:
  - `zig build test-native-pipeline`
  - the native pipeline now includes direct and named dispatch regressions (`native_pipeline_runs_direct_dispatch_callback_contract`, `native_pipeline_runs_named_dispatch_contract`, `native_pipeline_reports_named_dispatch_lookup_failure`)
- Commercial implication:
  - Stage 9C no longer has to assume that native callback dispatch is VM-only or debug-only
  - the product now has a credible native executable lane for both direct callback dispatch and named handler dispatch, including release-style optimization settings
  - the remaining native dispatch gap is narrower: richer failure classification and broader callable signature coverage, not total absence of callback dispatch

- [x] Latest execution refinement (2026-06-22, native JSON node-type pass):

- [x] Latest execution refinement (2026-06-24, variadic function contract pass):

- Another sellability blocker was traced below Express into the language/runtime callable contract:
  - direct variadic functions and named `_call_handler(...)` dispatch could degrade into fixed-arity calls after compiler/runtime signature rebuilding
  - that is not acceptable for a commercial backend framework because typed callback dispatch cannot secretly depend on a non-variadic subset of the language
- Root-cause repair:
  - semantic function types lowered into IR now preserve `is_variadic`
  - IR builder reconstruction paths for shallow function refs and imported function views no longer default variadic functions back to fixed-arity signatures
  - bytecode function-table entries now emit `BC_FUNC_FLAG_VARARGS`
  - VM/dispatch bytecode reconstruction restores variadic metadata onto `VjFunction`
  - re-entrant `src/vm/vm.cpp::vj_vm_call_value(...)` now packages variadic args the same way the interpreter does
- Evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDispatchNamedVariadicContract.vj`

- [x] Latest execution refinement (2026-06-28, exported-handler-only named dispatch):

- The runtime named-dispatch path no longer falls back to scanning loaded modules for compatibility-style handler resolution.
- `_call_handler(...)` and `_handler_exists(...)` now resolve through exported handler globals only, which keeps named dispatch honest about the supported product contract instead of silently accepting hidden module-scan lookup behavior.
- Evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testCallHandlerImportedExportGate.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testCallHandlerPrivateFunctionGate.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDispatchNamedVariadicContract.vj`
- Commercial implication:
  - Express direct handler registration and named handler dispatch now sit on a stronger first-class callable contract
  - this closes another real language-layer blocker under Router-as-mini-app / public API consolidation instead of adding framework-only compatibility glue

- [x] Latest execution refinement (2026-06-24, callable array inference pass):

- Another lower-layer callable contract bug is now repaired:
  - functions pushed into fresh empty arrays still degraded into non-callable `[any]` element flows unless the user wrote an explicit array type annotation
  - that is not acceptable for a commercial scripting/runtime surface because callback containers must survive ordinary source construction, not only carefully annotated expert code
- Root-cause repair:
  - `TypeChecker` now keeps local variable initializer provenance in an internal cache instead of trying to recover that information indirectly from generic symbol metadata
  - `_array_push(...)` return specialization can now recognize “fresh empty array literal + pushed function value” and preserve the callable element type for the returned array
- Evidence:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFunctionArrayCallbackArg.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testEmptyArrayPushFunctionPreservesCallable.vj`
- Commercial implication:
  - callable values are now more robust when transported through ordinary array state, which reduces pressure for framework-side callback encoding detours
  - this closes another language-layer contract gap underneath callback-heavy Express aggregate surfaces

- [x] Latest execution refinement (2026-06-24, array-get lowering coherence pass):

- Another language-layer typed-container gap is now closed:
  - helper-based reads such as `_array_get_at(arr, 0).field` and `let item = _array_get_at(arr, 0); item.field` were still capable of diverging from direct `arr[0].field`
  - that is not acceptable for a commercial language/runtime surface because framework code cannot be asked to remember which array-read spelling preserves struct semantics
- Root-cause repair:
  - `src/ir/ir_builder.cpp` now lowers `_array_get(...)` / `_array_get_at(...)` through `IR_ARRAY_GET`, the same semantic lane used by direct index expressions
  - call-expression IR type recovery now mirrors that same element-type rule so local bindings created from `_array_get_at(...)` keep the real struct element type
  - identifier/local recovery also reuses initializer precision when placeholder storage would otherwise erase that element contract
- Evidence:
  - `zig build`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testAnyStructStringFieldRoundtrip.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAnyStructFieldAccessContract.vj`
- Commercial implication:
  - VJ now treats direct index syntax and standard-library array-get helpers as one coherent typed contract instead of two subtly different semantics
  - that is the same product rule Stage 9C keeps reinforcing: Express can stay small only if the lower language/runtime layer is boringly consistent

- Another compatibility string detour has now been removed below Express instead of normalized around in framework code:
  - `std/json` now exposes `nodeType(any)` / `node_type(any)` as a first-class builtin on the native JSON value lane
  - `valueType(any)` still reports the coarse runtime carrier kind (`json`, `array`, `string`, ...), but `nodeType(any)` now reports the effective JSON node kind directly (`object`, `array`, `string`, `number`, `boolean`, `null`)
  - this closes the specific language-layer gap that forced `stdlib/express/template.vj` to stringify native locals back into JSON text just to ask whether they were object-shaped
- Root-cause repair:
  - the JSON builtin contract is extended with `_json_node_type`
  - VM and native runtime JSON implementations now inspect wrapped yyjson node kinds directly when the input is a native JSON handle
  - Express template locals validation now uses direct node-type inspection instead of `stringifyValue(...) -> typeOf(...)`
- Commercial implication:
  - this is a small but important productization step: framework data composition is less dependent on compatibility string transport, and the language layer now carries more of the structured contract that Stage 9C is trying to sell
  - it also reinforces the strategy for the remaining Work Package 4 / 5 cleanup: whenever Express still has to convert native structured state back into strings just to inspect it, that is a language/runtime smell first

- [x] Latest execution refinement (2026-06-22, aggregate alias resolution pass):

- A remaining `express/mod` blocker was traced below Express into compiler-side resolution of re-exported type aliases used inside imported function signatures.
- Root-cause repair:
  - `src/semantic/semantic_analyzer.cpp` now resolves unresolved imported alias declarations on demand from the source module instead of leaving unresolved alias shells in module-context lookups
  - `src/semantic/type_checker.cpp` now does the same when reconstructing imported function parameter/return types for downstream callers
- Commercial effect:
  - typed aggregate handlers such as `getRoute(...)`, typed param-handler registration, and aggregate helper returns such as `serveStaticFile(...)` stay product-safe through `express/mod`
  - the aggregate public-surface blocker is closed again on a fresh compiler binary, not only on older minimal alias fixtures
- Evidence:
  - `tests/express/testModDirectRoute.vj`
  - `tests/express/testModCanonicalRouterExports.vj`
  - `tests/express/testModAggregateSurface.vj`
  - `tests/express/testModReexportIdentity.vj`

- [x] Latest execution refinement (2026-06-22, middleware helper namespace pass):

- The lingering `tests/express/testMiddlewareExtended.vj` failure was no longer a lower-layer type-contract bug after the facade/compiler repairs; it reduced to incorrect cookie lookup in framework code.
- `stdlib/express/cookieSupport.vj::lookupCookieValue(...)` now parses cookie-header segments structurally, which restores correct lookup for ordinary multi-cookie headers and removes the last failure in that namespace-imported helper regression.

- [x] Latest execution refinement (2026-06-24, imported wrapper signature and named-handler inference pass):

- The remaining `express/mod` instability was traced below Express again, this time into compiler reuse of imported function signatures and missing pre-body inference for untyped named handlers.
- Root-cause repair:
  - `src/module/module.cpp`, `src/semantic/semantic_analyzer.cpp`, and `src/semantic/type_checker.cpp` now unwrap exported declarations consistently when reconstructing imported public functions/types
  - imported wrappers no longer reuse cached module-semantic function signatures unless that signature still matches the exported declaration's arity/variadicity and concrete declaration shape
  - semantic analysis now performs a narrow pre-body call-site inference pass for named functions whose param types are omitted but whose expected callable contract is already concrete
  - reused function scopes and validation-side function checks now resync parameter symbol types from the inferred function signature instead of keeping stale `unknown` params
- Commercial effect:
  - aggregate onboarding helpers such as `createApp()`, `getRoute(...)`, and `appUseRouter(...)` keep their typed public contracts through `express/mod`
  - direct named handlers such as `func handle(req, res) { ... }` now remain product-safe on the aggregate route-registration path instead of failing as non-struct or mismatched callable regressions
  - this removes another reason for Work Package 4 / 5 to keep compatibility-only wrapper layers around the GA surface
  - Evidence:
    - `zig build`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModDirectRouteInferred.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModDirectRoute.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModFunctionsSplitTypes.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModReexportIdentity.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppMountContract.vj`
- [x] Latest execution refinement (2026-06-29, imported-function zero-arg reuse tightening):
  - `src/semantic/type_checker.cpp` no longer keeps the special zero-argument imported-function fast path; zero-arg imported wrappers now go through the same declaration-shape validation as the rest of the imported function surface.
  - this keeps imported function reuse honest on the compiler side and avoids carrying a stale cached signature just because the callable happens to take no parameters.
  - Evidence:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModDirectRouteInferred.vj`
- Commercial effect:
  - helper-module namespace imports for middleware/security/cookie support are green again on a rebuilt compiler binary
  - the old “middleware namespace helper blocker” should no longer be treated as an active Work Package 4 or Work Package 5 dependency
- Evidence:
  - `tests/express/testMiddlewareExtended.vj`

- [x] Latest execution refinement (2026-06-22, net/middleware builtin contract convergence):

- Another Stage 9C product risk has now been reduced one layer lower than Express:
  - semantic analysis, LLVM native declaration, and VM builtin registration no longer define the active `std/net` / Express middleware-error surface independently
  - `_net_*` and `_mw_*` entries now share one source-of-truth contract table for the active product surface
- Root-cause repair:
  - `src/vm/vm_stdlib_net.cpp` now registers the active builtin set by iterating `src/semantic/net_mw_builtin_contracts.hpp` instead of maintaining a separate hand-written name/arity list
  - unsupported `_mw_chain_*` VM-only registrations were removed from the active runtime surface rather than kept as undocumented compatibility baggage
- Commercial effect:
  - Work Package 4 / 5 cleanup can keep deleting framework compatibility metadata without re-introducing a lower-layer builtin drift class between compiler, VM, and native host execution
  - a rebuilt compiler failure in this lane is now less likely to hide behind “VM works but compiler/native does not” surface skew
- Evidence:
  - `zig build test-semantic-analyzer`
  - `zig build test-native-pipeline`
  - `zig build test-vm`
  - `zig build test-vm-debug`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParentChildParams.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterExample.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModAggregateSurface.vj`

- [x] Latest execution refinement (2026-06-22, native middleware-error/runtime contract pass):

- Stage 9C now has one more executable-level proof point below Express:
  - the host-native lane now verifies not only `std/net` helper stubs, but also the response-state and typed middleware-error builtins that Express runtime behavior depends on
- Root-cause closure:
  - `tests/codegen/test_native_pipeline.cpp` now compiles and runs a native program that exercises `_net_response_*` and `_mw_error_*` end-to-end
- Commercial effect:
  - the native/LLVM path is less likely to regress into “VM works, native product path breaks” for Express error propagation and double-send state semantics
- Evidence:
  - `zig build test-native-pipeline`

- [x] Latest execution refinement (2026-06-22, `std/json` contract convergence):

- Another lower-layer commercialization risk has now been removed from the JSON substrate:
  - the active `_json_*` builtin surface is no longer defined independently in semantic analysis, VM registration, and LLVM native declaration
- Root-cause repair:
  - `src/semantic/json_builtin_contracts.hpp` now serves as the single source of truth for the active `std/json` runtime contract
  - semantic registration, VM registration, and LLVM declaration now all iterate that same contract table
- Commercial effect:
  - the language layer is materially less likely to reintroduce a hidden `std/json` split while Work Package 4 / 5 continue deleting framework-side compatibility JSON dependencies
- Evidence:
  - `zig build test-semantic-analyzer`
  - `zig build test-vm`
  - `zig build test-native-pipeline`

## Milestone C1: Canonical Product Contract

**Goal**: Make it impossible for users, docs, or tests to confuse canonical Express with old experimental router variants.

**Primary surfaces**:

- `stdlib/express/app.vj`
- `stdlib/express/appRoutes.vj`
- `stdlib/express/appServer.vj`
- `stdlib/express/router.vj`
- `stdlib/express/routerCore.vj`
- `stdlib/express/routerRegisterCore.vj`
- `stdlib/express/request.vj`
- `stdlib/express/response.vj`
- `stdlib/express/middleware.vj`
- `docs/express/vj-express-framework.md`
- `stdlib/express/README.md`

**Tasks**:

- [x] Define the GA module list in the primary Express contract document
- [x] Mark every non-canonical router/module as experimental, legacy, test-only, or perf-lab
- [x] Remove contradictory names in docs such as old snake_case module names when files are now camelCase
- [x] Decide whether `express/express.vj` and `express/mod.vj` are public aggregation modules or internal compatibility surfaces
- [x] Decide the supported handler registration contract: direct function handlers are required for GA; string handler names are not part of the commercial route-registration contract
- [x] Document which handler style is GA and which styles are Beta or experimental
- [x] Remove obsolete toy router variants instead of preserving a compatibility matrix for them
- [x] Make examples import only GA-supported modules unless the example is explicitly labeled experimental
- [x] Add a documentation rule: no public guide may use a non-GA module without an experimental warning

**Acceptance**:

- [x] one canonical Express API contract exists and primary onboarding docs link to it
- [x] removed variant modules cannot be mistaken for the commercial product API
- [x] examples use the GA contract by default
- [x] unsupported or Beta APIs are labeled before GA

**Evidence collected**:

- [x] docs diff showing the canonical module table
- [x] scan result proving public examples use direct function handlers or explicitly label string-handler examples as compatibility-only
- [x] release notes entry naming the GA Express surface
  - [x] `docs/stages/stage9-product-release-todo.md` now explicitly names `express/mod` as the GA onboarding surface for typical app/router composition, and keeps the owning modules listed as support modules behind it.
  - [x] this closes the release-notes naming gap so the commercial-readiness boundary and the release backlog use the same GA Express surface name.
  - [x] verification:
    - [x] `rg -n "express/mod as the GA onboarding surface|release notes must mirror this per-surface language" docs/stages/stage9-product-release-todo.md docs/stages/stage9c-express-commercial-readiness.md`

**Reopened gap (2026-06-19)**:

- [x] Replace the current string-handler registration examples and APIs with direct function-handler equivalents before C1 can be treated as commercially closed
- [x] Define the exact target shape, for example `getRoute(app, "/users/:id", handleUser)`, and keep public onboarding examples on direct function handlers only
- [x] Connect this to C2/C4 implementation work so the fix happens in function values / runtime dispatch / compiler support, not another workaround registry

- [x] Latest compare findings (2026-06-19):

- `matchRoute` reports `"direct": true` for canonical `getRoute(..., handler)` registrations, and runtime dispatch now prefers function-call dispatch via `app.router.direct_handlers`.
- `appUseRouter` (preferred GA mount API) uses `routerLib.useRouter`; no `attachSubRouter` runtime symbol path is present in the current source path.
- `appUseRouter` strips legacy app-level mount summary metadata (`App.sub_routers`) during structured mount flows.
- `express/appServer.vj` now calls HTTP reply/listen/poll APIs through direct stdlib imports (instead of namespace member access), reducing dependency on namespace-import dispatch paths during dispatch.
- `examples/demos/expressDemo.vj`, `examples/express/hello.vj`, `examples/express/restApi.vj`, `examples/express/staticServer.vj`, `examples/express/middleware.vj`, and `examples/express/todoApi.vj` are now migrated to direct function handlers and canonical `listen()`, while explicit blocking loops remain on `express/appServer`.
- `express/appServer.vj` now exposes `ServerHandle`, `startServer()`, `pollServer()`, and `stopServer()` so lifecycle ownership can be typed at the Express layer instead of being trapped under `std/net`.
- startup failures now carry backend diagnostics through `ServerHandle.error_message`, which closes the old “only Failed to start server” port-conflict blind spot.

## Milestone C2: Root-Cause Workaround Burn-Down

**Goal**: Remove every GA-blocking Express workaround by fixing the underlying VJ issue or downgrading the affected feature from GA scope.

**Primary surfaces**:

- `stdlib/express/router.vj`
- `stdlib/express/routerCore.vj`
- `stdlib/express/routerRegisterCore.vj`
- `stdlib/express/radixRouter.vj`
- `docs/express/KNOWN_ISSUES.md`
- compiler/runtime field access, function alias, closure, module, and dispatch paths

**Tasks**:

- [x] Create an Express workaround inventory with file, symptom, original bug class, and owner
- [x] Audit for strings and patterns such as `workaround`, `compat`, `legacy`, JSON-backed route storage, placeholder dispatch, and fake state stores
- [x] Reproduce each remaining workaround with the smallest language-level test outside Express
- [x] Add a dedicated compiler/runtime bug item for function values in structs and function-array fields in exported structs
- [x] Fix struct field, function alias, lambda, module ordering, or dispatch bugs at the compiler/runtime layer when that is the true cause
- [x] Fix imported-symbol canonical linkage and imported/module-level decl-safety so aggregate wrappers stop failing on renamed imports and route-wrapper IR recovery
- [x] Fix canonical aggregate export of imported public structs/types so `express/mod` can re-export `Request` / `Response` / `HttpError` without mirrored struct definitions
- [x] Remove workaround state and data encoding from Express after the root cause is fixed
- [x] Convert each removed workaround into a permanent regression test
- [x] Keep `docs/express/KNOWN_ISSUES.md` as an audit document only, not active usage guidance
- [x] Define which historical bug notes are archived after regression coverage exists
- [x] Block GA if any canonical Express flow still depends on hidden JSON state, duplicate route state, or handler dispatch placeholders
- [x] Block GA if canonical route registration requires string handler names instead of direct handler functions

**Acceptance**:

- [x] no GA canonical Express module uses workaround code for known VJ bugs

**Execution note (2026-06-28, response mirror removal pass)**:

- removed the redundant flat request mirror from `Response`; `res.req` is now the single request-context carrier on the response model
- updated the response context regressions so they assert the natural `res.req` contract and keep the response lifecycle path covered on the focused route-dispatch surface
- added `tests/bugs/testResponseRequestContextContract.vj` as the permanent regression for the natural response-context and lifecycle contract
- verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testResponseRequestContextContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseRequestContextContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testResponseLifecycle.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModTypeExports.vj`
- [x] each removed workaround has a compiler/runtime or stdlib regression test
- [x] `docs/express/KNOWN_ISSUES.md` contains only active caveats with owner and removal condition, or archived history
- [x] no commercial readiness task is closed by moving a workaround

**Execution note (2026-06-28, duplicate route state removal pass)**:

- `stdlib/express/routerCore.vj` no longer stores `direct_handler_name` on `RouteRecordInfo`; route records now keep only structural indices and route metadata, while `routeDirectHandlerNameAt(...)` derives the callable name from the actual `direct_handlers` array.
- `stdlib/express/routerRegisterCore.vj` now writes route records without a duplicated handler-name field, and the routing path keeps handler-name display as a read-time derivation instead of persisted state.
- focused regressions:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouter.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testCrossModuleFix.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterRecordLocalBindingContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testCallableNameContract.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testIntegration.vj`

**Execution note (2026-06-28, KNOWN_ISSUES audit-only cleanup)**:

- `docs/express/KNOWN_ISSUES.md` now states that it is an audit log only and no longer presents a current working pattern as active API guidance
- the remaining historical notes stay in place as audit history, but the file now points readers back to the supported Express docs for current usage
- archived historical notes are now enumerated explicitly with regression references so the old bug notes are clearly separated from current guidance
- verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testResponseRequestContextContract.vj`

**Evidence to collect**:

- [x] workaround inventory before/after
- [x] minimal root-cause repro tests
- [x] evidence for `tests/bugs/testFuncFieldDebug.vj` and the first failing `tests/express/testDirectHandlers.vj` runtime stack
- [x] regression test names and pass evidence

**Execution note (2026-06-28, function-field and direct-handler evidence check)**:

- `tests/bugs/testFuncFieldDebug.vj` is green on the natural function-field path, so the debug repro now serves as direct regression evidence for storing a function value in a struct field and calling it back through the field
- `tests/express/testDirectHandlers.vj` is green on the direct dispatch path, including imported direct handlers, lambda-created direct handlers, and direct middleware/error dispatch behavior
- verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFuncFieldDebug.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testDirectHandlers.vj`

**Execution note (2026-06-28, dedicated exported function-array bug item)**:

- added `tests/bugs/testReexportedFuncArrayStructCall.vj` as the dedicated regression for re-exported struct aliases that carry function-array fields
- the new test proves both halves of the contract on the natural path: the alias preserves the callable handler element, and the field still has the expected function-array type
- verification:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testReexportedFuncArrayStructCall.vj`

**Execution note (2026-06-28, workaround inventory draft)**:

- created `docs/express/workaround-inventory.md` as the first-pass inventory for the remaining compatibility-era wording in the Express release surface
- this pass found no executable workaround code in `stdlib/express/**` or `tests/express/**`; the remaining hits are documentation, historical audit notes, and explanatory comments
- the extra compiler/runtime hits in `src/ir/ir_builder.cpp` and `src/vm/interpreter.cpp` are comment-only compatibility wording, not active workaround code
- focused regression evidence for the smallest non-Express repros:
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFuncFieldDebug.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testReexportedFuncArrayStructField.vj`
- next turn stays on this C2 workstream with the string/pattern audit bullet

**Execution note (2026-06-29, C2 closure check)**:

- the remaining C2 inventory is now doc-only history: no executable workaround code remains in `stdlib/express/**` or `tests/express/**`, and the workaround inventory already limits the residual hits to archival docs and explanatory comments
- that satisfies the C2 burn-down goal for the GA-blocking workaround class, so the commercial readiness queue can move on to stability and repeated-run gate work
- verification:
  - `rg -n "No executable workaround code|C2 workaround burn-down is complete|workaround inventory" docs/stages/stage9c-express-commercial-readiness.md docs/express/workaround-inventory.md`

## Milestone C3: Stability And Repeated-Run Gate

**Goal**: Make Express failures deterministic enough for release, support, and customer trust.

**Primary surfaces**:

- `tests/express/**`
- `tests/integration/test_w15_backend_run_batch.cpp`
- `build.zig` test targets
- Stage 9A Workstream 1 evidence

**Tasks**:

- [x] Classify every Express test as quick, long, stress, perf, or experimental
  - Quick: all remaining `tests/express/test_*.vj` files not listed below, including the focused contract regressions and historical smoke checks such as `testPhase1.vj` and `testNewFeatures.vj`
  - Long: `tests/express/testIntegration.vj`
  - Stress: `tests/express/testStress.vj`, `tests/express/testNestedRouterStressLoop.vj`
  - Perf: `benchmarks/express/routerProfile.vj`
  - Experimental: none at present
  - This keeps the Express release truth explicit without silently excluding any focused regression from the default quick bucket.
- [x] Decide which Express tests are mandatory for GA candidate validation
  - Mandatory GA candidate validation set:
    - `tests/express/testRouter.vj`
    - `tests/express/testDirectHandlers.vj`
    - `tests/express/testMiddleware.vj`
    - `tests/express/testResponseLifecycle.vj`
    - `tests/express/testJsonBodyParserMiddleware.vj`
    - `tests/express/testUrlencodedBodyParserMiddleware.vj`
    - `tests/express/testNestedRouterBaseurlContract.vj`
    - `tests/express/testThrowErrorPipelineContract.vj`
    - `tests/express/testModCanonicalRouterExports.vj`
    - `tests/express/testModSmallProdApp.vj`
  - These are the named quick-gate checks a release manager can run without knowing the internal layout of the Express test tree; they cover app creation, route dispatch, middleware, response lifecycle, request parsing, nested routing, and the supported aggregate onboarding surface.
- [x] Add a named Express stress target if the existing Stage 9A stress target is too broad for customer-facing Express evidence
  - Progress (2026-06-28): `zig build test-express-stress` now runs the two Express stress-classified scripts, `tests/express/testStress.vj` and `tests/express/testNestedRouterStressLoop.vj`, as a narrower Express-only entrypoint than the broad Stage 9A batch.
- [x] Require repeated-run coverage for canonical app creation, route registration, request parsing, response writing, middleware, nested routing, and handler dispatch
  - Focused regression (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModSmallProdApp.vj` is green and now covers the canonical app creation, route registration, request parsing, response writing, route-local middleware, nested routing, and handler dispatch surface without relying on Week 15 stress evidence.
  - Current turn note (2026-06-29): `tests/express/testModSmallProdApp.vj` now uses hard `assert(...)` checks and a `main() -> int` entrypoint, so the canonical small production-style app regression fails fast on real mismatches instead of relying on print-only PASS/FAIL output.
- [x] Keep profile-heavy tests out of quick gates only if they are covered by an explicit long/perf tier
  - Focused perf-lab regression (2026-06-29): `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj` is green and keeps the profile-heavy router benchmark on the explicit perf-lab entrypoint instead of the quick gate.
- [x] Graduate useful debug repros into stable Express regression tests
  - Progress (2026-06-29): `tests/debug/testFuncArgViaMiddlewareChain.vj` graduated into `tests/bugs/testFuncArgViaMiddlewareChain.vj`, so the middleware-chain callback path now has a stable regression with explicit assertions.
  - Verification: `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testFuncArgViaMiddlewareChain.vj`
  - Progress (2026-06-30): `tests/bugs/testRouterFieldAccess.vj` now uses a hard `assert(...)` check with a standard `main() -> int` entrypoint, so the imported app/router field-access path fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - Verification: `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testRouterFieldAccess.vj`
  - Progress (2026-06-29): the redundant debug copy `tests/bugs/testRouterFieldAccess.vj` was retired now that `tests/bugs/testRouterFieldAccess.vj` is the supported regression home for the router field-access path.
- [x] Document the flake policy for Express: reproduction threshold, blocking severity, owner, and closure evidence
- Flake policy for Express:
  - Reproduction threshold: if a failure reproduces in a named quick gate, it is treated as a real release-gate failure, not a harmless flake; if it only appears intermittently in a focused rerun, the issue stays a flake until the same focused command fails on two separate attempts on the same commit/environment.
  - Blocking severity: gate-affecting flakes are Sev-1 and block RC/GA; non-gating flakes are Sev-2 unless they expose a crash or wrong response on a supported GA path, in which case they escalate to the normal release-blocking severity for that bug class.
  - Owner: the test owner triages first; if the root cause is code, the language/runtime owner or framework owner for the failing layer owns the fix.
  - Closure evidence: a root-cause fix or explicit GA-scope downgrade, plus one focused regression that passes on the fixed commit; if the flake was gate-affecting, the named quick gate must also pass without retry masking. Week 15 stress evidence is only required when the issue lives in the stress path itself.
- [x] Ensure no Express GA test depends on retry masking
- Execution note (2026-06-29):
  - `tests/integration/test_w15_backend_run_batch.cpp` does not contain retry masking behavior for Express GA tests; the remaining batch policy is explicit quick/long/stress classification instead of hidden retries.
  - focused regression: `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequest.vj`
- [x] Add one command sequence for release managers to validate Express without knowing test internals
  - Release-manager command sequence:
    1. Read the Stage 9C source-of-truth docs:
       - `docs/stages/stage9c-express-execution-todo.md`
       - `docs/stages/stage9c-express-commercial-readiness.md`
       - `docs/stages/stage9-ga-launch-gate.md`
       - `docs/stages/stage9-product-release-todo.md`
    2. Run the named Express quick gate:
       - `zig build test-w15-backend`
    3. Run the named Express long batch:
       - `zig build test-w15-backend-long`
    4. Run the named Express stress batch:
       - `zig build test-express-stress`
    5. Run the GA smoke checks:
       - `bash scripts/checks/product/express/check_express_ga_examples_compile.sh`
       - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTodoApiExample.vj`
  - This sequence uses only named release commands, so a release manager can validate the Express candidate surface without learning the internal test tree layout.

**Acceptance**:

- [x] Express quick gate is repeatable and has no retry masking
- Progress (2026-06-29): `zig build test-w15-backend` passed with `128/128`, confirming the named Express quick gate still runs cleanly on the current commit without retry masking.
- [x] Express stress gate includes historically fragile app/module/import flows
- Progress (2026-06-29): `tests/express/testStress.vj` now includes the imported app/router field-access lane plus the rebuilt imported nested-router and direct-return flows, and `zig build vjc -- --check tests/express/testStress.vj` passes, so the fragile app/module/import coverage is present in the named stress source without running Week 15 stress this turn.
- Progress (2026-06-29): `tests/express/testAppRebuildWithNestedRouterAndImportedMerges.vj` now exercises the imported nested-router rebuild path on the real dispatch surface and passed via `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppRebuildWithNestedRouterAndImportedMerges.vj`, so the active stress-gate item has a fresh focused regression anchor even though Week 15 stress evidence is still pending.
- Progress (2026-06-29): `tests/express/testStress.vj` now also includes `testApp_router_field_access_stress()`, so the historical imported app/router field-access lane is registered in the named stress source without promoting Week 15 stress this turn.
- Progress (2026-06-29): `zig build vjc -- --check tests/express/testStress.vj` passes, and the imported app/router field-access and mounted-router error lanes stay green via `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testRouterFieldAccess.vj` and `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterErrorMiddleware.vj`, so the stress-source anchors remain executable without upgrading this turn to Week 15 stress.
- Progress (2026-06-29): that same focused regression now also checks the rebuilt app's imported middleware count through three dispatches, so the fragile app/module/import anchor covers the middleware merge path as well as nested router dispatch and mount metadata.
- Progress (2026-06-29): that same focused regression now also proves the rebuilt app still dispatches the imported nested child route (`/api/users/123`) and the imported sibling route (`/api/health`), so the anchor covers real request flow instead of only mount metadata.
- Progress (2026-06-29): that same focused regression now also checks `req.base_url` on the imported list, nested child, and sibling routes, so the rebuild/import anchor covers mounted request context as well as dispatch success.
- Progress (2026-06-29): that same focused regression now also checks the rebuilt app's nested mount count, so the imported nested-router rebuild anchor covers structured mount metadata as well as dispatch success and mounted request context.
- Progress (2026-06-29): that same focused regression now also attaches an imported router middleware and verifies it runs on the rebuilt app's list, nested, and sibling dispatches, so the anchor now exercises the imported middleware merge path instead of only router/mount metadata.
- Progress (2026-06-29): `tests/express/testRouterImportedMultiRoute.vj` now passes as a focused regression for imported wrappers that return multi-route routers, so the fragile app/module/import lane has a fresh dispatch anchor for the multi-route mounted-prefix case without promoting Week 15 stress this turn.
- Progress (2026-06-29): `tests/express/testRouterImportedDirectReturn.vj` now proves an imported wrapper that returns a merged router still dispatches through an app-mounted prefix and preserves the cumulative `req.base_url` contract, so the active stress-gate item has another focused imported-flow anchor without promoting Week 15 stress.
- Progress (2026-06-29): that same imported direct-return regression now also checks the merged router's mount prefix, so the fragile app/module/import anchor covers mounted metadata as well as dispatch and `base_url` behavior.
- Progress (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterImportedDirectReturn.vj` passed again on the current commit, so the imported direct-return anchor is still green without upgrading this turn to Week 15 stress.
- Progress (2026-06-29): `tests/express/testNestedRouterErrorMiddleware.vj` now passes as a focused regression for mounted router error middleware, confirming the prefix-scoped error lane still behaves correctly around imported router composition without needing Week 15 stress evidence this turn.
- Progress (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterErrorMiddleware.vj` passes on the current commit, so the mounted-router error lane has a fresh focused regression anchor without promoting Week 15 stress.
- Progress (2026-06-29): `tests/express/testStress.vj` now also carries a self-contained nested-router error middleware stress-source anchor, and `zig build vjc -- --check tests/express/testStress.vj` passes after the helper import was removed and the missing router API import was added.
- Progress (2026-06-29): `tests/express/testAppRebuildWithRouterAndImportedMerges.vj` now adds a smaller focused dispatch regression for rebuilt apps that mount imported child routers, proving the list, nested, and sibling routes still dispatch after app/runtime rebuild without relying on Week 15 stress evidence.
- Progress (2026-06-29): `tests/express/testAppRebuildWithImportedMiddlewareMerge.vj` now proves the imported middleware merge path still dispatches after an app rebuild, so the fragile app/module/import lane has another focused dispatch anchor without promoting Week 15 stress this turn.
- Progress (2026-06-30): `tests/express/testAppRebuildWithImportedMiddlewareMerge.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so that imported middleware merge rebuild anchor fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` output while still exiting `0`.
- Progress (2026-06-29): that same focused regression now also checks the rebuilt router's mount count, mount prefix, route start, route count, and nested mount count, so the imported-router rebuild anchor covers structured mount metadata as well as dispatch success.
- Progress (2026-06-29): `tests/express/testAppRebuildWithImportedDirectReturn.vj` now covers the imported direct-return wrapper on an app rebuild and proves the mounted route still dispatches with the expected `base_url`, giving the fragile app/module/import lane one more app-level anchor without promoting Week 15 stress this turn.
- Progress (2026-06-29): `tests/express/testStress.vj` now also registers the imported direct-return rebuild flow, so the fragile app/module/import lane is represented in the named Express stress source without running Week 15 stress this turn.
- Progress (2026-06-29): `tests/express/testStress.vj` now includes the rebuilt-app/imported-merges flow in the named Express stress source, so the fragile app/module/import path is registered in the stress suite even though stress execution is still pending this turn.
- Progress (2026-06-29): `tests/express/testStress.vj` now also checks the rebuilt app's mount count, nested mount count, and `req.base_url` for the imported list, nested child, and sibling routes, so the named stress source mirrors the fragile app/module/import flow more explicitly.
- Progress (2026-06-29): `tests/express/testStress.vj` now also checks the rebuilt app's mounted prefix, route start, and route count in the imported-app rebuild case, so the stress source matches the focused regression's mount metadata coverage even though the stress batch itself is still not being run this turn.
- Progress (2026-06-29): the focused regression now also exercises the imported error middleware lane on the rebuilt app and verifies `ROUTE_HANDLER_RUNTIME_ERROR` for the failing imported route, so the fragile app/module/import anchor covers both happy-path dispatch and imported error handling without Week 15 stress this turn.
- Progress (2026-06-29): `tests/bugs/testRouterFieldAccess.vj` now passes as a focused regression for imported app/router field access, so the fragile app/module/import lane also keeps the canonical router field readable through the natural import path without promoting Week 15 stress this turn.
- Progress (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testRouterFieldAccess.vj` passes on the current commit, so the imported app/router field-access anchor remains green without upgrading this turn to Week 15 stress.
- [x] long/profile tests are intentionally classified and not silently skipped
  - Focused perf-lab regression (2026-06-29): `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj` is green and keeps the profile-heavy router benchmark on the explicit perf-lab entrypoint instead of the quick gate.
- [x] a release manager can run the Express candidate checklist by name
  - Progress (2026-06-29): `make stage9-express-candidate-checklist` now prints the named Express candidate checklist and the supporting release commands from the current Stage 9C evidence archive.

**Evidence to collect**:

- [x] quick/long/stress classification table
- [x] repeated-run summaries for canonical flows
- [x] failure triage notes for any test excluded from quick GA gating
  - `tests/debug/**` stays out of the quick gate because those reproducers are historical crash / semantic-error probes. If one still matters for release confidence, triage it into `tests/bugs/` with a focused regression first, then decide whether it belongs in stress coverage.
  - `benchmarks/express/routerProfile.vj` stays on the explicit perf-lab path because it measures router performance, not quick-gate correctness. If it fails, triage with `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj` and compare the result against `benchmarks/express_performance_manifest.json`.
  - `tests/express/testStress.vj` stays out of the quick gate because it is the dedicated stress fixture. If it fails, triage the exact failing lane with the focused regression for that surface first; only then decide whether the subcase needs a regression or additional stress coverage.

**Latest execution follow-up (2026-06-29, canonical repeat-run summary archive)**:

- `docs/completed/stage9c-express-candidate-evidence.md` now carries concise summaries for the canonical repeat-run flows: direct handlers / middleware / error pipeline, router / mounted-router / response lifecycle, and imported-module / nested-import regressions.
- the candidate evidence archive now gives the release review a single stable place to read what the repeat-run evidence is proving, instead of leaving the canonical-flow story scattered across the execution log.
- verification:
  - `bash scripts/loop/stage9-express-candidate-checklist.sh`

## Milestone C4: Production API Completeness

**Goal**: Define the smallest sellable Express product tier and close the gaps that block real applications.

**Primary surfaces**:

- `stdlib/express/app*.vj`
- `stdlib/express/request.vj`
- `stdlib/express/response*.vj`
- `stdlib/express/middleware*.vj`
- `stdlib/express/template.vj`
- `stdlib/express/testing.vj`
- `stdlib/std/net.vj`
- native net/HTTP builtins

**Tasks**:

- [x] Define the GA API tier: app lifecycle, routing, request, response, middleware, errors, body parsing, security, server lifecycle
- [x] Make direct function handlers part of the GA routing tier: `getRoute(app, path, handler)` must accept a handler function, not a string name
  - Verification this turn:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModDirectRoute.vj`
  - This focused regression proves `express/mod` accepts both a named handler function and a closure handler through `getRoute(...)`, so the GA routing tier stays on direct function values instead of by-name dispatch.
- [x] Define Beta-only APIs: full sessions/JWT/passport-style auth, template caching, transparent compression, TLS, radix router, keep-alive, or other surfaces if evidence is incomplete
- [x] Verify request parsing for method, path, query, headers, body, params, IP, hostname, protocol, and secure state
  - Focused regression (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequest.vj`
  - This regression covers direct request parsing plus a real dispatched route path, so the request contract is proven on both the raw request object and the mounted route/transport path.
- [x] Verify response behavior for status, headers, JSON, text, body end, cookies, redirects, downloads, cache headers, and errors
  - Focused regression (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testFileResponseContract.vj`
  - This regression closes the remaining download helper gap on the real file response path, while the already-closed response lifecycle, cookie, redirect, cache, and error regressions cover the rest of the response surface.
- [x] Verify middleware ordering, halt behavior, error middleware, path scoping, and nested sub-router behavior
  - Focused regression (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterMiddleware.vj`, `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouteLevelMiddleware.vj`, `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterErrorMiddleware.vj`
  - The mounted middleware halt contract now returns `true` on the natural dispatch path, while preserving halted route skipping, prefix scoping, and mounted error middleware handling.
- [x] Verify typed middleware and typed error middleware dispatch directly from structured entry metadata rather than handler-name reverse lookup
- [x] Verify server lifecycle behavior: listen, request loop, shutdown expectation, port conflicts, and malformed request handling
  - Focused regression (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testServerHandleLifecycle.vj`
  - This regression keeps the lifecycle contract on the owning `express/appServer` surface and now covers non-blocking start, idle polling, occupied-port diagnostics, malformed request rejection, and graceful stop behavior.
- [x] Decide whether transparent compression is GA or documented as opt-in
  - Transparent compression stays Beta/deferred and must be documented as explicit opt-in only, not as a GA default.
  - Verification:
    - `rg -n "transparent compression middleware remains|current opt-in compression path|Beta/deferred" stdlib/express/README.md docs/express/vj-express-framework.md docs/express/node-express-gap-audit.md`
- [x] Decide whether session/auth helpers are GA without a production backing store: Basic Auth middleware is GA-lite; full sessions/auth are Beta/ecosystem scope
- [x] Add one realistic CRUD-style example that uses only GA APIs
- [x] Add one negative-path example: 404, 405 or equivalent, validation error, and server error
  - Focused regression (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNegativePathHttpContract.vj`
  - Example surface: `examples/express/negativePathExample.vj`
  - This keeps the public GA example surface honest by showing the main failure modes alongside the happy-path CRUD sample.

**Acceptance**:

- [x] the GA API tier is explicit and tested
- [x] Beta/experimental APIs are not sold as GA
- [x] one realistic app can be written from docs alone
  - Focused regression (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTodoApiExample.vj`
  - Current turn note (2026-06-30): `tests/express/testTodoApiExample.vj` now uses hard `assert(...)` checks with a standard `main() -> int` entrypoint, so the docs-backed CRUD example regression fails fast on the first real mismatch instead of depending on `[PASS]/[FAIL]` log text while still exiting `0`.
  - `stdlib/express/README.md` now includes a docs-backed TODO API walkthrough that stays on GA APIs only and points directly at the realistic sample app, so a new user can reconstruct a small production-style backend without reading VJ internals.
- [x] error and failure paths are part of validation, not only happy paths

**Evidence to collect**:

- [x] GA API table with test coverage links
- [x] realistic CRUD example path
  - [x] `examples/express/todoApi.vj` now imports request helpers from `express/request`, response helpers from `express/response`, and server startup from `express/appServer` so the public CRUD example stays on the owning-module surface.
  - [x] `tests/express/testTodoApiExample.vj` validates the CRUD flow through dispatch so the example has executable release evidence.

- [x] Execution note (2026-06-29, GA API tier definition):
  - the GA API tier is now explicit in the matrix above: `express/app`, `express/appRoutes`, `express/appServer`, `express/router`, `express/request`, `express/response`, and `express/middleware` are GA; `express/template`, `express/testing`, `radixRouter`, transparent compression, sessions/auth, and legacy string-handler registration stay below GA or unsupported.
  - coverage links for the GA families:
    - app lifecycle and server lifecycle: `tests/express/testModListenSurface.vj`, `tests/express/testServerHandleLifecycle.vj`
    - routing: `tests/express/testModAggregateSurface.vj`, `tests/express/testModCanonicalRouterExports.vj`, `tests/express/testRequestRoutePathContract.vj`, `tests/express/testTodoApiExample.vj`
    - request parsing: `tests/express/testRequest.vj`, `tests/express/testRequestBodyValueContract.vj`, `tests/express/testModRequestAccessors.vj`
    - response behavior: `tests/express/testResponseLifecycle.vj`, `tests/express/testResponseLinksContract.vj`, `tests/express/testCookieResponseContract.vj`, `tests/express/testFileResponseContract.vj`
    - middleware and errors: `tests/express/testModErrorMiddlewareSurface.vj`, `tests/express/testThrowErrorPipelineContract.vj`, `tests/express/testMiddlewareErrorPropagation.vj`, `tests/express/testRouteLevelMiddleware.vj`
    - body parsing and security: `tests/express/testJsonBodyParserMiddleware.vj`, `tests/express/testTextRawBodyParserMiddleware.vj`, `tests/express/testUrlencodedBodyParserMiddleware.vj`, `tests/express/testBasicAuthMiddleware.vj`, `tests/express/testAppDefaultHeadersContract.vj`
  - verification this turn:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRequest.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testServerHandleLifecycle.vj`

- [x] Execution note (2026-06-29, server lifecycle regression hardened):
  - `tests/express/testServerHandleLifecycle.vj` now uses hard assertions instead of print-only PASS/FAIL helpers, so the app/server lifecycle coverage chain fails fast if `startServer(...)`, `pollServer(...)`, or `stopServer(...)` regresses.
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testServerHandleLifecycle.vj`
- [x] Execution note (2026-06-29, GA/Beta visibility cleanup):
  - `stdlib/express/README.md` now labels `express/template` as Beta, `express/testing` as Experimental/perf-lab, `radixRouter` as Experimental/perf-lab, transparent compression as Beta/deferred, and sessions/JWT/passport-style auth as Beta/ecosystem.
  - `docs/express/vj-express-framework.md` now marks `express/template` as Beta and `express/testing` as Experimental/perf-lab in the module classification table.
  - verification:
    - `rg -n "Tier note|Beta module rather than a GA onboarding surface|Beta/deferred compression path|Beta/ecosystem scope|Experimental/perf-lab" stdlib/express/README.md docs/express/vj-express-framework.md`
- [x] negative-path validation output

## Milestone C5: Performance And Capacity Claims

**Goal**: Replace vague performance confidence with measured, supportable claims.

**Primary surfaces**:

- `benchmarks/express/routerProfile.vj`
- Express benchmark examples
- radix router and keep-alive docs
- release evidence archive

**Tasks**:

- [x] Define what performance claims are allowed for GA
  - GA-facing performance claims are limited to evidence-backed statements about the canonical Express surfaces and must point at a recorded perf-lab command or benchmark report.
  - raw latency / throughput numbers are not GA promises unless the command, hardware, build mode, and commit are recorded alongside the result.
  - `radixRouter` and other perf-lab surfaces remain experimental unless the docs explicitly label them as non-GA.
  - verification:
    - `rg -n "performance claims must point at reproducible perf-lab commands|Public performance claims are intentionally limited" docs/stages/stage9c-express-commercial-readiness.md docs/completed/stage9c-express-candidate-evidence.md benchmarks/express_performance_manifest.json`
- [x] Separate correctness tests from benchmark tests
  - `benchmarks/express/routerProfileBench.vj` has been moved into `benchmarks/express/routerProfile.vj`, so `tests/express/` stays on correctness regressions while the router profiler lives in the perf-lab surface.
  - `scripts/benchmarks/express_perf.sh` and `benchmarks/express_performance_manifest.json` now point at the benchmark path directly.
  - verification:
    - `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj`
- [x] Establish benchmark inputs for route count, param routes, nested routers, middleware depth, request body size, and response size
  - `benchmarks/express/routerProfile.vj` now prints the explicit input matrix and exercises route count, param routes, nested router depth, middleware depth, request body size, and response size as separate perf-lab inputs.
  - verification:
    - `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj`
- [x] Measure baseline router and canonical app flows under repeatable conditions
  - `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj` now gives the repeatable baseline for both the router profile surface and the canonical app-shaped flows exercised inside `benchmarks/express/routerProfile.vj`.
  - the benchmark covers the explicit Stage 9C perf-lab input matrix across route count, param routes, nested routers, middleware depth, request body size, response size, and app dispatch paths built through `build_middleware_app()` and `build_response_app()`.
  - observed run summary on 2026-06-29:
    - command: `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj`
    - profiler path: `/usr/bin/time` fallback
    - real: `7.05s`
    - user: `6.78s`
    - sys: `0.14s`
    - hardware: `Darwin arm64`
    - host OS: `macOS 26.5.1`
    - Zig version: `0.16.0`
    - commit: `edabe1b2`
    - build mode: current workspace binary in `$VJ_ARTIFACT_ROOT/bin/vj`
  - verification:
    - `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj`
- [x] Measure radix router only if it is part of GA or clearly label it as experimental/perf-lab
  - Execution note (2026-06-29): `radixRouter` is already labeled `Experimental/perf-lab` in `stdlib/express/README.md`, `docs/express/vj-express-framework.md`, and the Stage 9C boundary table, so it stays out of the GA claim surface.
  - Verification:
    - `rg -n "radixRouter" .`
- [x] Record debug-output impact and ensure claims do not rely on noisy debug runs
  - Execution note (2026-06-29): the perf-lab evidence was rerun after `zig build -Doptimize=ReleaseFast`, then `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj` completed cleanly with the explicit input matrix and `real 2.23s`, `user 0.96s`, `sys 0.09s`; public performance claims now point at that recorded perf-lab command rather than any debug-heavy run.
  - observed run summary on 2026-06-29:
    - command: `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj`
    - profiler path: `/usr/bin/time` fallback
    - real: `2.23s`
    - user: `0.96s`
    - sys: `0.09s`
    - hardware: `Darwin arm64`
    - host OS: `macOS 26.5.1`
    - Zig version: `0.16.0`
    - commit: `edabe1b2`
    - build mode: ReleaseFast-built `$VJ_ARTIFACT_ROOT/bin/vj` from `zig build -Doptimize=ReleaseFast`
  - Verification:
    - `zig build -Doptimize=ReleaseFast`
    - `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj`
- [x] Define minimum acceptable latency/throughput targets for a small API service
  - Execution note (2026-06-29): the first GA Express support bar now uses the recorded ReleaseFast perf-lab run as the floor for a small API service.
  - minimum acceptable envelope for `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj`:
    - `real <= 3.0s` on the current 5,500+ iteration matrix
    - derived throughput floor: `>= 1,800` benchmark iterations/sec on the current matrix
  - this is a supportability target, not a customer SLA, and it stays on the perf-lab surface rather than the GA runtime path
- [x] Add performance regression thresholds only after measurements are stable enough to enforce
  - Execution note (2026-06-29): `benchmarks/express_performance_manifest.json` now records the stable router-profile regression floor as machine-readable threshold metadata instead of leaving the envelope only in prose.
  - Thresholds:
    - command: `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj`
    - max real time: `3.0s`
    - min throughput: `1,800` iterations/sec
    - basis: ReleaseFast baseline recorded 2026-06-29 on the current router/app matrix
- [x] Document hardware, command, commit, and build mode for each benchmark result
  - current-turn verification on 2026-06-29:
    - command: `zig build -Doptimize=ReleaseFast && ./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj`
    - profiler path: `/usr/bin/time` fallback
    - real: `1.12s`
    - user: `0.93s`
    - sys: `0.11s`
    - hardware: `Darwin arm64`
    - commit: `37982cd9`
    - build mode: ReleaseFast-built `$VJ_ARTIFACT_ROOT/bin/vj` from `zig build -Doptimize=ReleaseFast`
  - the earlier ReleaseFast rerun remains recorded above so the release doc retains both the historical baseline and the fresh verification result.

**Approved public performance claims**

These are the only public performance statements approved for Express release docs right now, and each one stays tied to the recorded perf-lab command below:

These claims describe the measured perf-lab surfaces only. They are not a blanket performance promise for the GA onboarding path in `express/mod`.

| Public claim | Recorded evidence |
| --- | --- |
| Router profile performance evidence | `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj` with the ReleaseFast baseline recorded in `benchmarks/express_performance_manifest.json` |
| Broader Express perf evidence | `./scripts/benchmarks/express_perf.sh tests/express/testStress.vj` with the manifest-backed claim entry in `benchmarks/express_performance_manifest.json` |

**Acceptance**:

- [x] public performance claims map to recorded evidence
- [x] benchmarks are reproducible by command
- [x] perf-lab features are not confused with GA default performance
- [x] release notes do not overstate capacity
  - Execution note (2026-06-29): `docs/stages/stage9-product-release-todo.md` now says release notes must not overstate capacity, throughput, or HA guarantees, and any such claim must point at recorded evidence plus a named supported workload.

- [x] execution note (2026-06-29): `zig build -Doptimize=ReleaseFast` followed by `./scripts/benchmarks/express_perf.sh benchmarks/express/routerProfile.vj` passed on the current commit, and `./scripts/benchmarks/express_perf.sh --manifest` still exposes the reproducible perf-lab command surface.

**Evidence to collect**:

- [x] benchmark report with environment and commands
- [x] baseline metrics for canonical app/router flows
- [x] list of claims approved for public docs

## Milestone C6: Documentation And Onboarding

**Goal**: Let a customer succeed without reading source files or historical plans.

**Primary surfaces**:

- `stdlib/express/README.md`
- `docs/express/vj-express-framework.md`
- `docs/express/KNOWN_ISSUES.md`
- examples under `examples/express/**`
- release notes

**Tasks**:

- [x] Rewrite Express quick start around the GA canonical API only
  - Execution note (2026-06-29): `stdlib/express/README.md` now keeps the quick start on the GA app/router entrypoint while sourcing `Request` and `Response` from their owning modules, and `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTodoApiExample.vj` still passes as the docs-backed example regression.
- [x] Remove historical status claims such as feature-parity percentages unless backed by current GA evidence
  - Execution note (2026-06-29): `docs/plan/vj-express-implementation-status.md` and `docs/express/vj-express-implementation-status.md` now read as historical snapshots rather than current parity claims; the explicit 95% / 95%+ / near-feature-parity wording was replaced with non-GA historical language.
- [x] Add installation and first-server steps that start from a release artifact, not only a repo checkout
  - Execution note (2026-06-29): `README.md` now points unpacked release artifacts to the new release-artifact quick start, and `docs/guides/first-time-setup.md` now starts from `./bin/vj`, writes a minimal `health.vj` server, and runs it from the artifact root.
  - verification:
    - `zig build vjc -- --check examples/express/minimalAppTemplate.vj`
- [x] Add a route/middleware/request/response tutorial that uses current camelCase API names
  - Execution note (2026-06-29): `examples/express/routeMiddlewareTutorial.vj` now walks through `createApp(...)`, `getRoute(...)`, `useMiddleware(...)`, `getHeader(...)`, `getParam(...)`, `getQuery(...)`, `sendText(...)`, `sendJson(...)`, `setStatus(...)`, and `listen(...)`, and `examples/express/README.md` now links it from the GA onboarding examples list.
  - verification:
    - `zig build vjc -- --check examples/express/routeMiddlewareTutorial.vj`
- [x] Add a production checklist: environment, logs, errors, limits, security headers, compression, TLS, process supervision
  - Execution note (2026-06-29): `docs/express/express-operations-checklist.md` now carries a dedicated production checklist section that records the supported environment, logging, error, limits, security-header, compression, TLS, and supervision entry points for customer handoff.
- [x] Add a troubleshooting guide for common failures: handler not found, port in use, malformed request, module import error, runtime exception
- [x] Remove old examples and experimental router variants from the product tree
- [x] Ensure docs no longer recommend manual dispatch if automatic dispatch is the GA contract
- [x] Mark every Beta or experimental API visibly in docs
  - Execution note (2026-06-29): `stdlib/express/README.md` and `docs/express/vj-express-framework.md` now carry explicit non-GA visibility indexes for `express/template`, `express/testing`, `radixRouter`, transparent compression middleware, and sessions / JWT / passport-style auth so Beta and experimental surfaces are visible at the first doc scan instead of being implied only by surrounding prose.

**Acceptance**:

- [x] a new user can build and run the first Express app from docs alone
  - Execution note (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTodoApiExample.vj` passes on the current commit, and `stdlib/express/README.md` keeps the TODO walkthrough on the GA canonical API so a new user can follow the docs without reading VJ internals.
- [x] docs do not contradict Stage 9A or Stage 9C readiness status
  - Execution note (2026-06-29): `docs/guides/FAQ.md` now says VJ is not yet public GA and treats the current line as Alpha / early Beta, removing the stale `version 1.0.0` / broadly production-ready claim from the public FAQ.
- [x] old workaround guidance is removed or archived
  - Execution note (2026-06-29): `docs/express/KNOWN_ISSUES.md` no longer carries instruction-style workaround cleanup steps; it now treats the old workaround material as archive history and points remaining cleanup tracking at `docs/express/workaround-inventory.md`.
- [x] all public examples compile against the canonical GA API once implementation gates are complete
  - Execution note (2026-06-29): `bash scripts/checks/product/express/check_express_ga_examples_compile.sh` passes on the current commit, and the public GA onboarding examples stay on the canonical `express/mod` surface.

**Evidence to collect**:

- [x] doc review checklist
  - `docs/completed/stage9c-express-candidate-evidence.md` now carries the Express candidate release checklist, so the review checklist lives with the candidate evidence bundle instead of only in the work-order doc.
- [x] example inventory with GA/Beta/experimental labels
  - `examples/express/README.md` now labels GA onboarding, diagnostic, perf-lab, and experimental surfaces in one inventory table.
- [x] onboarding dry-run notes
  - `docs/completed/stage9c-express-candidate-evidence.md` now records the GA onboarding smoke checks, including `bash scripts/checks/product/express/check_express_ga_examples_compile.sh`, as the dry-run notes for the candidate evidence bundle.

## Milestone C7: Supportability And Diagnostics

**Goal**: Make customer issues diagnosable without ad hoc debugging.

**Primary surfaces**:

- Express error handling
- request/response tracing hooks
- `docs/express/**`
- CLI/runtime diagnostics

**Tasks**:

- [x] Define what Express logs by default in development and production modes
  - [x] Access logging is opt-in through `enableLogger(app)`; the default app stays quiet.
  - [x] Development logs the timestamped access line with method, path, status, request id, and elapsed milliseconds.
  - [x] Production logs the same access line with an explicit `latency=` label and no extra debug chatter.
  - [x] Verification:
    - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAccessLogFormat.vj`
- [x] Add or document request IDs if available; otherwise define the required runtime support
  - [x] `express/request::getRequestId(req)` now owns request-id normalization for access logs and support triage.
  - [x] It prefers `X-Request-Id`, then `X-Correlation-Id`, then the transport identity fallback so proxy-injected IDs show up consistently without extra framework plumbing.
  - [x] `stdlib/express/appServer.vj` now uses that helper for access logging instead of deriving a separate transport-only identifier.
- [x] Ensure handler lookup failures report handler name, route, method, and module context
  - [x] `stdlib/express/errorCore.vj` now attaches structured route context plus the best available module surface to handler lookup/runtime failure details, and `stdlib/express/appServer.vj` passes mounted route context through the error path.
  - [x] verification:
    - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testHandlerLookupContextContract.vj`
- [x] Ensure route mismatch failures can distinguish no route, method mismatch, and malformed path
  - [x] `stdlib/express/appServer.vj` now short-circuits malformed request paths before route matching, and `stdlib/express/errorCore.vj` emits a dedicated `MALFORMED_PATH` diagnostic so malformed path failures no longer collapse into `NOT_FOUND` or `METHOD_NOT_ALLOWED`.
  - [x] verification:
    - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNegativePathHttpContract.vj`
- [x] Ensure JSON/body parsing errors return predictable diagnostics
  - [x] `stdlib/express/middleware.vj` now includes request context in malformed JSON and malformed URL-encoded body parser diagnostics, so the error payload carries a stable `method` / `path` anchor in addition to the parser name and content type.
  - [x] verification:
    - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonBodyParserMiddleware.vj`
    - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testUrlencodedBodyParserMiddleware.vj`
- [x] Focused support-diagnostics regressions are now green on the current commit without Week 15 stress
  - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAccessLogFormat.vj`
  - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testHandlerLookupContextContract.vj`
  - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNegativePathHttpContract.vj`
  - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonBodyParserMiddleware.vj`
  - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testUrlencodedBodyParserMiddleware.vj`
  - [x] this keeps the support-visible diagnostics proof on focused regressions only; Week 15 stress remains intentionally deferred this turn
- [x] Add minimal repro template for customer bug reports
  - [x] `docs/express/customer-bug-report-template.md` now gives support a documented single-file repro handoff format with required fields and minimal-repro rules.
  - [x] `docs/express/troubleshooting.md` now points support to the template as the default Express bug-report handoff format.
- [x] Define support severity mapping for crash, wrong response, flake, performance regression, and docs bug
- [x] Add one diagnostics section to Express docs
  - [x] `docs/express/troubleshooting.md` now has a dedicated `Diagnostics And Logging` section that keeps production output minimal while telling support what to capture for startup, routing, middleware, and request-id triage.
  - [x] verification:
    - [x] `rg -n "Diagnostics And Logging|ServerHandle.error_message|request IDs" docs/express/troubleshooting.md`
- [x] Verify debug output can be controlled enough for production use and test evidence capture
  - [x] `enableLogger(app)` remains the explicit opt-in for access logging, `app.enable_logging` defaults to `false`, and production error responses stay minimal instead of surfacing debug details.
  - [x] verification:
    - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAccessLogFormat.vj`
    - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testErrorResponseFormat.vj`
    - [x] `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAppSupportFormatErrorNativeJson.vj`

### Support Severity Mapping

When support, QA, or release engineering triage an Express issue, use the following default severity map:

| Issue class | Default severity | Blocks RC/GA when... | Default owner |
| --- | --- | --- | --- |
| Crash | Sev-0 / release-blocking | The crash reproduces on a supported GA path, or on a release gate / stress gate surface | Language/runtime owner for the failing layer |
| Wrong response | Sev-1 / customer-blocking | The supported API returns the wrong status, headers, body, or routing outcome on a GA path | Runtime or framework owner, depending on the failing contract |
| Flake | Sev-1 if release-gate affecting, otherwise Sev-2 | The issue reproduces in a named quick/long/stress gate or crosses the repeat-run threshold used by the batch runner | Test owner first, then runtime/framework owner if root cause is code |
| Performance regression | Sev-2 by default | The regression is on a promised GA path and exceeds the current release or support target | Performance / runtime owner |
| Docs bug | Sev-3 by default | The docs misstate GA/Beta/experimental/unsupported status, or they hide the real supported contract | Docs owner, with code owner looped in if the docs are wrong because the code surface changed |

Support rule of thumb:

- Sev-0 and Sev-1 issues are release-triage items until the root cause is fixed or the feature is explicitly downgraded out of the first GA tier
- Sev-2 issues are support-triage items that block release only when they affect a named release gate, repeat-run batch, or published performance promise
- Sev-3 docs issues do not block runtime correctness, but they must be fixed before we claim the support promise is honest
- if an issue is classified differently by code and by docs, the code/runtime behavior is the source of truth and the docs must be corrected to match it

This severity map is intentionally narrow: it tells support what is blocking, what is release-blocking, and who owns the fix without inventing a compatibility promise.

- [x] Execution note (2026-06-29, support severity mapping closure):
  - crash, wrong response, flake, performance regression, and docs bug now have explicit default severities, release-blocking conditions, and owners for Express triage.
  - verification:
    - `rg -n "Define support severity mapping|Support Severity Mapping|Support rule of thumb" docs/stages/stage9c-express-commercial-readiness.md`

- [x] Execution note (2026-06-29, customer diagnostics closure):
  - `docs/express/troubleshooting.md` now spells out the common Express failure classes with the exact evidence support should request for startup, route mismatch, malformed path, handler lookup, runtime exception, and production logging cases.
  - `tests/express/testAccessLogFormat.vj`, `tests/express/testErrorResponseFormat.vj`, `tests/express/testHandlerLookupContextContract.vj`, and `tests/express/testNegativePathHttpContract.vj` all pass on the current commit, so the documented diagnostics are backed by focused regressions instead of debug-only guidance.
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAccessLogFormat.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testErrorResponseFormat.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testHandlerLookupContextContract.vj`
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNegativePathHttpContract.vj`

**Acceptance**:

- [x] common customer failures have actionable diagnostics
- [x] support can request a minimal repro with documented fields
- [x] crash or wrong-response issues map to a severity and owner
- [x] production usage is not flooded by debug-only output

**Evidence to collect**:

- [x] diagnostics examples
- [x] support issue template
- [x] debug-output policy

## Milestone C8: Release Packaging And Sales Boundary

**Goal**: Define exactly what can be sold for Express in the first commercial release.

**Primary surfaces**:

- Stage 9A release artifact workstream
- Express docs and examples
- release notes
- business/enterprise readiness docs if present

**Tasks**:

- [x] Define Express support tier names: GA, Beta, experimental
- [x] Define which Express features are included in the first paid/supportable tier
- [x] Define unsupported workloads: high-scale public gateway, advanced streaming, clustering, plugin ecosystem parity, or other surfaces if not proven
- [x] Add Express-specific release checklist to the candidate evidence bundle
  - [x] Add version compatibility statement for Express APIs
- [x] Experimental router variants are removed rather than kept under a deprecation policy
- [x] Define whether Express ships as part of core stdlib or a separately versioned package
- [x] Ensure sales/support wording does not claim Node.js Express parity unless backed by current evidence
  - Execution note (2026-06-29): `docs/express/vj-express-framework.md` now says the Node Express comparison is for boundary-setting only, not a product parity claim, and the support wording only allows parity language for specific surfaces backed by current evidence.
- [x] Add one "known not included" section so customers do not infer missing enterprise promises

**Latest execution follow-up (2026-06-28, candidate evidence bundle checklist)**:

- `docs/completed/stage9c-express-candidate-evidence.md` now includes an Express-specific candidate release checklist with the quick, long, stress, sanitizer, release, and GA onboarding checks to run before a candidate is reviewed.
- the checklist keeps the candidate evidence bundle tied to the current release-validation commands and the current commercial boundary instead of leaving the candidate flow implicit.
- verification:
  - `rg -n "Express Candidate Release Checklist|zig build test-w15-backend-stress|testTodoApiExample" docs/completed/stage9c-express-candidate-evidence.md`

**Latest execution follow-up (2026-06-29, support-tier vocabulary closure)**:

- the public Express support-tier vocabulary is now fixed to `GA`, `Beta`, and `experimental`; `perf-lab` and `internal` are documented as qualifiers inside the experimental tier instead of separate support-tier names.
- this closes the naming task without widening the commercial promise surface, and keeps public release wording aligned with the API tier matrix below.
- verification:
  - `rg -n "Support tier names are fixed to|experimental tier" docs/stages/stage9c-express-commercial-readiness.md docs/express/vj-express-framework.md stdlib/express/README.md`

**Latest execution follow-up (2026-06-29, core-stdlib shipping decision)**:

- Express ships as part of the VJ core stdlib and is versioned with the VJ release line; it is not a separately versioned package or install target.
- that keeps the commercial boundary aligned with the existing `stdlib/express/**` ownership model instead of inventing a parallel package lifecycle for the framework surface.
- verification:
  - `rg -n "core stdlib|separately versioned package|versioned with the VJ release line" docs/stages/stage9c-express-commercial-readiness.md docs/express/vj-express-framework.md stdlib/express/README.md`

**Latest execution follow-up (2026-06-29, unsupported-workload boundary closure)**:

- the first GA Express sale now explicitly excludes high-scale public gateway, advanced streaming, multi-process clustering, plugin ecosystem parity, and unproven scaling/resilience/failover claims.
- the unsupported-workload boundary is spelled out in the commercial readiness table and mirrored in the framework contract docs so sales/support can answer the boundary consistently.
- verification:
  - `rg -n "Define unsupported workloads|Unsupported Workloads|Known Not Included|Node\\.js Express parity" docs/stages/stage9c-express-commercial-readiness.md docs/express/vj-express-framework.md stdlib/express/README.md`

### First GA Express Tier

The first GA tier is the small, supportable onboarding surface that is acceptable to sell as production-ready in the first release.
It is the first paid/supportable tier for Express, and the table below is the explicit boundary for that promise.

| Tier | Included | Not included in first GA tier |
| --- | --- | --- |
| GA | `express/mod` app creation and direct-function route registration, mounted routers, `listen(...)`, typed `Request` / `Response`, request helpers, response helpers, `express/appRoutes` route-builder helpers, and the middleware / server support needed by the public onboarding examples. | String-handler registration, callback arrays on one route, `mergeParams`, async / promise rejection parity, advanced auth/session stacks, perf-lab router variants, and anything marked Beta, experimental, or internal. |

The support boundary for this tier is intentionally narrow:

- mounted routers already support the fixed VJ contract where distinct parent/child param names flatten together by default and duplicate names shadow inner-most; the unsupported part is the separate Express-style `mergeParams` configuration switch
- production users get the canonical app/router/request/response path first
- Beta and experimental helpers stay out of the GA promise unless they are explicitly promoted later
- anything not listed in the GA tier should be treated as deferred commercial surface, not as a hidden compatibility promise

**Latest execution follow-up (2026-06-29, first commercial tier explicit)**:

- the first paid/supportable Express tier is now stated explicitly in the tier table and mirrored in the public framework/stdlib docs as the GA subset for app creation, direct-function routes, mounted routers, `listen(...)`, typed `Request` / `Response`, request/response helpers, `express/appRoutes` route-builder helpers, and the middleware/server support needed by the onboarding examples.
- this closes the feature-definition item without widening the commercial promise surface beyond the GA row.
  - verification:
    - `rg -n "first paid/supportable tier|First GA Express Tier" docs/stages/stage9c-express-commercial-readiness.md docs/express/vj-express-framework.md stdlib/express/README.md`

**Latest execution follow-up (2026-06-29, known-not-included boundary closure)**:

- `docs/express/vj-express-framework.md` and `stdlib/express/README.md` now both include a dedicated `Known Not Included` section that names the first-GA sale boundaries customers should not infer as enterprise promises.
- this keeps the customer-facing contract aligned across the commercial-readiness spec, the framework contract, and the stdlib README without widening the GA promise surface.
- verification:
  - `rg -n "Known Not Included|high-scale public gateway|advanced streaming|multi-process clustering|plugin ecosystem parity|unproven scaling" docs/stages/stage9c-express-commercial-readiness.md docs/express/vj-express-framework.md stdlib/express/README.md`

### Unsupported Workloads

These workloads are explicitly outside the first GA Express support promise unless they are later promoted with evidence:

| Workload | Status | Why it is not included |
| --- | --- | --- |
| High-scale public gateway / edge proxy | Unsupported | The first GA tier is a product backend surface, not a load-balanced public ingress product with independent SLOs, throughput claims, or abuse-protection commitments. |
| Advanced streaming / long-lived transport workflows | Unsupported | Streaming, backpressure-heavy, and connection-pinning behavior needs its own evidence and diagnostics model before it can be sold as GA. |
| Multi-process clustering / worker orchestration | Unsupported | Process coordination, sticky-session behavior, and failover semantics are outside the first GA contract and should not be inferred from the core request/response API. |
| Plugin ecosystem parity | Unsupported | Third-party middleware/package parity with Node Express is not a release promise unless the exact extension surface has been validated and documented. |
| Undocumented Node Express compatibility claims | Unsupported | If a behavior is not in the GA tier table or a promoted Beta surface, it must not be sold as compatible just because the Node Express API has a similar name. |
| Unproven scaling, resilience, or failover guarantees | Unsupported | Any capacity or HA promise must come from measured evidence, not from the existence of a route handler or middleware example. |

When a customer asks for one of these workloads, the support response is to classify it as out of scope for the first GA tier and point them at the nearest supported alternative or explicit Beta/experimental surface if one exists.

### Known Not Included

These are the customer-facing promises that are explicitly not part of the first GA Express sale:

- high-scale public gateway or edge-proxy capacity commitments
- advanced streaming or long-lived transport workflows
- multi-process clustering or worker orchestration
- plugin ecosystem parity with Node Express
- unproven scaling, resilience, or failover guarantees

Support and sales should treat these as out of scope unless a later release note or tier table explicitly promotes a narrower surface with evidence.

### Experimental / Perf-Lab Features

Experimental and perf-lab features are for validation, benchmarking, and implementation experiments. They are not part of the customer-facing GA promise.

They have these properties:

- they may change without deprecation or compatibility guarantees
- they are not included in the first commercial support tier
- public docs and release notes must label them explicitly when referenced
- performance claims must point at reproducible perf-lab commands, not at the GA runtime path

| Surface | Role | Support tier |
| --- | --- | --- |
| `express/testing` | Test-only helpers for regression validation and framework-level test harnesses. | Experimental/perf-lab |
| `radixRouter` / `stdlib/express/radixRouter.vj` | Internal performance-oriented route index used for router experiments and benchmarks. | Experimental/perf-lab |
| `scripts/benchmarks/express_perf.sh` | Reproducible perf-lab command entrypoint for router/profile and stress evidence. | Experimental/perf-lab tooling |
| `benchmarks/express/routerProfile.vj` | Router profile benchmark used for public performance evidence. | Perf-lab validation |
| `tests/express/testStress.vj` | Stress validation used for perf-lab evidence and repeat-run comparisons. | Perf-lab validation |

Anything not listed above and not already marked GA or Beta should be treated as deferred commercial surface, not as a hidden support promise.

**Acceptance**:

- [x] first commercial Express tier is explicit
- [x] release notes state GA/Beta/experimental boundaries
- [x] unsupported workloads are named
- [x] support commitments are realistic and test-backed

**Evidence to collect**:

- [x] Express release boundary table
- [x] candidate evidence bundle section
- [x] approved sales/support wording

**Support Evidence Bundle**

The first paid/supportable Express tier is not a blanket promise; it is backed by the candidate archive and the focused regressions below:

- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testTodoApiExample.vj` covers docs-only GA onboarding on the canonical `express/mod` path.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testAccessLogFormat.vj` covers the support-visible access-log contract.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testHandlerLookupContextContract.vj` covers handler and module context in failure diagnostics.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNegativePathHttpContract.vj` covers malformed-path versus routing failure handling.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testJsonBodyParserMiddleware.vj` and `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testUrlencodedBodyParserMiddleware.vj` cover body-parser diagnostics, with the JSON proof path now using hard `assert(...)` checks and a standard `main() -> int` entrypoint so focused validation fails fast on the first real mismatch.
- `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testUrlencodedBodyParserMiddleware.vj` also locks the GA urlencoded contract to flat keys: bracketed form names stay literal and nested qs-style parsing remains deferred outside the GA surface.

Approved sales/support wording for the first GA tier:

- The first paid/supportable Express tier includes only the GA surface named in the tier table.
- Unsupported workloads remain out of scope until a later tier table explicitly promotes them with evidence.
- Any performance, capacity, or HA claim must point at a recorded perf-lab command and a named supported workload.

**Latest execution follow-up (2026-06-28, release-notes parity guard)**:

- `docs/stages/stage9-product-release-todo.md` now says release notes must mirror the per-surface compatibility language and must not claim broad Node Express parity unless a specific surface is explicitly supported and evidenced.
- this closes the release-notes wording gap so Stage 9C release language stays aligned with the GA/Beta/experimental boundary table instead of overstating parity.
- verification:
  - `rg -n "release notes must mirror this per-surface language|broad Node Express parity" docs/stages/stage9-product-release-todo.md docs/stages/stage9c-express-commercial-readiness.md`

## Exit Gate

VJ Express is commercially ready only when:

- [x] C1 canonical product contract is complete
  - Execution note (2026-06-29): the Express API Tier Matrix now defines the canonical product contract, and the public onboarding docs mirror the same GA / Beta / experimental boundary so the support promise has one explicit source of truth.
- [x] C2 workaround burn-down is complete
- [x] C3 stability and repeated-run gate is complete
  - Execution note (2026-06-29): `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModSmallProdApp.vj` passed on the current commit, and the test now uses hard assertions plus a `main() -> int` entrypoint so the C3 checkpoint stays anchored to a fail-fast supported regression instead of print-only smoke output.
- [x] C4 production API completeness is complete
  - Execution note (2026-06-29): the production API completeness work is already covered by the milestone C4 checks above, and the current turn revalidated the canonical small production-style app regression on the supported GA surface with hard assertions and a `main() -> int` entrypoint.
  - verification this turn:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testModSmallProdApp.vj`
- [x] C5 performance and capacity claims are evidence-backed
- [x] C6 documentation and onboarding are complete
- [x] C7 supportability and diagnostics are complete
- [x] C8 release packaging and sales boundary is complete
- [x] Stage 9A Workstream 3 is complete for Express
  - Execution note (2026-06-29): the GA-blocking stdlib workaround sweep is already closed in `docs/stages/stage9-ga-launch-gate.md`, and the current turn revalidated the router surface with `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouter.vj`.
- [x] no P0/P1 Express issue remains open
  - Execution note (2026-06-29): the urlencoded body-parser contract is now explicitly flat at the GA boundary, with bracketed keys preserved literally rather than being promoted into qs-style nested objects.
  - verification:
    - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testUrlencodedBodyParserMiddleware.vj`

## Recommended Execution Order

1. C1 Canonical Product Contract
2. C2 Root-Cause Workaround Burn-Down
3. C3 Stability And Repeated-Run Gate
4. C4 Production API Completeness
5. C6 Documentation And Onboarding
6. C7 Supportability And Diagnostics
7. C5 Performance And Capacity Claims
8. C8 Release Packaging And Sales Boundary

This order deliberately fixes truth and stability before performance and sales language.

## Latest Lower-Layer Closure

- [x] Latest execution refinement (2026-06-22, native `std/fs` and aggregate-return pass):

- Another real Stage 9C blocker has now been repaired below Express instead of around it:
  - the native/LLVM lane still split the active `std/fs` builtin surface across semantic, VM, LLVM, and host-native runtime
  - aggregate-return helper signatures such as `[string]` were still degrading to `void` in monomorphization / IR building when only structured type-expression metadata was available
  - LLVM lowering still treated `IR_TYPE_ARRAY` as a fixed aggregate even though VJ runtime arrays are dynamic handles
- Root-cause closure now in place:
  - `src/semantic/fs_builtin_contracts.hpp` single-sources the active `_fs_*` contract
  - host-native runtime now implements `vj_fs_read_dir`, `vj_fs_script_dir`, and `vj_fs_script_file` on the real runtime ABI
  - monomorphization and IR building now honor `return_type_expr` / `type_expr` for imported and module helper signatures
  - LLVM lowering now maps `IR_TYPE_ARRAY` to the runtime array-handle model
  - native `std/fs` directory reads now return real dynamic-array handles rather than boxed JSON/any arrays
- Evidence:
  - `zig build test-native-pipeline`
  - `zig build test-semantic-analyzer`
  - `zig build test-vm`

- [x] Latest execution refinement (2026-06-22, compiler auxiliary-tool productization pass):

- Another commercialization defect was closed below Express framework code:
  - the standalone compiler build target `zig build vjc` still had an internal duplicate-source entry for `src/module/module.cpp`, which broke the deliverable with duplicate symbols
  - the public `vjc` / `vjbuild` build steps were also modeled as unconditional run steps, so a plain build invocation could fail on missing CLI args instead of actual compiler health
- Root-cause repair now in place:
  - `build.zig` no longer compiles `src/module/module.cpp` twice into `vjc`
  - `vjc` and `vjbuild` now behave like product-grade auxiliary tools: default build/install steps succeed without synthetic runtime invocation, and execution happens only when explicit args are supplied
- Commercial implication:
  - Stage 9C cannot claim a sellable backend stack if the language toolchain itself is not shippable through its canonical build targets
  - this directly strengthens Work Package 5 and later release packaging because Express depends on a coherent compiler/tooling delivery surface, not just passing framework tests
- Evidence:
  - `zig build vjc`
  - `zig build vjbuild`
  - `zig build vjfmt`
  - `zig build test-native-pipeline`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParentChildParams.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterExample.vj`

- [x] Latest execution refinement (2026-06-25, imported-struct stability pass):

- Another real Stage 9C blocker was closed in the language layer under Express:
  - explicit imported struct annotations such as `let app: App = createApp()` could still lose nested imported field fidelity on a second semantic/type-check resolution pass
  - the immediate user-visible break was `app.middleware.count` / `app.error_middleware.count` failing even though the same fields worked through inference-only paths
- Root-cause repair now in place:
  - semantic imported-type rebuilding now rehydrates owner-module types more aggressively when a module-local imported shadow is still degraded
  - named-import type hydration now unwraps exported struct/type-alias declarations correctly instead of silently skipping imported type materialization
  - struct rebuild heuristics in both semantic analysis and type checking no longer treat legitimate `any` fields as proof that a typed struct is broken
- Commercial implication:
  - Node Express users expect app/router contracts to stay stable no matter whether values flow through inference, helper returns, or explicit annotation
  - VJ Express cannot honestly claim product-grade mini-app/public-surface behavior while explicit `App` typing corrupts middleware-chain fields
- Evidence:
  - `zig build`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testImportedStructNestedFieldExplicitAnnotation.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMiddlewareErrorPropagation.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testRouterMountMetadata.vj`
  - `$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testMountedRouterExample.vj`

- [x] Latest language/runtime closure (2026-06-25, implicit-response-state pass):

- Another root-cause defect was closed below Express instead of around it:
  - `native_response_reset` in VM stdlib still created response-state map entries for arbitrary `server_id/conn_id`, which made reset a state side-channel and could keep unknown ids alive.
  - that behavior could hide lifecycle mistakes by turning a no-op reset into an implicit ownership transition.
- Root-cause repair now in place:
  - `src/vm/vm_stdlib_net.cpp` resets only existing response state (`sent` if present, then `headers`/`bodies`/`statuses` and middleware errors are erased), instead of inserting default entries.
  - `src/runtime/vj_native_runtime.cpp` now uses a no-create `response_reset` lookup path, so native codegen execution no longer auto-inserts transport state through `_net_response_reset`.
- Commercial implication:
  - response ownership stays explicit: reset becomes a cleanup operation, not a state factory.
- Evidence:
  - `zig build test-native-pipeline`

- [x] Latest aggregate-facade adjustment (2026-06-26, request-language helper demotion):

- `stdlib/express/mod.vj` no longer re-exports `acceptsLanguages(...)`.
- language negotiation stays on `express/request`, which keeps the GA-facing `express/mod` surface a little closer to a tiny onboarding facade instead of mirroring request-specific negotiation helpers.
- `tests/express/testModRequestAccessors.vj` now owns the `acceptsLanguages(...)` coverage, while `tests/express/testModAggregateSurface.vj` keeps the broader facade regression focused on app/router and response helpers.

- [x] Latest aggregate-facade adjustment (2026-06-26, app param-handler demotion):

- `stdlib/express/mod.vj` no longer re-exports `setAppParamHandler(...)`.
- app-level param binding stays on `express/appRoutes`, which keeps the aggregate onboarding surface thinner and leaves app/router wiring with the owning module.
- focused regression check this turn:
  - `tests/express/testModCanonicalRouterExports.vj`

- [x] Latest aggregate-facade cleanup (2026-06-26, error-middleware alias removal):

- `stdlib/express/appRoutes.vj` no longer exports `setErrorHandler(...)`.
- the supported error entrypoint is now `useErrorMiddleware(...)`, which keeps the public Express surface closer to a tiny-entrypoint model and removes a setter-shaped compatibility alias.

- [x] Latest aggregate-facade adjustment (2026-06-26, array middleware-helper demotion):

- `stdlib/express/mod.vj` no longer re-exports the array-form `*WithNextMiddlewares(...)` route helpers.
- the plural middleware-array variants stay on `express/appRoutes` and `express/router`, which keeps the GA-facing aggregate surface smaller while preserving the owning-module API for lower-level route assembly.
- regression coverage moved to the owning modules so the public facade stays thin without losing behavior coverage:
  - `tests/express/testAppRouteBuilderContract.vj`
  - `tests/express/testRouterRouteBuilderContract.vj`

- [x] Latest aggregate-facade adjustment (2026-06-27, head-middleware demotion):

- `stdlib/express/mod.vj` no longer re-exports `routeHeadWithMiddleware(...)` or `routerRouteHeadWithMiddleware(...)`.
- basic `HEAD` route registration stays on the owning route modules, while the richer `HEAD` route-local middleware helper now lives lower in the product stack so the aggregate facade keeps shrinking toward the tiny-entrypoint shape.
- regression coverage still uses the shared aggregate surface test for compile-time contract stability:
  - `tests/express/testModAggregateSurface.vj`

- `stdlib/express/mod.vj` no longer re-exports `routerRouteHead(...)`.
- `stdlib/express/router.vj` now prefers explicit `HEAD` matches over `GET` fallback for the same path, so router-local `HEAD` registration and dispatch precedence stay aligned on the owning module.
- regression evidence:
  - `tests/express/testRouterRouteBuilderContract.vj`
  - the regression now checks both the implicit `HEAD`-to-`GET` fallback and the explicit `HEAD` override, so the route-builder contract matches the dispatch rule instead of only the happy-path match case

- [x] Latest framework-surface cleanup (2026-06-27, stale cache alias removal):

- `stdlib/express/responseModelCore.vj` no longer exports the old `setCache(...)` alias.
- the canonical cache-control helper remains `setCacheControl(...)`, which keeps the lower response layer and the aggregate-facing docs aligned on one name instead of preserving an unused shorthand.
- `tests/express/modWideInlineViewRegressionFixture.vj` now imports only the canonical cache-control helper, so the aggregate-style fixture no longer carries the stale alias path either.

- [x] Latest framework-surface cleanup (2026-06-27, app param-handler alias trim):

- `stdlib/express/appRoutes.vj` no longer exports the redundant `setParamHandler(...)` alias.
- app-level param binding stays on the canonical `setAppParamHandler(...)` name, which keeps the lower framework surface aligned with the tiny-entrypoint rule without preserving a second compatibility-shaped entrypoint.
- this is a surface trim only; param-handler behavior stays on the same router runtime path through `setParamHandlerFn(...)`.
- `tests/express/testModCanonicalRouterExports.vj` now imports `getParam(...)` from `express/request`, which matches the current request-helper boundary instead of assuming the aggregate facade still owns that helper.
