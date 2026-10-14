# Week 16 — Performance Sign-Off Report

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Date: 2026-06-09. Branch: `feature/cpp20-migration-master`.  
> Goal: C++20 migration path maintains **≥ 95% of C throughput** (no benchmark > 5% slower).

## Executive summary

| Area | C baseline | C++20 / optimized | Regressions > 5% | Verdict |
|------|------------|-------------------|------------------|---------|
| **Lexer** (22 micro-benches) | `baseline.json` | `-Dcpp20_lexer=true` | **0 / 22** | **PASS** |
| **Parser** (22 micro-benches) | C lexer + C parser | C++20 lexer + C parser | **0 / 22** | **PASS** |
| **VM dispatch** | computed goto | synthetic switch | N/A (micro-bench only) | No prod change |
| **NaN-box / ValueView** | C `VjValue` API | C++ `ValueView` | **0** (faster) | **PASS** |
| **Compile time** | 39.13s | **28.86–29.97s** | — | **PASS** (< 30s) |
| **Full test suite** | — | `zig build test` | 0 failed | **PASS** |
| **Runtime bench** | `bench-runtime` | — | blocked | **DEFERRED** |

**Week 16 sign-off: PASS** for all measured throughput targets. `bench-runtime` refresh tracked as follow-up (Week 17+).

---

## Day-by-day deliverables

| Day | Focus | Report |
|-----|-------|--------|
| 76 | Lexer benchmark baseline | [WEEK16_DAY76_BASELINE_REPORT.md](WEEK16_DAY76_BASELINE_REPORT.md) |
| 77 | Lexer + parser hot path | [WEEK16_DAY77_PERF_REPORT.md](WEEK16_DAY77_PERF_REPORT.md) |
| 78 | VM dispatch + NaN-box | [WEEK16_DAY78_PERF_REPORT.md](WEEK16_DAY78_PERF_REPORT.md) |
| 79 | Compile time | [WEEK16_DAY79_COMPILE_REPORT.md](WEEK16_DAY79_COMPILE_REPORT.md) |
| 80 | This rollup | — |

---

## Lexer (Day 76–77, re-verified Day 80)

```bash
zig build bench-lexer -Dcpp20_lexer=true -- -f json -o benchmarks/benchmark_cpp20.json -i 100 -q
python3 scripts/benchmarks/compare_benchmark_json.py benchmarks/benchmark_cpp20.json benchmarks/baseline.json --threshold 5
```

| Metric | Result |
|--------|--------|
| Benchmarks compared | 22 |
| Regressions (> 5% slower) | **0** |
| Improved (> 5% faster) | **22** |
| Worst case | `lexer/1000_comments` still **−25.6%** vs baseline (faster) |

Large-file lex (`benchmarks/fixtures/largeFile.vj`, 5003 lines): Day 77 measured **0.84s → 0.82s** real on cold runs (`scripts/benchmarks/lex_perf.sh`).

---

## Parser (Day 77, re-verified Day 80)

Parser stack remains C; only the lexer switches with `-Dcpp20_lexer=true`.

```bash
zig build bench-parser -- -f json -o benchmarks/benchmark_parser_c.json -i 100 -q
zig build bench-parser -Dcpp20_lexer=true -- -f json -o benchmarks/benchmark_parser_cpp20.json -i 100 -q
python3 scripts/benchmarks/compare_benchmark_json.py benchmarks/benchmark_parser_cpp20.json benchmarks/benchmark_parser_c.json --threshold 5
```

| Metric | Result |
|--------|--------|
| Benchmarks compared | 22 |
| Regressions (> 5% slower) | **0** |
| Within ±5% | 1 (`parser/scale_10000_decls`, **−4.68%**) |
| Improved | 21 |

**TokenStream optimizations** (Day 77): LA(1) fast path, `TOKEN_STREAM_PREFETCH` (32), keyword length pre-check in `lexer.cpp`.

---

## VM (Day 78)

### Dispatch

Synthetic 3-opcode loop (`bench-dispatch`): `switch` ~13% faster than computed goto on macOS ARM64. Production VM **unchanged** — keeps `VJ_USE_COMPUTED_GOTO` in `interpreter.c` / `fast_interp.c` (100+ opcodes, tiered paths).

### NaN-box

| Hot path | C ns | C++ ValueView ns | Delta |
|----------|------|------------------|-------|
| pack/unpack int | 36313.75 | 4627.07 | −87% |
| type dispatch | 90639.60 | 26870.00 | −70% |

`static_assert`: `sizeof(VjValue) == sizeof(ValueView) == 8`.

---

## Compile time (Day 79, re-verified Day 80)

```bash
rm -rf .zig-cache zig-out && /usr/bin/time -p zig build
# real 28.86–29.97
```

| Metric | Before | After |
|--------|--------|-------|
| Clean debug `zig build` | 39.13s | **< 30s** |
| Default install | vj + tools + 15 benchmarks | **vj only** |

Restore full install: `zig build -Dinstall_aux_tools=true -Dinstall_bench_tools=true`.

Header compile wins: `codegen.hpp` PIMPL, `test.hpp` `extern template`.

---

## Known gap: `bench-runtime`

`zig build bench-runtime` still fails — `benchmarks/runtime_bench.c` uses removed APIs (`gen_gc_init`, 2-arg `gen_gc_alloc`, stack `FastAllocator`, legacy shape helpers). Day 78 micro-benchmarks (`bench-dispatch`, `bench-value-nanbox*`) cover dispatch and NaN-box until runtime bench is refreshed.

**Follow-up**: rewrite `runtime_bench.c` against current `gen_gc.hpp` / `allocator.h` / `shape.h` (Week 17 backlog).

---

## Reproduction checklist

```bash
# Throughput sign-off
python3 scripts/benchmarks/compare_benchmark_json.py benchmarks/benchmark_cpp20.json benchmarks/baseline.json --threshold 5
python3 scripts/benchmarks/compare_benchmark_json.py benchmarks/benchmark_parser_cpp20.json benchmarks/benchmark_parser_c.json --threshold 5

# VM micro-benches (on demand)
zig build -Dinstall_bench_tools=true   # or rely on bench-* steps
zig build bench-dispatch -- -f json -o benchmarks/benchmark_dispatch.json -i 100 -q
zig build bench-value-nanbox -- -f json -o benchmarks/benchmark_value_nanbox_c.json -i 100 -q
zig build bench-value-nanbox-cpp -- -f json -o benchmarks/benchmark_value_nanbox_cpp.json -i 100 -q

# Compile + tests
rm -rf .zig-cache zig-out && /usr/bin/time -p zig build
zig build test
```

---

## Conclusion

C++20 lexer path meets the Week 16 contract: **zero benchmarks regress more than 5%** versus C baselines; the majority show substantial improvements. Parser end-to-end (C parser + C++20 lexer) meets the same bar. Compile time target (< 30s debug build) is met. Week 16 performance work is **complete**; proceed to Week 17 documentation.
