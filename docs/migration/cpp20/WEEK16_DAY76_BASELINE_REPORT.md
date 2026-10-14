# Week 16 Day 76 — Benchmark Baseline Report

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Date: 2026-06-13. Branch: `feature/cpp20-migration-master`.

## Summary

| Metric | Result |
|--------|--------|
| Suite | Lexer (`benchmarks/bench_lexer.c`, 22 benchmarks) |
| C++20 build | `-Dcpp20_lexer=true`, `ReleaseFast` |
| C baseline | `benchmarks/baseline.json` (historical C lexer run) |
| Regressions (>5% slower) | **0** |
| Improved (>5% faster) | **22 / 22** |

No lexer benchmark exceeds the 5% regression threshold versus the stored C baseline. All measured cases are faster under the C++20 lexer build on this machine.

## Methodology

```bash
# C++20 lexer benchmark (JSON)
zig build bench-lexer -Dcpp20_lexer=true -- -f json -o benchmarks/benchmark_cpp20.json -i 100 -q

# Compare vs C baseline
python3 scripts/benchmarks/compare_benchmark_json.py \
  benchmarks/benchmark_cpp20.json \
  benchmarks/baseline.json \
  --threshold 5
```

**Notes:**
- Comparison uses `mean_ns` per benchmark (lower is better).
- Baseline was captured from the legacy C lexer; current run uses `lexer.cpp` + interop when `-Dcpp20_lexer=true`.
- Large improvements may reflect both C++ implementation quality and different capture hardware; re-baseline on a fixed CI runner before Week 16 Day 80 sign-off.

## Hotspots for follow-up (Week 16 Days 77–78)

Even with no regressions, continue profiling on:

1. **Parser** — `zig build bench-parser` (still C lexer/parser in target; migrate next)
2. **VM dispatch** — `zig build bench-runtime` after `-Dcpp20_vm=true` coverage expands
3. **Compile time** — Day 79 `time zig build` target

## Detailed comparison

| Benchmark | Baseline ns | Current ns | Delta % | Status |
|-----------|-------------|------------|---------|--------|
| `lexer/1000_calls` | 150949.21 | 88336.68 | -41.48 | IMPROVED |
| `lexer/1000_comments` | 37701.17 | 24034.58 | -36.25 | IMPROVED |
| `lexer/1000_declarations` | 205717.29 | 117333.35 | -42.96 | IMPROVED |
| `lexer/arithmetic` | 4209.82 | 1607.07 | -61.83 | IMPROVED |
| `lexer/comments` | 939.47 | 416.65 | -55.65 | IMPROVED |
| `lexer/complex_program` | 14623.17 | 7756.65 | -46.96 | IMPROVED |
| `lexer/control_flow` | 4414.46 | 1839.56 | -58.33 | IMPROVED |
| `lexer/declarations` | 2765.65 | 1099.17 | -60.26 | IMPROVED |
| `lexer/functions` | 5868.76 | 2292.50 | -60.94 | IMPROVED |
| `lexer/keywords` | 3523.42 | 1370.85 | -61.09 | IMPROVED |
| `lexer/long_identifiers` | 32595.06 | 12289.60 | -62.30 | IMPROVED |
| `lexer/nested` | 6888.38 | 2779.95 | -59.64 | IMPROVED |
| `lexer/nested_100` | 17080.13 | 5085.36 | -70.23 | IMPROVED |
| `lexer/numbers` | 2458.36 | 1125.00 | -54.24 | IMPROVED |
| `lexer/operators` | 7053.50 | 2661.65 | -62.26 | IMPROVED |
| `lexer/scale_10000_decls` | 1755548.80 | 699583.30 | -60.15 | IMPROVED |
| `lexer/scale_1000_decls` | 189801.61 | 92297.10 | -51.37 | IMPROVED |
| `lexer/scale_100_decls` | 18693.94 | 10423.75 | -44.24 | IMPROVED |
| `lexer/scale_5000_decls` | 916439.70 | 356716.70 | -61.08 | IMPROVED |
| `lexer/scale_500_decls` | 101012.67 | 48464.59 | -52.02 | IMPROVED |
| `lexer/simple_expr` | 366.20 | 129.16 | -64.73 | IMPROVED |
| `lexer/strings` | 2087.36 | 1064.19 | -49.02 | IMPROVED |

## Regressions

None above the 5% threshold.
