# VM Struct/Loop Bug

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical incident record.** This April 2026 report is not a current
> release-blocker authority and must not be treated as an active P0 without a
> reproduction against the current C++20 pipeline. If reproduced, open a new
> issue with the exact source, command, target, observed output, and current
> commit rather than reviving the status below.

**Created:** 2026-04-11  
**Status:** ⛔ CRITICAL BLOCKER - Blocks all Phase G testing and future development  
**Category:** Runtime / VM Bug  
**Severity:** Critical

---

## Summary

The VJ VM has critical bugs when handling struct field access in loop conditions and complex struct operations, causing NaN panics and execution hangs. This blocks runtime testing for all Phase G performance optimizations and prevents new feature development.

---

## Bug 1: Struct Field Access in Loop Conditions Produces NaN

### Symptom

Using a struct field directly in a loop condition causes runtime panic:

```
thread 18516905 panic: nan is outside the range of representable values of type 'int'
```

### Example Code

```vj
// In stdlib/express/radixRouter.vj
export func router_to_radix(router: Router) -> RadixTree {
    let tree = radix_new();
    let i = 0;
    
    // ❌ THIS CAUSES NaN PANIC:
    while i < router.route_count {
        // ... loop body ...
        i = i + 1;
    }
    
    return tree;
}
```

### Stack Trace

```
Panic occurred at:
  native_json_array_get (src/vm/vm_stdlib_json.c:483)
    ↓ (casting NaN to int fails)
  _json_array_get (called from VJ code)
    ↓
  router_to_radix (stdlib/express/radixRouter.vj)
    ↓
  run_benchmarks (examples/express/benchRadixRouter.vj)
```

### Root Cause

When `router.route_count` is accessed in a loop condition:
1. The IR builder or VM evaluates the struct field access
2. For unknown reasons, the result is NaN instead of the integer value
3. This NaN propagates to array indexing operations (`routes[i]`)
4. `native_json_array_get` tries to cast NaN to int, triggering panic

**Affected Components:**
- IR Builder (`src/ir/ir_builder.c`) - struct field expression translation
- Semantic Analyzer (`src/semantic/`) - struct field resolution
- VM Interpreter (`src/vm/interpreter.c`) - struct field evaluation at runtime

### Workaround

Store the struct field in a local variable before the loop:

```vj
// ✅ WORKAROUND:
export func router_to_radix(router: Router) -> RadixTree {
    let tree = radix_new();
    let count = router.route_count;  // Extract field to local variable
    
    if count <= 0 {                   // Safety check
        return tree;
    }
    
    let i = 0;
    while i < count {                 // Use local variable
        // ... loop body ...
        i = i + 1;
    }
    
    return tree;
}
```

**Status:** ✅ Workaround prevents NaN panic, but execution still hangs (see Bug 2)

### Affected Files

- `stdlib/express/radixRouter.vj` (lines 427-445, router_to_radix function)

---

## Bug 2: Complex Struct Operations Cause Execution Hangs

### Symptom

Programs with complex combinations of struct operations hang indefinitely during execution:
- No error output
- No panic message
- Process hangs and must be killed with Ctrl+C

### Example Code

```vj
// In examples/express/benchRadixRouter.vj
func run_benchmarks() {
    // ❌ ORIGINAL (hangs):
    let counts = [10, 50, 100];
    for i in 0..3 {
        let count = counts[i];
        let router = create_router(count);
        let tree = router_to_radix(router);  // Accesses router.route_count
        benchmark_searches(router, tree, count);
    }
}
```

### Workaround Attempts

**Attempt 1:** Replace array indexing with explicit if-blocks:

```vj
// ⚠️ STILL HANGS:
func run_benchmarks() {
    for i in 0..3 {
        let count = 10;
        if i == 1 { count = 50; }
        if i == 2 { count = 100; }
        
        let router = create_router(count);
        let tree = router_to_radix(router);
        benchmark_searches(router, tree, count);
    }
}
```

**Attempt 2:** Reduce test scope:

```vj
// ⚠️ STILL HANGS:
func run_benchmarks() {
    // Reduced from 6 tests to 3
    // Reduced from 1000 iterations to 100
    for i in 0..3 {
        let count = 10;
        if i == 1 { count = 50; }
        if i == 2 { count = 100; }
        
        let router = create_router(count);
        let tree = router_to_radix(router);
        benchmark_searches(router, tree, count);
    }
}
```

**Status:** ⚠️ All workarounds still result in execution hangs

### Root Cause (Suspected)

The VM cannot handle the combination of:
1. Loop constructs (for loops, while loops)
2. Struct field access (router.route_count, router.routes)
3. Function calls returning structs (create_router, router_to_radix)
4. Array/JSON operations (accessing route data)

One or more of these operations causes the VM to enter an infinite loop or deadlock state.

**Likely Components:**
- VM Interpreter (`src/vm/interpreter.c`) - execution loop
- IR Builder (`src/ir/ir_builder.c`) - struct literal translation
- Bytecode Emitter (`src/codegen/bytecode_emitter.c`) - struct operation bytecode

### Affected Files

- `examples/express/benchRadixRouter.vj` (run_benchmarks function)
- `examples/express/testRadixConversion.vj` (compiles but runtime untested)
- `examples/express/testHttpsSimple.vj` (compiles but runtime untested)

---

## Impact

### Phase G (Performance) - Completely Blocked

✅ **Code Complete:** All 855 lines implemented and compiling  
❌ **Runtime Blocked:** Cannot execute tests or benchmarks

| Feature | Lines | Build Status | Runtime Status |
|---------|-------|--------------|----------------|
| Radix Tree Router | 450 | ✅ Compiles | ❌ Hangs |
| Keep-Alive Pooling | 185 | ✅ Compiles | ❌ Hangs |
| HTTPS/TLS Support | 220 | ✅ Compiles | ❌ Hangs |

**Consequences:**
- ❌ Cannot validate O(log n) vs O(n) performance claims
- ❌ Cannot measure actual speedup (expected 2-50x)
- ❌ Cannot test HTTPS/TLS functionality end-to-end
- ❌ Cannot verify keep-alive connection pooling works
- ❌ Cannot run any performance benchmarks

### Future Development - Blocked

⛔ **NEW FEATURE WORK MUST STOP** until VM is fixed.

**Blocked Work:**
- Phase H (future enhancements)
- Backlog items (regex routes, CSP builder, rate limiting, gzip)
- Any new Express features
- Any code using struct operations in loops

**Rationale:** If Phase G code cannot execute, more complex features will also fail.

---

## Build Status

Despite runtime issues, all code compiles successfully:

```bash
$ zig build
# Exit code: 0
# Warnings: 95 (all non-critical unused variable warnings)
# Errors: 0
```

**Warnings Breakdown:**
- 4 in `examples/express/benchRadixRouter.vj` (unused benchmark results: r1, r2, r3, counts)
- 91 in stdlib files (unused library exports - expected)

All warnings are expected and non-blocking.

---

## Required Fixes

### Priority 1: Fix Struct Field Access in Loop Conditions

**Location:** `src/semantic/` or `src/ir/ir_builder.c` or `src/vm/interpreter.c`

**Action Items:**
1. Trace struct field access evaluation in loop conditions
2. Identify where NaN value is introduced
3. Fix evaluation to return actual integer value
4. Add regression test for struct fields in loop conditions

**Test Case:**
```vj
struct Counter {
    value: int
}

func test_struct_loop() {
    let counter = Counter { value: 10 };
    let i = 0;
    while i < counter.value {  // Should work, currently NaN
        println(i);
        i = i + 1;
    }
}
```

### Priority 2: Fix Complex Struct Operation Hangs

**Location:** `src/vm/interpreter.c` or `src/ir/ir_builder.c`

**Action Items:**
1. Add debug logging to VM execution loop
2. Identify which bytecode instruction causes infinite loop
3. Fix instruction implementation or IR generation
4. Add regression test for complex struct operations

**Test Case:**
```vj
struct Data {
    count: int
}

func create_data(n: int) -> Data {
    return Data { count: n };
}

func test_complex_ops() {
    for i in 0..3 {
        let data = create_data(i * 10);
        let n = data.count;
        println(n);  // Should print 0, 10, 20
    }
}
```

### Priority 3: Add VM Regression Tests

**Location:** `tests/vm/` or `tests/integration/`

**Required Tests:**
- Struct field access in while loops
- Struct field access in for loops
- Struct field access in if conditions
- Functions returning structs used in loops
- Complex struct operations (multiple fields, nested access)
- Cross-module struct field access in loops (related to CROSS_MODULE_STRUCT_ACCESS_BUG.md)

---

## Related Documentation

- [CROSS_MODULE_STRUCT_ACCESS_BUG.md](../bugs/CROSS_MODULE_STRUCT_ACCESS_BUG.md) - Related struct access bug (RESOLVED)
- [vj-express-implementation-status.md](../plan/vj-express-implementation-status.md) - Phase G status
- [phase-g1-radix-router-completion-summary.md](../completed/phase-g1-radix-router-completion-summary.md) - G1 details
- [phase-g3-tls-completion-summary.md](../completed/phase-g3-tls-completion-summary.md) - G3 details

---

## Timeline

- **2026-04-11:** Bug discovered during Phase G testing
- **2026-04-11:** Workarounds applied, execution still hangs
- **2026-04-11:** Status document updated, development blocked
- **2026-04-11:** This documentation created

---

## Workaround Pattern (For Future Reference)

Until VM is fixed, developers must follow this pattern:

```vj
// ❌ AVOID:
while i < obj.field {
    // ... loop body ...
}

// ✅ USE INSTEAD:
let limit = obj.field;  // Extract to local variable
if limit <= 0 {         // Add safety check
    return default_value;
}
while i < limit {       // Use local variable
    // ... loop body ...
}
```

**Note:** This workaround only prevents NaN panics. Execution may still hang due to Bug 2.
