# VJ Language CLI Tools Analysis

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date**: 2026-02-12
**Status**: Historical technical snapshot (2026-02-12), not a current release or public-support contract.

> **Superseded for current decisions.** This analysis predates the C++20
> single-track migration, current tool ownership, and the portable-release
> contract. It must not be used to claim that all six source-build tools are
> formally shipped, that Windows is a current published-release target, or that
> the listed implementation paths remain current. For current product scope,
> read [`../plan/vj-product-direction-2026-07-18.md`](../plan/vj-product-direction-2026-07-18.md),
> [`../plan/vj-release-distribution-architecture-plan-2026-07-18.md`](../plan/vj-release-distribution-architecture-plan-2026-07-18.md),
> and [`../project/RELEASE.md`](../project/RELEASE.md).

## Executive Summary

VJ Language has successfully implemented **6 core CLI tools** with cross-platform release builds:
- ✅ `vj` - Main runtime/compiler with REPL
- ✅ `vjc` - Standalone compiler with LLVM backend
- ✅ `vjbuild` - Project build tool with incremental compilation
- ✅ `vjpm` - Package manager
- ✅ `vjdoc` - Documentation generator
- ✅ `vjfmt` - Code formatter

**Missing Tools**: `vjtest` (test runner), `vjlint` (linter CLI), `vjprof` (profiler), `vjbench` (benchmark runner)

---

## ✅ COMPLETED TOOLS

### 1. `vj` - Main Runtime/Compiler ✅
**Location**: `src/main.c`, `$VJ_ARTIFACT_ROOT/bin/vj`
**Commands**: `run`, `lex`, `debug`, `debug-server`, `repl`, `version`, `help`
**Features**: Full compilation pipeline, bytecode interpreter, GC, REPL, debug protocol
**Architecture**: Modern subcommand-based CLI (legacy removed 2026-02-10)

### 2. `vjc` - Standalone Compiler ✅
**Location**: `src/tools/vjc.c`, `$VJ_ARTIFACT_ROOT/bin/vjc`
**Features**: Bytecode compilation, optimization levels (O0-O3), LLVM backend, cross-compilation, bytecode linker
**Backends**: Native x86-64/ARM64 assembly, LLVM IR emission
**Status**: Production-ready with 721 lines implementation

### 3. `vjbuild` - Build Tool ✅
**Location**: `src/tools/vjbuild.c`, `$VJ_ARTIFACT_ROOT/bin/vjbuild`
**Commands**: `build`, `run`, `check`, `clean`, `--cross <platform>`
**Features**: Incremental compilation, build caching, parallel execution, multiple targets
**Configuration**: `vj.build.json` for project setup

### 4. `vjpm` - Package Manager ✅
**Location**: `src/package/vjpm.c`, `$VJ_ARTIFACT_ROOT/bin/vjpm`
**Commands**: `init`, `install`, `add`, `remove`, `update`, `list`, `run`, `publish`, `search`, `info`, `outdated`, `audit`, `cache clean`
**Features**: Semantic versioning, lock files, dependency resolution, registry client

### 5. `vjdoc` - Documentation Generator ✅
**Location**: `src/docgen/docgen_main.c`, `$VJ_ARTIFACT_ROOT/bin/vjdoc`
**Formats**: HTML, Markdown, JSON
**Features**: Multiple themes, custom CSS, single/multi-page output, cross-referencing

### 6. `vjfmt` - Code Formatter ✅
**Location**: `src/format/formatter.c`, `src/tools/vjfmt.c`, `$VJ_ARTIFACT_ROOT/bin/vjfmt`
**Commands**: Format, `--check`, `--diff`, `-r` (recursive)
**Features**: AST-based formatting, configurable rules, CI/CD integration
**Status**: 820 lines formatter + 405 lines CLI

---

## ❌ MISSING TOOLS

### 1. `vjtest` - Test Runner ❌
**Priority**: CRITICAL
**Comparison**: Like `pytest` (Python), `cargo test` (Rust), `go test` (Go)

**Expected**: Test discovery, execution engine, coverage integration, parallel running
**Current**: Testing framework exists in C (`src/stdlib/testing.h`), but no VJ-based CLI
**Estimated Work**: 4-6 days

### 2. `vjlint` - Linter CLI ⚠️
**Priority**: MEDIUM
**Comparison**: Like `pylint`, `eslint`, `clippy`

**Status**: Linting engine exists (`src/semantic/linter.c`), needs CLI wrapper
**Missing**: CLI wrapper, config file support, auto-fix mode
**Estimated Work**: 1-2 days

### 3. `vjprof` - Profiler ❌
**Priority**: LOW
**Comparison**: Like `python -m cProfile`, `cargo flamegraph`

**Status**: Profiling infrastructure exists (`src/runtime/perf_tracker.c`), needs CLI
**Estimated Work**: 2-3 days

### 4. `vjbench` - Benchmark Runner ❌
**Priority**: LOW
**Comparison**: Like `cargo bench` (Rust)

**Status**: Benchmarks exist in C (`benchmarks/`), needs VJ-based framework
**Estimated Work**: 3-4 days

---

## 📊 Language Ecosystem Comparison

| Tool          | Java          | Python        | Rust          | VJ Language   |
|---------------|---------------|---------------|---------------|---------------|
| Main          | `java`        | `python`      | `rustc`       | `vj` ✅       |
| Compiler      | `javac`       | -             | `rustc`       | `vjc` ✅      |
| Build         | `gradle/mvn`  | -             | `cargo`       | `vjbuild` ✅  |
| Package       | `mvn`         | `pip`         | `cargo`       | `vjpm` ✅     |
| Formatter     | (3rd party)   | `black`       | `rustfmt`     | `vjfmt` ✅    |
| Docs          | `javadoc`     | -             | `cargo doc`   | `vjdoc` ✅    |
| Type Check    | -             | `mypy`        | `cargo check` | `vjc --check` ✅ |
| Linter        | -             | `pylint`      | `clippy`      | `vjlint` ⚠️   |
| Test          | `junit`       | `pytest`      | `cargo test`  | `vjtest` ❌   |
| Bench         | -             | -             | `cargo bench` | `vjbench` ❌  |
| Profiler      | `jvisualvm`   | `cProfile`    | `flamegraph`  | `vjprof` ❌   |

**Legend**: ✅ Complete | ⚠️ Partial | ❌ Missing

---

## 🎯 Priorities & Roadmap

### Immediate Priority
1. **`vjtest`** (4-6 days) - Test runner with VJ-based tests
2. **`vjlint`** (1-2 days) - CLI wrapper for existing linter

### Future Enhancements
3. **`vjprof`** (2-3 days) - Profiler CLI
4. **`vjbench`** (3-4 days) - Benchmark runner
5. Watch mode for `vjc --check` (1-2 days)
6. Error explanation system (2-3 days)

### Completed ✅
- ~~`vjc` standalone compiler~~ (2026-02-05)
- ~~`vjbuild` build tool~~ (2026-02-06)
- ~~`vjfmt` code formatter~~ (2026-02-09)
- ~~CLI modernization~~ (2026-02-10)
- ~~Generic constraints~~ (2026-02-09, 100%)
- ~~Preprocessor~~ (2026-02-11, 100%)

---

## 📦 Build System

**Platforms**: Linux (x86_64, aarch64), macOS (x86_64, aarch64), Windows (x86_64)
**Commands**: `zig build`, `zig build release-all`, `zig build test`
**Outputs**: `vj`, `vjc`, `vjbuild`, `vjpm`, `vjdoc`, `vjfmt`
**Tests**: 648+ tests across 20+ categories

**Cross-Platform Builds**:
```bash
zig build release-linux-x86_64
zig build release-linux-aarch64
zig build release-macos-x86_64
zig build release-macos-aarch64
zig build release-windows-x86_64
```

---

## � Stage 8 Status

**Focus**: Language features (modules, exceptions, interfaces, lambdas, patterns, generics, preprocessor)
**Completion**: 95-98% complete

### Recently Completed Features ✅
- Module system (95%)
- Exception handling (100%)
- Interface declarations (100%)
- Lambda expressions (100% - 46 tests passing)
- Pattern matching (100% - all patterns working)
- Control flow with defer (100%)
- Generic constraints (100% - full implementation 2026-02-09)
- Preprocessor (100% - 14/14 tests passing 2026-02-11)

### Language Feature Status
All core language features for Stage 8 are complete. CLI tooling gaps (`vjtest`, `vjlint`) are infrastructure improvements, not language features.

---

## 🔍 Summary

**What We Have**: 6 implemented CLI-oriented tools in the repo-maintainer/developer workflow, but they are not public Stage 9 GA proof by themselves.

**What's Missing**: Standard developer tooling - test runner (`vjtest`), linter CLI (`vjlint`), profiler (`vjprof`), benchmark runner (`vjbench`).

**Next Steps**: Focus on `vjtest` (4-6 days) and `vjlint` (1-2 days) to achieve feature parity with mature language ecosystems.

---

## 📚 Key Source Files

**Build**: `build.zig` (7,363 lines), `build_utils.zig` (136 lines), `Makefile` (243 lines)
**Main Tools**: `src/main.c`, `src/tools/vjc.c` (721), `src/tools/vjbuild.c` (837), `src/package/vjpm.c` (271), `src/docgen/docgen_main.c` (358), `src/format/formatter.c` (820)
**Build API**: `include/vj/build.hpp` (693 lines)
**Binaries**: `$VJ_ARTIFACT_ROOT/bin/{vj,vjc,vjbuild,vjpm,vjdoc,vjfmt}`
**Tests**: 648+ tests passing

---

## ✅ Completed Milestones (2026-02-05 to 2026-02-11)

- 2026-02-05: `vjc` standalone compiler
- 2026-02-06: LLVM backend, `vjbuild` CLI, bytecode linker, cross-compilation
- 2026-02-06 evening: Modern subcommand-based CLI architecture for `vj`
- 2026-02-07: VSCode extension pattern matching support
- 2026-02-09: Generic constraints 100% complete, `vjfmt` code formatter
- 2026-02-10: Legacy functionality removed - modern CLI only
- 2026-02-11: Preprocessor implementation (14/14 tests passing)

---

## 📄 Conclusion

**Status**: VJ currently has 6 implemented CLI-oriented tools in the source tree, but the public Stage 9 release contract still ships only `vj` and the overall line remains `Alpha / early Beta`.

Public readiness and shipped-binary truth should be read from `docs/project/RELEASE.md#current-public-release-state` and `docs/project/RELEASE.md#stage-9-public-install-binary-inventory`, not from this historical subsystem analysis in isolation.

**Next Focus**: Implement `vjtest` (4-6 days) and `vjlint` CLI wrapper (1-2 days) to achieve feature parity with Python/Rust/Java.

---

**Generated**: 2026-02-05
**Last Updated**: 2026-02-12 (Document tidied)
