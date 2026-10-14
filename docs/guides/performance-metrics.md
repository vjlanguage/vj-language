# Performance Metrics

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the performance metrics, targets, and measurement methodology for vjlanguage.

## Performance Targets

Based on the project architecture goals:

| Component | Target | Status |
|-----------|--------|--------|
| Lexer Throughput | 10,000+ lines/second | ✅ Exceeded (2.8M+ lines/sec) |
| Memory Efficiency | < 100 bytes per token | ✅ Met |
| Startup Time | < 10ms for small files | ✅ Met |

## Key Metrics

### 1. Throughput (MB/s)

**Definition:** The rate at which the lexer processes source code, measured in megabytes per second.

**Why It Matters:** Higher throughput means faster compilation times, especially for large codebases.

**Current Performance:**
- Simple expressions: ~52 MB/s
- Variable declarations: ~44 MB/s
- Arithmetic expressions: ~39 MB/s
- Complex programs: ~53 MB/s
- **Average:** ~130 MB/s

### 2. Lines Per Second

**Definition:** Estimated lines of code processed per second, assuming ~50 characters per line.

**Why It Matters:** This is a developer-friendly metric that relates directly to file sizes.

**Current Performance:**
- Target: 10,000+ lines/second
- Actual: 2,800,000+ lines/second (280x target)

### 3. Operations Per Second

**Definition:** Number of complete tokenization operations per second.

**Why It Matters:** Indicates raw processing speed independent of input size.

**Current Performance:**
- Simple tokens: 2.7M ops/sec
- Complex programs: 240K ops/sec

### 4. Latency Statistics

For each benchmark, we measure:

| Metric | Description |
|--------|-------------|
| **Mean** | Average time per operation |
| **Std Dev** | Variation in timing (lower is better) |
| **Min/Max** | Best and worst case times |
| **Median** | Middle value (50th percentile) |
| **P95** | 95th percentile (worst 5% cutoff) |
| **P99** | 99th percentile (worst 1% cutoff) |

## Benchmark Categories

### Static Source Benchmarks

Pre-defined source code samples testing specific scenarios:

| Benchmark | Description | Typical Throughput |
|-----------|-------------|-------------------|
| `lexer/simple_expr` | Simple expression: `let x = 42 + 3.14` | 52 MB/s |
| `lexer/declarations` | Multiple variable declarations | 44 MB/s |
| `lexer/arithmetic` | Complex arithmetic expressions | 39 MB/s |
| `lexer/control_flow` | if/else/while statements | 39 MB/s |
| `lexer/strings` | String literals with escapes | 33 MB/s |
| `lexer/comments` | Single and multi-line comments | 38 MB/s |
| `lexer/mixed_tokens` | Varied token types | 38 MB/s |
| `lexer/operators` | All operator types | 35 MB/s |
| `lexer/numbers` | Various number formats | 41 MB/s |
| `lexer/functions` | Function declarations | 45 MB/s |
| `lexer/keywords` | All language keywords | 36 MB/s |
| `lexer/complex_program` | Realistic program sample | 53 MB/s |

### Generated Source Benchmarks

Dynamically generated source code for stress testing:

| Benchmark | Description | Typical Throughput |
|-----------|-------------|-------------------|
| `lexer/1000_declarations` | 1000 variable declarations | 100+ MB/s |
| `lexer/1000_calls` | 1000 function calls | 90+ MB/s |
| `lexer/nested_100` | 100 levels of nesting | 80+ MB/s |
| `lexer/long_identifiers` | 100-char identifiers | 95+ MB/s |
| `lexer/1000_comments` | 1000 comment lines | 85+ MB/s |

### Scalability Benchmarks

Tests how performance scales with input size:

| Size | Declarations | Typical Throughput |
|------|--------------|-------------------|
| 100 | 100 | 100+ MB/s |
| 500 | 500 | 105+ MB/s |
| 1000 | 1000 | 110+ MB/s |
| 5000 | 5000 | 115+ MB/s |
| 10000 | 10000 | 118+ MB/s |

**Observation:** Throughput *increases* slightly with larger inputs due to better CPU cache utilization.

## Running Benchmarks

### Quick Start

```bash
# Run all benchmarks
make benchmark

# Run lexer benchmarks only
make bench-lexer

# Save current results as baseline
make bench-baseline

# Check for performance regression
make bench-regression
```

### Detailed Options

```bash
# Run with more iterations for statistical accuracy
./tools/benchmark/run_benchmark.sh -a -i 1000

# Output as JSON
./tools/benchmark/run_benchmark.sh -a --json -o results.json

# Run specific benchmark category
./tools/benchmark/run_benchmark.sh lexer

# Compare against baseline
./tools/benchmark/run_benchmark.sh -a -b
```

## Regression Testing

### Threshold

Performance regressions are flagged when throughput decreases by more than **5%** from baseline.

Memory-usage regressions are flagged when workload-end RSS increases by more than **5%** from baseline on the named memory benchmark workloads.

### CI Integration

The GitHub Actions workflow automatically:
1. Runs benchmarks on every PR
2. Compares against cached baseline
3. Comments results on the PR
4. Fails the build if regression > 5%
5. Updates baseline when merging to main

### Manual Check

```bash
# Check for regression with default 5% threshold
make bench-regression

# Check with custom threshold (10%)
./tools/benchmark/check_regression.sh 10
```

## Interpreting Results

### Good Performance Indicators

- ✅ Throughput > 50 MB/s for typical code
- ✅ Low standard deviation (< 20% of mean)
- ✅ P99 within 2x of median
- ✅ Consistent results across runs

### Warning Signs

- ⚠️ High standard deviation indicates inconsistency
- ⚠️ Large gap between median and P99 suggests spikes
- ⚠️ Throughput < 30 MB/s may indicate bottleneck

### Common Causes of Slow Performance

1. **String-heavy code:** String parsing with escape sequences is slower
2. **Many keywords:** Keyword lookup has some overhead
3. **Deep nesting:** Stack pressure from nested expressions
4. **Very long lines:** Line tracking overhead

## Optimization Guidelines

### For Users

1. **Prefer simpler syntax** when performance matters
2. **Use comments sparingly** in hot paths
3. **Break long lines** for better cache behavior

### For Contributors

1. **Profile before optimizing** - use `make benchmark` to identify bottlenecks
2. **Test on multiple platforms** - performance varies by CPU
3. **Check regression** - run `make bench-regression` before committing
4. **Document changes** - note any expected performance impacts

## Baseline Management

### Updating Baseline

When performance changes are expected (new features, optimizations):

```bash
# Save new baseline
make bench-baseline

# Commit the baseline
git add benchmarks/baseline.json
git commit -m "chore: update performance baseline"
```

### Baseline Location

- **File:** `benchmarks/baseline.json`
- **Format:** JSON with per-benchmark statistics
- **CI Cache:** Stored in GitHub Actions cache

## Hardware Considerations

Performance varies significantly based on:

| Factor | Impact |
|--------|--------|
| **CPU Speed** | Direct correlation with throughput |
| **Cache Size** | Larger cache = better large-file performance |
| **Memory Speed** | Affects string processing |
| **CPU Architecture** | ARM vs x86 may differ by 10-20% |

### Reference Machine

The baseline was measured on:
- **OS:** macOS (Apple Silicon)
- **Compiler:** clang with -O2
- **Memory:** 16GB+

## Future Improvements

Planned performance work:

1. **SIMD acceleration** for keyword matching
2. **Memory pool** for token allocation
3. **Parallel lexing** for large files (experimental)
4. **Profile-guided optimization** (PGO)

## Related Documentation

- [Benchmark Framework README](../../tools/benchmark/README.md)
- [Architecture Document](../design/architecture.md)
- [Type Checker Performance Quick Reference](../performance/type-checker-quick-reference.md)
