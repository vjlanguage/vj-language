# Module IR Phase Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Purpose

This document is the contributor-facing contract for the current Stage 9
module/import compilation model.

It does **not** describe every historical detail of the pipeline.
That implementation snapshot stays in
[module-ir-compilation-pipeline.md](module-ir-compilation-pipeline.md).

When contributor docs, release docs, and code comments need one concise
module/import model, route them here and keep this file aligned with
`include/vj/module.hpp`.

## Canonical Top-Level Phases

For one module build, contributors should think in this order:

1. `parse`
2. `semantic bind`
3. `globals`
4. `local helper IR`
5. `exported function IR`
6. `imported entry-point IR`
6. `runtime init / finalize`

The loader-owned pre-IR contract is fixed in `include/vj/module.hpp` as:

- `parse -> semantic bind -> finalize`

Today, phases `1` and `2` are owned by the module loader and CLI registration
lane (`module_loader_load(...)` and `module_loader_register_cli_module(...)`).
Later IR-stage ownership begins only after a module has reached that finalized
loader-owned state.

Inside `IRBuilder`, the practical contract is:

1. imported scheduling starts from already-known imported symbols, not from
   incidental first-call discovery
2. imported module support may emit globals, local helpers, and exported
   functions before an imported entry point is lowered
3. current-module top-level declarations emit after imported scheduling support
   is settled
4. runtime init emits only after top-level declarations are done
5. no later step may re-enter an earlier top-level phase

## Current Enforced Rules

These are the rules now encoded in `src/ir/ir_builder.cpp`:

- top-level IR build advances through a monotonic `IRProgramPhase`
- imported modules now also advance through a monotonic module-local phase marker for:
  - globals
  - local helpers
  - exported functions
  - imported entry points
- imported-function scheduling enters before current-module top-level declaration emission
- runtime init cannot emit before top-level declarations complete
- finalization cannot happen before either:
  - top-level declarations complete, or
  - runtime init completes when runtime init is required
- imported-module support is split explicitly into:
  - globals
  - local helpers
- imported-module support now also precompiles exported top-level entry points through
  an explicit exported-function phase before imported entry-point scheduling continues
- local helpers are fenced to non-exported, non-`main` top-level functions
- transitive imported-function scheduling is worklist-driven and de-duplicated
- imported entry-point IR for one module cannot be emitted before that module has completed
  globals, local-helper support, and exported-function support
- same-module and imported callback/function-ref lowering must reuse scheduled
  module state instead of extending compilation on first reference

## Loader-Owned Reuse Contract

Contributors should treat loader cache entries as reusable only through the module
API contract in `include/vj/module.hpp`, not by reading raw cached fields.

The current ownership boundary is:

| Loader state | Later semantic reuse | Later IR build reuse |
| --- | --- | --- |
| `MODULE_STATUS_LOADING` | no | no |
| `MODULE_STATUS_ERROR` | no; only `module_get_loader_owned_error(...)` is valid | no |
| `MODULE_STATUS_LOADED + MODULE_COMPILE_PHASE_PARSED` | no | no |
| `MODULE_STATUS_LOADED + MODULE_COMPILE_PHASE_SEMANTIC_BOUND` | no; same-path cache owners may still be reclaimed or rebuilt before finalize | no |
| `MODULE_STATUS_LOADED + MODULE_COMPILE_PHASE_FINALIZED` with semantic symbols | yes; semantic consumers may reuse loader-owned semantic symbols | not yet, unless the IR-visible symbol table is also present |
| `MODULE_STATUS_LOADED + MODULE_COMPILE_PHASE_FINALIZED` with semantic symbols and symbol table | yes | yes |

In short:

- later semantic reuse requires a finalized loader-owned module with stable semantic symbols
- later IR build reuse is stricter and additionally requires the IR-visible symbol table
- parse-bound, semantic-bound, and errored cache entries do not feed later semantic or IR reuse
- contributor-facing docs should describe reused module state through those explicit
  accessors, not as raw cache-field reuse

## Canonical Accessor Map

Contributors should route each consumer through one accessor lane:

- ready imported-module discovery uses `module_loader_get_ready_module(...)`
- cached diagnostics and recovery use `module_loader_get_cached(...)` only for owner inspection, never for semantic or IR payload reuse
- later semantic/type lookup and imported-symbol lookup use `module_get_semantic_symbols_for_reuse(...)`
- later IR/module collection uses `module_get_ast_for_reuse(...)` for imported AST payload
- later IR/module collection uses `module_get_ir_symbol_table_for_reuse(...)` for imported IR-visible symbols
- errored cached-owner reporting uses `module_get_loader_owned_error(...)`

## What Contributors Should Avoid

Do not add changes that:

- compile exported entry points through the local-helper path
- re-run semantic analysis for imported modules from `main.cpp` just to rebuild symbol tables
- make imported-function traversal depend on hash-table iteration order
- let runtime init emit before imported support and top-level declaration emission are settled
- reintroduce direct recursive imported-function scheduling when the worklist can express the same flow
- reintroduce compile-on-reference scheduling tails for same-module helpers,
  exported functions, imported function refs, or imported entry points

## Acceptable Temporary Shape

The implementation is still transitional.

These are still acceptable for now:

- imported-module support being triggered from imported-function compilation
- CLI entry files and imported modules not yet sharing one explicit module-state object
- helper-path refactors that preserve the same explicit phase ordering and
  finalized loader-owned reuse contract

## Current Regression Coverage

Workstream 2 regression coverage now includes:

- helper-only imported path
- imported globals used by imported functions
- 2-hop imported path
- diamond imported path
- imported entry-point ordering across:
  - module globals
  - module-local helpers
  - transitive imported support
- circular dependency diagnostics at:
  - loader failure level
  - user-facing semantic error propagation level

## Next Tightening Steps

The next safe tightening steps are:

1. move from function-driven work scheduling toward module-driven scheduling
2. represent per-module phase completion explicitly instead of only top-level builder phase
3. add targeted regression tests for invalid phase re-entry
4. replace remaining patch-style helper flows with a single module-state machine
