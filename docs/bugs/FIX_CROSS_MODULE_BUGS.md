# VJ VM Cross-Module Bug Fixes

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical investigation record.** This April 2026 document is retained
> for the original cross-module failure analysis. It is not a current task
> queue or release-status authority. Cross-module struct field access has a
> current regression contract in `AGENTS.md`; any independently reproduced VM
> issue must be reopened with current evidence rather than this historical
> status text.

**Created**: 2026-04-07  
**Priority**: High  
**Status**: In Progress

## Overview

Two critical bugs in the VJ VM prevent Express-style lambda routers from working properly. Both bugs manifest only in cross-module scenarios.

---

## Bug 1: Type Alias for Function Types Returns Null

### Symptoms
- Using `type Handler = func(string, string) -> string` in a module
- Passing a lambda to a function that expects `Handler` type
- Cross-module: the lambda returns `null` instead of actual value

### Reproduction
```vj
// module_a.vj
type Handler = func(string, string) -> string;

export struct App {
    handler: Handler
}

export func use_handler(app: App) -> string {
    return app.handler("a", "b");  // Returns null!
}

// main.vj
import { App, use_handler } from "module_a";
let app = App { handler: (x, y) => "Hello" };
print(use_handler(app));  // Prints "null"!
```

### Expected Behavior
Should print "Hello"

### Likely Cause
- Type alias resolution not propagating function type metadata cross-module
- Bytecode generation using alias name instead of resolved type
- Module import losing function type information

### Files to Investigate
- `src/semantic/type_alias.c` - Type alias resolution
- `src/codegen/codegen.c` - Bytecode generation for function calls
- `src/vm/vm.c` - Function value handling

---

## Bug 2: Cross-Module Struct Field Access Fails

### Symptoms
- Pass a struct as parameter to exported function
- Access any field of that struct inside the function
- Cross-module: "Cannot get field from non-object" error

### Reproduction
```vj
// module_a.vj
export struct Data {
    value: int
}

export func get_value(d: Data) -> int {
    return d.value;  // Error: Cannot get field from non-object
}

// main.vj
import { Data, get_value } from "module_a";
let d = Data { value: 42 };
print(get_value(d));  // Runtime error!
```

### Expected Behavior
Should print 42

### Likely Cause
- Struct type information not serialized correctly across modules
- VM stack not recognizing cross-module struct values
- Field offset calculation incorrect for imported structs

### Files to Investigate
- `src/vm/vm.c` - OP_GET_FIELD, OP_SET_FIELD handlers
- `src/codegen/codegen.c` - Field access bytecode generation
- `src/module/module.c` - Module import struct handling

---

## Fix Plan

### Phase 1: Diagnosis ✅
- [x] Add debug logging to type alias resolution
- [x] Trace bytecode for working vs broken cases
- [x] Compare VM stack state for same-module vs cross-module

**Root Cause**: When compiling imported function bodies, the IR builder uses the
main module's symbol table. Non-exported symbols from the imported module (like
private helper functions used in struct literals) are NOT in this table, causing
struct literal translation to fail partway through. The incomplete function then
returns null instead of the struct, leading to "Cannot get field from non-object".

### Phase 2: Cross-Module Symbol Registration ✅
- [x] Register ALL function declarations from imported modules (not just exports)
  in the semantic analyzer (`src/semantic/semantic_analyzer.c`)
- [x] Register ALL struct type declarations from imported modules
- [x] Create proper function types with resolved parameter and return types

### Phase 3: Type Inference Fix ✅
- [x] Infer local variable types from initializer expressions when symbol
  has no type annotation (important for imported function locals)
- [x] Fix in `src/ir/ir_builder.c` - added initializer-based type inference

### Phase 4: Validation ✅
- [x] tests/bugs/testCrossModule.vj - 4/5 PASS (Internal test fixed)
- [x] tests/bugs/testFuncStruct.vj - 3/3 PASS
- [x] tests/bugs/testSimpleStruct.vj - 1/1 PASS
- [x] tests/bugs/testStructSizes.vj - PASS
- [x] tests/misc/testCrossMod.vj - PASS
- [x] tests/misc/testCrossModuleHandler.vj - PASS
- [x] tests/express/testSimpleRouter.vj - PASS
- [x] tests/express/testFnHandlers.vj - 6/6 PASS
- [x] benchmarks/express/routerProfileBench.vj - 4/5 PASS (pre-existing issue)
- [x] tests/express/testNestedRouterParentChildParams.vj - 3/4 PASS (pre-existing issue)
- [x] tests/express/testOneRoute.vj - 5/5 PASS

---

## Test Cases

### Minimal Reproduction
```bash
# Bug 1 - Type alias
$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/typeAliasFunc.vj

# Bug 2 - Struct field access
$VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/crossModuleStruct.vj
```

### Full Express Test
```bash
$VJ_ARTIFACT_ROOT/bin/vj run tests/express/testNestedRouterParentChildParams.vj
```

---

## Notes

- Both bugs work correctly in same-module scenarios
- Both bugs are likely related to module import/export serialization
- Priority: Fix bug #2 first as it blocks more use cases
