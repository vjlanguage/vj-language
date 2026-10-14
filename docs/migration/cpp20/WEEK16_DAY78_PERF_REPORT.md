# Week 16 Day 78 — VM Dispatch & NaN-box Performance Report

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Date: 2026-06-09. Branch: `feature/cpp20-migration-master`.

## Summary

| Area | Result |
|------|--------|
| Dispatch micro-bench (`bench-dispatch`) | `switch` **~13% faster** than computed goto on synthetic 3-opcode loop (macOS ARM64) |
| Production VM | Keeps **computed goto** (`VJ_USE_COMPUTED_GOTO` in `interpreter.c`, `fast_interp.c`) |
| NaN-box C vs C++ `ValueView` | **0 regressions**; layout verified 8-byte; C++ hot paths ≥ C |
| `zig build test` | Pass |
| `zig build bench-runtime` | **Blocked** — `runtime_bench.c` API drift (pre-existing; not Day 78 scope) |

## Dispatch loop analysis

Production interpreter uses **direct threading / computed goto** on GCC/Clang:

```138:140:src/vm/interpreter.c
#  define VJ_USE_COMPUTED_GOTO 1
#ifdef VJ_USE_COMPUTED_GOTO
```

Added isolated micro-benchmark `benchmarks/bench_dispatch.c` comparing a 256-byte synthetic bytecode loop (3 opcodes × 200 outer iterations):

```bash
zig build bench-dispatch -- -f json -o benchmarks/benchmark_dispatch.json -i 100 -q
```

| Benchmark | Mean ns | Ops/sec | vs switch |
|-----------|---------|---------|-----------|
| `dispatch/computed_goto` | 40637.55 | 24607.78 | +15.3% slower |
| `dispatch/switch` | 35249.18 | 28369.45 | baseline |

**Interpretation**: On this small synthetic loop, Clang optimizes `switch` slightly better than `goto*` indirect threading. The real VM has **100+ opcodes**, handler-local state, and tiered paths (`fast_interp.c`); micro-bench results do **not** justify switching production dispatch to `switch`. **No change** to `interpreter.c`.

## NaN-box / ValueView efficiency

C API: `include/vj/value.hpp` (inline NaN-box, 64-bit `VjValue`).

C++ wrapper: `include/vj/value_view.hpp` — header-only `vj::ValueView`, no heap, copies one `uint64_t`.

Compile-time checks in `bench_value_nanbox_cpp.cpp`:

- `static_assert(sizeof(VjValue) == sizeof(uint64_t))`
- `static_assert(sizeof(vj::ValueView) == sizeof(VjValue))`

Benchmarks (10 000 ops/iteration, 100 timed iterations):

```bash
zig build bench-value-nanbox -- -f json -o benchmarks/benchmark_value_nanbox_c.json -i 100 -q
zig build bench-value-nanbox-cpp -- -f json -o benchmarks/benchmark_value_nanbox_cpp.json -i 100 -q
```

| Hot path | C mean ns | C++ ValueView mean ns | Delta % | Status |
|----------|-----------|------------------------|---------|--------|
| pack / unpack int | 36313.75 | 4627.07 | -87.26 | IMPROVED |
| type tag dispatch | 90639.60 | 26870.00 | -70.36 | IMPROVED |

C++ bench uses `volatile` loop bound to prevent DCE (C bench uses `volatile` accumulator — slightly different anti-optimization style). Both confirm **`ValueView` adds no layout overhead** and hot paths remain inline-friendly.

## Known gap: `bench-runtime`

`zig build bench-runtime` fails (21 errors): `benchmarks/runtime_bench.c` uses stale signatures for `gen_gc_alloc`, `allocator`, and `shape` APIs. Track under Week 16 Day 80 cleanup or a dedicated runtime-bench refresh; Day 78 deliverables use the new targeted micro-benchmarks above.

## Build targets added

| Step | Source |
|------|--------|
| `bench-dispatch` | `benchmarks/bench_dispatch.c` |
| `bench-value-nanbox` | `benchmarks/bench_value_nanbox.c` |
| `bench-value-nanbox-cpp` | `benchmarks/bench_value_nanbox_cpp.cpp` |

## Next (Day 80)

Full Week 16 performance rollup, refresh stale `bench-runtime`, final `perf(migration/w16)` commit.
