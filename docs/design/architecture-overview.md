# VJ Language Architecture Overview

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

> **Updated**: 2026-06-17 (C++ single-track complete)  
> **Build**: Zig (`build.zig`) | **Implementation**: C++20 under `src/` | **Embedding headers**: C++ (`include/vj/**/*.hpp`)
> **Entry**: `src/main.cpp`

## Summary

VJ is a **C++20 compiler and VM**. Its embedding headers live under `include/vj/**/*.hpp`, alongside implementation headers that are still physically exposed. The project has both C++ APIs and selected C-linkage boundaries; each API's linkage and compatibility contract must be verified individually. Do not assume every exported declaration is a stable C ABI. The curated embedding surface is a next-major redesign target. Project-owned implementation code lives in `src/`; third-party/vendor code is intentionally retained.

---

## Compilation pipeline

```
Source (.vj)
    ↓
┌─────────────┐
│  Lexer      │  token.cpp, lexer.cpp (+ interop)
└─────────────┘
    ↓ tokens
┌─────────────┐
│  Parser     │  LL(*) only — parser/llstar_parser.cpp + grammar sources
└─────────────┘
    ↓ AST (C++ structures in ast.hpp)
┌─────────────┐
│  Semantic   │  semantic/*.cpp
└─────────────┘
    ↓
┌─────────────┐
│  IR         │  ir/*.cpp (SSA, CFG, regalloc)
└─────────────┘
    ↓
┌─────────────┐
│  Codegen    │  optimizer + passes + bytecode + backends (.cpp)
└─────────────┘
    ↓ bytecode / native
┌─────────────┐
│  VM         │  vm/*.cpp, bytecode interpreter
└─────────────┘
    ↓
┌─────────────┐
│  Runtime    │  GC, FFI, concurrency — runtime/*.cpp
└─────────────┘
```

---

## C++ namespace layout

All C++ code uses `namespace vj::<module>`. C headers stay the stable boundary.

| Namespace | Headers | Role |
|-----------|---------|------|
| `vj::lexer` | `lexer/token.hpp`, `lexer/lexer.hpp` | Token types, scanner |
| `vj::parser` | `llstar_parser.hpp`, grammar headers | LL(*) parser and grammar ownership |
| `vj::semantic` | `semantic/type.hpp`, … | Type interner, semantic analysis |
| `vj::ir` | `ir/ir.hpp` | IR layer |
| `vj::codegen` | `codegen/codegen.hpp` | Optimizer / pass manager |
| `vj::utils` | `utils/*.hpp` | Arena, vector, hashtable, buffer |
| `vj` (root) | `value_view.hpp`, `ir_view.hpp`, … | Header-only view wrappers for tests |

**View pattern**: thin C++20 types wrap C structs without changing layout.

---

## Interop bridges

See [src/interop/README.md](../../src/interop/README.md). Rule: **never reorder C struct fields** mirrored in C++.

---

## Build system (`build.zig`)

Shared helpers wire the same C++ module graph for `vj`, tools, and tests:

- `addCompilerCoreUtils`, `Lexer`, `Parser`, `Semantic`
- `addCompilerCoreIrMain`, `IrSsa`, `Codegen`, `CodegenSupport`
- `addCompilerCoreVmCore`, `VmMain`, `VmJit`, `Runtime*`, …

Default install:

```bash
zig build                                    # vj binary
zig build -Dinstall_aux_tools=true           # vjc, vjbuild, vjfmt, vjpm, vjdoc
zig build -Dinstall_bench_tools=true         # benchmark binaries
zig build test                               # 276/276 aggregate
```

Optional wrapper smoke tests: `-Dcpp20_vm`, `-Dcpp20_runtime`, `-Dcpp20_ir`, `-Dcpp20_test_framework` (see [MIGRATION_GUIDE.md](../migration/cpp20/MIGRATION_GUIDE.md)).

---

## Module inventory (default `zig build`)

| Module | Language | Notes |
|--------|----------|-------|
| Lexer / Parser / Semantic | **C++20** | LL(*) only parser path |
| IR / Codegen | **C++20** | Full pass pipeline |
| VM / Runtime | **C++20** | Interpreter + GC |
| Stdlib / REPL / tools | **C++20** | vjc, vjbuild, vjfmt, … |
| Vendor deps | C/C++ | sqlite, mbedtls, zstd, … — out of scope |

---

## Project layout

```
vj/
├── build.zig                 # Zig build; shared addCompilerCore* helpers
├── include/vj/
│   ├── *.h                   # C public API (stable ABI)
│   └── **/*.hpp              # C++ modules & views
├── src/
│   ├── main.cpp              # CLI entry
│   ├── interop/              # *_interop.cpp index
│   ├── lexer/ parser/ …      # C++20 implementation
│   └── vendor/               # third-party C/C++ (retained)
├── tests/ benchmarks/        # C++ harnesses (vendor C where needed)
└── docs/plan/                # single-track plan + wave log
```

---

## Related documents

| Document | Topic |
|----------|-------|
| [PARSER.md](PARSER.md) | LL(*) parser implementation |
| [../plan/cpp-single-track-implementation-plan.md](../plan/cpp-single-track-implementation-plan.md) | Migration execution log |
| [../migration/cpp20/MIGRATION_GUIDE.md](../migration/cpp20/MIGRATION_GUIDE.md) | Downstream / embedder notes |
| [architecture-decisions.md](architecture-decisions.md) | C++20 migration ADRs |
