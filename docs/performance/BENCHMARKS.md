# VJ Language Benchmark Methodology

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the benchmarking methodology used for the VJ language compiler and runtime.

## Table of Contents

1. [Overview](#overview)
2. [Benchmark Categories](#benchmark-categories)
3. [Measurement Methodology](#measurement-methodology)
4. [Statistical Analysis](#statistical-analysis)
5. [Regression Detection](#regression-detection)
6. [Running Benchmarks](#running-benchmarks)
7. [Interpreting Results](#interpreting-results)
8. [Adding New Benchmarks](#adding-new-benchmarks)

## Overview

Our benchmarking infrastructure provides:

- **Comprehensive coverage** of all compiler stages and runtime components
- **Statistical rigor** with proper warmup, iteration counts, and analysis
- **Regression detection** with configurable thresholds and trend analysis
- **CI integration** for automated performance monitoring
- **Cross-language comparison** against other languages

## Benchmark Categories

### Compiler Benchmarks

| Category | Description | Key Metrics |
|----------|-------------|-------------|
| **Lexer** | Token scanning performance | Tokens/second, throughput |
| **Parser** | AST construction | Nodes/second, memory usage |
| **Semantic** | Type checking, resolution | Symbols/second |
| **Codegen** | IR and native code generation | Instructions/second |
| **Optimization** | SSA, DCE, inlining passes | Improvement ratio |

### Runtime Benchmarks

| Category | Description | Key Metrics |
|----------|-------------|-------------|
| **Memory** | Allocation, GC performance | Allocs/second, pause times |
| **Crypto** | Hash functions, encryption | MB/second |
| **Concurrency** | Threads, channels, atomics | Operations/second |

### Standard Benchmarks

Cross-language comparison using standard algorithms:

1. **Fibonacci** (recursive/iterative) - Function call overhead
2. **Prime Sieve** - Loop and arithmetic performance
3. **N-Body** - Floating point, array access
4. **Binary Trees** - Allocation, GC stress
5. **String Concatenation** - String handling
6. **Hash Table** - Hash function, memory access
7. **Matrix Multiplication** - Nested loops, cache usage
8. **Quicksort** - Recursion, array manipulation
9. **JSON Parse** - Parser performance

## Measurement Methodology

### Timing

```c
// High-resolution timing
typedef struct {
    uint64_t start_ns;
    uint64_t end_ns;
    uint64_t elapsed_ns;
} TimingMeasurement;
```

We use platform-specific high-resolution timers:
- **macOS**: `mach_absolute_time()`
- **Linux**: `clock_gettime(CLOCK_MONOTONIC)`
- **Windows**: `QueryPerformanceCounter()`

### Warmup

Before measurement, we run warmup iterations to:
- Populate CPU caches
- Stabilize memory allocator state

**Default**: 10 warmup iterations (configurable)

### Iteration Count

We use adaptive iteration counts:

```c
// Target measurement time: 100ms minimum
// Maximum iterations: 10,000,000
// Minimum iterations: 100

size_t calculate_iterations(double single_run_ns) {
    size_t target_ns = 100 * 1000 * 1000;  // 100ms
    size_t iters = (size_t)(target_ns / single_run_ns);
    return clamp(iters, 100, 10000000);
}
```

### Outlier Handling

We use the IQR (Interquartile Range) method:

1. Calculate Q1 (25th percentile) and Q3 (75th percentile)
2. Compute IQR = Q3 - Q1
3. Flag values outside [Q1 - 1.5×IQR, Q3 + 1.5×IQR]
4. Report outlier percentage

## Statistical Analysis

### Metrics Collected

| Metric | Description | Formula |
|--------|-------------|---------|
| **Mean** | Average time | Σ(xᵢ) / n |
| **Median** | 50th percentile | Middle value |
| **Std Dev** | Spread measure | √(Σ(xᵢ - μ)² / n) |
| **Min/Max** | Range bounds | - |
| **P95/P99** | Tail latencies | 95th/99th percentile |
| **Ops/sec** | Throughput | 1e9 / mean_ns |

### Coefficient of Variation

We track CV (stddev/mean) to assess measurement stability:

| CV Range | Interpretation |
|----------|---------------|
| < 1% | Excellent stability |
| 1-5% | Good stability |
| 5-10% | Acceptable |
| > 10% | High variance (investigate) |

### Confidence Intervals

We report 95% confidence intervals using the t-distribution:

```
CI = mean ± (t_critical × stddev / √n)
```

## Regression Detection

### Threshold-Based Detection

Default threshold: **5%** increase in mean time

```c
typedef enum {
    REGRESSION_NONE,        // Within threshold
    REGRESSION_MINOR,       // Slight, not significant
    REGRESSION_SIGNIFICANT, // > threshold, significant
    REGRESSION_SEVERE,      // > 20% slower
} RegressionSeverity;
```

### Statistical Significance

We use Welch's t-test for unequal variances:

```c
TTestResult welch_ttest(
    double mean1, double stddev1, size_t n1,
    double mean2, double stddev2, size_t n2,
    double confidence  // 0.95 for 95% confidence
);
```

A regression is considered significant if:
1. Change exceeds threshold AND
2. t-test shows statistical significance (p < 0.05)

### Trend Analysis

We perform linear regression on historical data:

- **Slope**: Change per run (ns/run)
- **R²**: Coefficient of determination (goodness of fit)
- **Degrading**: Flagged if slope > 0 AND R² > 0.5 AND total change > 5%

## Running Benchmarks

### Quick Run

```bash
# Run all benchmarks
zig build bench

# Run specific category
$VJ_ARTIFACT_ROOT/bin/bench_runner --filter "lexer/*"
```

### Full Suite

```bash
# With all options
$VJ_ARTIFACT_ROOT/bin/bench_runner \
    --iterations 1000 \
    --warmup 50 \
    --format json \
    --output results.json \
    --baseline baseline.json \
    --threshold 5.0
```

### CI Integration

```bash
# Check for regressions (returns exit code 1 on failure)
$VJ_ARTIFACT_ROOT/bin/bench_runner \
    --baseline baseline.json \
    --fail-on-regression
```

### Command-Line Options

| Option | Description | Default |
|--------|-------------|---------|
| `--iterations N` | Minimum iterations | 100 |
| `--warmup N` | Warmup iterations | 10 |
| `--format FMT` | Output format (text/json/csv/html) | text |
| `--output FILE` | Output file path | stdout |
| `--baseline FILE` | Baseline for comparison | none |
| `--threshold N` | Regression threshold (%) | 5.0 |
| `--filter PATTERN` | Filter benchmarks by name | * |
| `--fail-on-regression` | Exit 1 on regression | false |
| `--verbose` | Show detailed output | false |

## Interpreting Results

### Text Output

```
╔══════════════════════════════════════════════════════════════════════════════╗
║                        VJ LANGUAGE BENCHMARK REPORT                         ║
╠══════════════════════════════════════════════════════════════════════════════╣
║  Benchmark                                  │ Mean (ns) │ Stddev    │ Ops/sec║
╠══════════════════════════════════════════════════════════════════════════════╣
║ ↓lexer/tokenize_1kb                         │     12.50 │      0.50 │  80000 ║
║  lexer/tokenize_10kb                        │    125.00 │      5.00 │   8000 ║
║ ↑parser/parse_simple                        │    450.00 │     15.00 │   2222 ║
╚══════════════════════════════════════════════════════════════════════════════╝
```

- **↓** = Improved (faster than baseline)
- **↑** = Regressed (slower than baseline)
- No arrow = Within threshold

### Status Indicators

| Status | Meaning | Action |
|--------|---------|--------|
| ✅ IMPROVED | Significantly faster | Document the improvement |
| ✓ OK | Within threshold | No action needed |
| ⚠️ MINOR | Slight regression, not significant | Monitor |
| ❌ REGRESSION | Significant regression | Investigate |
| 🔴 SEVERE | >20% slower | Block merge, investigate |

## Adding New Benchmarks

### 1. Create Benchmark Function

```c
#include "vj/benchmark.hpp"

void bench_my_feature(VJBenchContext* ctx) {
    // Setup (not measured)
    MyData* data = setup_test_data();
    
    VJ_BENCH_START(ctx);
    
    // Code to benchmark
    my_function(data);
    
    VJ_BENCH_END(ctx);
    
    // Teardown (not measured)
    cleanup_test_data(data);
}
```

### 2. Register Benchmark

```c
void register_my_benchmarks(void) {
    vj_bench_register("my_feature/operation", bench_my_feature, NULL);
}
```

### 3. Add to Suite

The historical C `bench_comprehensive` driver was retired during the C++20
migration. Add new coverage to the maintained benchmark runners instead:

```c
void register_all_benchmarks(void) {
    register_lexer_benchmarks();
    register_parser_benchmarks();
    register_my_benchmarks();  // Add here
}
```

### Best Practices

1. **Isolate the operation** - Only benchmark the specific code path
2. **Use realistic data** - Representative of actual usage
3. **Avoid I/O** - Don't include disk/network in measurements
4. **Prevent optimization** - Use `volatile` or consume results
5. **Document expectations** - Note expected performance characteristics

## Baseline Management

### Updating Baseline

```bash
# After verified improvement
cp benchmarks/results/current.json benchmarks/baseline.json
git add benchmarks/baseline.json
git commit -m "Update benchmark baseline"
```

### Baseline in CI

The baseline is automatically cached per branch:
- PRs compare against `main` baseline
- Pushes to `main` update the baseline

### Manual Baseline Update

```bash
# Force baseline update via workflow dispatch
gh workflow run benchmarks.yml -f baseline_update=true
```

## Environment Considerations

### Reproducibility

For consistent results:

1. **Disable CPU frequency scaling**
   ```bash
   sudo cpupower frequency-set -g performance
   ```

2. **Minimize background processes**
   ```bash
   systemctl stop cron
   ```

3. **Use dedicated benchmark machines** in CI

### Platform Differences

Results may vary between platforms due to:
- CPU architecture (x86_64 vs ARM64)
- Memory hierarchy (cache sizes)
- OS scheduling differences

Always compare within the same platform.

## Files Reference

| File | Purpose |
|------|---------|
| `benchmarks/bench_*.cpp` | Maintained component benchmarks |
| `benchmarks/bench_runner.c` | CLI runner |
| `benchmarks/bench_report.c` | Report generation |
| `benchmarks/bench_comparison.c` | Cross-language comparison |
| `benchmarks/regression_detector.c` | Regression analysis |
| `benchmarks/baseline.json` | Current baseline data |
| `benchmarks/results/` | Output directory |
| `.github/workflows/benchmarks.yml` | CI workflow |
| `include/vj/benchmark.hpp` | Benchmark API |
| `include/vj/perf_tracker.hpp` | Performance tracking API |

## References

- [How to Benchmark Code](https://easyperf.net/blog/2019/08/02/Perf-measurement-environment-on-Linux)
- [Statistics for Engineers](https://www.brendangregg.com/blog/2014-05-02/compilers-love-messing-with-benchmarks.html)
- [Google Benchmark Library](https://github.com/google/benchmark)
