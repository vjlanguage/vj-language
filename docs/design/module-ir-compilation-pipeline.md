# Module IR Compilation Pipeline

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This document records the **current actual** module and IR compilation flow in VJ.

It is not the target architecture. It is the source-of-truth snapshot we need before
finishing Workstream 2 in `stage9-ga-launch-gate.md`.

For the contributor-facing ordering contract that new changes should preserve, see
[module-ir-phase-contract.md](module-ir-phase-contract.md).

## Current Pipeline

### 1. Parse CLI entry files

`src/main.cpp` first parses the CLI-provided source files into `all_asts[]`.

At this point:

- only the directly requested files are in the build list
- imported modules are not yet part of `total_modules`
- parse errors stop the build before semantic analysis

### 2. Semantic analysis of CLI entry files

For each CLI file, `main.cpp` creates a fresh `SemanticAnalyzer` and runs
`semantic_analyze()`.

Important current behavior:

- builtins are registered per analyzer
- when multiple CLI files are passed, top-level declarations are cross-registered
  into each analyzer as a backward-compat multi-file mode
- import declarations trigger `module_loader_load()`

### 3. Module loader parse + analyze imported modules eagerly

Inside `src/module/module.cpp`, `module_loader_load()`:

- resolves the import path
- creates a `VJModule`
- parses the imported file
- creates a semantic analyzer for that module
- runs `semantic_analyze()` immediately
- stores `module->semantic_symbol_table`
- caches the loaded module by `resolved_path`

So imported modules are not just parsed during semantic analysis. They are also
semantically analyzed at load time and cached with symbol-table state.

### 4. Main build registers the CLI root and collects ready imported modules

After CLI semantic analysis finishes, `main.cpp` registers each CLI root through
`module_loader_register_cli_module(...)` and then discovers imported modules
through the loader-owned ready-module lane.

- CLI entry paths and imported module paths now converge on the same canonical
  cache-key normalization path
- later build discovery uses finalized loader-owned module reuse accessors
  instead of reading raw cached fields
- discovered imported modules are collected in canonical resolved-path order
  through `module_loader_collect_ready_modules(...)`

Current improvement:

- discovered imported modules now reuse the loader-owned module semantic state
  instead of creating a second quick semantic pass in `main.cpp`
- CLI entry files now enter the same loader-owned finalized state machine instead
  of living on a separate pre-IR ownership lane
- later consumers now have one explicit accessor policy instead of raw cached-field
  reuse: discovery uses `module_loader_get_ready_module(...)`, imported semantic
  lookup uses `module_get_semantic_symbols_for_reuse(...)`, imported AST reuse
  uses `module_get_ast_for_reuse(...)`, imported IR symbol reuse uses
  `module_get_ir_symbol_table_for_reuse(...)`, and errored-owner reporting uses
  `module_get_loader_owned_error(...)`

This reduces duplicate semantic ownership for imported modules, but the overall lifecycle
is still not yet a formal explicit module pipeline.

### 5. IR build starts per module

In Phase 3, `main.cpp` creates one `IRBuilder` per module in `all_paths[]` and calls:

`ir_builder_build_program(builder, ast, symbol_table, module_loader)`

This happens for:

- original CLI files
- imported modules discovered from loader cache

### 6. Imported scheduling is compiled before local declarations

Inside `src/ir/ir_builder.cpp`, `ir_builder_build_program()` currently does:

1. clear per-builder imported-module support tracking
2. collect imported function symbols from the active symbol table
3. sort them deterministically by module path, source location, and symbol name
4. compile imported scheduling first
5. compile local declarations in declaration order

This ordering is important because many entry modules reference imported functions directly.

### 7. Imported function compilation also pulls module support

When imported scheduling is about to lower one imported entry point,
`compile_imported_func()`:

- finds the original loaded module from the module loader cache
- switches to that module's semantic symbol table when available
- compiles module support first via `ir_compile_module_support()`

Current definition of "module support":

- global variables declared in that module
- module-local helper functions needed by imported entry points
- exported top-level entry points for that module

Current fence:

- globals, local helpers, and exported functions are emitted through separate helper paths
- "local helper" is now treated explicitly as a non-exported, non-`main` top-level function
- exported entry points are precompiled once through an explicit exported-function phase before
  later imported-entry scheduling drains the worklist
- same-module helpers, exported functions, imported function refs, and namespace
  function refs now reuse this scheduled state instead of compiling on first reference

This support state is now tracked per `IRBuilder`, not through a file-static process cache.

### 8. Transitive imported functions now flow through a worklist

After compiling one imported function, the builder appends that module's imported
functions into an explicit worklist and continues draining the queue.

Current improvement:

- the recursive walk is now deterministic
- it no longer depends on raw `unordered_map` iteration order from symbol tables
- the traversal is now encoded as a queue-style worklist instead of direct self-recursion
- queued imported-function symbols are de-duplicated so transitive imports do not re-expand indefinitely
- circular-import failures now propagate the real loader message into semantic diagnostics
- later callback/function-ref/member-call lowering now consumes the same scheduled
  imported owner path instead of extending the schedule opportunistically

### 9. Runtime init now uses a dedicated module entry

When runtime initialization is needed, IR build now emits `__vj_init` instead of
creating a second synthetic `main`.

Current behavior:

- imported-module globals with initializers are recorded as pending runtime init work
- `__vj_init` performs those stores first
- top-level statements run inside `__vj_init`
- if a module has a user-defined `main` and **no** top-level statements, `__vj_init`
  calls `main()` explicitly
- the VM prefers `__vj_init` as the entry point and falls back to `main`

This prevents name collisions between synthetic init logic and user-defined `main`.

### 10. Local declarations then compile in AST order

After imported functions are handled, the current module compiles:

- direct `DECL_FUNCTION`
- struct inline methods
- global variables
- exported wrapped declarations
- synthetic `main` init when required

This part is already mostly AST-order driven.

Recent implementation cleanup:

- `ir_builder_build_program()` now delegates these boundaries through dedicated helpers
  instead of carrying the whole lifecycle inline:
  - imported function compilation
  - top-level declaration emission
  - pending imported-module global initialization
  - current-program global initialization
  - runtime init emission

## Current Risks Still Present

- CLI entry files and imported modules still do not share one explicit module-state object
- module support, imported functions, and local/export declarations are still split across helper paths rather than one canonical per-module state machine
- CLI multi-file compatibility mode still injects declarations outside the import system

The current pipeline is deterministic, but it is still transitional:

- imported scheduling still begins from discovered imported symbols rather than a
  fully module-driven planner
- phase ownership is explicit enough for correctness, but not yet collapsed into
  one single per-module state-machine implementation

## What Changed In This Iteration

The 2026-06-19 stability fix moved two critical pieces toward deterministic behavior:

- imported function compilation no longer depends on raw `symbol_table_foreach()` order
- imported module support tracking is now owned by `IRBuilder` instead of a file-static 32-entry cache
- imported modules discovered by `main.cpp` no longer receive a second semantic-analysis pass

These changes were enough to move:

- `tests/express/testIntegration.vj` from repeated-loop failure to `pass:100`
- `tests/express/testCrossModuleFix.vj` from repeated-loop failure to `pass:100`
- `tests/module/workstream2/testModuleGlobalImport.vj` from runtime failure to `pass:100`
- circular-import semantic diagnostics to a stable explicit regression test

while keeping:

- `zig build test-w15-backend` green at `70/70`
- `zig build test-module` green

## Next Architecture Step

The next Workstream 2 step should be to finish collapsing the remaining helper
paths into one explicit per-module compile lifecycle:

1. parse
2. semantic bind
3. register globals
4. compile local helpers
5. compile exported functions
6. compile imported entry points
7. finalize module IR

That change should happen after this document is used to align the actual current flow.
