# Profiler

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

## Purpose
Performance profiling tools for vjlanguage programs.

## Quick Start

```bash
# Build with profiling support
./tools/profiler/run_profiler.sh --build

# Profile with auto-detected tool
./tools/profiler/run_profiler.sh $VJ_ARTIFACT_ROOT/bin/vj run examples/hello.vj

# Profile with specific tool
./tools/profiler/run_profiler.sh -t perf $VJ_ARTIFACT_ROOT/bin/vj examples/test.vj
```

## Components

### Built-in Profiler (`include/vj/profiler.hpp`)
The VJ profiler is a lightweight, header-only profiling library for internal use.

```c
#define VJ_PROFILER_ENABLED 1
#include "vj/profiler.hpp"

void my_function(void) {
    VJ_PROFILE_FUNCTION();  // Profile entire function
    
    VJ_PROFILE_SCOPE("parsing");  // Profile named scope
    // ... parsing code ...
}

// At end of program
VJ_PROFILE_REPORT();  // Print report to stdout
```

### Integration Script (`run_profiler.sh`)
Shell script for integrating with external profiling tools:

- **macOS**: Instruments, sample, dtrace
- **Linux**: perf, valgrind (callgrind), gprof
- **Cross-platform**: Built-in VJ profiler

## Features

### CPU Profiling
- Sampling profiler (low overhead, via perf/sample)
- Instrumentation profiler (accurate, via callgrind)
- Call graph analysis
- Hot spot detection

### Memory Profiling
```c
vj_profiler_set_memory_tracking(profiler, true);
VJ_PROFILE_ALLOC(size);
VJ_PROFILE_FREE(size);
```

### Performance Metrics
- Execution time (total, self, avg, min, max)
- Function call counts
- Memory allocation tracking
- Peak memory usage

## Usage

### Command Line Options
```bash
./run_profiler.sh [options] <executable> [args...]

Options:
    -t, --tool <tool>     Profiling tool (auto, vj, perf, instruments, sample, callgrind, gprof)
    -o, --output <file>   Output file for profiling data
    -f, --format <fmt>    Output format (text, json, csv, flamegraph)
    -d, --duration <sec>  Duration for sampling profilers (default: 30)
    --build               Build the project with profiling support
    -h, --help            Show help message
```

### Examples
```bash
# Profile with perf and generate flamegraph
./run_profiler.sh -t perf -f flamegraph -o profile.svg $VJ_ARTIFACT_ROOT/bin/vj examples/benchmark.vj

# Quick sample on macOS
./run_profiler.sh -t sample -d 5 $VJ_ARTIFACT_ROOT/bin/vj examples/test.vj

# Use callgrind for detailed analysis
./run_profiler.sh -t callgrind $VJ_ARTIFACT_ROOT/bin/vj examples/test.vj
```

## Output Formats

### Text Report
```
╔══════════════════════════════════════════════════════════════════════════════╗
║                           VJ PROFILER REPORT                                 ║
╠══════════════════════════════════════════════════════════════════════════════╣
║ Total Time: 125.45 ms                                                        ║
║ Peak Memory: 2.5 MB                                                          ║
╠══════════════════════════════════════════════════════════════════════════════╣
║ Name                              Calls        Total         Self          Avg ║
╠══════════════════════════════════════════════════════════════════════════════╣
║ parse                                10      100.2 ms       50.1 ms       10.0 ms ║
║ lex                                 100       45.3 ms       45.3 ms      0.45 ms ║
╚══════════════════════════════════════════════════════════════════════════════╝
```

### JSON Report
```json
{
  "total_time_ns": 125450000,
  "peak_memory": 2621440,
  "entries": [
    {
      "name": "parse",
      "calls": 10,
      "total_ns": 100200000,
      "self_ns": 50100000
    }
  ]
}
```

### Flamegraph
Generate SVG flamegraphs for visual analysis (requires flamegraph.pl).

## API Reference

### Lifecycle
- `vj_profiler_create()` - Create profiler instance
- `vj_profiler_destroy()` - Destroy profiler
- `vj_profiler_reset()` - Reset statistics
- `vj_profiler_global()` - Get global profiler singleton

### Timing
- `vj_profiler_start(name)` - Start timing region
- `vj_profiler_stop(name)` - Stop timing region
- `vj_profiler_scope_enter(name)` - Enter nested scope
- `vj_profiler_scope_exit()` - Exit nested scope

### Memory
- `vj_profiler_alloc(size)` - Track allocation
- `vj_profiler_free(size)` - Track deallocation
- `vj_profiler_set_memory_tracking(enabled)` - Enable/disable

### Reporting
- `vj_profiler_report(output, format)` - Generate report
- `vj_profiler_report_sorted(output, format, order)` - Sorted report
- `vj_profiler_report_to_file(path, format)` - Write to file

## Environment Variables

| Variable | Description |
|----------|-------------|
| `VJ_PROFILE_LEVEL` | Profiling detail level (1-3) |
| `VJ_PROFILE_OUTPUT` | Default output file |
| `VJ_PROFILE_FORMAT` | Default output format |
| `VJ_PROFILER_ENABLED` | Enable at runtime (0/1) |
- JSON for analysis tools

## Integration
- Compatible with standard profiling tools
- Export to Chrome DevTools format
- Integration with performance analysis tools

## Status

The VJ profile command and source-checkout integration script are implemented.
The script translates `vj run <file>` to the real `vj profile <file>` command;
external Instruments/perf/callgrind modes remain platform/tool dependent.

## Dependencies
- Runtime system
- VM instrumentation
- Timing utilities

## Next Steps
1. Implement sampling profiler
2. Add instrumentation
3. Create memory profiler
4. Generate flame graphs
5. Build reporting tools
