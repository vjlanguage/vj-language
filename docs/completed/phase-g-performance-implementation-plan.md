# Phase G: Performance & Infrastructure — Implementation Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Truth-Source Status**: Historical archive only. This document preserves pre-GA implementation context, including historical VJ `snake_case` snippet names, and is not current VJ naming guidance. Use `docs/project/RELEASE.md` for Stage 9 release truth and `docs/standards/vj-style-guide.md` for the current VJ naming contract.

**Created:** 2026-04-11
**Status:** G1 ~85% Complete, G2-G3 Planning
**Priority:** Medium (G1 for 1000+ routes, G2-G3 for production use)

---

## Overview

Phase G focuses on performance optimizations and production-ready infrastructure for VJ Express. This includes route matching optimization (radix tree), HTTP connection reuse (keep-alive), and secure connections (HTTPS/TLS).

**Phases A-F Status:** ✅ Complete (95+ tasks, ~95% Express parity)
**Phase G Status:** 🔧 In Progress

---

## G1. Radix Tree Router — ~85% Complete

### Purpose
Optimize route matching from O(n) linear scan to O(log n) using radix tree (Patricia trie). Critical for applications with 1000+ routes.

### Implementation Status

#### ✅ Completed (2026-04-11)
- **Core Data Structure** (`stdlib/express/radixRouter.vj`, 450+ lines)
  - `radix_tree_new()` — Create empty radix tree
  - `radix_insert()` — Insert route with node splitting (O(m) where m=path length)
  - `radix_search()` — Search tree with parameter extraction (O(log n * m))
  - `router_to_radix()` — Convert linear Router to RadixTree
  - `longest_common_prefix()` — String utility for node merging
  - JSON-based node storage (works around lack of native hashmaps)

- **Test Infrastructure** (`examples/express/testRadixSimple.vj`, 170 lines)
  - Static route tests (`/api/users`, `/api/posts`)
  - Parametric route tests (`/users/:id`, `/posts/:id/comments`)
  - Complex nested routes (`/api/v2/:org/projects/:id/builds/:num`)
  - Compiles successfully

- **Benchmark Infrastructure** (`examples/express/benchRadixRouter.vj`, 200 lines)
  - Linear router vs radix tree comparison
  - Route counts: 10, 50, 100, 500, 1000, 5000
  - Expected speedup: 2-50x at 1000+ routes

- **Documentation**
  - `docs/express/radix-router-implementation.md` — Implementation guide
  - `docs/completed/phase-g1-radix-router-implementation.md` — Summary report

#### ⚠️ Blocked Issues
1. **Benchmark Timing API Mismatch** (Blocker)
   - **Problem:** Benchmark uses `time.now_ms()` which doesn't exist
   - **Root Cause:** `stdlib/std/time.vj` only exports `now()` (returns seconds, not milliseconds)
   - **Solution:** Replace `time.now_ms()` with `time.now()` and calculate milliseconds manually
   - **Files to Fix:** `examples/express/benchRadixRouter.vj` (lines 48, 74, 80, 106)
   - **Fix:** `let start = time.now() * 1000;` (convert seconds to milliseconds)

2. **Test Output Not Displaying**
   - **Problem:** `println()` calls in tests not showing output
   - **Status:** Tests compile successfully, but verification blocked
   - **Investigation Needed:** Check if issue is in VM stdio or test runner

#### 🔲 Remaining Tasks
- [ ] Fix benchmark timing API calls (replace `time.now_ms()` → `time.now()`)
- [ ] Run benchmarks and capture performance data
- [ ] Debug test output issues
- [ ] Validate correctness with comprehensive test suite
- [ ] Document performance results (expected: O(log n) vs O(n) proof)
- [ ] Integration strategy: opt-in or auto-detect route count
  - Option A: Manual conversion: `let radix = router_to_radix(app.router);`
  - Option B: Auto-detect in `app.listen()` if route count > 100

**Estimated Remaining Effort:** 4-6 hours

---

## G2. Keep-Alive / Connection Pooling — Planning

### Purpose
Enable HTTP connection reuse for multiple requests, reducing TCP handshake overhead. Critical for high-traffic production deployments.

### Current State
**HTTP Client** (`src/vm/vm_stdlib_net.c`):
- All requests use `Connection: close` header (lines 94, 145, 202, 215, 276)
- No connection pooling logic
- Each request creates a new TCP connection

**HTTP Server**:
- Uses mongoose's default behavior (keep-alive supported by mongoose)
- No explicit keep-alive configuration exposed to VJ

### Implementation Plan

#### Step 1: C Runtime Modifications
**File:** `src/vm/vm_stdlib_net.c`

1. **Add Connection Pool Structures:**
```c
#define VJ_NET_MAX_CONN_POOL 16

typedef struct {
    char* host;
    int port;
    struct mg_connection* conn;
    uint64_t last_used;  // timestamp for timeout
    bool in_use;
} VjNetPooledConn;

static VjNetPooledConn vj_conn_pool[VJ_NET_MAX_CONN_POOL];
```

2. **Connection Reuse Functions:**
```c
static struct mg_connection* find_pooled_conn(const char* host, int port);
static void return_conn_to_pool(struct mg_connection* c);
static void cleanup_idle_connections(uint64_t timeout_ms);
```

3. **Modify HTTP Client Functions:**
- Replace `Connection: close` with `Connection: keep-alive`
- Add connection pooling logic in:
  - `native_net_http_get()` (line 74)
  - `native_net_http_post()` (line 120)
  - `native_net_http_request()` (line 174)

#### Step 2: VJ API Additions
**File:** `stdlib/std/net.vj`

Add configuration functions:
```vj
export func http_set_keepalive(enabled: bool) -> bool;
export func http_set_keepalive_timeout(timeout_ms: int) -> bool;
export func http_pool_stats() -> string;  // Return JSON: {"active": N, "idle": M}
```

#### Step 3: Express Integration
**File:** `stdlib/express/app.vj`

Add configuration options:
```vj
export func app_set_keepalive(app: App, enabled: bool, timeout_ms: int) -> App {
    net.http_set_keepalive(enabled);
    net.http_set_keepalive_timeout(timeout_ms);
    return app;
}
```

#### Step 4: Testing
**Files:** `examples/express/testKeepalive.vj`, `examples/express/benchKeepalive.vj`

- Test connection reuse (multiple requests to same host)
- Test connection timeout
- Benchmark: requests/sec with and without keep-alive

**Estimated Effort:** 8-12 hours

---

## G3. HTTPS / TLS Support — Planning

### Purpose
Enable secure HTTPS connections for production deployments. Required for handling sensitive data and modern web standards.

### Current State
**Mongoose TLS Support:**
- ✅ Mongoose includes built-in TLS support (`MG_ENABLE_TLS`, `MG_TLS_BUILTIN`)
- ✅ Supports `MG_EV_TLS_HS` event for TLS handshake completion
- ✅ Includes `mg_url_is_ssl()` for HTTPS URL detection
- ❌ Not exposed in VJ runtime or API

**Missing Components:**
- TLS initialization in mongoose manager
- Certificate/key loading
- VJ API for TLS configuration

### Implementation Plan

#### Step 1: C Runtime TLS Support
**File:** `src/vm/vm_stdlib_net.c`

1. **Add TLS Context Structures:**
```c
typedef struct {
    char* cert_path;
    char* key_path;
    bool initialized;
    void* tls_ctx;  // mongoose TLS context
} VjNetTLSConfig;

static VjNetTLSConfig vj_tls_config = {0};
```

2. **TLS Initialization Function:**
```c
static VjValue native_net_init_tls(int arg_count, VjValue* args) {
    // args: cert_path, key_path
    const char* cert = vj_as_string(args[0])->chars;
    const char* key = vj_as_string(args[1])->chars;
    
    // Read cert and key files
    // Initialize mongoose TLS context
    // Store in vj_tls_config
    
    return vj_value_bool(true);
}
```

3. **Modify Server Listen:**
```c
static VjValue native_net_listen_tls(int arg_count, VjValue* args) {
    // Similar to native_net_listen, but:
    // 1. Use "https://" URL scheme
    // 2. Attach TLS context to mg_connection
    // 3. Set up TLS event handlers
    
    svr->listener = mg_http_listen(&svr->mgr, url->chars, 
                                   server_event_handler_tls, svr);
    return vj_value_int(id);
}
```

4. **HTTP to HTTPS Redirect:**
```c
static VjValue native_net_redirect_https(int arg_count, VjValue* args) {
    // Create redirect middleware
    // Return 301/302 with Location: https://...
}
```

#### Step 2: VJ API Additions
**File:** `stdlib/std/net.vj`

```vj
/// Initialize TLS with certificate and private key
/// Returns true on success
export func init_tls(cert_path: string, key_path: string) -> bool {
    return _net_init_tls(cert_path, key_path);
}

/// Start HTTPS server on the given port
/// Requires init_tls() to be called first
/// Example: net.listen_tls("https://0.0.0.0:8443")
export func listen_tls(url: string) -> int {
    return _net_listen_tls(url);
}

/// Enable automatic HTTP to HTTPS redirect
export func enable_https_redirect(http_port: int, https_port: int) -> bool {
    return _net_redirect_https(http_port, https_port);
}
```

#### Step 3: Express Integration
**File:** `stdlib/express/app.vj`

```vj
/// Listen on HTTPS with TLS certificate
/// Example: app.listen_tls(8443, "./cert.pem", "./key.pem")
export func app_listen_tls(app: App, port: int, cert_path: string, key_path: string) -> int {
    // Initialize TLS
    if (!net.init_tls(cert_path, key_path)) {
        println("ERROR: Failed to initialize TLS");
        return -1;
    }
    
    // Build HTTPS URL
    let url = "https://0.0.0.0:" + string.from_int(port);
    let srv = net.listen_tls(url);
    
    if (srv < 0) {
        println("ERROR: Failed to start HTTPS server on port " + 
                string.from_int(port));
        return -1;
    }
    
    println("🔒 HTTPS server listening on port " + string.from_int(port));
    return app_serve_internal(app, srv);
}

/// Enable HTTP to HTTPS redirect
/// Example: app.redirect_to_https(80, 443)
export func app_redirect_to_https(app: App, http_port: int, https_port: int) -> App {
    net.enable_https_redirect(http_port, https_port);
    return app;
}
```

#### Step 4: Build Configuration
**File:** `build.zig`

Enable TLS in mongoose compilation:
```zig
// Add TLS compilation flags
const mongoose_flags = [_][]const u8{
    "-DMG_ENABLE_TLS=1",
    "-DMG_TLS=MG_TLS_BUILTIN",  // or MG_TLS_OPENSSL if OpenSSL available
    // ... existing flags
};
```

#### Step 5: Testing
**Files:**
- `examples/express/testHttpsSimple.vj` — Basic HTTPS server
- `examples/express/healthReadiness.vj` — HTTP→HTTPS redirect
- `benchmarks/express/smallProdAppBench.vj` — Performance overhead measurement

**Test Cases:**
1. HTTPS server with self-signed cert
2. HTTP→HTTPS automatic redirect
3. Mixed HTTP and HTTPS servers
4. TLS handshake error handling
5. Performance: TLS vs non-TLS overhead

**Estimated Effort:** 12-20 hours

---

## Dependencies

### G1 Dependencies
- ✅ `stdlib/std/time.vj` — Time module with `now()` function
- ✅ `stdlib/express/router.vj` — Router data structures
- ✅ JSON module for node storage

### G2 Dependencies
- ✅ Mongoose HTTP client (already integrated)
- ⚠️ Needs connection tracking and timeout logic
- ⚠️ Needs C runtime modifications (vm_stdlib_net.c)

### G3 Dependencies
- ✅ Mongoose TLS support (MG_TLS_BUILTIN available)
- ⚠️ Build system changes (enable TLS flags)
- ⚠️ Certificate/key file reading
- ⚠️ C runtime TLS initialization (vm_stdlib_net.c)

---

## Risk Assessment

### G1 Risks
- **Low Risk:** Core algorithm complete, just needs timing API fix
- **Mitigation:** Use `time.now()` * 1000 for millisecond precision

### G2 Risks
- **Medium Risk:** Connection pooling adds complexity
  - Connection timeout management
  - Thread safety (if VJ adds threading)
  - Memory leaks if connections not released
- **Mitigation:** Start with simple pool (max 16 connections), add timeouts

### G3 Risks
- **High Risk:** TLS misconfiguration can break security
  - Certificate validation errors
  - Insecure cipher suites
  - Memory leaks in TLS context
- **Mitigation:**
  - Use mongoose's tested TLS implementation
  - Require explicit TLS initialization
  - Document security best practices
  - Add comprehensive error handling

---

## Performance Impact

### G1: Radix Tree Router
**Expected Improvement:**
- 10 routes: ~1.0x (no benefit, slight overhead)
- 100 routes: ~2-3x speedup
- 1000 routes: ~10-20x speedup
- 5000+ routes: ~30-50x speedup

**Break-even Point:** ~50-100 routes (worth the conversion overhead)

### G2: Keep-Alive
**Expected Improvement:**
- Latency: 20-50% reduction (saves TCP handshake)
- Throughput: 30-100% increase (more requests/sec)
- Most beneficial for multiple requests to same host

### G3: HTTPS/TLS
**Expected Overhead:**
- Initial handshake: +50-200ms (first request only)
- Per-request overhead: +5-15% (encryption/decryption)
- With keep-alive: Overhead amortized across requests

---

## Testing Strategy

### G1 Testing
1. **Correctness Tests** (examples/express/testRadixSimple.vj)
   - Static routes
   - Parametric routes (`:id`, `:slug`)
   - Wildcard routes (`*`)
   - Nested routes
   - Edge cases (empty path, root `/`, trailing slash)

2. **Performance Benchmarks** (examples/express/benchRadixRouter.vj)
   - Linear vs radix comparison
   - Route counts: 10, 50, 100, 500, 1000, 5000
   - Hit ratio: first route, middle route, last route
   - Document O(log n) vs O(n) results

### G2 Testing
1. **Functional Tests** (examples/express/testKeepalive.vj)
   - Multiple requests reuse connection
   - Connection timeout works
   - Pool size limits enforced

2. **Performance Benchmarks** (examples/express/benchKeepalive.vj)
   - Requests/sec with and without keep-alive
   - Latency distribution
   - Connection churn rate

### G3 Testing
1. **Functional Tests** (examples/express/testHttpsSimple.vj)
   - HTTPS server starts successfully
   - Certificate loading works
   - TLS handshake completes
   - HTTP→HTTPS redirect works

2. **Security Tests**
   - Invalid certificate handling
   - Expired certificate handling
   - Mixed content (HTTP on HTTPS page)

---

## Rollout Plan

### Phase 1: G1 Completion (Week 1)
- Fix benchmark timing API
- Run performance benchmarks
- Document results
- Integration decision (opt-in vs auto-detect)
- Mark G1 as complete

### Phase 2: G2 Implementation (Week 2-3)
- C runtime connection pooling
- VJ API additions
- Express integration
- Testing and benchmarks

### Phase 3: G3 Implementation (Week 4-6)
- Build system TLS enablement
- C runtime TLS support
- VJ API additions
- Express integration
- Security testing

### Phase 4: Documentation & Polish (Week 7)
- Performance guide
- Security best practices
- Migration guide (G1 adoption)
- Production deployment guide

---

## Success Metrics

### G1 Success
- ✅ O(log n) performance proven with benchmarks
- ✅ No regressions in correctness tests
- ✅ Clear documentation on when to use radix tree
- ✅ Integration strategy documented

### G2 Success
- ✅ 30%+ throughput improvement demonstrated
- ✅ Connection reuse working correctly
- ✅ No memory leaks in long-running tests
- ✅ Configurable timeout working

### G3 Success
- ✅ HTTPS server working with valid certificates
- ✅ TLS handshake completing successfully
- ✅ HTTP→HTTPS redirect working
- ✅ Security audit passes (no SSL/TLS vulnerabilities)
- ✅ Performance overhead <20% vs HTTP

---

## Next Actions

1. **Immediate (Today):**
   - Fix `benchRadixRouter.vj` timing API (replace `time.now_ms()` with `time.now()`)
   - Run benchmarks and capture results
   - Update G1 status to "Complete"

2. **This Week:**
   - Start G2 planning (review mongoose connection API)
   - Create proof-of-concept for connection pooling
   - Draft C runtime modifications

3. **Next Week:**
   - Begin G2 implementation
   - Test keep-alive with simple HTTP client

4. **Future:**
   - G3 planning after G2 completes
   - Build system TLS configuration
   - Certificate generation guide for development

---

## References

- **Radix Tree Paper:** Morrison, D.R. (1968). "PATRICIA—Practical Algorithm To Retrieve Information Coded in Alphanumeric"
- **Mongoose Documentation:** https://mongoose.ws/documentation/
- **Express.js Keep-Alive:** https://expressjs.com/en/advanced/best-practice-performance.html#use-keepalive
- **TLS Best Practices:** https://wiki.mozilla.org/Security/Server_Side_TLS

---

**Document Status:** Living document, updated as implementation progresses
**Last Updated:** 2026-04-11
**Next Review:** After G1 completion
