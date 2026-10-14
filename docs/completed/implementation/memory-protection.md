# Memory Protection System

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview

The VJ compiler includes a comprehensive memory protection system to prevent runaway compilation processes from consuming excessive system memory and crashing your machine.

## Background

During development, a bug was discovered where parsing interface declarations could cause an infinite loop, consuming up to 265GB of RAM and making systems unresponsive. To prevent such catastrophic failures, VJ now monitors memory usage at each compilation stage.

## Features

### Automatic Memory Monitoring

Memory usage is checked after each major compilation phase:
- **Parsing**: After converting source code to AST
- **Semantic Analysis**: After type checking and validation
- **IR Generation**: After generating intermediate representation
- **Bytecode Generation**: After emitting bytecode

### Configurable Limits

**Default Limit**: 2048 MB (2 GB)

Set a custom limit using the `VJ_MEMORY_LIMIT_MB` environment variable:

```bash
# Set limit to 4 GB
export VJ_MEMORY_LIMIT_MB=4096
vj run my_program.vj

# Set limit to 1 GB for this run only
VJ_MEMORY_LIMIT_MB=1024 vj run my_program.vj

# Disable limit (not recommended)
VJ_MEMORY_LIMIT_MB=0 vj run my_program.vj
```

### Verbose Memory Tracking

Track memory usage at each compilation stage:

```bash
# Show memory usage after each phase
VJ_VERBOSE_MEMORY=1 vj run my_program.vj
```

Output example:
```
[Memory] Parsing: 3 MB
[Memory] Semantic Analysis: 4 MB
[Memory] IR Generation: 4 MB
[Memory] Bytecode Generation: 4 MB
```

## Error Handling

When the memory limit is exceeded, compilation is **immediately terminated** with a detailed error message:

```
FATAL ERROR: Memory limit exceeded
Stage: Semantic Analysis
Current memory usage: 2500 MB
Memory limit: 2048 MB

The compilation process has been terminated to prevent system instability.

Suggestions:
  - Set VJ_MEMORY_LIMIT_MB environment variable to a higher value
  - Break your code into smaller modules
  - Check for infinite loops in macros or constexpr evaluation
```

## Example Usage

### Testing with Low Limit

```bash
# Force trigger protection with 1 MB limit
VJ_MEMORY_LIMIT_MB=1 vj run test.vj
```

### Development with Verbose Tracking

```bash
# Monitor memory during development
VJ_VERBOSE_MEMORY=1 vj run large_project.vj
```

### Production with Higher Limit

```bash
# Allow more memory for large codebases
export VJ_MEMORY_LIMIT_MB=8192
vj run complex_application.vj
```

## Technical Details

### Memory Measurement

- **macOS**: Uses `mach_task_basic_info` to get resident set size
- **Linux**: Reads `/proc/self/statm` or falls back to `getrusage()`
- **Windows**: Uses `GetProcessMemoryInfo()` to get working set size
- **BSD**: Uses `getrusage()` to get RSS

### Implementation

The memory check function (`check_memory_limit`) is called after each major compilation phase. If the current process RSS exceeds the configured limit, the process terminates with exit code 1.

### Performance Impact

Memory checks are lightweight (microseconds) and occur only 4 times per compilation, so performance impact is negligible.

## Best Practices

1. **Set appropriate limits** for your system and project size
2. **Use verbose mode** during development to understand memory patterns
3. **Break large files** into smaller modules if hitting limits
4. **Check for infinite recursion** in macros or generic instantiation
5. **Monitor trends** - if memory usage grows over time, investigate

## Troubleshooting

### Memory limit too low
```
VJ_MEMORY_LIMIT_MB=4096 vj run my_file.vj
```

### Want to see memory usage
```
VJ_VERBOSE_MEMORY=1 vj run my_file.vj
```

### Suspected memory leak in compiler
```bash
# Track memory over multiple compilations
for file in src/*.vj; do
    echo "Compiling $file..."
    VJ_VERBOSE_MEMORY=1 vj run "$file" 2>&1 | grep Memory
done
```

## Related

- [PARSER.md](../../design/PARSER.md) - Parser implementation details
- [ARCHITECTURE.md](../../design/architecture.md) - Compiler architecture
- [CONTRIBUTING.md](../../CONTRIBUTING.md) - Development guidelines
