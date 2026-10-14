# `vjbuild` C++ Convergence Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Superseded migration plan.** The C++20 single-track migration is complete.
> The `.c` paths and temporary exceptions below are historical planning
> evidence, not instructions for current `vjbuild` ownership.

## Purpose

This plan is the first concrete implementation design for **Phase 2** of the C++ single-track migration.

Its scope is narrow on purpose:

- stop `vjbuild` from preserving its own independent C-heavy compiler truth
- make `vjbuild` consume the same compiler-core source-selection policy as canonical `vj`
- prepare the same pattern for later reuse by `vjc`, `vjfmt`, and `vjdoc`

Related docs:

- [cpp-single-track-implementation-plan.md](cpp-single-track-implementation-plan.md)
- [cpp-target-truth-table.md](cpp-target-truth-table.md)
- [cpp-core-flag-matrix.md](cpp-core-flag-matrix.md)
- [cpp-single-track-removal-roadmap.md](cpp-single-track-removal-roadmap.md)

## Problem Statement

Today `vjbuild` is the strongest toolchain blocker for C++ single-track convergence because:

- `src/tools/vjbuild.c` is only the CLI wrapper
- `src/build/build.c` drives a full compile pipeline internally
- `build.zig` hardwires a large list of compiler-core `.c` files directly into `vjbuild_exe`
- only a small subset of codegen files is allowed to follow existing `cpp20_*` switches

That means `vjbuild` is not merely "still partly C".

It is effectively a **separate C-first compiler assembly** embedded inside the repo, even when `vj` is moving toward a C++-primary graph.

## Design Goal

The goal is **not** to rewrite `vjbuild` first.

The goal is:

1. keep the CLI surface stable
2. keep `build.c` behavior stable
3. remove target-specific source drift in `build.zig`
4. make `vjbuild` inherit the same module-selection truth as `vj` wherever practical

## Non-Goals

- do not migrate `src/tools/vjbuild.c` to C++ in this first step
- do not rewrite `src/build/build.c` internals yet
- do not force runtime / VM convergence as part of `vjbuild`
- do not delete `.c` files in this step

## Current Reality

### What `vjbuild` actually compiles today

`vjbuild_exe` currently hardwires:

- C lexer
- C parser
- C semantic
- C IR
- C module parser
- C utilities
- mostly C codegen, with only selected pass families following `cpp20_codegen_*`

### Why this is worse than ordinary migration debt

Because `vjbuild` embeds its own compiler-core graph in `build.zig`, even a successful default flip for `vj` would still leave `vjbuild` proving older behavior.

That creates three bad outcomes:

- contributors fix the wrong implementation track
- `zig build test` remains green on a mixed reality
- product claims about C++ convergence stay overstated

## Recommended Strategy

Use a **build-graph convergence** approach, not a rewrite approach.

That means:

1. extract shared compiler-core source-selection helpers in `build.zig`
2. move `vjbuild` to those helpers
3. only keep truly tool-specific sources local to `vjbuild`
4. validate `vjbuild` under the same flag matrix as `vj`

## Proposed Refactor Shape

### Layer 1 — Shared compiler-core selection helpers

Create helper functions in `build.zig` for the module families that already have `cpp20_*` switches:

- `addCompilerCoreUtils(...)`
- `addCompilerCoreLexer(...)`
- `addCompilerCoreParser(...)`
- `addCompilerCoreSemantic(...)`
- `addCompilerCoreIrMain(...)`
- `addCompilerCoreIrSsa(...)`
- `addCompilerCoreCodegen(...)`

Each helper should:

- take a compile target (`exe`)
- use existing `cpp20_*` flags
- add either the `.c` or `.cpp` family consistently
- handle required `c++` linking in one place

### Layer 2 — Shared common C-only support blocks

Some files are not yet under a C/C++ dual-track switch, but they are shared infrastructure and should still stop being copy-pasted across targets.

Examples:

- parser support still always C:
  - `parser_debug`
  - `error_suggest`
  - `grammar`
  - `vj_grammar*`
  - `llstar_parser`
  - `llstar_error_recovery`
  - `hybrid_parser`
- codegen support still always C:
  - `const_prop`
  - `cse`
  - `algebraic`
  - `loop_opt`
  - `escape`
  - `partial_eval`
- tool-shared infrastructure:
  - `platform.c`
  - `module.c`
  - `module_parser.c`
  - `build.c`
  - `profiler.c`

These should become helper blocks too, even if they remain C for now.

### Layer 3 — `vjbuild` target-specific wrapper only

After extraction, `vjbuild_exe` should mainly add:

- `src/tools/vjbuild.c`
- target-specific include paths
- tool-specific support like `src/vendor/cJSON/cJSON.c`
- shared compiler-core helpers

That turns `vjbuild` from a special compiler assembly into a normal consumer of the shared graph.

## Step-by-Step Implementation Plan

### Step 1 — Extract helper functions without changing behavior

Goal:

- no semantic build-graph change
- just move duplicated source lists behind helper functions

Target result:

- `vjbuild` still builds exactly the same graph as before
- but the graph is declared through shared helper APIs, not handwritten local lists

### Step 2 — Align `vjbuild` with existing compiler-core flags

Goal:

- ensure `vjbuild` uses the same `cpp20_utils`, `cpp20_lexer`, `cpp20_parser`, `cpp20_semantic`, `cpp20_ir_main`, `cpp20_ir_ssa`, and `cpp20_codegen_*` routing as `vj`

Target result:

- when a compiler-core flag flips, `vjbuild` moves with it automatically

### Step 3 — Reduce `vjbuild`-only fallback behavior

Goal:

- identify files that exist in `vjbuild` only because the target was assembled historically, not because they are truly tool-specific

Target result:

- fewer local source declarations
- clearer split between compiler engine and build-tool shell

### Step 4 — Add explicit validation notes

Goal:

- make future flag flips evidence-driven

Target result:

- `vjbuild` becomes part of the default flip checklist for:
  - `cpp20_utils`
  - `cpp20_lexer`
  - `cpp20_parser`
  - `cpp20_semantic`
  - `cpp20_ir_main`

## Recommended Extraction Order

Do not extract everything at once.

Use this order:

1. `utils`
2. `lexer`
3. `parser`
4. `semantic`
5. `ir`
6. `codegen`
7. tool-shared support blocks

Why this order:

- it matches the compiler pipeline
- it matches the planned flag-flip order
- it keeps review diffs easier to verify

## Key Implementation Rules

### Rule 1 — No new `vjbuild`-specific compiler truth

If a compiler-core source decision already exists for `vj`, `vjbuild` should not redefine it locally.

### Rule 2 — Preserve C CLI wrapper for now

`src/tools/vjbuild.c` can remain C temporarily.  
The current problem is the embedded compiler-core graph, not the wrapper language.

### Rule 3 — Prefer helper convergence over file deletion

At this stage, duplication in `build.zig` is the bigger risk than leftover `.c` files on disk.

### Rule 4 — Keep runtime / VM out of this slice

`vjbuild` currently compiles through lexer -> parser -> semantic -> IR -> bytecode.  
Do not expand this slice into runtime/VM migration.

## Risks

### Risk 1 — Hidden coupling in parser/codegen support files

Some support files may appear generic but are only linked by certain targets today.

Mitigation:

- extract in pipeline order
- keep behavior-preserving commits

### Risk 2 — Accidental flag semantics drift

If helper extraction changes which files are controlled by which flag, we could silently change migration semantics.

Mitigation:

- first pass should preserve existing routing exactly
- behavior changes only in later commits

### Risk 3 — Review becomes too broad

Trying to solve `vjc`, `vjfmt`, and `vjdoc` in the same patch would blur ownership.

Mitigation:

- make `vjbuild` the first consumer
- reuse helpers for other targets in later slices

## Acceptance Criteria

This slice is complete when:

- `vjbuild` no longer hand-maintains the main compiler-core source-selection logic
- compiler-core source routing in `vjbuild` is derived from shared helper functions
- existing `cpp20_*` flags affect `vjbuild` and `vj` consistently for the covered module families
- `vjbuild` local source list is clearly reduced to wrapper/tool-specific pieces

## Immediate Follow-Up After This Plan

The next coding slice should be:

1. introduce shared helper functions for `utils` and `lexer`
2. migrate `vjbuild` to those helpers first
3. verify no behavior change in target structure
4. then continue with `parser` and `semantic`

## Progress Snapshot

Completed in the first implementation slice:

- [x] introduced shared `build.zig` helpers for compiler-core `utils`
- [x] introduced shared `build.zig` helpers for compiler-core `lexer`
- [x] moved canonical `vj` to those helpers
- [x] moved `vjbuild` to those helpers
- [x] verified install-style build still succeeds after the extraction

Completed in the second implementation slice:

- [x] introduced shared `build.zig` helpers for compiler-core `parser`
- [x] introduced shared `build.zig` helpers for compiler-core `semantic`
- [x] moved canonical `vj` parser / semantic routing to those helpers
- [x] moved `vjbuild` parser / semantic routing to those helpers
- [x] preserved `vjbuild`-specific parser support behavior by keeping non-switched support files local

Completed in the third implementation slice:

- [x] introduced shared `build.zig` helpers for compiler-core `ir`
- [x] introduced shared `build.zig` helpers for flag-controlled compiler-core `codegen`
- [x] moved canonical `vj` IR / codegen routing to those helpers
- [x] moved `vjbuild` IR / codegen routing to those helpers
- [x] preserved `vjbuild`-specific support behavior by keeping `bytecode_serial.c` and other non-switched support files local
- [x] corrected `codegen` helper scope so shared helpers do not duplicate support files already anchored in the main `vj` base source list

Next slice:

- [x] apply the same shared helper pattern to `vjc`
- [x] begin converging `vjfmt` and `vjdoc`
- [ ] decide whether to split remaining support-file helpers from compiler-core helpers

Additional progress after `vjbuild`:

- [x] migrated `vjc` to the shared compiler-core helper pattern for `utils`, `lexer`, `parser`, `semantic`, `ir`, and flag-controlled `codegen`
- [x] narrowed semantic helper scope so targets can opt out of `linter` when their historical build graph did not include it

Additional progress after `vjc`:

- [x] migrated `vjfmt` to shared `lexer`, `parser`, and `utils` helpers with `cpp20_*` flag routing
- [x] migrated `vjdoc` to the same shared helper pattern
- [x] extended parser helper with `include_llstar_support` so lightweight targets keep their historical parser subset
- [x] extended utils helper with `include_vector` and `include_debug` so `vjdoc` can omit `vector` and both tools can omit `debug`
- [x] preserved target-specific support files locally (`preprocessor`, `ast_visitor`, `error_suggest`, `module_parser`; `parser_debug` for `vjdoc`)

Additional progress after `vjfmt` / `vjdoc`:

- [x] migrated `vjpm` and `test_vjpm` to shared `utils` helper with `cpp20_utils` flag routing
- [x] migrated `test_docgen` to the same shared `lexer` / `parser` / `utils` helper pattern as `vjdoc`
- [x] extended utils helper with `include_buffer` so `vjpm` can keep its historical arena + hashtable-only graph

Additional progress after `vjpm`:

- [x] introduced `addCompilerCoreParseSupport` so lightweight targets can share `preprocessor` / `parser_debug` / `error_suggest` / `ast_visitor` wiring without re-copying lists
- [x] migrated `test_repl` lexer/parser/utils/semantic/ir/codegen core selection to shared helpers while keeping REPL/debug-server language toggles intact
- [x] verified `zig build test-repl` passes after the migration

Additional progress after `addCompilerCoreParseSupport`:

- [x] extended parse-support helper with `include_module_parser`
- [x] routed canonical `vj`, `vjc`, `vjbuild`, `vjfmt`, `vjdoc`, `test_docgen`, and `test_repl` through the shared helper instead of local duplicate lists
- [x] migrated `bench_parser` to shared `lexer` / `parse-support` / `parser` helpers with `cpp20_*` flag routing

## Current Recommendation Summary

The right first implementation move is not "rewrite `vjbuild` in C++".

It is:

**turn `vjbuild` from a handwritten C-heavy compiler assembly into a consumer of the same compiler-core source-selection policy as canonical `vj`.**
