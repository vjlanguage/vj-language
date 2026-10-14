# Benchmark Framework

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Overview

The vjlanguage benchmark framework provides comprehensive performance testing
with statistical analysis, multiple output formats, and baseline comparison.

## Quick Start

```bash
# Run all benchmarks
./tools/benchmark/run_benchmark.sh -a

# Run specific benchmark
./tools/benchmark/run_benchmark.sh lexer

# Run with more iterations
./tools/benchmark/run_benchmark.sh lexer -i 10000

# Save results as JSON
./tools/benchmark/run_benchmark.sh -a -o results.json --json

# Save current results as baseline
./tools/benchmark/run_benchmark.sh -a -s

# Compare against baseline
./tools/benchmark/run_benchmark.sh -a -b
```

## Using the C API

### Basic Usage

```c
#include "vj/benchmark.hpp"

int main(void) {
    // Create a benchmark suite
    VJBenchmark* bench = vj_benchmark_create("My Benchmarks");
    
    // Configure
    vj_benchmark_set_warmup(bench, 10);      // 10 warmup iterations
    vj_benchmark_set_iterations(bench, 1000); // 1000 timed iterations
    
    // Run a benchmark
    vj_benchmark_run(bench, "my_function", 0, my_function, NULL);
    
    // Generate report
    vj_benchmark_report(bench, stdout, VJ_BENCH_FORMAT_TEXT);
    
    // Cleanup
    vj_benchmark_destroy(bench);
    return 0;
}
```

### Using the Macro API

```c
VJBenchmark* bench = vj_benchmark_create("Benchmarks");
vj_benchmark_set_warmup(bench, 10);

VJ_BENCHMARK(bench, "my_benchmark", 1000) {
    // Code to benchmark
    result = expensive_operation();
    VJ_BENCH_KEEP(result);  // Prevent optimization
}

vj_benchmark_report(bench, stdout, VJ_BENCH_FORMAT_TEXT);
```

### Throughput Benchmarks

```c
vj_benchmark_run_throughput(
    bench,
    "lexer/tokenize",
    1000,                   // iterations
    source_length,          // bytes per iteration
    benchmark_lexer,
    &lexer_context
);
```

## Output Formats

### Text (Human Readable)

```
═══════════════════════════════════════════════════════════════════════
  Lexer Benchmarks
═══════════════════════════════════════════════════════════════════════

  lexer/simple
  ───────────────────────────────────────────────────────────────────
    Iterations:   1000 (warmup: 10)
    Mean:         1.23 µs
    Std Dev:      0.12 µs (9.8%)
    Min:          1.05 µs
    Max:          2.34 µs
    Median:       1.20 µs
    P95:          1.45 µs
    P99:          1.89 µs
    Ops/sec:      813008.13
    Throughput:   45.23 MB/s
```

### JSON

```json
{
  "name": "Lexer Benchmarks",
  "benchmarks": [
    {
      "name": "lexer/simple",
      "iterations": 1000,
      "mean_ns": 1234.56,
      "stddev_ns": 123.45,
      "min_ns": 1050,
      "max_ns": 2340,
      "ops_per_sec": 813008.13
    }
  ]
}
```

### CSV

```csv
name,iterations,warmup,mean_ns,stddev_ns,min_ns,max_ns,median_ns,p95_ns,p99_ns,ops_per_sec,throughput_mbps
lexer/simple,1000,10,1234.56,123.45,1050,2340,1200.00,1450.00,1890.00,813008.13,45.23
```

### Markdown

```markdown
| Benchmark | Mean | Std Dev | Min | Max | Ops/sec |
|-----------|------|---------|-----|-----|---------|
| lexer/simple | 1.23 µs | 0.12 µs | 1.05 µs | 2.34 µs | 813008.13 |
```

## Baseline Comparison

### Save Baseline

```bash
# Run benchmarks and save as baseline
./tools/benchmark/run_benchmark.sh -a -s
```

### Compare to Baseline

```bash
# Run and compare
./tools/benchmark/run_benchmark.sh -a -b
```

Results show:
- ✓ OK - Performance within threshold
- ↑ IMPROVED - Performance improved beyond threshold
- ↓ REGRESSED - Performance degraded beyond threshold

### Setting Threshold

```c
// Set 5% regression threshold (default)
vj_benchmark_set_threshold(bench, 5.0);
```

## CI Integration

```bash
# CI mode: compare to baseline, fail on regression
./tools/benchmark/run_benchmark.sh --ci
```

In CI mode:
- Results saved to `benchmarks/results/` with timestamp
- JSON format for machine parsing
- Exit code 1 if regression detected

## Available Benchmarks

| Name | Description |
|------|-------------|
| lexer | Tokenization performance |
| parser | Parsing performance |
| vm | Virtual machine execution |
| data-structures | Vector, hashtable, arena |

## API Reference

### Core Functions

```c
// Lifecycle
VJBenchmark* vj_benchmark_create(const char* name);
void vj_benchmark_destroy(VJBenchmark* bench);

// Configuration
void vj_benchmark_set_warmup(VJBenchmark* bench, size_t warmup);
void vj_benchmark_set_iterations(VJBenchmark* bench, size_t iterations);
void vj_benchmark_set_threshold(VJBenchmark* bench, double threshold);

// Running
VJBenchResult* vj_benchmark_run(bench, name, iterations, func, userdata);
VJBenchResult* vj_benchmark_run_throughput(bench, name, iters, bytes, func, userdata);

// Reporting
void vj_benchmark_report(bench, output, format);
bool vj_benchmark_save(bench, filename, format);

// Baseline
bool vj_benchmark_load_baseline(bench, filename);
bool vj_benchmark_save_baseline(bench, filename);
bool vj_benchmark_has_regression(bench);
```

### Utility Functions

```c
uint64_t vj_benchmark_now_ns(void);  // High-resolution timer
char* vj_benchmark_format_time(ns, buffer, size);
char* vj_benchmark_format_throughput(bytes_per_sec, buffer, size);
void vj_benchmark_do_not_optimize(void* ptr);
void vj_benchmark_clobber_memory(void);
```

### Macros

```c
VJ_BENCHMARK(bench, name, iterations) { ... }
VJ_BENCH_KEEP(value)     // Prevent optimization
VJ_BENCH_CLOBBER()       // Memory barrier
```

## Best Practices

1. **Warmup**: Always use warmup iterations (default: 10)
2. **Iterations**: Use enough iterations for statistical significance (1000+)
3. **Prevent Optimization**: Use `VJ_BENCH_KEEP()` on results
4. **Isolate**: Benchmark single operations when possible
5. **Consistent Environment**: Disable CPU frequency scaling for reproducibility
6. **Multiple Runs**: Run benchmarks multiple times to check consistency

## Files

```
include/vj/benchmark.hpp               # Header file
src/utils/benchmark.c                # Implementation
tools/benchmark/run_benchmark.sh     # Runner script
tools/benchmark/check_regression.sh  # Regression checker
tools/benchmark/README.md            # This file
benchmarks/                          # Results directory
benchmarks/baseline.json             # Baseline metrics
.github/workflows/benchmark.yml      # CI workflow
```

## Performance Regression Testing

The framework includes automated performance regression testing that can be
used locally and in CI/CD pipelines.

### Local Usage

```bash
# Check for regression (5% threshold)
make bench-regression

# Or run the script directly with custom threshold
./tools/benchmark/check_regression.sh 10  # 10% threshold
```

### How It Works

1. **Baseline**: Performance baseline is stored in `benchmarks/baseline.json`
2. **Current Run**: Benchmarks are executed and results captured
3. **Comparison**: Current throughput compared against baseline
4. **Verdict**: Fails if performance decreased by more than threshold

### CI Integration

Performance regression testing runs automatically on:
- Push to main/develop branches
- Pull requests to main/develop branches

The CI workflow (`.github/workflows/benchmark.yml`):
- Runs benchmarks on every PR
- Comments results on the PR
- Fails if regression exceeds 5%
- Updates baseline when merging to main
- Caches baseline between runs

### Updating Baseline

When performance changes are expected (e.g., new features):

```bash
# Save new baseline
make bench-baseline

# Commit the baseline
git add benchmarks/baseline.json
git commit -m "chore: update performance baseline"
```

