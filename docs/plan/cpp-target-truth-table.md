# C++ Single-Track Target Truth Table

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical document (2026-06-17):** Target convergence is **complete**. All release-critical targets (`vj`, `vjc`, `vjbuild`, `vjfmt`, `vjdoc`, `vjpm`, `test_repl`, `zig build test`) share the same C++ module graph via `addCompilerCore*` helpers. Counts: project-owned `.c` = 0 outside vendor. See [cpp-single-track-implementation-plan.md](cpp-single-track-implementation-plan.md). The audit below records pre-convergence state.

## Purpose

This table answers a simple but critical question:

**Which implementation track is each release-critical target actually proving today?**

That question matters because our end state is not "healthy dual-track C/C++ maintenance".

Our end state is:

- remove project-owned pure C implementations under `src/`
- keep C++ as the only maintained implementation track
- treat third-party C/C++ code as out of scope

Related docs:

- [cpp-single-track-removal-roadmap.md](cpp-single-track-removal-roadmap.md)
- [cpp-single-track-implementation-plan.md](cpp-single-track-implementation-plan.md)
- [cpp-core-flag-matrix.md](cpp-core-flag-matrix.md)
- [../stages/stage9-product-release-todo.md](../stages/stage9-product-release-todo.md)

## Reading Guide

- `C++ canonical` means the target is already on the intended long-term track.
- `Mixed` means the target includes some C++ surfaces but still proves large C-only compiler/runtime paths.
- `C-heavy` means the target still hardwires core C modules and is a direct blocker for single-track convergence.

## Executive Summary

The current project truth is:

- `vj` is already the canonical C++ CLI driver
- release builds inherit that `main.cpp` entry path
- compiler-core defaults are still mostly flag-gated and default to C
- several auxiliary tools still hardwire C compiler-core modules directly
- `zig build test` is therefore not yet a clean proof of the same C++-primary graph as release `vj`

So the near-term objective is not "flip flags everywhere immediately".

It is:

1. preserve `vj` as the canonical truth path
2. remove C-hardwired toolchain targets that undermine that truth
3. only then flip compiler-core defaults in a controlled order

## Target Matrix

| Target | Entry / focus | Current track truth | What it really proves today | Alignment with final goal | Priority |
|------|------|------|------|------|------|
| `vj` | canonical CLI | `Mixed, but C++-led` | `main.cpp` is canonical, but many compiler-core families still default to C unless `cpp20_*` flags flip | good source-of-truth entry, but not yet single-track | `P0` |
| `release-*` | packaged release builds | `Mixed, but follows vj` | cross-release targets delegate to the full `main.cpp` pipeline | same blockers as `vj`; packaging truth is acceptable, module truth still mixed | `P0` |
| `vjc` | standalone compiler | `C-heavy` | directly compiles C lexer/parser/semantic/IR/utils; only selected codegen and IR-SSA pieces are flag-switchable | strong blocker | `P1` |
| `vjbuild` | project build tool | `C-heavy` | directly embeds a C compiler pipeline from lexer through semantic/IR/utils | strongest Phase 2 blocker | `P1` |
| `vjfmt` | formatter CLI | `Mixed, tool-surface C++` | formatter engine defaults to C++, but lexer/parser/module_parser/utils are hardwired C | misleadingly modern surface with old core underneath | `P1` |
| `vjdoc` | docs generator | `Mixed, tool-surface C++` | docgen modules default to C++, but lexer/parser/module_parser/utils are hardwired C | same pattern as `vjfmt` | `P1` |
| `vjpm` | package manager | `Mixed, tool-surface C++` | package engine defaults to C++, but CLI and utilities still hardwire C | not compiler-core critical, but still not single-track clean | `P2` |
| `test_repl` | REPL integration path | `Mixed leaning C-heavy` | REPL/debug-server default C++, but compiler core, VM, runtime, and stdlib are largely C | useful migration signal, not release-truth proof | `P1` |
| `zig build test` | aggregate suite | `Mixed by aggregation` | inherits all of the above, so it still validates many C-only or mixed targets | not yet a pure proof of C++ single-track readiness | `P0` |

## Target Details

### `vj`

**Current truth**

- `src/main.cpp` is always compiled as the canonical CLI driver
- README already documents `src/main.cpp` as canonical
- many compiler-core families remain controlled by `cpp20_*` flags that still default to `false`

**What this means**

`vj` already gives us the right ownership center, but not yet the right default module graph.

**Main blockers**

- `cpp20_utils`
- `cpp20_lexer`
- `cpp20_parser`
- `cpp20_semantic`
- `cpp20_ir_main`
- `cpp20_ir_ssa`
- `cpp20_codegen_*`

**Practical judgment**

Keep `vj` as the single release truth and make other targets converge toward it.

### `release-*`

**Current truth**

- cross-platform `release-*` steps delegate to the full `main.cpp` pipeline
- this is the right release wiring direction

**What this means**

Packaging truth is already centered on the canonical CLI path, which is good.

**Main blockers**

- release targets still inherit the same mixed compiler-core defaults as `vj`
- release confidence is weakened if test/tool targets keep proving a different graph

**Practical judgment**

Do not redesign release entrypoints.  
Instead, make the shared module graph under them C++-primary.

### `vjc`

**Current truth**

- `src/tools/vjc.c` is the CLI entry
- lexer/parser/semantic/module/IR/utils are explicitly compiled from `.c`
- only selected codegen families and `ir_serial` / `ir_utils` remain flag-switchable

**What this means**

`vjc` is still a compiler tool built on a predominantly C core, even though some migrated codegen pieces can be toggled.

**Why it matters**

If `vjc` remains C-heavy while `vj` moves C++-primary, the project will keep validating two different compiler truths.

**Practical judgment**

This is a top Phase 2 refactor target.

### `vjbuild`

**Current truth**

- `src/tools/vjbuild.c` is the CLI entry
- `src/build/build.c` links a compile callback that directly embeds a long list of C lexer/parser/semantic/IR/codegen/module/utils files
- only a small slice of codegen is conditionally C++

**What this means**

`vjbuild` is the clearest example of a tool that still ships its own hardwired C compiler graph.

**Why it matters**

This target can silently keep old C behavior alive even after `vj` becomes more C++-primary.

**Practical judgment**

This is the strongest Phase 2 blocker and likely the first tool target that needs structural cleanup.

### `vjfmt`

**Current truth**

- formatter engine defaults to `formatter.cpp`
- lexer/parser/module_parser/utils are still explicitly `.c`

**What this means**

The visible surface is C++, but the parsing substrate is still old-track.

**Why it matters**

It creates a false sense that the formatter is already fully migrated.

**Practical judgment**

Refactor after `vjc` / `vjbuild`, but before claiming toolchain-wide C++ convergence.

### `vjdoc`

**Current truth**

- docgen modules default to `.cpp`
- lexer/parser/module_parser/utils are still explicitly `.c`

**What this means**

`vjdoc` matches the same pattern as `vjfmt`: C++ outer modules on top of a C parsing foundation.

**Practical judgment**

Treat together with `vjfmt` as a shared cleanup wave.

### `vjpm`

**Current truth**

- `src/package/package.cpp` is enabled by default
- `src/package/vjpm.c` remains the CLI entry
- utility dependencies still hardwire `arena.c` and `hashtable.c`

**What this means**

This target is partially migrated, but still not single-track clean.

**Practical judgment**

Lower urgency than compiler-facing tools, but it should eventually stop carrying project-owned C utility dependencies.

### `test_repl`

**Current truth**

- debug server defaults to C++
- REPL modules default to C++
- compiler core, VM, runtime, stdlib, and many dependencies are still explicitly C

**What this means**

This target is useful for migration smoke and integration coverage, but it is not yet proof that the end-to-end interactive stack is C++-primary.

**Practical judgment**

Keep it as a signal target, but do not mistake it for completion.

### `zig build test`

**Current truth**

- aggregate `test_step` depends on many run targets
- compiler-core suites (`test-cfg`, `test-ssa`, `test-ir`, `test-w15-midend`, etc.) now compile C++ IR/CFG paths by default (`cpp20_ir_ssa=true`)
- VM/runtime-heavy targets (`test_repl`, integration batches) still exercise mixed C graphs

**What this means**

`zig build test` is green under C++-primary compiler-core defaults (validated 2026-06-17). Remaining drift is in VM/runtime and targets that still hardcode `.c` lists.

**Practical judgment**

Safe to use as a gate for compiler-core promotion. Interpret VM/runtime coverage separately until Phase 3.

## Cleanup Order Recommendation

This is the current best order for Phase 2 cleanup:

1. `vjbuild`
2. `vjc`
3. `vjfmt`
4. `vjdoc`
5. `test_repl`
6. `vjpm`

Rationale:

- `vjbuild` and `vjc` most directly preserve a parallel C compiler truth
- `vjfmt` and `vjdoc` are simpler but still user-facing examples of mixed-core tooling
- `test_repl` touches runtime/VM and therefore should trail compiler-core cleanup
- `vjpm` matters, but it is less central than compiler-facing tools

## Immediate Follow-Up Tasks

### Task 1 — Lock the target truth into the plan

- [x] document target -> module-track truth for release-critical targets

### Task 2 — Start Phase 2 with the strongest blocker

- [ ] design how `vjbuild` stops hardwiring C compiler-core files
- [ ] decide whether `vjbuild` should reuse the same source-selection helpers as `vj`

### Task 3 — Prepare Phase 1 flag flips with real target awareness

- [ ] revisit `cpp20_utils` with `vjbuild` / `vjc` impact in mind
- [ ] revisit `cpp20_lexer` once the first tool blockers are mapped to concrete edits

## Current Recommendation Summary

The most important truth is:

**The project already has a canonical C++ release entrypoint, but it does not yet have a canonical C++ release-critical build graph.**

That is why the next implementation steps should focus on removing C-hardwired tool targets before aggressively flipping more defaults.
