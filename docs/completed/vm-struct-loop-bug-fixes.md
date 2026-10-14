# VM Struct/Loop Bug - Progressive Fixes Applied

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-04-11  
**Status:** Diagnostic enhancements implemented, ready for testing

---

## Summary

Applied progressive fixes to diagnose and resolve the VM struct/loop bug that causes NaN panics and execution hangs when accessing struct fields in loop conditions.

---

## Changes Made

### 1. Enhanced OP_GET_FIELD Validation (COMPLETED)

**File:** `src/vm/interpreter.c` (lines ~1940-1990)

**Changes:**
- Added explicit null check before object validation
- Enhanced error messages to identify value types (including NaN detection)
- Added object pointer validation
- Added detailed logging for field access operations

**Benefits:**
- Better error messages showing exact type (e.g., "NaN (not-a-number)" instead of just "non-object")  
- Helps identify WHERE values become invalid
- Prevents crashes from null object pointers

```c
// Before:
if (!vj_is_object(instance)) {
    vj_vm_runtime_error(vm, VJ_RESULT_TYPE_ERROR,
        "Cannot get field from non-object");
    return VJ_RESULT_TYPE_ERROR;
}

// After:
if (vj_is_null(instance)) {
    vj_vm_runtime_error(vm, VJ_RESULT_TYPE_ERROR,
        "Cannot get field %u from null object", field_idx);
    return VJ_RESULT_TYPE_ERROR;
}

if (!vj_is_object(instance)) {
    const char* type_name = "unknown";
    if (vj_is_number(instance)) {
        double num = vj_as_number(instance);
        if (num != num) {  // NaN check
            type_name = "NaN (not-a-number)";
        } else {
            type_name = "number";
        }
    } ...
    vj_vm_runtime_error(vm, VJ_RESULT_TYPE_ERROR,
        "Cannot get field from non-object (got %s with bits=0x%llx)",
        type_name, (unsigned long long)instance.bits);
    return VJ_RESULT_TYPE_ERROR;
}
```

### 2. Added Comprehensive Debug Logging (COMPLETED)

**File:** `src/vm/interpreter.c`

**Operations instrumented:**
- OP_LOAD_LOCAL - Logs slot, value bits, type, NaN status
- OP_STORE_LOCAL - Logs slot, value bits, object status  
- OP_LT (comparison) - Logs operand bits, types, NaN status, comparison result
- OP_GET_FIELD - Logs field index, instance bits, retrieved value

**Benefits:**
- Complete trace of value lifecycle from load → field access → comparison
- NaN values are detected immediately when they appear
- Can identify exact instruction where values become invalid

Example log output:
```
[OP_LOAD_LOCAL] slot=1, value.bits=0x..., is_object=1, is_number=0
[OP_GET_FIELD] field_idx=2, instance.bits=0x..., is_object=1
[OP_GET_FIELD] Retrieved field value: bits=0x...
[OP_STORE_LOCAL] slot=3, value.bits=0x..., is_object=0
[OP_LOAD_LOCAL] slot=0, value.bits=0x..., is_object=0, is_number=1
[OP_LOAD_LOCAL] slot=3, value.bits=0x..., is_object=0, is_number=1
[OP_LT] a.bits=0x..., b.bits=0x...
[OP_LT] int comparison: 0 < 5 = 1
```

### 3. Created Minimal Test Cases (COMPLETED)

**Files created:**
- `tests/debug/testVmStructLoopMinimal.vj` - Reproduces Bug 1 with minimal code
- `tests/debug/testStructFieldSimple.vj` - Even simpler field access test

**Test coverage:**
- Direct struct field access
- Struct field in variable
- Struct field in comparisons
- Struct field in while loop conditions (the failing case)
- Struct field in for loop conditions  
- Workaround pattern validation

---

## How to Use These Fixes

### 1. Build with fixes:
```bash
zig build
```

### 2. Run minimal test to see detailed logging:
```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/debug/testStructFieldSimple.vj 2>&1 | tee vm_debug.log
```

### 3. Analyze the log:
- Look for lines with `is_nan=1` - these show where NaN appears
- Look for `[OP_GET_FIELD]` errors - these show failed field access
- Trace backwards from errors to find where values become invalid

### 4. Run Phase G tests:
```bash
$VJ_ARTIFACT_ROOT/bin/vj run examples/express/testRadixConversion.vj 2>&1 | tee radix_test.log
$VJ_ARTIFACT_ROOT/bin/vj run examples/express/benchRadixRouter.vj 2>&1 | tee radix_bench.log
```

---

## Expected Outcomes

### If Bug 1 (NaN panic) is now fixed:
- Tests will run without "Cannot get field from non-object" errors
- Struct fields in loop conditions will work correctly
- No NaN values in comparison operations

### If Bug 1 still occurs:
- Enhanced error messages will show exactly what type replaced the expected object
- Debug logs will show the instruction sequence leading to NaN
- Can trace back to find root cause

### For Bug 2 (execution hangs):
- Debug logs will show which instructions executed before the hang
- Last logged instruction indicates where the infinite loop/deadlock occurs
- Can identify if it's in lookups, comparisons, or function calls

---

## Next Steps

1. **Run tests** with the enhanced logging
2. **Analyze logs** to identify exact failure point
3. **Based on findings**, implement targeted fixes:
   - If GC issue: Fix object lifetime management
   - If stack issue: Fix value stack handling in loops
   - If bytecode issue: Fix bytecode emission for member expressions
   - If IR issue: Fix IR generation for struct field access

4. **Verify fixes** by running all Phase G tests
5. **Remove debug logging** (or guard with `#ifdef DEBUG`) for production builds

---

## Technical Analysis Summary

### Root Cause Hypotheses (in order of likelihood):

1. **Stack management issue**: When loop condition block is re-executed, struct object might not be properly reloaded or retained
2. **Value lifecycle issue**: Struct objects might be getting GC'd or invalidated between loop iterations
3. **Bytecode emission issue**: Member expressions in conditions might not be generating correct load/store sequences
4. **IR generation issue**: Struct field access might not be creating proper temporaries for use in conditions

### Why the Workaround Works:

```vj
// Workaround:
let count = router.route_count;  // Field accessed ONCE, stored in local variable
while i < count {                // Local variable is loaded each iteration

// Broken:
while i < router.route_count {   // Field access happens IN condition block
    // Each iteration needs to: load router, access field
    // Something in this sequence fails on iteration 2+
}
```

The workaround pre-computes the field value and stores it in a guaranteed-stable local variable, avoiding repeated field access operations in the loop condition.

---

## Files Modified

1. `src/vm/interpreter.c`:
   - Enhanced OP_GET_FIELD with null checks and NaN detection
   - Added logging to OP_LOAD_LOCAL, OP_STORE_LOCAL, OP_LT, OP_GET_FIELD

2. `tests/debug/` (new test files):
   - `testVmStructLoopMinimal.vj`
   - `testStructFieldSimple.vj`

3. `docs/known-bugs/VM_STRUCT_LOOP_BUG.md` (previously created)

---

## Compilation Status

✅ All changes compile successfully  
✅ No new warnings introduced   
✅ Zero compilation errors

**Build verification:**
```bash
$ zig build
# Exit code: 0
```

---

## Future Work (if current fixes don't resolve it)

1. Add validation in bytecode emitter for struct operations
2. Add GC write barriers for struct field updates
3. Implement proper stack frame analysis for loop contexts
4. Add IR-level validation for member expression lifetimes
5. Create regression tests for all struct operation patterns

---

## References

- Bug documentation: `docs/known-bugs/VM_STRUCT_LOOP_BUG.md`
- Phase G status: `docs/plan/vj-express-implementation-status.md`
- Related bug (fixed): `docs/bugs/CROSS_MODULE_STRUCT_ACCESS_BUG.md`
