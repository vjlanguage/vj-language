# C++ Single-Track Removal Roadmap

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Status (2026-06-17):** Waves 1–4 **complete** (project-owned C eliminated; vendor C retained). Wave 4ks cleaned doc drift and stale file-header gate comments. Sections below marked *historical* describe pre-convergence state. See [cpp-single-track-implementation-plan.md](cpp-single-track-implementation-plan.md) for the wave log.

## Current execution authority

The earlier single-track work removed project-owned C implementations from the
maintained source path, but it did not define the newly approved breaking
change to remove every project-owned C API surface, `.h` header, and
`extern "C"` declaration. That work is now governed by the detailed
[C++20 native source purge matrix](cpp20-native-source-purge-matrix.md).

The new target is stricter than this historical roadmap:

- all project-owned headers become `.hpp`;
- all project-owned implementations become `.cpp`;
- project-owned C API and `extern "C"` are removed;
- C++20 types, ownership, and namespaces become the only project API;
- third-party and operating-system ABI boundaries remain explicitly
  allowlisted.

Do not mark this migration complete from the historical “C implementation
eliminated” status. Use the B0–B10 checklist and evidence requirements in the
purge matrix.

## Goal

Remove **project-owned pure C implementations under `src/`** and converge on **C++ as the only maintained implementation track**.

Third-party code under `vendor/` / `third_party/` is **out of scope** and may remain in C/C++ as-is.

## Why This Exists

The repository has converged on **C++20 as the only maintained implementation track** under `src/`:

- **canonical CLI driver** in `src/main.cpp`
- **zero** project-owned `.c` under `src/`, `tests/`, `benchmarks/`, `tools/` (vendor excluded)
- shared `addCompilerCore*` helpers in `build.zig` — no per-target C/C++ divergence
- rollback `-Dcpp20_*` flags removed (Wave 4kp)

Remaining C in the tree is **third-party/vendor code only**.

## Non-Goals

- Do not migrate or delete third-party code in `src/vendor/` or `third_party/`
- Do not force immediate deletion of all C files before the C++ path is proven across release-critical targets
- Do not treat "C++ file exists" as sufficient reason to delete the `.c` twin

## Policy

From this point forward:

- `src/main.cpp` is the canonical CLI driver for the release line
- new bug fixes should land in the **C++ primary path first**
- project-owned pure C files are considered **migration debt**, not long-term coequal implementations
- any remaining `.c` fallback must have a reason, an owner, and a deletion plan

## Current Truth

### Canonical release entry

- `README.md` states the canonical CLI is `src/main.cpp`
- `build.zig` always compiles `src/main.cpp` for the main `vj` executable

### Current dual-track shape

`src/` currently contains a large number of project-owned `.c` / `.cpp` pairs across:

- `utils`
- `lexer`
- `parser`
- `semantic`
- `ir`
- `codegen`
- `runtime`
- `vm`
- `repl`
- `docgen`
- `format`
- `package`
- `debug`
- `stdlib`
- `tools`

### Most important current mismatch

The main `vj` executable has moved to `main.cpp`, but many key tool and test targets still hardwire project-owned C implementations for compiler core subsystems.

This is the main reason the project is **not yet truly C++-single-track**, even if some user-facing pieces already default to C++.

## Status Bands

Use these status labels for every module family:

- `Band A: C++ default or canonical now`
- `Band B: C++ path exists, but default build still prefers C`
- `Band C: C++ path is smoke-gated / not production-owned yet`
- `Band D: Peripheral or mixed tooling; audit before deletion`

## Module Matrix

### Band A — C++ Default Or Canonical Now

These areas already point at C++ by default in the current build setup, or are explicitly called canonical.

| Area | Current state | Notes |
|------|---------------|-------|
| `main` | `src/main.cpp` canonical | Main release CLI already anchored here |
| `debug/debug_server` | `use_cpp_debug_server = true` | Default prefers C++ |
| `repl/*` | `use_cpp_repl = true` | REPL modules default to C++, but test harness still links large C core |
| `format/formatter` | `use_cpp_formatter = true` | Formatter engine defaults to C++, but lexer/parser/utils it links are still C |
| `package/package` | `use_cpp_package = true` | Package core defaults to C++, but `vjpm.c` CLI wrapper remains C |
| `docgen/*` | `use_cpp_docgen = true` | Docgen modules default to C++, but parser/lexer/utils dependencies remain C |
| `tools/test_runner` | `use_cpp_test_runner = true` | Test runner itself defaults to C++ |
| selected VM stdlib modules | `use_cpp_*_stdlib = true` for array/time/io/dispatch/regex/fs/net/db/collections/crypto | Important: stdlib wrappers may be C++-default while runtime core is not |
| `stdlib/logging` | tests always use `logging.cpp` | Already effectively C++-anchored |
| `utils/vj_logger.cpp` | always included | Supporting C++ logging infra already in main path |

**Interpretation**:

These modules are the best candidates for **early deletion of project-owned `.c` twins**, but only after confirming nothing release-critical still compiles the C twin elsewhere.

### Band B — C++ Path Exists, But Default Build Still Prefers C

These are the most important compiler-core areas to migrate next. They already have project-owned `.cpp` implementations wired into `build.zig`, but the relevant `cpp20_*` flags still default to `false`, so the default build remains on C.

| Area | Build control | Current reality |
|------|---------------|-----------------|
| `utils` (`arena/vector/hashtable/buffer/debug`) | `cpp20_utils` | C++ path exists; default still C |
| `lexer` (`token/lexer`) | `cpp20_lexer` | C++ path exists; default still C |
| `parser` core pairs | `cpp20_parser` | C++ path exists; default still C |
| `semantic` core | `cpp20_semantic` | C++ path exists; default still C |
| `ir` main path (`ir/ir_builder/regalloc/...`) | `cpp20_ir_main` | C++ path exists; default still C |
| `ir` SSA/utils path (`cfg/ssa/ssa_opt/ir_utils/...`) | `cpp20_ir_ssa` | C++ path exists; default still C |
| `codegen` optimizer core | `cpp20_codegen_opt` | C++ path exists; default still C |
| `codegen` optimization passes | `cpp20_codegen_passes*` | C++ path exists; default still C |
| `codegen` bytecode | `cpp20_codegen_bytecode` | C++ path exists; default still C |
| `codegen` backends (`llvm_backend/native/wasm`) | `cpp20_codegen_backends` | C++ path exists; default still C |

**Interpretation**:

This band is the real center of gravity for the migration.  
Until these are promoted from optional flags to the default release path, the project is still mostly a C compiler core behind a C++ entrypoint.

### Band C — C++ Path Is Smoke-Gated / Not Production-Owned Yet

These areas have documented C++ migration progress, but the docs explicitly say the production path still uses the C implementation.

| Area | Evidence | Current reality |
|------|----------|-----------------|
| `vm` core | `cpp20_vm` / migration notes | smoke-gated, not default production |
| `runtime` core | `cpp20_runtime` / migration notes | smoke-gated, not default production |
| `vm/compile_opt` | migration notes | C++ smoke path exists, production still C |
| `vm/interpreter` | paired `.c/.cpp` exists | release-critical, but not yet proven as C++ primary |
| `runtime/gc` / `runtime/ffi` | paired `.c/.cpp` exists | not yet ready for C deletion based on current evidence |

**Interpretation**:

Do **not** delete project-owned C in this band yet.  
First, these modules must graduate from smoke-gated migration artifacts into release-owned C++ paths with real test coverage.

### Band D — Peripheral Or Mixed Tooling Requiring Target-Level Audit

These modules may default to C++ in isolation, but their surrounding toolchains still link large C-only compiler/runtime surfaces.

| Area | Why it is mixed |
|------|-----------------|
| `vjpm` | `package.cpp` may be C++-default, but CLI wrapper `vjpm.c` remains C |
| `vjfmt` | formatter is C++-default, but lexer/parser/utils dependencies are hardwired C |
| `vjdoc` | docgen modules are C++-default, but parser/lexer/utils are hardwired C |
| `vjc` | still hardwires C lexer/parser/semantic/IR core in current build setup |
| `vjbuild` | still hardwires large C compiler pipeline in current build setup |
| `test_repl` | REPL modules may be C++-default, but linked compiler/runtime core is overwhelmingly C |
| test targets in general | many still reference `.c` sources directly instead of inheriting the same track as the main executable |

**Interpretation**:

These are where "we thought we migrated it" turns into drift.  
The tool entrypoint might be C++-default while the real engine below it is still C.

## Deletion Waves

### Wave 0 — Freeze The Rules

Before deleting anything:

- [x] declare `src/main.cpp` the only canonical release CLI
- [x] declare project-owned pure C implementations as temporary migration debt — **eliminated** (vendor only)
- [x] require fixes to land on the C++ primary path first
- [x] stop treating fallback C code as coequal unless explicitly justified

### Wave 1 — Make The Compiler Core C++-Primary

Target:

- `utils`
- `lexer`
- `parser`
- `semantic`
- `ir`
- `codegen` optional clusters

Required steps:

- [x] flip `cpp20_utils` to default-on — then removed (4kp)
- [x] flip `cpp20_lexer` to default-on — then removed (4kp)
- [x] flip `cpp20_parser` to default-on — then removed (4kp)
- [x] flip `cpp20_semantic` to default-on — then removed (4kp)
- [x] flip `cpp20_ir_main` to default-on — then removed (4kp)
- [x] flip `cpp20_ir_ssa` to default-on — then removed (4kp)
- [x] flip `cpp20_codegen_opt` / `passes*` / `bytecode` / `backends` to default-on where validated — then removed (4kp)
- [x] ensure `zig build test`, `vjc`, `vjbuild`, `vjfmt`, and release builds all use the same core track

Exit condition:

- the compiler pipeline is C++-primary across `vj`, `vjc`, `vjbuild`, and release-critical tests

### Wave 2 — Remove Toolchain Hidden C Dependencies

Target:

- `vjbuild`
- `vjc`
- `vjfmt`
- `vjdoc`
- `test_repl`
- `vjpm`

Required steps:

- [x] replace hardwired C compiler-core source lists with the same C++-primary module selection used by main build
- [x] eliminate target-specific silent fallback to `.c`
- [x] ensure tool binaries and the main executable are testing the same language core

Exit condition:

- tools no longer prove a different implementation than the release executable

### Wave 3 — Graduate Runtime / VM From Smoke Gate To Product Path

Target:

- `vm`
- `runtime`
- `interpreter`
- `compile_opt`
- VM stdlib execution surfaces

Required steps:

- [x] convert smoke-gated C++ runtime/vm paths into release-owned paths
- [x] add full-path test coverage, not only migration smoke tests — `zig build test` 276/276
- [ ] validate performance and correctness under the real release workload
- [x] only then begin deleting project-owned C twins — done (Waves 4ka–4kh)

Exit condition:

- runtime and VM C++ paths are part of the actual production build, not migration scaffolding

### Wave 4 — Delete Project-Owned Pure C Fallbacks

Target:

- all project-owned `.c` twins in bands A/B that are no longer compiled anywhere meaningful

Required steps:

- [ ] remove dead `cpp20_*` rollback switches once no longer needed
- [ ] remove stale `.c` twins
- [ ] remove dual-track docs and fallback guidance
- [ ] update contributor docs to reflect C++ single-track reality

Exit condition:

- project-owned `src/` implementation is C++ single-track

## Immediate Priorities

If the goal is to start now, the next practical sequence should be:

1. `main.cpp` source-of-truth declaration
2. `semantic` + `ir` + `parser` + `lexer` + `utils` default-on conversion plan
3. `vjc` / `vjbuild` / `vjfmt` hardwired C dependency cleanup
4. runtime/vm release-path audit
5. staged removal of project-owned C twins

## Immediate No-Delete List

Do **not** delete project-owned C yet in these areas:

- `runtime/*`
- `vm/*`
- `interpreter`
- `compile_opt`
- any module where docs still describe the C++ path as smoke-gated or non-production
- any module still hardwired into `vjc` / `vjbuild` / `test_repl` only through C sources

## First Deletion Candidates

After target-level audit, the best likely early candidates are:

- `main.c`
- `tools/test_runner.c`
- `debug/debug_server.c`
- `format/formatter.c`
- `package/package.c`
- `docgen/*.c`

Only delete them after confirming:

- they are not used by any release-critical target
- tests/tools no longer compile them
- docs no longer advertise them as rollback paths

## Required Follow-Up Docs

This roadmap should feed:

- [ ] `stage9-phase2-module-ir-and-dual-track.md`
- [ ] a build-target matrix doc: target -> canonical module track
- [ ] a deletion checklist doc for each wave

## Summary Judgment

Right now the project is **not** "C++-primary with a few leftover C files".  
It is closer to:

- **C++ canonical entrypoint**
- **mixed toolchain**
- **optional C++ compiler-core switches**
- **smoke-gated C++ runtime/vm**

So the correct strategy is:

1. make the compiler core truly C++-primary everywhere
2. make tools consume the same core
3. graduate runtime/vm from smoke gate
4. only then delete project-owned C aggressively
