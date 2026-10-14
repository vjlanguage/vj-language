# Native Build Acceleration — Design & Strategy

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** In progress (Phase B prebuilt stdlib linked)  
**Audience:** VJ compiler / build-system maintainers  
**Related:** `docs/plan/vjbuild-cpp-convergence-plan.md`, `docs/guides/vjbuild.md`

---

## Problem

`vj build vjblog/app.vj --emit exe` currently spends most time in:

1. **LLVM codegen** — one giant IR for entry + all folded imports (~78 modules for vjblog).
2. **Runtime recompilation** — `native_codegen.cpp` invokes `system("c++ … -c")` on **80+ C/C++ sources** (runtime, sqlite, mbedtls, cmark, crypto) on **every** link, serially.
3. **No incremental cache** — changing one `.vj` file rebuilds everything.
4. **No parallelism** — `-j` exists in `vjbuild` scaffolding but is unused; `vj build` has no job flag.

After skipping redundant per-import Phase-3 codegen (folded-import fix), vjblog dropped from ~3 min to ~41 s. The remaining ~33 s is mostly LLVM + runtime `system()` compiles.

---

## Three Build Layers (Today)

| Layer | Tool | Incremental | Parallel | Native link |
|-------|------|-------------|----------|-------------|
| Compiler binary | `zig build` | Zig cache | Zig `-j` | N/A |
| Project build (shipped) | `vj build` (`main.cpp`) | **None** | **None** | LLVM + runtime `system()` |
| Legacy tool | `vjbuild` (`build.cpp`) | Scaffolding (broken save path) | `-j` stored, unused | Bytecode only |

**Goal:** Converge `vj build` toward Cargo/`go build` semantics without workarounds.

---

## Lessons from Rust (Cargo) and Go

### Compilation unit

| | Rust | Go | VJ (target) |
|---|------|-----|-------------|
| Unit | Crate (package root + modules) | Package (directory) | **Module** (`.vj` file) |
| Dependency graph | `cargo` dep-graph from `Cargo.toml` + `mod` | Import DAG | `VJModuleLoader` import DAG |
| Root artifact | rlib / dylib / bin | archive in `pkg/` | `.o` per module or folded entry TU |

### Fingerprint / cache key

| | Rust | Go | VJ (target) |
|---|------|-----|-------------|
| Store | `target/` fingerprinted artifacts | `GOCACHE` content-addressed | `.vj-cache/` |
| Key inputs | Source hash, dep fingerprints, rustc version, flags, target triple | Import path, file content hash, go version, GOOS/GOARCH | Source hash, **import closure hash**, `VJ_VERSION`, opt/target, codegen flags |
| Granularity | Crate + metadata file | Per-action (compile/link) | Per-module `.o` + program link manifest |

Cargo's **fingerprint** (`rustc --emit=dep-info` + `.d` files) and Go's **build ID** (`-buildid=`) both ensure: *if inputs unchanged, skip work*.

VJ should use the same invariant:

```
cache_key = H(vj_version, target, opt, debug, feature_flags, sorted(module_path → content_hash)*)
```

### Parallelism

| | Rust | Go | VJ (target) |
|---|------|-----|-------------|
| Model | `cargo build -j N` — job queue over crate graph | `GOMAXPROCS`; package compile concurrent when deps ready | `-j N` on `vj build` |
| Graph scheduling | Topological levels; independent crates in parallel | Import-ready packages | Module DAG levels; runtime C++ sources embarrassingly parallel |
| Link | Often serial per bin | Serial per main | Serial per executable (LLD `--threads` already used) |

Reference implementation in-tree: `src/vm/compile_opt.cpp` (pthread pool), `src/build/build.cpp` (`VJBuildGraph` — needs wiring).

### Prebuilt standard library

| | Rust | Go | VJ (target) |
|---|------|-----|-------------|
| Std | `sysroot` + crates.io | `GOROOT/pkg` | `$VJ_ARTIFACT_ROOT/lib/libvj_stdlib.a` (VJ IR) + `libvj_native_link.a` (C++ runtime) |
| App build | Link prebuilt std unless `#![no_std]` | Link std from cache | Link prebuilt express/json/net **only recompile app modules** |

### Dev vs release loop

| | Rust | Go | VJ |
|---|------|-----|-----|
| Fast iteration | `cargo check`, `cargo run` (debug, incremental) | `go run` | **`vj run`** (VM bytecode, seconds) |
| Native verify | `cargo build --release` | `go build` | **`vj build --emit exe`** (native HTTP, libhv) |

**Workflow contract:** Daily development uses `vj run`; native build is for release, perf, and native-only paths (libhv, native builtins).

---

## Root Causes (Fix Order)

### 1. Runtime bundle recompiled every link (highest ROI)

`native_codegen.cpp` walks up from cwd and runs `system()` on runtime + sqlite + mbedtls + cmark + crypto — **serial**.

**Fix:** Ship `libvj_native_link.a` from `zig build` (mirror `libnet_backend.a`). `native_resolve_vj_native_link_archive()` skips all `system()` compiles when present.

### 2. No incremental object cache

**Fix:** Content-addressed `.vj-cache/native/objects/<key>.o` for program LLVM object; later per-module `.o` when multi-TU splitting lands.

### 3. No parallel jobs on `vj build`

**Fix:** `-j N` / `--jobs N` (0 = auto CPU count):

- Parallel runtime C++ compiles (fallback when prebuilt archive missing).
- Parallel `native_compile_modules` sub-TU compiles.

### 4. Folded-import single giant LLVM module

vjblog: 78 modules → 1 IR → 1 LLVM module. Correct for symbol folding today; limits incremental granularity.

**Future:** Split stdlib/express into prelinked static IR archive or separate `.o` (like Go's std pkg), app modules incremental.

### 5. `vjbuild` / `VJBuildSystem` divergence

`build_cache_load` works; save path incomplete; no native link. Converge per `vjbuild-cpp-convergence-plan.md`.

---

## Cache Layout

```
.vj-cache/
  native/
    objects/
      <64-hex-fingerprint>.o      # LLVM-emitted program object
    manifest.json                 # optional debug manifest (version 1)
  bytecode/                       # future: per-module .vjbc
```

**Invalidation:** Any change to source content, import closure, `VJ_VERSION`, target triple, opt level, or debug flags → new fingerprint.

**Env flags:**

- `VJ_CACHE=/path` — cache root (default `.vj-cache/`)
- `VJ_NATIVE_SPLIT_APP=1` — experimental split-TU app build + per-module LLVM
  object cache (default remains the folded entry TU until the incremental
  rebuild gate is promoted)

**Opt-out:** `vj build --no-cache`

---

## CLI Additions

```
vj build [OPTIONS] <files...>

  -j, --jobs <N>     Parallel compile jobs (0 = auto, default)
  --no-cache         Disable incremental object cache
```

---

## Implementation Phases

### Phase A — Foundation (current)

- [x] Skip redundant Phase-3 per-import codegen for folded native builds (`main.cpp`)
- [x] `-j` / `--jobs` on `vj build`
- [x] Parallel runtime `system()` compiles
- [x] Parallel `native_compile_modules`
- [x] Program-level LLVM object cache (`.vj-cache/native/`)
- [x] `libvj_native_link.a` in `zig build` + resolver in `native_codegen.cpp`

### Phase B — Prebuilt stdlib object + app-only LLVM cache (current)

- [x] `stdlib/nativeLinkEntry.vj` — express + std modules used by vjblog; `stdlibNativeBundleAnchor()` pulls transitive express IR
- [x] `ir_builder_set_prebuilt_stdlib_link` — app IR emits **external** stubs for stdlib/express; definitions live in prebuilt `.o`
- [x] `ir_builder_set_bundle_object_mode` — bundle build skips `main`/`__vj_init`; `ir_compile_bundle_stdlib_closure()` materializes **all** loader stdlib modules (not only import-closure reachability)
- [x] `zig build` → `$VJ_ARTIFACT_ROOT/lib/libvj_stdlib_native.o` (~2.5 s rebuild)
- [x] App-only fingerprint in `main.cpp` (`build_filter_app_module_paths`) — stdlib changes do not bust app LLVM object cache
- [x] Link app `.o` + `libvj_stdlib_native.o` + `libvj_native_link.a`

**Symbol contract:** canonical keys `stdlib/express/app.vj::createApp` (see `ir_builder_canonical_module_key`).

**Remaining Phase B work:**

- [x] Split-app IR + per-module object cache plumbing (`ir_builder_set_split_app_module`, `native_compile_modules(..., module_fingerprints)`)
- [x] Split TU link fix: module-qualified function symbols in split mode (`path::fn`); entry `main` stays unqualified for C runtime
- [x] Split TU end-to-end verified (`VJ_NATIVE_SPLIT_APP=1`, VJBlog API native
  executable gate: `make check-vjblog-split-native`)
- [ ] Enable split TU by default after incremental single-module rebuild benchmark (today: `VJ_NATIVE_SPLIT_APP=1`)
- Smaller app IR parse/sem (today still analyzes full 78-module closure even with prebuilt stdlib)

### Phase C — Full stdlib precompile (partial overlap with B)

- [x] Prebuilt VJ stdlib **native object** for vjblog stack (subset, not entire stdlib)
- [ ] Expand `nativeLinkEntry` or split per-module prebuilt objects for full stdlib coverage
- [ ] `libvj_stdlib_ir.a` / bytecode bundle alternative

### Phase D — Unified build system

- Wire `VJBuildSystem` graph scheduler into `vj build`
- Fix `build_cache_save` persistence
- Native link path in `vjbuild`

### Phase E — Documentation & workflow

- Update `docs/guides/vjbuild.md`
- vjblog README: `vj run` dev loop vs `vj build` native

---

## Metrics (vjblog, macOS arm64, O0)

| Stage | Before fold fix | After fold fix | Phase A | Phase B (measured) |
|-------|-----------------|----------------|---------|---------------------|
| Parse + sem + IR | ~30 s | ~8 s | ~6 s | ~6 s (app closure only in fingerprint; still analyzes imports) |
| LLVM codegen | ~3 s × 79 modules | ~3 s | ~3 s (cached: **skipped**) | ~15 s cold app IR → **~0.16 s** warm (app-only object cache) |
| Runtime compile + link | ~2 min | ~30 s | **~0.4 s** warm | **~0.4 s** warm (+ link `libvj_stdlib_native.o`) |
| **Total** | **~3 min** | **~41 s** cold | **~34 s** cold → **~6.6 s** warm | **~21 s** cold → **~7 s** warm |

Warm rebuild command: `vj build vjblog/app.vj --emit exe` (default `.vj-cache/` enabled).

---

## Non-Goals (this document)

- Distributed / remote cache (sccache) — future
- LTO across prebuilt std + app — explicit opt-in later
- WASM runtime bundle — separate path (no libc runtime)

---

## References

- Rust: [The Cargo Book — Cache](https://doc.rust-lang.org/cargo/reference/cargo-target-directory.html), fingerprint in `rustc` dep-info
- Go: [Go build cache design](https://go.dev/s/go15buildplan), `GOCACHE`, content-addressed action IDs
- In-tree: `src/vm/compile_opt.cpp`, `src/build/build.cpp`, `src/codegen/native_codegen.cpp`
