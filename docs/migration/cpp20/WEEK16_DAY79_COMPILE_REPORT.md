# Week 16 Day 79 — Compile Time Optimization Report

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Date: 2026-06-09. Branch: `feature/cpp20-migration-master`. Machine: macOS ARM64, LLVM 18.

## Summary

| Metric | Before | After | Target |
|--------|--------|-------|--------|
| Clean `time zig build` (Debug) | **39.13s** | **29.97s** | < 30s |
| Default install artifacts | vj + 5 tools + 15+ benchmarks | **vj only** | — |
| `zig build test` | Pass | Pass | Pass |

## Root cause

Default `zig build` ran the **install** step, which compiled **every** `b.installArtifact(...)` target. That included 15+ benchmark/profile executables (many recompiling parser/lexer stacks in ReleaseFast) plus auxiliary tools — even when developers only needed the `vj` binary.

## Changes

### 1. Lazy install for benchmarks (`-Dinstall_bench_tools`)

Benchmark binaries build **on demand** via `bench-*` and `profile-llstar`; the
obsolete C-based `demo-profiling` target has been removed from the C++20-only
build and is covered by the maintained semantic and profiler test lanes.

```bash
# Opt back in to old behaviour
zig build -Dinstall_bench_tools=true
```

### 2. Lazy install for auxiliary tools (`-Dinstall_aux_tools`)

`vjpm`, `vjc`, `vjbuild`, `vjfmt`, `vjdoc` are skipped on default install. Steps still work:

```bash
zig build vjc
zig build vjbuild
zig build -Dinstall_aux_tools=true   # install all aux tools
```

### 3. PIMPL: `codegen/codegen.hpp`

Moved IR/PGO-heavy pass implementations into `src/codegen/codegen_passes.cpp`. The public header now forward-declares `IRModule` and hides `PassManager` / pass state behind `std::unique_ptr<Impl>`.

### 4. `extern template`: `tests/test.hpp`

Added `extern template class FixtureRunner<TestFixture>;` with explicit instantiation in `tests/test_fixture_inst.cpp` (linked by `test-cpp20-test-framework`).

## Measurement

```bash
rm -rf .zig-cache zig-out
/usr/bin/time -p zig build
# real 29.97

zig build --summary all
# install vj only (compile ~23s + LLVM link)

# Full developer toolchain restore
zig build -Dinstall_aux_tools=true -Dinstall_bench_tools=true
```

## Notes

- Main `vj` compile remains ~23s; LLVM link dominates remaining wall time.
- Further header slimming (parser/semantic includes in `main.cpp` bridge) is Week 18 cleanup scope.
- `codegen_passes.cpp` is ready for C++ pass-manager wiring; not yet linked into the main `vj` binary.

## Next (Day 80)

Full Week 16 performance rollup, refresh stale `bench-runtime`, final `perf(migration/w16)` commit.
