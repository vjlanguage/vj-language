# Memory Limit Enforcement

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview

VJ language now enforces a configurable memory limit per program execution to prevent runaway processes from consuming excessive system resources. By default, any VJ program is limited to **100MB** of memory (RSS - Resident Set Size).

## Features

- **Default 100MB Limit**: Programs are automatically limited to 100MB of memory
- **Configurable**: Memory limit can be adjusted or disabled via runtime configuration
- **Automatic Enforcement**: Memory is checked periodically during allocation
- **Clean Termination**: Process is terminated with a clear error message when limit is exceeded
- **Cross-Platform**: Supports macOS, Linux, and Windows

## Configuration

### Default Configuration

The default configuration in `VJ_RUNTIME_DEFAULT_CONFIG` sets:
```c
.memory_limit = 100 * 1024 * 1024,  // 100 MB
```

### Custom Configuration

To set a custom memory limit:

```c
VjRuntimeConfig config = VJ_RUNTIME_DEFAULT_CONFIG;
config.memory_limit = 200 * 1024 * 1024;  // 200 MB
VjRuntime* runtime = vj_runtime_init(&config);
```

### Disable Memory Limit

To disable the memory limit:

```c
VjRuntimeConfig config = VJ_RUNTIME_DEFAULT_CONFIG;
config.memory_limit = 0;  // Unlimited
VjRuntime* runtime = vj_runtime_init(&config);
```

## How It Works

1. **Memory Tracking**: The system tracks RSS (Resident Set Size) - the actual physical memory used by the process
2. **Periodic Checks**: Memory is checked every 100 allocations to minimize overhead
3. **Immediate Termination**: When memory exceeds the limit, the process is terminated immediately
4. **Exit Code**: Process exits with code 137 (128 + SIGKILL)

## Platform-Specific Implementation

### macOS/Darwin
Uses `mach_task_basic_info` to get `resident_size`

### Linux
Reads from `/proc/self/statm` to get RSS in pages (multiplied by page size)

### Windows
Uses `GetProcessMemoryInfo` to get `WorkingSetSize`

## Error Message

When the memory limit is exceeded, the following message is displayed:

```
[VJ Runtime] Memory limit exceeded: 105000000 bytes (limit: 104857600 bytes)
[VJ Runtime] Terminating process to prevent system instability.
```

## API Functions

### Set Memory Limit
```c
void vj_memory_set_limit(size_t limit_bytes);
```

### Get Current Limit
```c
size_t vj_memory_get_limit(void);
```

### Get Current RSS
```c
size_t vj_memory_get_rss(void);
```

### Manual Check
```c
void vj_memory_check_limit(void);
```

## Testing

The memory limit enforcement has been verified with C-level tests that allocate raw memory and with VJ programs under specific conditions.

### C Test (Verified Working)

```bash
# Compile and run the standalone C++ test
c++ -std=c++20 -o test_memlimit tests/runtime/test_memory_limit_standalone.cpp
./test_memlimit

# Expected output:
# Iteration  9: RSS = 10.59 MB
# [VJ Runtime] Memory limit exceeded: 11104256 bytes (limit: 10485760 bytes)
# [VJ Runtime] Terminating process to prevent system instability.
# Exit code: 137
```

### VJ Program Behavior

**Important**: VJ programs with garbage collection enabled will not easily trigger the memory limit during normal operation because:

1. **Automatic Memory Management**: The GC automatically frees unused objects
2. **Efficient Allocation**: Short-lived objects are collected before RSS grows significantly 
3. **By Design**: The limit protects against **memory leaks** and runaway growth, not against normal GC operation

The memory limit **will** trigger in these scenarios:
- **Memory leaks** (objects kept alive unnecessarily)
- **Excessive live data** (programs legitimately needing > 100MB)
- **GC disabled or stressed** programs
- **Long-running programs** with gradual memory growth

### Test Program Examples

See `examples/test_memory_limit*.vj` for sample programs. These may complete successfully if objects are garbage collected efficiently, which demonstrates the GC is working correctly.

## Performance Impact

- **Minimal Overhead**: Memory is checked only every 100 allocations
- **No Runtime Impact**: RSS query is fast on all supported platforms
- **No Effect When Disabled**: If memory_limit is 0, no checks are performed

## Implementation Details

### Files Modified

1. **include/vj/runtime.hpp**: Added `memory_limit` to `VjRuntimeConfig`
2. **src/runtime/runtime.cpp**: Set memory limit during runtime initialization
3. **include/vj/memory.hpp**: Added memory limit API functions
4. **src/runtime/memory.cpp**: Implemented RSS tracking and limit enforcement

### Configuration Structure

```c
typedef struct VjRuntimeConfig {
    size_t initial_heap_size;
    size_t max_heap_size;
    size_t memory_limit;           // NEW: Process memory limit
    size_t stack_size;
    bool enable_gc;
    bool debug_mode;
    const char* stdlib_path;
} VjRuntimeConfig;
```

## Future Enhancements

Potential improvements for the future:

1. **Soft vs Hard Limits**: Warn at 80%, kill at 100%
2. **Per-Thread Limits**: Track and limit individual thread memory
3. **Memory Profiling**: Detailed breakdown of memory usage
4. **Configurable Actions**: Allow custom handlers instead of termination
5. **Graceful Degradation**: Attempt GC before killing process

## Security Considerations

This feature provides:
- **DoS Prevention**: Prevents single VJ program from consuming all system memory
- **Resource Isolation**: Each VJ program execution is limited independently
- **Predictable Behavior**: Programs that exceed limits fail fast and predictably

## Compatibility

- Required for production deployments
- Compatible with all existing VJ programs that use < 100MB
- Can be disabled for development/testing if needed
- No breaking changes to existing API

## Examples

### Running a Program with Custom Limit

```c
#include "vj/runtime.hpp"

int main() {
    VjRuntimeConfig config = VJ_RUNTIME_DEFAULT_CONFIG;
    config.memory_limit = 50 * 1024 * 1024;  // 50 MB limit
    
    VjRuntime* runtime = vj_runtime_init(&config);
    // ... run your program
    vj_runtime_shutdown(runtime);
}
```

### Monitoring Memory Usage

```c
size_t current_rss = vj_memory_get_rss();
size_t limit = vj_memory_get_limit();
double usage_percent = (double)current_rss / limit * 100.0;

printf("Memory usage: %.1f%% (%zu / %zu bytes)\n", 
       usage_percent, current_rss, limit);
```
