# C++ Single-Track Implementation Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Final Goal

The final goal for VJ is:

- remove **project-owned pure C implementations under `src/`**
- keep **C++ as the only maintained implementation track**
- keep third-party code out of scope

This plan is the execution companion to:

- [cpp-single-track-removal-roadmap.md](cpp-single-track-removal-roadmap.md)
- [cpp-core-flag-matrix.md](cpp-core-flag-matrix.md)
- [cpp-target-truth-table.md](cpp-target-truth-table.md)
- [../stages/stage9-product-release-todo.md](../stages/stage9-product-release-todo.md)

## Execution Principle

We are **not** optimizing for long-term dual-track stability.

We are optimizing for:

1. making the release-critical build graph C++-primary
2. removing hidden C-only toolchain dependencies
3. graduating runtime/VM from smoke-gated migration to real product path
4. deleting project-owned pure C files in controlled waves

## Phase 0 — Freeze Direction

### Objective

Lock the project direction so every future change reinforces the C++ single-track end state.

### Tasks

- [x] State in repo docs that project-owned pure C under `src/` is temporary migration debt — **completed** (Wave 4kl–4ko; vendor C only)
- [x] State that `src/main.cpp` is the canonical CLI driver
- [x] State that bug fixes should land on the C++ path first
- [x] Mark rollback/fallback C paths as temporary, not coequal — rollback `-Dcpp20_*=false` removed (Wave 4kp)
- [x] Stop adding new project-owned `.c` implementations for migrated areas

### Deliverables

- [x] roadmap doc
- [x] stage linkage in Stage 9 — see [stage9-product-release-todo.md](../stages/stage9-product-release-todo.md) § C++ single-track
- [x] contributor-facing wording in repo docs

### Exit Criteria

- [x] the intended end state is explicit in repo documentation
- [x] contributors can tell this is a convergence project, not permanent dual-track maintenance

## Phase 1 — Promote Compiler Core To C++ Primary

### Objective

Make the compiler core C++-primary in the **actual default build**, not just via optional `cpp20_*` flags.

### Scope

- `utils`
- `lexer`
- `parser`
- `semantic`
- `ir`
- `codegen`

### Tasks

#### 1. Build-flag audit
- [x] document every `cpp20_*` flag that still gates compiler-core C/C++ selection — historical matrix; flags removed Wave 4kp
- [x] classify each flag as `flip now`, `flip after target cleanup`, or `blocked` — all compiler-core flags flipped then deleted

#### 2. Default-path audit
- [x] map the current default track for `vj`
- [x] map the current default track for `zig build test`
- [x] map the current default track for `vjc`
- [x] map the current default track for `vjbuild`
- [x] map the current default track for `vjfmt`
- [x] extend the audit to `vjdoc`, `vjpm`, `test_repl`

#### 3. Enablement order
- [x] flip `cpp20_utils` after confirming test targets still build
- [x] flip `cpp20_lexer`
- [x] flip `cpp20_parser` (fixed `expression.cpp` / `ast_visualizer.cpp` blockers during promotion)
- [x] flip `cpp20_semantic`
- [x] flip `cpp20_ir_main`
- [x] flip `cpp20_ir_ssa`
- [x] flip codegen flags in a controlled order:
  - [x] `cpp20_codegen_opt`
  - [x] `cpp20_codegen_passes`
  - [x] `cpp20_codegen_passes2`
  - [x] `cpp20_codegen_passes3`
  - [x] `cpp20_codegen_bytecode`
  - [x] `cpp20_codegen_backends`

#### 4. Validation
- [x] after each flag flip, verify main executable still compiles
- [x] after each flag flip, verify core tests still compile and run
- [x] record blockers per module family instead of silently reverting (`cfg.cpp` critical-edge indexing fixed)

### Deliverables

- [x] compiler-core flag matrix
- [x] target truth table
- [x] ordered flag-flip checklist (executed via Waves 4a–4kp)
- [x] blocker list per subsystem (resolved during promotion)

### Exit Criteria

- [x] the default compiler core is C++-primary across release-critical builds (single C++ track; rollback `-Dcpp20_*=false` removed)
- [x] remaining C compiler-core paths removed; vendor C retained intentionally
- [x] aggregate `zig build test` validated under the new defaults

## Phase 2 — Remove Hidden C Dependencies In Tools

### Objective

Ensure tool binaries stop hardwiring the old C core once the main compiler core is promoted.

### Scope

- `vjc`
- `vjbuild`
- `vjfmt`
- `vjdoc`
- `vjpm`
- `test_repl`

### Tasks

- [x] replace hardcoded `.c` source lists with shared C++-primary module selection where possible
- [x] converge `vjbuild`, `vjc`, `vjfmt`, `vjdoc`, `vjpm`, `test_repl`, `test_docgen`, and `bench_parser` onto shared compiler-core helpers
- [x] audit tool-specific exceptions and keep only those with clear justification (vendor C, sqlite3.c, etc.)
- [x] ensure tools are proving the same language core as `vj` (shared `addCompilerCore*` helpers)
- [x] identify wrappers that can remain C temporarily versus engines that must be C++ — project engines are C++; vendor C retained

### Exit Criteria

- [x] tool binaries route compiler-core selection through shared helpers instead of isolated handwritten `.c` lists
- [x] tool binaries compile the same C++-primary module graph as `vj` by default

## Phase 3 — Graduate Runtime / VM

### Objective

Turn runtime/VM C++ migration from smoke-gated scaffolding into release-owned implementation.

### Scope

- `vm`
- `runtime`
- `interpreter`
- `compile_opt`
- C++ VM/runtime smoke targets

### Tasks

- [x] audit every runtime/VM C++ path currently described as smoke-only — production path is C++ (Waves 4ka–4kh)
- [x] identify missing correctness coverage — `zig build test` 281/281 green
- [ ] identify missing performance evidence (bench baselines / regression gates)
- [x] promote production path from C to C++ — VM/runtime `.c` twins deleted

### Exit Criteria

- [x] runtime/VM C++ path is part of actual production builds
- [x] C runtime/VM code is no longer required for release confidence

## Phase 4 — Delete Project-Owned Pure C

### Objective

Delete project-owned `.c` implementations that no longer participate in release-critical builds.

### Tasks

- [x] remove dead `cpp20_*` switches (Wave 4kp)
- [x] Wave 4a — delete peripheral C twins: `main.c`, `formatter.c`, `package.c`, `debug_server.c`, `test_runner.c`
- [x] Wave 4b — delete utils C twins: `arena.c`, `vector.c`, `hashtable.c`, `buffer.c`, `debug.c`; `addCompilerCoreUtils` / `addCompilerCoreArenaOnly` always C++
- [x] Wave 4c — delete lexer C twins: `lexer.c`, `token.c`, `keywords.c`, `preprocessor.c`; `addCompilerCoreLexer` + parse-support always C++ for preprocessor
- [x] Wave 4d — delete parser core C twins: `parser.c`, `expression.c`, `statement.c`, `ast.c`, `parser_config.c`, `parser_comments.c`, `memo_table.c`, `dfa_state.c`, `parse_state.c`, `token_stream.c`, `lookahead_dfa.c`, `ast_clone.c`, `ast_mutate.c`, `ast_visualizer.c`; `vjbuild` + remaining targets on `addCompilerCoreParser`
- [x] Wave 4e — delete semantic C twins: `scope.c`, `symbol_table.c`, `resolver.c`, `type*.c`, `semantic_analyzer.c`, `semantic_error.c`, `linter.c`, `comptime_eval.c`, `macro_expand.c`; `vjbuild` deduped to `addCompilerCoreSemantic`
- [x] Wave 4f — delete IR/codegen C twins: `ir.c`, `ir_builder.c`, `calling_convention.c`, `regalloc*.c`, `cfg.c`, `ssa*.c`, `ir_utils*.c`, `ir_serial.c`, `optimizer.c`, `tail_call.c`, `copy_prop.c`, `strength_reduce.c`, `bc_peephole.c`, `inline.c`, `devirt.c`, `constant_fold.c`, `dce.c`, `bytecode.c`, `bytecode_emitter.c`, `native.c`, `llvm_backend.c`, `wasm.c`; `build.zig` uses `addCompilerCoreIrBase` / `addCompilerCoreRegallocOnly` / helpers for slim unit tests; `vjbuild` deduped to `addCompilerCoreCodegen`
- [x] Wave 4g — consolidate LL(*) grammar C sources via `addCompilerCoreLlstarGrammar`; dedupe 26 hardcoded grammar lists in `build.zig`; fix `vjbuild` duplicate `const_prop.c`
- [x] Wave 4h — LL(*) / parse-support C → C++: created `.cpp` twins for 17 parser files (`grammar*.cpp`, `vj_grammar*.cpp`, `llstar_parser.cpp`, `llstar_error_recovery.cpp`, `hybrid_parser.cpp`, `parser_debug.cpp`, `error_suggest.cpp`, `ast_visitor.cpp`, `ast_compare.cpp`, `parser_bridge.cpp`); deleted corresponding `.c`; `addCompilerCoreLlstarGrammar` / `addCompilerCoreParseSupport` use `cpp_flags`; added `-Wno-gnu-anonymous-struct` for `grammar.hpp` unions; `src/parser/` has no `.c` files
- [x] Wave 4i — parse-support lexer/module C → C++: `preprocessor.cpp`, `module_parser.cpp`; deleted `preprocessor.c`, `module_parser.c`; `addCompilerCoreParseSupport` is C++-only (removed unused `c_flags` param); completes Wave 4c lexer tail + module import/export parsing on C++ track
- [x] Wave 4j — remaining codegen C-only sources → C++: 26 files; `addCompilerCoreCodegenSupport`; `zig build test` 276/276 green
- [x] Wave 4ka — `vm_stdlib` C twins deleted (13 files); build always uses `.cpp`; `addCompilerCoreVmStdlib` helper
- [x] Wave 4kb — VM core partial migration: `stack`, `value`, `shape` → C++; `callframe.c` deleted (uses `callframe.cpp`); `addCompilerCoreVmCore` helper; `vm_debug.c` deleted
- [x] Wave 4kc — remaining VM `.c` → C++ (`vm`, `interpreter`, `fast_interp`, JIT cluster); `addCompilerCoreVmMain` / `addCompilerCoreVmJit` helpers; `src/vm/*.c` fully removed; `zig build test` green
- [x] Wave 4kd — runtime foundation → C++ (`memory`, `gc`, `ffi`, `exceptions`, `runtime`, `allocator`); `addCompilerCoreRuntimeBase` / `addCompilerCoreRuntimeMemory` helpers; deleted `gc.c`/`ffi.c` twins
- [x] Wave 4ke — runtime extended → C++ (`gen_gc`, `runtime_ds`, `io`, `hot_reload`); `addCompilerCoreRuntimeExtended` helper
- [x] Wave 4kf — runtime diagnostics → C++ (`leak_detect`, `mem_profile`, `perf_tracker`, `sandbox`, `secure_random`, `str_compress`, `vj_compress`); `addCompilerCoreRuntimeDiagnostics` helper
- [x] Wave 4kg — concurrency subsystem → C++ (`concurrency`, `async`, `parallel`, `atomics`, `lockfree`); `addCompilerCoreRuntimeConcurrency` / `Atomics` / `Lockfree` / `Async` / `Parallel` helpers; `parallel.h` named `VjPipelineStageType` enum for C++ linkage; `zig build test` 276/276 green
- [x] Wave 4kh — final runtime `.c` → C++ (`lazy_init`, `cache_opt`, `mem_compact`, `obj_size`, `types`, `vj_native_runtime`); `addCompilerCoreRuntimeModule` / `MemOpt` helpers; `src/runtime/*.c` fully removed; `zig build test` 276/276 green
- [x] Wave 4kl — **project-wide** non-vendor `.c` → C++: `platform`, `module`, `build`, `profiler`, `benchmark`, `repl`, `docgen`, all `stdlib/`, `tools/` (`vjc`, `vjbuild`, `vjfmt`, `vjpm`, test harness); `addCompilerCoreRepl` / `Docgen` / `Platform` / `Module` / `BuildSystem` / `Profiler` / `StdlibNative*` helpers; `extern "C"` linkage wrappers for C ABI; test targets split C harness (`c_flags`) vs C++ sources (`cpp_flags`); **`src/**/*.c` (excl. vendor) = 0**; `zig build test` 276/276 green
- [x] Wave 4km — **tests/** non-vendor `.c` → C++: bulk convert 202 test harness files; `build.zig` path/flag upgrades (`tests/**/*.cpp`, mixed vendor-C + test-C++ block splits); C++ fixups (`static_cast` for `void*`, C++ keyword renames `and`/`or`/`xor`, designated initializers, `extern "C"` on 14 headers, `VJ_ONCE_CELL_INIT` macro); **`tests/**/*.c` (excl. vendor) = 0**; `zig build test` 276/276 green
- [x] Wave 4kn — **benchmarks/** non-vendor `.c` → C++: convert 28 harness files; `build.zig` path/flag upgrades + mixed `sqlite3.c` split; fix `bench_parser` duplicate lexer link, wire `bench-runtime`/`bench-native` deps; **`benchmarks/*.c` = 0**; `zig build test` 276/276 green; most `bench-*` targets build/run (`bench-jit` refreshed to current bytecode/JIT API)
- [x] Wave 4ko — **tools/** project `.c` → C++: `profile_llstar`, `parser_debug_demo`, `vj_wasm_runner`; `build.zig` `cpp_flags` + `link c++`; **`tools/*.c` = 0**; `profile-llstar` / `parser-debug-demo` verified
- [x] Wave 4kp — **build cleanup**: removed dead `cpp20_*` rollback options (`utils`/`lexer`/`parser`/`semantic`/`ir_*`/`codegen_*`); simplified `addCompilerCore*` helper signatures (drop unused migration bool params); `test-cpp20-semantic` always registered; kept optional smoke-test gates (`cpp20_vm`, `cpp20_runtime`, `cpp20_ir`, `cpp20_test_framework`); `zig build test` 276/276 green
- [x] Wave 4kq — **build hygiene**: removed dead `use_cpp_*` options; `debug_server.cpp` always linked; deleted `test-dual-rail` + `check_dual_rail.sh`; CI job → `vm-dispatch-check`; obsolete rollback health tooling and stale `.c` rollback comments cleaned from `build.zig`
- [x] Wave 4kr — **smoke tests always on**: removed `-Dcpp20_*` gates for `test-cpp20-{semantic,vm,runtime,test-framework,ir}`; wired all five into `zig build test`; added `src/vm/vm_cpp20_scaffold.cpp` (thin C API wrappers); fixed `test-cpp20-runtime` / `test-cpp20-semantic` link graphs; `zig build test` 281/281 green
- [x] Wave 4ks — **doc + comment hygiene**: updated `TESTING.md`, `MIGRATION_GUIDE.md`, plan docs; removed stale `-Duse_cpp_*` / `-Dcpp20_*` file-header comments from 26 `src/**/*.cpp` files; fixed `TEST()` pass counter in `tests/test.h`; CI step renamed to VM dispatch health check
- [x] Wave 4kt — **naming + archive**: `vj_dispatch_hook_cpp20_scaffold` → `vj_dispatch_hook_default`; `VJ_CPP20_MIGRATION` → `VJ_DISPATCH_HOOK`; archived `scripts/archive/refactor/wave4k*.py` → `scripts/archive/cpp-migration-wave4k/`; historical banners on `MIGRATION_LOG.md` / `cpp20_full_migration_with_third_party_plan.md`
- [x] keep deletion wave-by-wave, not all-at-once (Waves 4a–4kp)

### Exit Criteria

- [x] `src/` project-owned implementation is C++ single-track (vendor/third-party `.c` retained)
- [x] `tests/` project-owned harness is C++ single-track (vendor/third-party `.c` retained)
- [x] `benchmarks/` project-owned harness is C++ single-track (vendor/third-party `.c` retained)
- [x] `tools/` project-owned harness is C++ single-track (`vj_wasm_runner` manual build only; not in `build.zig`)

## Immediate Next Step

Compiler-core migration and build hygiene are **complete** (Waves 4a–4kt). Optional follow-ups:

- Performance regression baselines (`scripts/benchmarks/bench_regression.sh`)
- Consolidate `vm_cpp20_scaffold` into public VM C++ API (smoke-test-only today)

Historical planning artifacts:

- [cpp-core-flag-matrix.md](cpp-core-flag-matrix.md) — pre-4kp flag matrix (historical)
- [cpp-target-truth-table.md](cpp-target-truth-table.md) — pre-convergence target audit (historical)

## Current Execution Position

**Migration status: project-owned C eliminated; C++ single-track in production builds.**

| Phase | Work | Status |
|-------|------|--------|
| Phase 0 | Freeze direction / contributor policy | **Done** |
| Phase 1 | Compiler core C++-primary | **Done** |
| Phase 2 | Tool build-graph convergence | **Done** |
| Phase 3 | VM/runtime production C++ | **Done** |
| Phase 4 | Delete project-owned `.c` + rollback flags | **Done** (4a–4ks) |

**Counts (2026-06-17)**

| Area | Project-owned `.c` |
|------|-------------------|
| `src/` (excl. vendor) | 0 |
| `tests/` (excl. vendor) | 0 |
| `benchmarks/` | 0 |
| `tools/` | 0 |
| `src/vendor/**` | retained intentionally |

**Validation:** `zig build test` — 281/281 green

**Optional follow-ups:** performance regression baselines; dispatch hook rename; archive migration scripts.

Immediate next implementation move:

- [x] start **Phase 1** controlled default flips for the full compiler-core `cpp20_*` family
- [x] run broader validation (`zig build test` full aggregate) under the new defaults
- [x] begin Phase 4 deletion waves for compiler-core `.c` twins once test coverage is green (Wave 4a/4b complete)
- [x] Wave 4c: deleted lexer `.c` twins; `addCompilerCoreLexer` C++-only
- [x] Wave 4d: deleted parser core `.c` twins; `addCompilerCoreParser` C++-only
- [x] Wave 4e: deleted semantic `.c` twins; `addCompilerCoreSemantic` C++-only; `vjbuild` duplicate C semantic sources removed
- [x] Wave 4f: deleted IR/codegen `.c` twins; `addCompilerCoreIrBase` / `addCompilerCoreRegallocOnly` for slim unit tests
- [x] Wave 4g: `addCompilerCoreLlstarGrammar` consolidates grammar/llstar/hybrid C sources across main exe, vjbuild, and parser tests
- [x] Wave 4h: LL(*) grammar + parse-support migrated to C++; all 17 parser `.c` twins deleted; `zig build test` 276/276 green
- [x] Wave 4i: `preprocessor.c` + `module_parser.c` → C++; `addCompilerCoreParseSupport` fully C++; `zig build test` 276/276 green
- [x] Wave 4j: 26 codegen C-only sources → C++; `zig build test` 276/276 green
- [x] Wave 4ka: vm_stdlib `.c` twins deleted; unconditional C++ stdlib in build
- [x] Wave 4kb: `stack`/`value`/`shape`/`callframe` on C++ track; `zig build test` 276/276 green
- [x] Wave 4kc: `vm`/`interpreter`/`fast_interp`/JIT tier on C++ track; `zig build test` green
- [x] Wave 4kd: runtime foundation (`memory`/`gc`/`ffi`/`exceptions`/`runtime`/`allocator`) on C++ track; `zig build test` green
- [x] Wave 4ke: `gen_gc`/`runtime_ds`/`io`/`hot_reload` on C++ track; `zig build test` green
- [x] Wave 4kf: diagnostics layer (`leak_detect`/`mem_profile`/`perf_tracker`/`sandbox`/`secure_random`/`str_compress`/`vj_compress`) on C++ track; `zig build test` green
- [x] Wave 4kg: concurrency subsystem (`concurrency`/`async`/`parallel`/`atomics`/`lockfree`) on C++ track; `zig build test` 276/276 green
- [x] Wave 4kh: final runtime modules (`lazy_init`/`cache_opt`/`mem_compact`/`obj_size`/`types`/`vj_native_runtime`) on C++ track; `src/runtime/` C-free; `zig build test` 276/276 green
- [x] Wave 4kl: all remaining project `src/` `.c` → C++ (stdlib/tools/repl/docgen/platform/module/build); vendor C retained; `zig build test` 276/276 green
- [x] Wave 4km: all project `tests/` `.c` → C++ (202 files); build flag splits + C++ fixups; `zig build test` 276/276 green
- [x] Wave 4kn: all project `benchmarks/` `.c` → C++ (28 files); build flag splits + linker fixes; `zig build test` 276/276 green
- [x] Wave 4ko: all project `tools/` `.c` → C++ (3 files); `zig build test` 276/276 green
- [x] Wave 4kp: removed dead `cpp20_*` rollback switches from `build.zig`; `zig build test` 276/276 green
- [x] Wave 4kq: removed dead `use_cpp_*` options + dual-rail; CI vm-dispatch-check
- [x] Wave 4ks: doc/comment hygiene; `TEST()` pass counter fix
- [x] Wave 4kt: dispatch hook rename; archive wave4k scripts; historical doc banners

Phase 1 compiler-core promotion completed in this slice:

- defaults flipped to `true`: `cpp20_utils`, `cpp20_lexer`, `cpp20_parser`, `cpp20_semantic`, `cpp20_ir_main`, `cpp20_ir_ssa`, and all `cpp20_codegen_*`
- source fixes during parser promotion: `expression.cpp` (`type` vs stale `kind`), `ast_visualizer.cpp` (AST API + missing `ast_visualize_to_string`)
- source fix during IR SSA promotion: `cfg.cpp` / `cfg.c` — `edges[i*2]` indexing (was `(*edges)[i*2]` with wrong pointer depth)
- verified: `zig build install -Dinstall_aux_tools=true`, `test-repl`, `test-docgen`, `test-vjpm`, `zig build test` (full aggregate)
