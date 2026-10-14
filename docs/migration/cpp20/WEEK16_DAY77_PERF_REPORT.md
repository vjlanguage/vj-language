# Week 16 Day 77 — Lexer + Parser Performance Report

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> Date: 2026-06-13. Branch: `feature/cpp20-migration-master`.

## Summary

| Area | Result |
|------|--------|
| Lex hot path (`5003`-line fixture) | C: **0.84s** real → C++20: **0.82s** real (`scripts/benchmarks/lex_perf.sh`) |
| Parser benchmarks (22 cases) vs C lexer | **0 regressions >5%**, 22/22 improved |
| `zig build test` | Pass |

## Optimizations applied

1. **`TokenStream` LA(1) fast path** — skip `sync()` when current token is already buffered (`token_stream.c` / `.cpp`).
2. **Lookahead prefetch** — `TOKEN_STREAM_PREFETCH` (32) on buffer miss to improve repeated `LA(k)` cache hits.
3. **Keyword lookup** — length check before `string_view` compare in `lexer.cpp` (zero-copy preserved).

## Lexer analysis

Fixture: `benchmarks/fixtures/largeFile.vj` (5000 `let` declarations).

```bash
zig build                              # C lexer
./scripts/benchmarks/lex_perf.sh                  # real 0.84s

zig build -Dcpp20_lexer=true           # C++20 lexer
./scripts/benchmarks/lex_perf.sh                  # real 0.82s
```

macOS note: `perf stat` unavailable; `scripts/benchmarks/lex_perf.sh` falls back to `/usr/bin/time`. On Linux, the script uses `perf stat` when installed.

**string_view**: C++ lexer stores lexemes as `std::string_view` pointing into source; `lexer_interop.cpp` exports `lexeme`/`length` without copying.

## Parser benchmarks

```bash
zig build bench-parser -- -f json -o benchmarks/benchmark_parser_c.json -i 100 -q
zig build bench-parser -Dcpp20_lexer=true -- -f json -o benchmarks/benchmark_parser_cpp20.json -i 100 -q
python3 scripts/benchmarks/compare_benchmark_json.py benchmarks/benchmark_parser_cpp20.json benchmarks/benchmark_parser_c.json --threshold 5
```

Parser stack remains C; only lexer switches with `-Dcpp20_lexer=true`. Largest wins on scale tests (e.g. `parser/scale_100_decls` **-92%** mean_ns).

## Detailed parser comparison

| Benchmark | Baseline ns (C) | Current ns (C++20) | Delta % | Status |
|-----------|-----------------|---------------------|---------|--------|
| `parser/1000_declarations` | 686570.80 | 176750.44 | -74.26 | IMPROVED |
| `parser/500_calls` | 196844.56 | 60678.36 | -69.17 | IMPROVED |
| `parser/arithmetic` | 6402.91 | 1422.09 | -77.79 | IMPROVED |
| `parser/binary_chain_100` | 101476.24 | 3804.15 | -96.25 | IMPROVED |
| `parser/comparisons_50` | 937096.63 | 163647.09 | -82.54 | IMPROVED |
| `parser/control_flow` | 7496.63 | 2463.75 | -67.14 | IMPROVED |
| `parser/declarations` | 2587.08 | 946.66 | -63.41 | IMPROVED |
| `parser/depth_10` | 2176.27 | 890.43 | -59.08 | IMPROVED |
| `parser/depth_100` | 29611.23 | 9262.08 | -68.72 | IMPROVED |
| `parser/depth_200` | 115346.27 | 15505.40 | -86.56 | IMPROVED |
| `parser/depth_25` | 5115.79 | 2086.23 | -59.22 | IMPROVED |
| `parser/depth_50` | 9687.10 | 4011.66 | -58.59 | IMPROVED |
| `parser/expressions` | 22604.19 | 3882.97 | -82.82 | IMPROVED |
| `parser/functions` | 14772.08 | 1814.99 | -87.71 | IMPROVED |
| `parser/nested_50` | 9245.01 | 4085.83 | -55.81 | IMPROVED |
| `parser/scale_10000_decls` | 62757733.40 | 13404120.70 | -78.64 | IMPROVED |
| `parser/scale_1000_decls` | 1289709.10 | 179630.84 | -86.07 | IMPROVED |
| `parser/scale_100_decls` | 162734.96 | 12553.34 | -92.29 | IMPROVED |
| `parser/scale_5000_decls` | 30118312.70 | 3272791.50 | -89.13 | IMPROVED |
| `parser/scale_500_decls` | 650590.82 | 76242.46 | -88.28 | IMPROVED |
| `parser/simple_expr` | 360.83 | 205.83 | -42.96 | IMPROVED |
| `parser/struct` | 5569.62 | 1240.41 | -77.73 | IMPROVED |

## Regressions

None above the 5% threshold.

## Next (Day 78)

VM dispatch loop analysis (`bench-runtime`, `-Dcpp20_vm=true` when applicable).
