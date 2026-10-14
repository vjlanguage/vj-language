# C++ Compiler-Core Flag Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical document (2026-06-17):** Compiler-core `-Dcpp20_*` rollback flags were removed in Wave 4kp. Project-owned `.c` twins are deleted. See [cpp-single-track-implementation-plan.md](cpp-single-track-implementation-plan.md) for current status. The matrix below records pre-convergence planning state.

## Purpose

This matrix is the execution baseline for **Phase 1** of the C++ single-track plan.

It answers, for each compiler-core `cpp20_*` flag:

- current default
- what part of the compiler core it switches
- what release-critical targets it affects
- what validation evidence already exists
- what currently blocks flipping the default to C++

Related docs:

- [cpp-single-track-implementation-plan.md](cpp-single-track-implementation-plan.md)
- [cpp-single-track-removal-roadmap.md](cpp-single-track-removal-roadmap.md)
- [../stages/stage9-product-release-todo.md](../stages/stage9-product-release-todo.md)

## Reading Guide

- `Ready` means there is already strong evidence and the main remaining work is target cleanup / rollout discipline.
- `Needs audit` means the module itself may be validated, but release-critical tools or tests still hardwire the C path.
- `Blocked` means the C++ path exists but is not yet the real production path.

## Matrix

| Flag | Default | Scope | Main `vj` path today | Evidence | Current blockers | Recommendation |
|------|---------|-------|----------------------|----------|------------------|----------------|
| `cpp20_utils` | `false` | `utils/arena`, `vector`, `hashtable`, `buffer`, `debug` | Optional C++; default still C | dedicated utils tests exist in `build.zig`; migration infra and interop files are in place | many release-critical tools still directly compile C utils; need target-level audit first | `Needs audit` |
| `cpp20_lexer` | `false` | `lexer/token`, `lexer/lexer` | Optional C++; default still C | `zig build test -Dcpp20_lexer=true` passed; lexer benchmarks and reports exist | parser/tooling often still assume mixed stacks; several tools hardwire C lexer sources | `Ready after tool audit` |
| `cpp20_parser` | `false` | parser core pairs (`memo_table`, `dfa_state`, `parse_state`, `parser`, `expression`, `statement`, `ast`, etc.) | Optional C++; default still C | multiple historical passes of `zig build test -Dcpp20_parser=true`; parser docs call it dual-file mode | `vjc`, `vjbuild`, `vjfmt`, `vjdoc`, `test_repl` still hardwire C parser sources | `Needs audit` |
| `cpp20_semantic` | `false` | semantic core (`scope`, `symbol_table`, `resolver`, `type*`, `semantic_analyzer`, `linter`, `semantic_error`) | Optional C++; default still C | repeated full-suite passes of `zig build test -Dcpp20_semantic=true`; dedicated smoke test target exists | many tests/tools still reference `semantic_analyzer.c` directly; bug docs still point at C files; toolchain cleanup required | `Needs audit` |
| `cpp20_ir_main` | `false` | `ir`, `calling_convention`, `regalloc_target`, `ir_builder`, `regalloc`, `regalloc_algo` | Optional C++; default still C | repeated successful `zig build test -Dcpp20_ir_main=true`; cross-module fix landed in both `.c` and `.cpp` | `vjc`, `vjbuild`, many test targets still compile C IR sources directly; release truth not consolidated | `Needs audit` |
| `cpp20_ir_ssa` | `false` | `cfg`, `ssa`, `ssa_opt`, `ir_utils`, `ir_utils_interp`, `ir_serial` | Optional C++; default still C | `zig build test -Dcpp20_ir_ssa=true -Dcpp20_ir_main=true` passed historically | dependent on IR-main promotion; several tests still conditionally compile C path | `Needs audit` |
| `cpp20_codegen_opt` | `false` | `optimizer` core | Optional C++; default still C | `zig build test-optimizer -Dcpp20_codegen_opt=true`; `zig build test -Dcpp20_codegen_opt=true` passed historically | `vjc`, `vjbuild`, `test_repl`, optimizer tests all still have explicit C fallback branches | `Needs audit` |
| `cpp20_codegen_passes` | `false` | `tail_call`, `copy_prop`, `strength_reduce` | Optional C++; default still C | historical full-suite pass with `cpp20_codegen_opt=true` + `cpp20_codegen_passes=true` | toolchain and test targets still branch explicitly between `.c` and `.cpp` | `Needs audit` |
| `cpp20_codegen_passes2` | `false` | `bc_peephole`, `inline`, `devirt` | Optional C++; default still C | migration log shows dedicated flag and rollout work | release-critical target usage still mixed; no current single source-of-truth matrix yet | `Needs audit` |
| `cpp20_codegen_passes3` | `false` | `constant_fold`, `dce` | Optional C++; default still C | migration log shows dedicated flag and rollout work | same mixed-target issue as other codegen passes | `Needs audit` |
| `cpp20_codegen_bytecode` | `false` | `bytecode`, `bytecode_emitter` | Optional C++; default still C | migration log records branch and C++ linkage | bytecode path is central to many tools/tests; target unification required first | `Needs audit` |
| `cpp20_codegen_backends` | `false` | `native`, `llvm_backend`, `wasm` | Optional C++; default still C | migration log records branch creation; release builds and native path are active concerns | backend path touches release packaging, LLVM, and native codegen; should not flip before core pipeline stabilizes | `Later in Wave 1` |

## Flag Details

### `cpp20_utils`

**What it controls**

- `arena`
- `vector`
- `hashtable`
- `buffer`
- `debug`
- interop helpers for the C++ path

**Why it matters**

This is near the bottom of the dependency stack.  
If we cannot flip utils safely, the rest of the compiler-core migration will remain awkward.

**Primary blockers**

- release-critical tool targets still directly compile C utils
- shared target-level abstraction for "compiler core module selection" does not exist yet

**Practical judgment**

Good early flip candidate, but only after we know which tools/tests will immediately break.

### `cpp20_lexer`

**What it controls**

- `token.cpp` / `token_interop.cpp`
- `lexer.cpp` / `lexer_interop.cpp`

**Evidence**

- full test passes under `-Dcpp20_lexer=true`
- lexer benchmarks exist
- performance reports indicate no significant regressions, and in some cases improvements

**Primary blockers**

- many downstream tool targets still hardwire C lexer sources
- parser stack can still remain C while lexer flips, so target truth must be documented clearly

**Practical judgment**

This is the strongest early candidate in Phase 1.

### `cpp20_parser`

**What it controls**

- parser core and supporting structures
- AST / clone / mutate / visualizer pairs
- expression/statement/parser core

**Evidence**

- repeated historical `zig build test -Dcpp20_parser=true` passes
- parser-specific test targets validated

**Primary blockers**

- `vjfmt`, `vjdoc`, `vjbuild`, `vjc`, and several test targets still explicitly list C parser files
- parser docs still describe this as dual-file mode

**Practical judgment**

Technically promising, operationally still blocked by toolchain coupling.

### `cpp20_semantic`

**What it controls**

- semantic analysis core
- type system core
- resolver / scope / symbols
- `semantic_analyzer`
- diagnostics-related semantic files

**Evidence**

- historical full-suite passes with `-Dcpp20_semantic=true`
- dedicated smoke target exists

**Primary blockers**

- many targets still compile `semantic_analyzer.c` directly
- several docs and bug writeups still reference the C implementation as the obvious location

**Practical judgment**

Should be promoted early in Wave 1, but only with target cleanup planned at the same time.

### `cpp20_ir_main`

**What it controls**

- `ir`
- `calling_convention`
- `regalloc_target`
- `ir_builder`
- `regalloc`
- `regalloc_algo`

**Evidence**

- historical full-suite passes with `-Dcpp20_ir_main=true`
- recent cross-module SIGSEGV root fix landed in both tracks

**Primary blockers**

- several targets still explicitly compile C IR files
- release truth is still ambiguous because tool builds often bypass the main executable wiring

**Practical judgment**

Very important and very risky.  
Must move together with semantic/parser cleanup, not in isolation.

### `cpp20_ir_ssa`

**What it controls**

- `cfg`
- `ssa`
- `ssa_opt`
- `ir_utils`
- `ir_utils_interp`
- `ir_serial`

**Evidence**

- historical passing runs when paired with `cpp20_ir_main=true`

**Primary blockers**

- depends on IR main path already being C++-primary
- test targets still branch between C and C++

**Practical judgment**

Promote after `cpp20_ir_main`, not before.

### `cpp20_codegen_*`

**What they control**

- optimizer core
- optimization passes
- bytecode core
- backends (`native`, `llvm_backend`, `wasm`)

**Evidence**

- migration log records successful builds/tests for at least optimizer and pass families

**Primary blockers**

- codegen is wired into many different targets
- `vjc`, `vjbuild`, `test_repl`, optimizer tests, and benches still contain explicit C/C++ branch logic
- backend flips should trail core front-end/IR unification

**Practical judgment**

These are Phase 1 tasks, but they should happen **after** utils/lexer/parser/semantic/IR main have clearer ownership.

## Release-Critical Targets Most Affected

These are the targets that matter most when flipping defaults:

- `vj`
- `zig build test`
- `vjc`
- `vjbuild`
- `vjfmt`
- `vjdoc`
- `test_repl`
- release builds (`release-*`)

If a flag flip only works for `vj` but breaks one of the above, the project is still not truly C++-primary.

## Recommended Flip Order

This is the current best-order recommendation:

1. `cpp20_utils`
2. `cpp20_lexer`
3. `cpp20_parser`
4. `cpp20_semantic`
5. `cpp20_ir_main`
6. `cpp20_ir_ssa`
7. `cpp20_codegen_opt`
8. `cpp20_codegen_passes`
9. `cpp20_codegen_passes2`
10. `cpp20_codegen_passes3`
11. `cpp20_codegen_bytecode`
12. `cpp20_codegen_backends`

## Immediate Implementation Tasks

### Task 1 — Build target truth table

- [ ] create target -> module-track mapping for `vj`, `vjc`, `vjbuild`, `vjfmt`, `vjdoc`, `test_repl`, `zig build test`

### Task 2 — Flip-readiness audit

- [ ] mark each compiler-core flag as `flip now`, `flip after target cleanup`, or `blocked`

### Task 3 — First flag candidate

- [ ] prepare `cpp20_utils` for first controlled default flip
- [ ] prepare `cpp20_lexer` immediately after

## Current Recommendation Summary

The compiler core is **closer than the runtime/VM path**, but it is still not ready for blind default flips.

The biggest blocker is no longer "does the C++ code compile?"  
The biggest blocker is:

- **do release-critical targets all consume the same C++-primary core once we flip the defaults?**

That is why the next concrete step after this matrix should be a target truth table, not an immediate mass flag flip.
