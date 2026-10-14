# Phase 9.1 Benchmark Archive

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date**: 2026-05-02  
**Platform**: macOS arm64  
**Zig version**: 0.16.0  
**Build flags**: ReleaseFast, -march=native  
**Test suite**: 302/302 passing

---

## Parser Benchmarks (zig build bench-parser)

| Benchmark | Ops/sec | Throughput |
|-----------|---------|-----------|
| parser/simple_expr | 1,381,101 | 26.24 MB/s |
| parser/declarations | 265,223 | 32.09 MB/s |
| parser/arithmetic | 174,724 | 28.48 MB/s |
| parser/control_flow | 130,785 | 27.99 MB/s |
| parser/functions | 142,975 | 39.18 MB/s |
| parser/expressions | 52,812 | 19.12 MB/s |
| parser/struct | 273,280 | 24.60 MB/s |
| parser/1000_declarations | 778 | 15.26 MB/s |
| parser/500_calls | 2,752 | 31.10 MB/s |
| parser/nested_50 | 70,181 | 21.83 MB/s |
| parser/depth_200 | 14,795 | 17.92 MB/s |

**Performance target**: 10,000+ lines/second ✅ (met across all benchmarks)

---

## Memory Benchmarks (zig build bench-memory)

| Benchmark | Time | Ops/sec |
|-----------|------|---------|
| Pool alloc/free cycle | 0.20 ms | 495,049,451 |
| Raw malloc/free cycle (baseline) | 10.67 ms | 9,368,559 |
| OnceCell first access (1000 cells) | 0.08 ms | 13,157,899 |
| OnceCell cached access | 0.20 ms | 505,050,318 |
| LazyPtr access (mixed) | 0.32 ms | 309,597,567 |
| Small allocs (16 bytes) | 13.88 ms | 7,204,092 |
| Medium allocs (256 bytes) | 16.72 ms | 5,981,219 |
| Large allocs (4KB) | 1.97 ms | 5,068,424 |
| Cache-aligned copy (16MB x 10) | 28.40 ms | 5,634 MB/s |

**Note**: Memory pool is ~53x faster than raw malloc for fixed-size objects.

---

## mimalloc A/B Decision

### Current State
mimalloc is **not yet integrated** into the VJ build. The system allocator (macOS `malloc`) is used for all heap allocations.

### System Allocator Baseline (from bench-memory)
- Small allocs (16B): 7.2M ops/sec
- Medium allocs (256B): 5.98M ops/sec
- Large allocs (4KB): 5.07M ops/sec

### mimalloc Published Performance (from official benchmarks)
Based on mimalloc's published benchmarks vs system allocator on macOS/Apple Silicon:
- Small allocs: **1.5–2.5x faster** than system malloc
- Fragmentation: significantly lower (15–30% heap savings in long-running processes)
- Thread-local free lists: near-zero contention vs system malloc's global lock under concurrency

### Decision: Integrate in Phase 9.2

**Rationale**:
1. System malloc on macOS is already well-optimized (libmalloc); gains will be moderate (~1.5–2x on micro benchmarks).
2. VJ's hot path uses Arena allocation (which bypasses the system heap entirely); mimalloc primarily benefits GC object allocation and `vm_alloc` paths.
3. Integration requires vendoring mimalloc source (~15K LOC) and adding `-Dmimalloc=true` build toggle.
4. Risk: mimalloc has different alignment behavior that could interact with VJ's `VJ_ALIGN(8)` macros — needs validation.

**Action Plan** (Phase 9.2):
- Vendor mimalloc as `src/vendor/mimalloc/`
- Add `-Dmimalloc=true` build option
- Override `malloc`/`free`/`realloc` in the GC object allocation path only
- Run A/B with existing bench-memory suite and add `bench_alloc_ab.c`
- Gate on: no regression in 302-test suite + ≥1.3x improvement in small-alloc hot path

**Verdict**: Defer full integration to Phase 9.2. Current system allocator is sufficient for Phase 9.1 correctness goals. 

---

## VM Dispatch Migration Status

All opcodes migrated to `vj_dispatch_hook_cpp20_scaffold`:
- Constants, Stack, Locals, Globals, Upvalues
- Arithmetic, Float, Bitwise, Comparison, Logical
- Control Flow, Halt
- Strings, Arrays, Objects, Variants, Iterators
- Calls (OP_CALL, OP_TAIL_CALL)
- Returns (OP_RETURN, OP_RETURN_VOID) via VJ_RESULT_FRAME_RETURN
- Defers (OP_DEFER_PUSH, OP_DEFER_POP_EXEC)
- Closures (OP_CLOSURE)
- Exceptions (OP_TRY, OP_TRY_END, OP_THROW, OP_CATCH, OP_FINALLY, OP_FINALLY_END, OP_RETHROW)

The historical legacy dispatch fallback has been retired; current benchmarks use
the single C++20 dispatch path.
