# Semantic Analyzer Profiling Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview

The semantic analyzer includes comprehensive profiling capabilities to measure and analyze the performance of each analysis pass. This guide explains how to use the profiling features.

## Features

### 1. Timing Measurement
- Per-pass timing (nanosecond precision)
- Total analysis time
- Percentage breakdown of time spent in each pass

### 2. Work Tracking
- Declarations processed per pass
- Statements checked per pass
- Expressions checked per pass

### 3. Performance Metrics
- Throughput calculations (operations per millisecond)
- Work distribution analysis
- Error and warning counts per pass

## Usage

### Enabling Profiling

```c
// Create configuration with profiling enabled
SemanticConfig config = semantic_config_default();
config.enable_profiling = true;  // This is default

// Create analyzer with profiling
SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, type_ctx, arena);
```

### Running Analysis

```c
// Run analysis - profiling is automatic
bool success = semantic_analyze(analyzer, program);
```

### Accessing Profiling Data

#### Method 1: Print Formatted Report

```c
// Print comprehensive profiling report with tables
semantic_print_profiling_report(analyzer);
```

Output example:
```
╔════════════════════════════════════════════════════════════════╗
║          Semantic Analysis Profiling Report                   ║
╚════════════════════════════════════════════════════════════════╝

Total Analysis Time: 0.123 ms

Pass Breakdown:
┌──────────────────────────┬──────────┬──────────┬────────────┐
│ Pass                     │ Time(ms) │ Percent  │ Status     │
├──────────────────────────┼──────────┼──────────┼────────────┤
│ DeclCollection           │    0.041 │   33.33% │ COMPLETED  │
│ TypeResolution           │    0.025 │   20.33% │ COMPLETED  │
│ Validation               │    0.057 │   46.34% │ COMPLETED  │
└──────────────────────────┴──────────┴──────────┴────────────┘

Work Breakdown:
┌──────────────────────────┬──────────┬──────────┬──────────┐
│ Pass                     │ Decls    │ Stmts    │ Exprs    │
├──────────────────────────┼──────────┼──────────┼──────────┤
│ DeclCollection           │       10 │        0 │        0 │
│ TypeResolution           │       10 │       45 │       89 │
│ Validation               │       10 │       45 │       89 │
└──────────────────────────┴──────────┴──────────┴──────────┘

Performance Metrics:
  Declarations/ms: 243.9
  Statements/ms:   731.7
  Expressions/ms:  1445.5
```

#### Method 2: Programmatic Access

```c
// Get total time
double total_ms = semantic_get_total_time_ms(analyzer);
printf("Total: %.3f ms\n", total_ms);

// Get individual pass times
double pass1_ms = semantic_get_pass_time_ms(analyzer, SEMANTIC_PASS_DECL_COLLECTION);
double pass2_ms = semantic_get_pass_time_ms(analyzer, SEMANTIC_PASS_TYPE_RESOLUTION);
double pass3_ms = semantic_get_pass_time_ms(analyzer, SEMANTIC_PASS_VALIDATION);

printf("Pass 1: %.3f ms\n", pass1_ms);
printf("Pass 2: %.3f ms\n", pass2_ms);
printf("Pass 3: %.3f ms\n", pass3_ms);
```

#### Method 3: Get Formatted String

```c
// Get profiling report as string
char buffer[1024];
size_t written = semantic_get_profiling_report(analyzer, buffer, sizeof(buffer));

// Use the buffer (e.g., write to file, send to logging system)
fprintf(log_file, "%s", buffer);
```

Output format:
```
Total: 0.123 ms
DeclCollection: 0.041 ms (33.3%)
TypeResolution: 0.025 ms (20.3%)
Validation: 0.057 ms (46.3%)
```

### Additional Reports

#### Pass Execution Info

```c
semantic_print_pass_info(analyzer);
```

Output:
```
=== Pass Execution Information ===
DeclCollection: COMPLETED (0.04 ms) [0 errors, 0 warnings]
TypeResolution: COMPLETED (0.02 ms) [0 errors, 0 warnings]
Validation: COMPLETED (0.06 ms) [0 errors, 1 warnings]
```

#### Statistics Summary

```c
semantic_print_stats(analyzer);
```

Output:
```
=== Semantic Analysis Statistics ===
Total time: 0.12 ms
Errors: 0
Warnings: 1

--- Per-Pass Statistics ---
DeclCollection:
  Time: 0.04 ms
  Declarations: 10
  Statements: 0
  Expressions: 0
  Errors: 0
  Warnings: 0
...
```

## API Reference

### Functions

#### semantic_print_profiling_report
```c
void semantic_print_profiling_report(const SemanticAnalyzer* analyzer);
```
Prints comprehensive profiling report with formatted tables to stdout.

#### semantic_get_profiling_report
```c
size_t semantic_get_profiling_report(const SemanticAnalyzer* analyzer,
                                    char* buffer,
                                    size_t buffer_size);
```
Writes profiling summary to buffer. Returns number of bytes written.

#### semantic_get_pass_time_ms
```c
double semantic_get_pass_time_ms(const SemanticAnalyzer* analyzer,
                                SemanticPassType pass);
```
Returns duration of specific pass in milliseconds.

#### semantic_get_total_time_ms
```c
double semantic_get_total_time_ms(const SemanticAnalyzer* analyzer);
```
Returns total analysis duration in milliseconds.

#### semantic_print_pass_info
```c
void semantic_print_pass_info(const SemanticAnalyzer* analyzer);
```
Prints execution status of each pass.

#### semantic_print_stats
```c
void semantic_print_stats(const SemanticAnalyzer* analyzer);
```
Prints detailed statistics for all passes.

## Performance Tips

### 1. Interpreting Results

- **Declaration Collection** is typically the fastest pass (simple symbol table population)
- **Type Resolution** involves type lookups and can be moderate
- **Validation** is usually the slowest (full type checking)

### 2. Optimization Opportunities

If profiling shows slow performance:
- Check for deeply nested scopes (affects symbol lookup)
- Look for excessive type conversions
- Consider caching frequently used types
- Profile with larger programs to see scaling behavior

### 3. When to Use Profiling

Enable profiling:
- During development to identify bottlenecks
- When analyzing large codebases
- For regression testing (performance comparisons)
- In benchmarking suites

Disable profiling:
- In production if minimal overhead is critical
- When only correctness matters, not performance

## Configuration

```c
typedef struct {
    // ... other fields ...
    bool enable_profiling;  // Enable timing measurements
} SemanticConfig;
```

Default: `true` (profiling enabled)

## Overhead

The profiling system has minimal overhead:
- Timing calls use high-resolution monotonic clock
- No additional memory allocations
- Data structures are inline in analyzer
- Negligible impact on analysis performance (<1%)

## Platform Support

- **Linux/Unix**: Uses `clock_gettime(CLOCK_MONOTONIC, ...)`
- **macOS**: Uses `clock_gettime(CLOCK_MONOTONIC, ...)`
- **Windows**: Falls back to basic timing (0 if not available)
- **Other**: Returns 0 if high-resolution timing unavailable

## Example Use Cases

### 1. Benchmarking

```c
SemanticConfig config = semantic_config_default();
config.enable_profiling = true;

for (int i = 0; i < 100; i++) {
    SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, type_ctx, arena);
    semantic_analyze(analyzer, program);
    
    double time = semantic_get_total_time_ms(analyzer);
    times[i] = time;
}

// Calculate average, min, max, etc.
```

### 2. Performance Regression Testing

```c
double baseline_time = 0.150;  // ms
double current_time = semantic_get_total_time_ms(analyzer);
double tolerance = 1.20;  // 20% tolerance

if (current_time > baseline_time * tolerance) {
    fprintf(stderr, "Performance regression: %.3f ms > %.3f ms\n",
            current_time, baseline_time * tolerance);
}
```

### 3. Logging to File

```c
FILE* log = fopen("profiling.log", "a");
char buffer[1024];

semantic_get_profiling_report(analyzer, buffer, sizeof(buffer));
fprintf(log, "=== Analysis %d ===\n%s\n", run_id, buffer);

fclose(log);
```

## See Also

- [Semantic Analyzer Architecture](../design/architecture.md)
- [Stage 3 TODO](../stages/stage3-todo.md)
- [Type System Documentation](type-system.md)
