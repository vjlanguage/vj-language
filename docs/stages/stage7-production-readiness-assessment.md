# Stage 7 — Production Readiness Assessment

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical stage record.** This document preserves pre-C++20-convergence planning and evidence. It does not define current source paths, grammar status, product priority, or release scope; use the current product and grammar authorities instead.

> **Date**: 2026-06-09  
> **Scope**: Architecture, implementation quality, and distance to product-grade release  
> **Context**: Post–cross-module SIGSEGV fix (`ir_compile_module_support`), C++20 migration Week 19

## Executive Summary

VJ Language has the **shape of a production language** (full compiler pipeline, VM, LLVM toolchain, tooling, large test suite) but is **not yet production-ready** for general third-party use.

| Maturity target | Estimated distance |
|-----------------|-------------------|
| Internal pilots / research / controlled scripts | **Near** (after June 2026 stability fixes) |
| Small-team controlled scenarios | **~3–6 months** (stability hardening + sanitizer CI) |
| Public GA with semver guarantees | **~12–18 months** |
| Competitive web backend (Node/Go class) | **2+ years** (performance + ecosystem) |

**Overall position**: **Alpha / early Beta** — broad feature coverage, uneven reliability and ecosystem.

---

## Readiness by Dimension

```
┌─────────────────────────────────────────────────────────┐
│  Vision / roadmap breadth        ████████████████░░  ~85% │
│  Compiler capability breadth     ██████████████░░░░  ~75% │
│  Runtime / module correctness    ████████░░░░░░░░░░  ~50% │
│  Production stability            ██████░░░░░░░░░░░░  ~40% │
│  Standard library & real apps  █████░░░░░░░░░░░░░  ~35% │
│  Ecosystem & release ops         ████░░░░░░░░░░░░░░  ~25% │
└─────────────────────────────────────────────────────────┘
```

### What is already product-shaped

- **Full pipeline**: Lexer → hybrid parser (RD + LL\*) → semantic analysis → IR → verified optimizer pipeline → bytecode interpreter / LLVM AOT
- **Toolchain skeleton**: `vj`, `vjc`, `vjbuild`, `vjpm`, `vjfmt`, `vjdoc`; VS Code extension + LSP; DAP debugging
- **Scale**: 180+ test suites; integration batch runners; benchmark infrastructure
- **Advanced runtime**: generational GC, FFI, WASM target, native linker (LLD)

These are beyond typical research prototypes.

### Critical gaps (ordered by severity)

#### 1. Stability and correctness

Intermittent failures in module + IR paths demonstrated **P0-class** issues (heap corruption / undefined symbols), not polish items.

| Signal | Status (2026-06-09) |
|--------|---------------------|
| Cross-module express SIGSEGV | **Fixed** — `ir_compile_module_support()` compiles module globals + non-exported helpers before imported entry points |
| `testCrossModuleFix.vj` × 500 | **0 failures** |
| `zig build test-w15-backend` | **64/64** (profile tests excluded; see below) |
| Batch subprocess retry (3×) | Still in harness — target: remove when flake rate ≈ 0 |
| `test_ast_clone` / clone crashes | **Open** |
| ASAN/UBSAN full pass | **Deferred** → Week 20 Day 97 |
| Express known issues (type alias, multi-route) | **Partial** — see `docs/express/KNOWN_ISSUES.md` |

**Product bar**: core paths flake-free, sanitizers green, no harness masking.

#### 2. Dual C/C++ implementation track

Parallel implementations (`ir_builder.c` / `.cpp`, `semantic_analyzer.c` / `.cpp`, `main.cpp` vs `main.c`) create **drift risk**. The `vj` binary uses `src/main.cpp`; edits to `main.c` do not affect the default executable.

**Product bar**: single canonical implementation path with a defined migration completion line.

#### 3. Module / IR compilation model

Import compilation relied on ad-hoc callbacks (`compile_imported_func`) that only handled `SYMBOL_FLAG_IMPORTED` symbols. Internal helpers (e.g. `r_get_routes` in `stdlib/express/router.vj`) were omitted, causing intermittent runtime failures.

The June 2026 fix is correct but **patch-shaped**. Product-grade design needs:

- Explicit per-module compilation unit: globals → local functions → exports
- Dependency-graph-driven compile ordering
- Single semantic-analysis pass policy (avoid load-time + Phase 2b double analysis)

#### 4. Standard library and real-world validation

`router.vj` stores routes as JSON strings to work around struct-field limitations — **stdlib compensating for compiler/VM bugs**. Product languages should not ship core libraries on workarounds.

`testRouter_profile.vj` completes successfully (~42s for 5500+ iterations) but exceeds the 8s batch timeout; excluded via `*_profile.vj` skip rule in `test_w15_backend_run_batch.c`.

#### 5. Performance

Default `vj run` interpreter path is not competitive for web-scale workloads. LLVM AOT exists, while a future runtime compiler would require an independently verified VM-frame ABI and performance contract.

#### 6. Ecosystem and release engineering

`vjpm` and registry client exist; **public package ecosystem does not**. Product release requires: semver policy, reproducible multi-platform CI, installation/upgrade paths, changelog discipline.

#### 7. Documentation consistency

`README.md` still references VM struct loop blockers while `CLAUDE.md` marks cross-module struct access resolved. Stage 7 todo historically marked “production-grade stability ✅ COMPLETE” — **misaligned with measured behavior**.

**Action**: treat this document as the honesty check for Stage 7; update `README.md` in Week 20 release pass.

---

## Stage Mapping

| Roadmap stage | Honest status (2026-06-09) |
|---------------|----------------------------|
| Stage 1–5 (foundation → VM) | Largely complete |
| Stage 6 (tools & ecosystem) | Skeleton complete; ecosystem thin |
| Stage 7 (production readiness) | **In progress** — components exist, stability/ecosystem lag |
| Stage 8 (grammar & advanced features) | Parsing largely complete; runtime validation ongoing |

Stage 7 **component checklists** (optimizations, WASM, etc.) reflect **code presence**, not **production certification**. The former JIT/OSR research prototype was removed on 2026-07-20 after its product-path audit.
Stage 7 completion reflects implementation breadth and production-hardening progress, not public GA certification.
Use [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owner for current public maturity and release-certification wording.

---

## June 2026 Stability Fix (Reference)

**Root cause**: `compile_imported_func` compiled only imported symbols; module-internal helpers never received IR, causing undefined symbols and intermittent SIGSEGV.

**Fix** (`src/ir/ir_builder.c`, `src/ir/ir_builder.cpp`):

- `ir_compile_module_support()` — per-module globals + non-exported `DECL_FUNCTION` helpers
- `resolved_path`-keyed deduplication; NULL-safe symbol lookup
- `src/main.cpp` Phase 2b skips modules with existing `semantic_symbol_table`
- `src/module/module.c` — full-path module cache keys; `analyzer->module_loader` during load

**Verification**:

```bash
# 500 consecutive runs — 0 failures (2026-06-09)
for i in $(seq 1 500); do
  $VJ_ARTIFACT_ROOT/bin/vj run tests/express/testCrossModuleFix.vj >/dev/null 2>&1 || echo fail $i
done

zig build test-w15-backend   # 64/64
```

---

## Recommended Priorities (Stage 7 completion)

1. **Stability gates** — ASAN/UBSAN in CI; remove batch retry; transitive-import unit tests
2. **Unified module compile model** — replace scattered import callbacks with explicit per-module phases
3. **End dual-track drift** — freeze secondary track; document canonical `main.cpp` + IR/semantic sources
4. **Remove stdlib workarounds** — native struct fields for `Router`; delete JSON storage layer when VM allows
5. **Align public status** — README + stage docs reflect Beta / API-unstable until GA criteria met

---

## GA Exit Criteria (Proposed)

Before marking Stage 7 complete or tagging a public GA:

- [ ] `zig build test` + `test-w15-backend` green **without** subprocess retry
- [ ] ASAN/UBSAN clean on supported platforms
- [ ] No P0/P1 open issues in `docs/migration/cpp20/WEEK19_ISSUE_TRIAGE.md`
- [ ] Express stdlib free of compiler-bug workarounds (or documented temporary with end date)
- [ ] Single canonical compiler driver documented (`main.cpp` path)
- [ ] README and `docs/stages/README.md` consistent with this assessment
- [ ] Multi-platform release smoke tests (Week 20 Day 96)

---

## Related Documents

| Document | Purpose |
|----------|---------|
| [stage7-todo.md](stage7-todo.md) | Component-level Stage 7 task list |
| [stage8-todo.md](stage8-todo.md) | Grammar / feature completion (parallel track) |
| [README.md](README.md) | Roadmap overview |
| [../migration/cpp20/WEEK19_ISSUE_TRIAGE.md](../migration/cpp20/WEEK19_ISSUE_TRIAGE.md) | Week 19 issue resolution |
| [../express/KNOWN_ISSUES.md](../express/KNOWN_ISSUES.md) | Express / lambda router limitations |
