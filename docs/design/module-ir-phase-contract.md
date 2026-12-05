# Module IR Phase Contract

<!-- VJ-DOC-SCOPE: current contributor contract; reviewed 2026-12-05 -->
> **Applicability:** Contributor-facing phase and reuse policy for the C++ compiler.

This document is the contributor-facing contract for the current Stage 9
module/import compilation model. The historical implementation snapshot is in
[module-ir-compilation-pipeline.md](module-ir-compilation-pipeline.md).

## Phase authority

[`module.hpp`](../../include/vj/module.hpp) owns the loader lifecycle
defined as:

- `parse -> semantic bind -> finalize`

It also owns the canonical cross-owner phase table,
and the module ownership/accessor policies. [`ir_builder.cpp`](../../src/ir/ir_builder.cpp)
owns top-level IR phase progression and per-module progress through globals,
local helpers, exported functions, and entry points. Phase setters assert
monotonic progression. Imported work is collected through a de-duplicated
module worklist; runtime initialization follows top-level declarations.

Later IR-stage ownership starts only after the module reaches loader-owned
finalize. The source tables and accessors are the authority for exact states
and allowed reuse; [`module.cpp`](../../src/module/module.cpp) implements
them, and [`test_module.cpp`](../../tests/module/test_module.cpp) covers the
ownership boundaries.

## Canonical Accessor Map

- ready imported-module discovery uses `module_loader_get_ready_module(...)`
- cached diagnostics and recovery use `module_loader_get_cached(...)` only for owner inspection, never for semantic or IR payload reuse
- later semantic/type lookup and imported-symbol lookup use `module_get_semantic_symbols_for_reuse(...)`
- later IR/module collection uses `module_get_ast_for_reuse(...)` for imported AST payload
- later IR/module collection uses `module_get_ir_symbol_table_for_reuse(...)` for imported IR-visible symbols
- errored cached-owner reporting uses `module_get_loader_owned_error(...)`

same-module and imported callback/function-ref lowering must reuse scheduled
module state instead of extending compilation on first reference. Do not
reintroduce compile-on-reference scheduling tails for same-module helpers,
exported functions, imported function refs, or imported entry points.

Imported support is currently entered from imported-function compilation.
Refactors may change that trigger while preserving the phase ordering, finalized
loader-owned reuse boundary, and accessor policy above.
