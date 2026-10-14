# Cross-Module Struct Field Access Bug

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical resolved issue.** This April 2026 investigation is retained for
> root-cause history. Cross-module struct field access is fixed in the current
> IR/module pipeline; do not use the workaround below or treat this record as
> an open release blocker. Current regression commands are documented in
> `AGENTS.md` and include `tests/bugs/testCrossModuleStructAccess.vj`,
> `tests/bugs/testCrossModuleStructAccess.vj`, and
> `tests/express/testNewFeatures.vj`.

**Historical status**: Known Issue - Required Semantic Analyzer Fix

**Symptom**: When a struct is returned from a function in an imported module, attempting to access its fields results in runtime error: "Cannot get field from non-object".

**Example**:
```vj
// In stdlib/express/app.vj
export func app_create() -> App {
    return App {
        router: router_new(),
        // ... 12 fields total
    };
}

// In test file
import { app_create } from "express/app";
let app = app_create();
let env = app.env;  // Error: Cannot get field from non-object
```

**Root Cause**: Struct definitions are NOT being added to the symbol table during semantic analysis. When app.vj is semantically analyzed for the purpose of compiling imported functions:

- Imported structs (Router, Request, Response) ARE in the symbol table
- Locally-defined structs (App) are NOT in the symbol table
- The symbol table lookup for "App" returns NULL

**Technical Details**:
- The semantic symbol table for app.vj contains:
  - `Router` (kind=6 = SYMBOL_STRUCT) - imported
  - `Request` (kind=6 = SYMBOL_STRUCT) - imported
  - `Response` (kind=6 = SYMBOL_STRUCT) - imported
  - `app` (kind=0 = SYMBOL_VARIABLE) - not the struct
- But NO "App" key (SYMBOL_STRUCT)
- During IR building, `translate_struct_literal` looks up "App" in the symbol table and fails
- This causes the IR builder to return NULL, and the struct literal is not compiled

**Workaround**: Helper functions in the same module as the struct definition:
```vj
// In stdlib/express/app.vj
export func app_get_env(app: App) -> string {
    return app.env;  // Works within same module
}

// In test file
import { app_create, app_get_env } from "express/app";
let app = app_create();
let env = app_get_env(app);  // Works via helper
```

**Required Fix**: Fix the semantic analyzer to properly register struct definitions in the symbol table. The issue is in how struct definitions (DECL_STRUCT with DECL_EXPORT) are processed during semantic analysis.

**Files Involved**:
- `src/semantic/semantic_analyzer.c` - Struct definition processing
- `src/semantic/resolver.c` - Symbol registration
- `src/module/module.c` - Module loading and symbol table management
- `src/main.c` (lines 1011, 1075, 1733) - Symbol table assignment

**Investigation Notes**:
- The issue is specific to locally-defined structs in the module being imported
- Imported structs (from other modules) ARE in the symbol table
- The symbol table's global scope is correctly set (type=0, parent=NULL)
- The App struct definition exists in the AST but is not in the symbol table
- This suggests struct definitions are being skipped during symbol table building

**Related Issues**:
- Bytecode emission limit (256 local variables) - Fixed by increasing to 4096
- Module context switching in interpreter - Fixed by updating vm->current_module on call/return
