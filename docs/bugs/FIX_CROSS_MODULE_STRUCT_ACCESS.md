# Fix Cross-Module Struct Field Access & Middleware Response Detection

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical resolved fix record.** The cross-module struct field-access
> failure described here is fixed in the current IR/module pipeline. Retain the
> reproduction as root-cause history only; current regression evidence is owned
> by `AGENTS.md`, not by this April 2026 status text.

**Created:** 2026-04-07
**Priority:** High
**Status:** Partially Fixed

---

## Bug 1: Cross-Module Struct Field Access Fails with Multiple Imports

### Symptoms
- Importing from multiple express modules (e.g., `express/response` + `express/router`) causes runtime crash
- `router_match()` returns `{"matched": false}` even for valid routes
- `Cannot get field from non-object` error when accessing fields on structs returned from cross-module functions
- Works fine when only importing a single express module

### Reproduction
```vj
// This FAILS — importing both modules breaks struct field access
import { Response, create_response, res_header } from "express/response";
import { Router, router_new, router_get, router_match } from "express/router";

func main() -> void {
    let rr = router_new();
    rr = router_get(rr, "/users", "list_handler");
    let m = router_match(rr, "GET", "/users");
    // Returns {"matched": false} instead of {"matched": true}
}
main();
```

```vj
// This WORKS — single module import
import { Router, router_new, router_add, router_match } from "express/router";

func main() -> void {
    let rr = router_new();
    rr = router_add(rr, "GET", "/users", "handle_users");
    let m = router_match(rr, "GET", "/users");
    // Returns {"matched": true} correctly
}
main();
```

### Root Cause (Suspected)

When importing multiple modules (e.g., `express/response` and `express/router`), the semantic analyzer registers ALL function declarations from each imported module. Some of these functions have parameter types that reference types from OTHER imported modules (transitive dependencies).

The chain:
1. Test imports `express/app` and `express/router`
2. `app.vj` imports `express/middleware`, `express/response`, `express/router`
3. When registering `app.vj`'s functions in the test's symbol table, function parameter types like `Router`, `MiddlewareChain`, `Response` need to be resolved
4. `resolve_type_from_module_context()` can resolve types from the direct module (`app.vj`'s own types)
5. But it CANNOT resolve types that `app.vj` itself imports from OTHER modules (like `Router` from `router.vj`)
6. This results in null `param_types[]` entries in function types
7. When IR builder processes these functions via `compile_imported_func`, it crashes or generates incorrect bytecode

### Evidence
- `testRouter_profile.vj` works because it only imports `express/router` (no transitive deps)
- `test_one_route.vj` works because it only imports `express/one_route` (self-contained types)
- `test_fn_handlers.vj` works because it uses inline lambda handlers (no cross-module struct passing)
- The crash occurs in `compile_imported_func` → `translate_decl_stmt` → `ir_builder_ast_type_to_ir` when a symbol's type has null param_types

### Files to Investigate
- `src/semantic/semantic_analyzer.c` — `resolve_type_from_module_context()` needs to handle transitive imports
- `src/ir/ir_builder.c:4197` — `TYPE_FUNCTION` case in `ir_builder_ast_type_to_ir()` should handle null param_types gracefully (defensive fix)
- `src/semantic/type_system.c` — Type resolution chain for cross-module references

### Fix Plan

#### Phase 1: Defensive Fix (IR Builder) ✅
- [x] Add null checks in `ir_builder_ast_type_to_ir()` `TYPE_FUNCTION` case for `param_types` array and individual entries
- [x] Fall back to `IR_TYPE_PTR` for unresolved types (allows compilation to proceed)
- [x] This prevents crashes but doesn't fix the underlying type resolution

#### Phase 2: Transitive Type Resolution (Semantic Analyzer) ✅ (partial)
- [x] When resolving a type from a module context, also check types from that module's imported modules
- [x] Register structs BEFORE functions in the import loop (so struct types are available for function signatures)
- [ ] **STILL BROKEN**: The VM bytecode cannot properly represent struct values across module boundaries.
  The struct layout information is lost during bytecode generation for imported functions.
  This requires a deeper fix in the bytecode format or VM struct value handling.

#### Phase 3: Validation
- [x] Existing tests still pass (test_fn_handlers, test_one_route, testSimple_struct, testRouter_profile)
- [ ] Test importing `express/response` + `express/router` together — STILL FAILS at runtime
- [ ] Test `router_match()` returns correct results with multiple imports — STILL FAILS
- [ ] Test `app_use_router()` from external test file — STILL FAILS

### Remaining VM Issue

The cross-module struct passing bug is deeper than the semantic analyzer. Even with correct type resolution, the VM's bytecode for imported functions doesn't properly handle struct values. When a function like `router_match(router, method, path)` is compiled as an imported function, the `Router` struct parameter is not correctly represented in bytecode — the VM treats it as a generic value instead of a struct, causing `Cannot get field from non-object` at runtime.

**Files still needing work:**
- `src/codegen/codegen.c` — Bytecode generation for struct parameters in imported functions
- `src/vm/vm.c` — OP_GET_FIELD handler needs proper struct type info at runtime

---

## Bug 2: Middleware Execution Can't Detect Response Already Sent

### Symptoms
- Middleware can call `res_send()` or `res_json()` but the caller can't detect it
- Multiple middleware may all send responses, causing duplicate `net.server_reply()` calls
- No way to short-circuit the middleware chain early

### Root Cause

VJ structs are **value types** (immutable copies). When middleware is called via `_call_handler(name, req, res)`:
1. The C built-in `_call_handler` invokes the named function with `(req, res)` arguments
2. Inside the handler, `res_send(res, body)` creates a NEW Response struct with `sent: true` and calls `net.server_reply()`
3. But the NEW struct is returned from `res_send()` — it's never communicated back to the caller
4. The middleware loop in `handle_request()` still has the original `res` with `sent: false`
5. So the loop continues executing all middleware and the route handler even if a response was already sent

### Possible Fixes

#### Option A: Global Sent Flag
- [ ] Add a runtime function `_response_sent(server_id, conn_id) -> bool` that checks if a response was already sent on a connection
- [ ] Call this after each middleware execution in `handle_request()`
- [ ] Pro: Works with current architecture, no language changes needed
- [ ] Con: Requires new C built-in, tracks state outside the VJ type system

#### Option B: Handler Return Convention
- [ ] Convention: middleware functions return `"next"` to continue or `"done"` to stop the chain
- [ ] Change `_call_handler` to actually return the handler's return value (requires C change)
- [ ] Con: Requires modifying the VM's `_call_handler` implementation

#### Option C: Thread-Local Response State
- [ ] Use `_set_response_sent(conn_id)` built-in inside `res_send()`/`res_json()`
- [ ] Check `_is_response_sent(conn_id)` in middleware loop
- [ ] Pro: Minimal changes, works at the net layer
- [ ] Con: Adds coupling between response module and runtime

### Recommended: Option A ✅ IMPLEMENTED
Simplest to implement, fits the current architecture. Add `_response_sent()` built-in to check if `net.server_reply` was already called for a given `(server_id, conn_id)` pair.

### Implementation
- [x] Added `replied_conn_ids[]` tracker and `replied_count` to `VjNetServer` struct
- [x] Added `_net_response_sent(server_id, conn_id) -> bool` native in `vm_stdlib_net.c`
- [x] Added `_net_response_reset(server_id, conn_id) -> bool` native in `vm_stdlib_net.c`
- [x] Track replies in `native_net_server_reply()` — records conn_id after each `mg_http_reply()`
- [x] Updated `handle_request()` in `app.vj` to check `_net_response_sent()` after each middleware call
- [x] If middleware already sent response, `handle_request()` returns early (stops chain + route handler)

### Files Modified
- `src/vm/vm_stdlib_net.c` — Added response tracking and natives
- `stdlib/express/app.vj` — Middleware chain now checks `_net_response_sent()` after each call

---

## Priority
Fix Bug 1 first — it blocks comprehensive testing of the Express framework. Bug 2 is a correctness issue that can be worked around by careful middleware design.
