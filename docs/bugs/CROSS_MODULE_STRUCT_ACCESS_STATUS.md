# Cross-Module Struct Field Access Bug - Status

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical resolved status.** This record describes the April 2026 failure
> investigation. The current IR/module pipeline fixes cross-module struct field
> access; the evidence and regression commands are owned by `AGENTS.md`.
> Do not treat the state below as a current release blocker.

## Current Status

The bug has been traced to a complex interaction between module loading and semantic analysis phases.

## Root Cause

When the app.vj module is loaded:
1. The parser correctly parses `export struct App` and creates AST with 50 declarations
2. semantic_analyze is called on the app module
3. During semantic analysis, import statements are processed, triggering other modules to load
4. The app module's type resolution phase is never completed
5. As a result, struct fields are never populated (field_count=0)

## Evidence

- Parser output shows: `parse_export_decl: matched=struct, current_token=11` and `decl_parse returned type=2` (DECL_STRUCT)
- But type resolution shows: `struct_type_semantic=..., field_count=0`
- App module has 50 declarations but only ~18 are processed before analysis stops
- semantic_analyze returns 0 (false) for app module

## Module Loading Flow

```
Main program (2 imports)
    ↓
Import triggers app module loading
    ↓
app module semantic_analyze starts (50 declarations)
    ↓
Processes DECL_IMPORT statements
    ↓
Triggers net module loading
    ↓
net module semantic_analyze completes (18 declarations)
    ↓
net module type resolution runs
    ↓
[App module analysis never completes]
```

## Key Files

- `/Users/macbook/lab/vj/src/module/module.c` - Module loading, semantic_analyze call, semantic_symbol_table save
- `/Users/macbook/lab/vj/src/semantic/semantic_analyzer.c` - DECL_EXPORT handling in semantic_collect_decl and semantic_resolve_decl
- `/Users/macbook/lab/vj/src/ir/ir_builder.c` - IR building for struct literals

## Workaround

Use helper functions within the same module:

```vj
// In app.vj
export func app_get_env(app: App) -> string {
    return app.env;  // Works within same module
}
```

## Fix Status

PARTIAL FIX:
- Added DECL_EXPORT case in semantic_collect_decl ✓
- Added DECL_EXPORT case in semantic_resolve_decl ✓
- Added semantic_symbol_table save in module.c ✓

REMAINING:
- App module's type resolution phase is not completing
- Struct fields not being populated during module semantic analysis
- Complex module loading order/type resolution interaction

## Next Steps

Need to investigate:
1. Why app module's semantic_analyze is not completing
2. Why type resolution phase is being skipped or interrupted for app module
3. Whether there's a circular dependency issue with app module imports
