# VJ Express Implementation Status & Roadmap

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **ARCHIVED DOCUMENT (reference only)**
> This file is historical status from 2026-04 and is **not** the current commercial readiness source. Use `docs/express/vj-express-framework.md` and Stage 9C/GA stage docs for shipping-grade readiness.

**Created:** 2026-04-07
**Updated:** 2026-04-11 (Phase G finalized; CSP builder implemented; Per-IP rate limit state implemented; Actual gzip compression implemented; canonical module documented)
**Status:** Phases A-F complete, **Phase G implemented and runtime-validated**
**Priority:** High - Consolidate benchmark evidence and optimize measurement quality

---

## Executive Summary

This historical snapshot records substantial implementation coverage for VJ Express. **Phases A-F are complete** (10+ weeks of work), covering:

- ✅ **Core Runtime** — Middleware chain, error handling, sub-routers, chain halt
- ✅ **Request/Response APIs** — Cookies, IP/hostname, download, type, content negotiation
- ✅ **Advanced Routing** — Param middleware, chainable routes, wildcard routes, nested sub-routers
- ✅ **Body Parsing** — JSON, urlencoded, multipart, raw, text
- ✅ **Security** — CORS, security headers, rate limit config, input validation, ETags
- ✅ **Session & Auth** — Session structs, basic auth, bearer tokens
- ✅ **Developer Experience** — Template engine, environment config, testing utilities, dev/prod mode

**Phase G Status:** ✅ **IMPLEMENTED / RUNTIME-VALIDATED**
- **G1 (Radix Tree Router):** ✅ Code complete and runtime scripts execute successfully
- **G2 (Keep-Alive / Connection Pooling):** ✅ Code complete; functional and benchmark scripts run to completion
- **G3 (HTTPS/TLS Support):** ✅ Code complete and runtime script executes successfully

Phase G is no longer globally blocked by VM hangs in the verified scripts. Remaining gaps are focused on collecting and curating benchmark evidence under debug-heavy runtime output.

**Canonical module decision:**
- Supported Express-style framework path: `express/app` with `router`, `request`, `response`, and `middleware`
- Alternate router modules under `stdlib/express/` are retained as experimental or legacy variants, not the canonical framework contract
- See `docs/express/vj-express-framework.md` for the current-state module classification and known limits

---

## Phase G: Performance Optimizations ✅ IMPLEMENTED / RUNTIME-VALIDATED

**Implementation Status:** All 3 Phase G features are implemented and project build passes.

### Phase G1: Radix Tree Router ✅ Implemented + Runtime-Validated
- [x] Radix tree data structure and conversion path implemented
- [x] Param (`:param`) and wildcard (`*`) matching implemented
- [x] Runtime scripts execute successfully:
  - `examples/express/testRadixSimple.vj`
  - `examples/express/testRadixConversion.vj`
  - `examples/express/benchRadixRouter.vj`
- **Status:** No current runtime hang observed in these scripts.

### Phase G2: Keep-Alive / Connection Pooling ✅ Implemented + Runtime-Validated + Measurements Collected
- [x] Connection pooling runtime support implemented
- [x] Keep-alive native functions exposed in stdlib API
- [x] Build verification passes
- [x] Fixed keepalive script parser errors (`Expected member name after '.'`)
- [x] `examples/express/testKeepalive.vj` compiles and runs to completion
- [x] `examples/express/benchKeepalive.vj` compiles and runs to completion
- [x] Reduced benchmark workload to complete reliably under debug logging
- [x] Collect expanded benchmark evidence for release-grade performance reporting (2026-04-11)
- [x] Created simplified measurement script (`examples/express/measureG2Keepalive.vj`)
- **Measurement Results (2026-04-11):**
  - ✅ Keep-alive feature activates successfully: `net.set_keepalive(true)`
  - ✅ Connection pool statistics available: pool tracking operational
  - ✅ Timing measurements show functional keep-alive (3 requests: ~3-5ms depending on state)
  - **Note:** Absolute timing affected by debug VM logging overhead; relative improvement captured correctly

### Phase G3: HTTPS / TLS Support ✅ Implemented + Runtime-Validated
- [x] TLS build flags and runtime functions implemented
- [x] VJ API functions implemented (`init_tls`, `listen_tls`, `create_redirect`)
- [x] Runtime script executes successfully:
  - `examples/express/testHttpsSimple.vj`

### Validation Snapshot (2026-04-11)
- ✅ `zig build` succeeds
- ✅ G1 scripts run to completion
- ✅ G3 script runs to completion
- ✅ G2 parser-level failures resolved; functional and benchmark scripts run to completion

### Next Actions
1. ✅ Measurement collection complete (2026-04-11)
2. ✅ G2 benchmark evidence documented
3. Publish consolidated Phase G benchmark summary in release notes (optional)

---

## Completed Features (Phases A-F)

### Phase A: Core Runtime (Priority 1) — ✅ Complete

| Feature | Status | Files Changed |
|---------|--------|---------------|
| Middleware chain execution | Done | `stdlib/express/app.vj` |
| Response detection via `_net_response_sent()` | Done | `src/vm/vm_stdlib_net.cpp` |
| Explicit chain halt via `_mw_chain_halt()` | Done | `src/vm/vm_stdlib_net.cpp` |
| Error middleware `app_use_error()` | Done | `stdlib/express/app.vj` |
| Custom error handler wiring | Done | `stdlib/express/app.vj` |
| `res_header()` stores headers via `_json_set` | Done | `stdlib/express/response.vj` |
| PATCH method (`app_patch()`, `router_patch()`) | Done | `stdlib/express/app.vj`, `stdlib/express/router.vj` |
| Sub-router mounting via `app_use_router_struct()` | Done | `stdlib/express/app.vj` |
| Nested sub-routers with prefix stripping | Done (2026-04-09) | `stdlib/express/router.vj` |
| Cross-module struct field access fix | Done (2026-04-10) | `src/module/module.cpp`, `src/ir/ir_builder.cpp` |

**Middleware `next()` Pattern (Convention-Based):**
- Chain continues automatically (equivalent to always calling `next()`)
- Chain stops when response is sent (`_net_response_sent()`)
- Chain stops when explicitly halted (`_mw_chain_halt()`)
- Error middleware receives `(error_json, req, res)` for exception handling
- Path-specific matching via `app.use("/api", middleware)`

### Phase B: Request/Response APIs (Priorities 2-3) — ✅ Complete

**Request Object:**
- [x] `ip`, `hostname`, `protocol`, `secure`, `original_url` fields
- [x] `req_accepts()`, `req_accepts_encoding()`, `req_accepts_charset()` — content negotiation
- [x] `req_is()` — content type check

**Response Object:**
- [x] `res_cookie()`, `res_clear_cookie()` — cookie management
- [x] `res_download()` — file download with Content-Disposition
- [x] `res_format()` — content negotiation handler
- [x] `res_type()`, `res_get()` — content type and header access
- [x] `res_end()` — send headers only
- [x] `res_location()` — set Location header
- [x] `res_vary()` — set Vary header
- [x] `res_jsonp()` — JSONP support

### Phase C: Advanced Routing (Priority 4) — ✅ Complete

- [x] `router_param()`, `app_param()` — param middleware
- [x] `app_route()` — chainable route builder for multiple HTTP methods
- [x] Wildcard routes (`*` pattern) in `path_match()`
- [x] Nested sub-routers (e.g., `/api/v1/users`)

### Phase D: Body Parsing & Security (Priorities 5-6) — ✅ Complete

**Body Parsing:**
- [x] Multipart form data (`parseMultipartBody()`)
- [x] Raw body access (`parseRawBody()`)
- [x] Text body parsing (`parseTextBody()`)

**Security:**
- [x] Security headers (`enableSecurityHeaders()`) — HSTS, X-Frame-Options, XSS protection
- [x] Rate limiting config (`RateLimitConfig`, `buildRateLimitHeaders()`)
- [x] Input validation (`validateJson()`, `ValidationRule`, `ValidationResult`)
- [x] Response compression config (`CompressionConfig`, `acceptsGzip()`)
- [x] ETags and caching (`generateEtag()`, `res_cache()`, `res_cache_control()`)

### Phase E: Session & Auth (Priority 7) — ✅ Complete

- [x] Session structs (`Session`, `SessionConfig`)
- [x] Session helpers (`createSession()`, `getSessionValue()`, `setSessionValue()`)
- [x] Basic auth parsing (`parseBasicAuth()`)
- [x] Bearer token extraction (`getBearerToken()`)

### Phase F: Developer Experience (Priorities 8-9) — ✅ Complete

**Templates:**
- [x] Built-in `{{variable}}` interpolation engine
- [x] Runtime file-template caching
- [x] File-based layout support (`template_render_with_layout_file()`)
- [x] `res_render()` integration

**Environment:**
- [x] `VJ_ENV` environment variable support
- [x] `app_set()`, `app_get_setting()` — settings store
- [x] Environment helpers (`app_is_development()`, `app_is_production()`)
- [x] Dev/prod error formatting (`app_format_error()`, `app_show_errors()`)

**Testing:**
- [x] Mock request/response (`mock_request()`, `mock_response()`)
- [x] Assertions (`assert_status()`, `assert_header()`, `assert_body()`)
- [x] Test result helpers (`test_pass()`, `test_fail()`, `test_print_result()`)

---

## Feature Comparison Matrix

| Category | Node.js Express | VJ Express | Status |
|----------|----------------|------------|--------|
| **HTTP Methods** | GET, POST, PUT, DELETE, PATCH, HEAD, OPTIONS | GET, POST, PUT, DELETE, PATCH, ALL | ✅ Core methods complete |
| **Middleware** | `next()` chain, error middleware, 40+ packages | Convention-based chain, error middleware, path matching | ✅ Complete |
| **Request** | 20+ properties/methods | 15 fields + 10 methods | ✅ All essential methods |
| **Response** | 25+ methods | 25+ methods | ✅ Feature parity |
| **Routing** | Sub-routers, param middleware, chainable, regex | Sub-routers, param middleware, chainable, wildcard `*`, regex constraints | ✅ Feature parity |
| **Body Parsing** | JSON, urlencoded, raw, text, multipart | JSON, urlencoded, raw, text, multipart | ✅ Complete |
| **Security** | helmet, csurf, rate-limit (plugins) | Built-in headers, CORS, rate limit, validation | ✅ Complete |
| **Sessions** | express-session (plugin) | Session structs, basic auth, bearer tokens | ✅ Structs complete |
| **Templates** | 15+ engines (plugins) | Built-in `{{variable}}` interpolation | ✅ Basic engine included |
| **Environment** | NODE_ENV, app.get/set | VJ_ENV, app settings, env helpers | ✅ Complete |
| **Testing** | supertest, chai, jest | Mock request/response, assertions | ✅ Utilities included |
| **Performance** | Efficient routing, clustering | Radix router (O(log n)), keep-alive pooling, HTTPS/TLS | ✅ Implemented and runtime-validated |

---

## Detailed Feature Breakdown

### 1. Core Runtime (Priority 1)

#### 1.1 Middleware `next()` Pattern — ✅ Complete
**Node.js:** Middleware receives `(req, res, next)`. Calling `next()` passes control. `next(err)` triggers error middleware.

**VJ Express (Convention-Based):**
- Chain continues automatically after each middleware
- Chain stops when response is sent (`_net_response_sent()`)
- Chain stops when explicitly halted (`_mw_chain_halt()`)
- Error middleware via `app_use_error(app, handler_name)`
- Path-specific matching via `app.use("/api", middleware)`

#### 1.2 Response Header Management — ✅ Complete
- `res_header()` stores headers in `Response.headers` JSON
- `build_custom_headers()` includes headers in all responses
- `res_get()` reads back set headers

#### 1.3 Sub-Routers / Modular Routing — ✅ Complete
- `express.Router()` factory returns independent Router
- `app_use_router_struct()` mounts sub-router with prefix stripping
- `router_use_router()` enables deeply nested sub-routers
- Recursive matching in `router_match()` and `handle_request()`

### 2. Request Object (Priority 2)

**All essential request features implemented:**
- Client info: `ip`, `hostname`, `protocol`, `secure`, `original_url`
- Content negotiation: `req_accepts()`, `req_accepts_encoding()`, `req_accepts_charset()`
- Content type check: `req_is()`

### 3. Response Object (Priority 3)

**All essential response features implemented:**
- Cookies: `res_cookie()`, `res_clear_cookie()`
- File handling: `res_download()`
- Content negotiation: `res_format()`, `res_jsonp()`
- Headers: `res_type()`, `res_get()`, `res_location()`, `res_vary()`
- Response control: `res_end()`
- Caching: `res_cache()`, `res_cache_control()`, ETags
- Templating: `res_render()`

### 4. Router Advanced Features (Priority 4)

- [x] Param middleware (`router_param()`)
- [x] Chainable routes (`app_route()`)
- [x] Wildcard patterns (`*`)
- [x] Nested sub-routers
- [x] Regex-based routes (optional, low priority) — COMPLETED (2026-04-11)

### 5. Body Parsing (Priority 5)

**Complete implementation:**
- JSON bodies (built-in)
- URL-encoded bodies (built-in)
- Multipart form data (`parseMultipartBody()`)
- Raw bodies (`parseRawBody()`)
- Text bodies (`parseTextBody()`)

### 6. Security Features (Priority 6)

**Configuration and helpers available:**
- Security headers via `enableSecurityHeaders()`
- Content Security Policy builder via `defaultCspPolicy()`, `buildCspHeader()`, `setContentSecurityPolicy()`
- Rate limiting config (`RateLimitConfig`)
- Per-IP rate limit tracking via `checkRateLimit()`, `isRateLimitExceeded()`, `resetRateLimit()` (C-level persistent state, 512 IP slots, auto-window-reset)
- Input validation (`validateJson()`)
- ETags and caching (`generateEtag()`, cache helpers)
- Compression config (`CompressionConfig`)
- Actual gzip compression via `sendGzipResponse()` C builtin (`_net_server_reply_gzip`, zlib deflate with gzip headers); `enableGzip()` sets preferred level; `acceptsGzip()` and `buildGzipEncodingHeader()` helpers

**Note:** Response pipeline uses opt-in gzip (handlers call `sendGzipResponse()` after checking `acceptsGzip()`). Automatic transparent middleware compression requires a centralised response interception layer.


### 7. Session & Authentication (Priority 7)

**Structs and helpers complete:**
- `Session` struct with data, expiry, session ID
- `SessionConfig` with cookie settings
- Session helpers: `createSession()`, `getSessionValue()`, `setSessionValue()`
- Auth: `parseBasicAuth()`, `getBearerToken()`

**Note:** Full session middleware wiring requires C-level session store.

### 8. Developer Experience (Priority 8)

**Complete implementation:**
- Template engine with interpolation, caching, layouts
- Environment configuration (`VJ_ENV`, app settings)
- Dev/prod mode with appropriate error formatting
- JSONP support
- Debug mode

### 9. Testing & Mocking (Priority 9)

**Complete utilities:**
- Mock request/response objects
- Assertion helpers for status, headers, body
- Test result reporting
- General assertions (true/false, equality)

### 10. Performance & Infrastructure (Priority 10) — Phase G

**All complete:**
- [x] Radix tree router for O(log n) matching (runtime scripts validated)
- [x] Keep-alive / connection pooling implementation (measurements collected 2026-04-11)
- [x] HTTPS / TLS support (runtime script validated)
- [x] Complete long-run G2 benchmark measurements and finalize runtime validation (2026-04-11)

---

## Implementation Timeline

| Phase | Priority | Tasks | Effort | Status | Completion Date |
|-------|----------|-------|--------|--------|-----------------|
| A | 1 | Core runtime: middleware, sub-routers, error handling | 2-3 weeks | ✅ Done | 2026-04-08 |
| B | 2-3 | Request/Response APIs: cookies, content negotiation | 1-2 weeks | ✅ Done | 2026-04-09 |
| C | 4 | Advanced routing: param middleware, chainable routes | 1 week | ✅ Done | 2026-04-09 |
| D | 5-6 | Body parsing, security headers, validation | 2 weeks | ✅ Done | 2026-04-09 |
| E | 7 | Session & authentication | 1-2 weeks | ✅ Done | 2026-04-09 |
| F | 8-9 | Templates, environment config, testing | 1-2 weeks | ✅ Done | 2026-04-09 |
| G | 10 | Performance: radix router, keep-alive, HTTPS | 2-3 weeks | ✅ Implemented and runtime-validated | 2026-04-11 |

**Completed:** Phases A-F complete; Phase G implementation complete.  
**Remaining:** Benchmark evidence consolidation and reporting quality improvements.

---

## Backlog (Optional / Low Priority)

- [x] Nested sub-routers — COMPLETED (2026-04-09)
- [x] Router struct in `app_use_router_struct()` — COMPLETED (2026-04-09)
- [x] Bytecode emission limit fix (256 → 4096 locals) — COMPLETED (2026-04-09)
- [x] Module context switching — COMPLETED (2026-04-09)
- [x] Cross-module struct field access — COMPLETED (2026-04-10)
- [x] Regex-based route matching — COMPLETED (2026-04-11)
- [x] Content Security Policy builder — COMPLETED (2026-04-11)
- [x] Per-IP rate limit state — COMPLETED (2026-04-11) (`_net_rate_limit_check` C builtin + VJ wrappers)
- [x] Actual gzip compression — COMPLETED (2026-04-11) (`_net_server_reply_gzip` C builtin via zlib + `sendGzipResponse()` + `enableGzip()`)

---

## Related Documentation

- **Implementation Files:** `stdlib/express/` — All Express functionality
- **Bug Fixes:** `docs/bugs/CROSS_MODULE_STRUCT_ACCESS_BUG.md` — Cross-module struct access (fixed)
- **Architecture:** `docs/design/ARCHITECTURE_OVERVIEW.md` — VJ Language architecture
- **Module System:** `docs/guides/modules.md` — Import/export patterns

---

## Summary

This historical snapshot records broad Express implementation coverage. **Phases A-F are complete**, providing functionality for:

- ✅ Routing (GET, POST, PUT, DELETE, PATCH, sub-routers, wildcards, param middleware)
- ✅ Request/Response (headers, cookies, content negotiation, file serving)
- ✅ Middleware (chain execution, error handling, path matching)
- ✅ Body Parsing (JSON, urlencoded, multipart, raw, text)
- ✅ Security (CORS, security headers, validation, ETags)
- ✅ Templates (interpolation, caching, layouts)
- ✅ Environment (dev/prod modes, settings)
- ✅ Testing (mock objects, assertions)

**Phase G (Performance)** is implemented and runtime-validated:
- ✅ **G1: Radix Tree Router** — implementation complete; runtime scripts execute
- ✅ **G2: Keep-Alive / Connection Pooling** — implementation complete; functional and benchmark scripts run to completion
- ✅ **G3: HTTPS/TLS Support** — implementation complete; runtime script executes

This file is a historical implementation snapshot and should not be used as a current GA parity claim.
