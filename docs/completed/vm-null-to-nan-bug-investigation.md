# VM Null-to-NaN Bug Investigation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Truth-Source Status**: Historical archive only. This document preserves pre-GA implementation context, including historical VJ `snake_case` snippet names, and is not current VJ naming guidance. Use `docs/project/RELEASE.md` for Stage 9 release truth and `docs/standards/vj-style-guide.md` for the current VJ naming contract.

**Date**: 2026-04-11
**Priority**: Critical - Blocks VJ Express Phase G runtime testing
**Status**: Partially Mitigated - Validation added, root cause identified but not fully fixed

## Summary

The VJ VM has a critical bug where NULL values are being interpreted as NaN (Not-a-Number) when used in numeric contexts, causing panics and undefined behavior. This blocks runtime testing of VJ Express Phase G implementation.

## Symptoms

1. **Panic**: `nan is outside the range of representable values of type 'int'` when casting NaN to int
2. **Stack trace** points to `native_json_array_get` → `vj_as_number(args[1])` → `(int)NaN`
3. **Runtime error**: Array access with NULL index instead of numeric index

## Root Cause Analysis

### Value Representation Issue

VJ uses NaN-boxing for value representation:
- **QNAN mask**: `0x7FF8000000000000` (IEEE 754 quiet NaN)
- **VJ_TAG_NULL**: `0` (shifted by 48 bits)
- **NULL value**: `QNAN | (VJ_TAG_NULL << TAG_SHIFT)` = `0x7FF8000000000000`

**THE BUG**: NULL and IEEE 754 NaN have **identical bit patterns**.

When `vj_as_number(v)` is called on a NULL value:
```c
static inline double vj_as_number(VjValue v) {
    if (vj_is_int(v)) {
        return (double)vj_as_int(v);
    }
    return v.as_double;  // 0x7FF8000000000000 interpreted as IEEE 754 double = NaN
}
```

### Variable Initialization Failure

Investigation revealed:
1. Local variables are initialized to NULL in `vj_stack_push_frame()` (src/vm/stack.c:275-280)
2. IR builder generates `IR_ALLOCA` + `IR_STORE` for `let i = 0;`
3. Bytecode emitter emits corresponding bytecode
4. **However**, in complex functions (especially with imported modules), some variables remain NULL at runtime

**Simple case** (`tests/debug/testVarInitSimple.vj`): ✅ Works correctly  
**Complex case** (`stdlib/express/radixRouter.vj:router_to_radix`): ❌  Fails - variable `i` is NULL

## Mitigation Applied

### 1. Validation in `native_json_array_get`

**File**: `src/vm/vm_stdlib_json.c`

Added null-check before numeric conversion:
```c
if (!vj_is_number(args[1])) {
    fprintf(stderr, "[_json_array_get ERROR] Index argument is not a number: bits=0x%llx, is_null=%d\n",
            (unsigned long long)args[1].bits, vj_is_null(args[1]));
    return vj_value_string(vj_string_new("", 0));
}
```

**Effect**: Prevents panic, returns empty string, logs diagnostic info

### 2. Enhanced Diagnostics

**Files**: `src/vm/interpreter.c`, `docs/completed/vm-struct-loop-bug-fixes.md`

- Added comprehensive logging to `OP_LOAD_LOCAL`, `OP_STORE_LOCAL`, `OP_LT`, `OP_GET_FIELD`
- Created minimal test cases for reproduction
- Documented failure patterns

## Test Results

### ✅ Simple Variable Initialization Test
```vj
func test_var_init() {
    let i = 0;
    let result = _json_array_get("[]", i);  // Works!
}
```
**Result**: PASS - Variable correctly initialized to 0

### ❌ Complex Router Conversion Test
```vj
export func router_to_radix(router: Router) -> RadixTree {
    let tree = radix_tree_new();
    let count = router.route_count;
    let i = 0;  // This remains NULL at runtime!
    while i < count {
        let route = _json_array_get(router.routes, i);  // Error: i is NULL
        // ...
    }
}
```
**Result**: FAIL - Variable `i` is NULL, triggers validation error

**Log Output**:
```
[_json_array_get ERROR] Index argument is not a number: bits=0x7ff8000000000000, is_null=1
```

## Analysis

### Why Simple Test Works

- Single function, no imports
- Direct variable initialization
- IR → Bytecode translation straightforward

### Why Complex Test Fails

Hypothesis (requires further investigation):
1. **Cross-module compilation complexity**: `router_to_radix` imports structs/functions from `./stdlib/express/router.vj`
2. **Symbol table switching**: `ir_builder_build_function` uses `symbols_to_use=0x...` (module's symbol table)
3. **Local variable mapping**: `get_or_create_local()` might not correctly map variables across symbol table boundaries
4. **IR optimization**: Some STORE instructions might be optimized away or not emitted correctly

### Key Evidence from Bytecode Emission

Debug logs showed:
```
[BC DEBUG] IR_ALLOCA: allocated slot for result=0x7fca...
[BC DEBUG] IR_STORE: value=0x7fca... (kind=1), dest=0x7fca... (kind=1)
```

- IR_ALLOCA and IR_STORE *are* being emitted
- But runtime shows NULL anyway

**Potential issue**: The STORE value might have wrong kind (kind=1 instead of kind=2 for constants)?

## Recommended Fixes

### Short-term (Workaround)

Store struct fields in local variables before loops:
```vj
// ❌ Don't do this (triggers bug):
while i < router.route_count { ... }

// ✅ Do this instead:
let count = router.route_count;
while i < count { ... }
```

### Medium-term (Proper Fix Needed)

**File**: `src/codegen/bytecode_emitter.c`

Options:
1. **Emit explicit initialization**: After `IR_ALLOCA`, emit `BC_CONST_I8 0` + `BC_STORE_LOCAL` for numeric variables
2. **Fix value kind detection**:  Ensure constants are properly identified in emit_load_value
3. **Validate IR correctness**: Add assertions that values being stored are actually constants when expected

### Long-term (Architecture Improvement)

**File**: `include/vj/value.hpp`

Fix NaN-boxing design to distinguish NULL from NaN:
```c
// Option 1: Use non-zero tag for NULL
VJ_TAG_NULL = 1,  // Not 0!
VJ_TAG_BOOL = 2,  // Shift all other tags

// Option 2: Reserve QNAN for actual NaN, use different pattern for NULL
#define VJ_NULL ((uint64_t)0x7FF9000000000000)  // Different from QNAN
```

## Impact Assessment

### Blocked Features
- ✅ VJ Express Phase G (code complete, runtime blocked)
- ✅ Benchmarks using array/struct combinations
- ✅ Any code with loops iterating over struct fields

### Working Features
- ✅ Simple variable initialization
- ✅ Basic struct operations without loops
- ✅ Compilation and IR generation

## Files Modified

### Permanent Changes
1. `src/vm/vm_stdlib_json.c` - Added validation (KEEP)
2. `tests/debug/testVarInitSimple.vj` - Test case (KEEP)
3. `tests/debug/testVmStructLoopMinimal.vj` - Test case (existing, KEEP)

### Temporary/Diagnostic Changes (Removed)
1. `src/codegen/bytecode_emitter.c` - Debug logging (REMOVED)
2. `src/vm/interpreter.c` - Debug logging (KEEP for now - useful)

## Next Steps

1. **Immediate**: Use workaround pattern in VJ Express code
2. **This Week**: Deep-dive into bytecode emitter's `emit_load_value()` to find why constants aren't loading correctly
3. **Next Sprint**: Redesign NaN-boxing to separate NULL from NaN
4. **Future**: Add comprehensive variable initialization tests across all contexts

## References

- `docs/known-bugs/VM_STRUCT_LOOP_BUG.md` - Original bug report
- `docs/completed/vm-struct-loop-bug-fixes.md` - Diagnostic fixes applied
- `docs/plan/vj-express-implementation-status.md` - Phase G status
- `include/vj/value.hpp` - NaN-boxing implementation
- `src/vm/stack.c:252-300` - Stack frame initialization
- `src/codegen/bytecode_emitter.c:601-604` - IR_ALLOCA handling

---

**Investigation Duration**: ~2 hours  
**Commits Required**: 2 (validation fix + test cases)  
**Risk Level**: HIGH - Core VM issue affecting all numeric operations
