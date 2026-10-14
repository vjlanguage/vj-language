# VJ Backend API Documentation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview

The VJ Backend API provides an abstraction layer for code generation backends. It supports multiple target architectures and output formats, enabling the VJ compiler to generate code for various platforms.

## Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                         IR Module                                │
└────────────────────────────┬────────────────────────────────────┘
                             │
                             ▼
┌─────────────────────────────────────────────────────────────────┐
│                      Backend Interface                           │
│  ┌───────────┐  ┌───────────┐  ┌───────────┐  ┌───────────┐    │
│  │ Bytecode  │  │  x86-64   │  │   ARM64   │  │  RISC-V   │    │
│  │  Backend  │  │  Backend  │  │  Backend  │  │  Backend  │    │
│  └─────┬─────┘  └─────┬─────┘  └─────┬─────┘  └─────┬─────┘    │
│        │              │              │              │            │
│        ▼              ▼              ▼              ▼            │
│  ┌───────────────────────────────────────────────────────┐      │
│  │                   Target Machine                       │      │
│  │  (Registers, Calling Convention, Features)            │      │
│  └───────────────────────────────────────────────────────┘      │
└─────────────────────────────────────────────────────────────────┘
                             │
                             ▼
┌─────────────────────────────────────────────────────────────────┐
│                      Backend Output                              │
│  (Code Buffer, Symbols, Relocations, Debug Info)                │
└─────────────────────────────────────────────────────────────────┘
```

## Supported Backends

| Backend | Target | Output Formats | Capabilities |
|---------|--------|---------------|--------------|
| bytecode | VJ VM | .vjb | AOT, Debug, Profiling, GC |
| x86_64 | x86-64 | .o, .s, exe | AOT, Debug, SIMD, PIC |
| arm64 | ARM64/AArch64 | .o, .s, exe | AOT, Debug, SIMD, PIC |
| riscv64 | RISC-V 64 | .o, .s | AOT, Debug, PIC |
| c | Any | .c | AOT, Debug |

## Quick Start

### Basic Compilation

```c
#include "vj/backend.hpp"
#include "vj/ir.hpp"

// Initialize the backend registry
backend_registry_init();

// Get the default backend (bytecode)
Backend* backend = backend_registry_get_default();

// Create target machine
TargetMachine* target = target_machine_create(TARGET_ARCH_VJ_REG_VM);

// Compile IR module
BackendOutput* output = NULL;
BackendError err = backend_compile(backend, module, target, NULL, &output);

if (err == BACKEND_OK) {
    // Write output to file
    backend_output_write_file(output, "output.vjb");
    backend_output_destroy(output);
}

// Cleanup
backend_destroy(backend);
target_machine_destroy(target);
backend_registry_shutdown();
```

### Selecting a Specific Backend

```c
// By name
Backend* backend = backend_registry_find("x86_64");

// By architecture
Backend* backend = backend_registry_find_for_arch(TARGET_ARCH_ARM64);

// Direct creation
Backend* backend = backend_x86_64_create();
```

### Configuration Options

```c
BackendOptions opts = backend_options_default();
opts.opt_level = BACKEND_OPT_AGGRESSIVE;  // -O3
opts.emit_debug_info = true;
opts.position_independent = true;

BackendOutput* output = NULL;
backend_compile(backend, module, target, &opts, &output);
```

## API Reference

### Backend Registry

#### `void backend_registry_init(void)`
Initialize the global backend registry. Registers all built-in backends.

#### `void backend_registry_shutdown(void)`
Shutdown the backend registry and release resources.

#### `bool backend_registry_register(name, arch, factory, description)`
Register a custom backend.
- `name`: Unique backend name
- `arch`: Target architecture
- `factory`: Factory function that creates the backend
- `description`: Human-readable description

#### `Backend* backend_registry_find(const char* name)`
Find a backend by name. Returns NULL if not found.

#### `Backend* backend_registry_find_for_arch(TargetArch arch)`
Find a backend for a specific architecture.

#### `Backend* backend_registry_get_default(void)`
Get the default backend (bytecode backend).

### Backend Interface

#### `Backend* backend_create(TargetArch arch)`
Create a backend for the specified architecture.

#### `void backend_destroy(Backend* backend)`
Destroy a backend and release its resources.

#### `bool backend_supports_format(backend, format)`
Check if backend supports a specific output format.

#### `bool backend_has_capability(backend, capability)`
Check if backend has a specific capability.

### Compilation

#### `BackendError backend_compile(backend, module, target, options, output)`
Compile an IR module to the backend's output format.

Parameters:
- `backend`: The backend to use
- `module`: IR module to compile
- `target`: Target machine description
- `options`: Compilation options (NULL for defaults)
- `output`: Pointer to receive the output

Returns: `BACKEND_OK` on success, error code otherwise.

#### `BackendError backend_link(backend, outputs, count, output_path)`
Link multiple outputs into a single file.

### Backend Context

#### `BackendContext* backend_context_create(backend, target)`
Create a compilation context.

#### `void backend_context_configure(ctx, options)`
Configure compilation options.

#### `uint32_t backend_context_gen_label(ctx)`
Generate a unique label ID.

### Backend Output

#### `BackendOutput* backend_output_create(format)`
Create an output structure for the specified format.

#### `void backend_output_destroy(output)`
Destroy output and release resources.

#### `bool backend_output_write_file(output, path)`
Write output to a file.

#### `bool backend_output_add_symbol(output, symbol)`
Add a symbol to the symbol table.

#### `bool backend_output_add_reloc(output, reloc)`
Add a relocation entry.

### Code Buffer

#### `CodeBuffer* code_buffer_create(capacity)`
Create a code buffer with initial capacity.

#### `bool code_buffer_emit8/16/32/64(buf, value)`
Emit values to the buffer.

#### `bool code_buffer_patch32(buf, position, value)`
Patch a 32-bit value at a specific position.

#### `bool code_buffer_align(buf, alignment)`
Align buffer to boundary.

## Output Formats

### BACKEND_OUTPUT_BYTECODE
VJ bytecode for the interpreter. This is the primary output format.

### BACKEND_OUTPUT_NATIVE_OBJ
Native object file (.o) that can be linked with system linker.

### BACKEND_OUTPUT_NATIVE_ASM
Assembly text output for debugging and inspection.

### BACKEND_OUTPUT_NATIVE_EXE
Native executable (requires linker).

### BACKEND_OUTPUT_C
C source code (transpiler mode).

## Optimization Levels

| Level | Name | Description |
|-------|------|-------------|
| O0 | None | No optimizations, fastest compilation |
| O1 | Basic | Basic optimizations |
| O2 | Standard | Standard optimizations (default) |
| O3 | Aggressive | Maximum performance |
| Os | Size | Optimize for binary size |
| Og | Debug | Optimize for debugging experience |

## Capabilities

| Capability | Description |
|------------|-------------|
| BACKEND_CAP_AOT | Supports ahead-of-time compilation |
| BACKEND_CAP_DEBUG_INFO | Can emit debug information |
| BACKEND_CAP_PROFILING | Supports profiling hooks |
| BACKEND_CAP_EXCEPTION | Supports exception handling |
| BACKEND_CAP_GC | Supports garbage collection |
| BACKEND_CAP_THREADS | Thread-safe code generation |
| BACKEND_CAP_POSITION_INDEP | Position-independent code |
| BACKEND_CAP_TAIL_CALL | Tail call optimization |
| BACKEND_CAP_SIMD | SIMD instruction support |

## Implementing a Custom Backend

To implement a custom backend:

1. Create backend-specific data structure
2. Implement the vtable functions
3. Register the backend

```c
// 1. Define backend data
typedef struct {
    // Backend-specific state
} MyBackendData;

// 2. Implement vtable functions
static bool my_init(Backend* backend) {
    MyBackendData* data = calloc(1, sizeof(MyBackendData));
    backend->private_data = data;
    return true;
}

static void my_cleanup(Backend* backend) {
    free(backend->private_data);
}

static BackendError my_compile_module(BackendContext* ctx, 
                                       const IRModule* module) {
    // Compile IR to your target format
    return BACKEND_OK;
}

// 3. Create factory function
Backend* my_backend_create(void) {
    Backend* backend = calloc(1, sizeof(Backend));
    backend->name = "my_backend";
    backend->description = "My custom backend";
    backend->version = "1.0.0";
    backend->target_arch = TARGET_ARCH_GENERIC;
    backend->capabilities = BACKEND_CAP_AOT;
    
    backend->vtable.init = my_init;
    backend->vtable.cleanup = my_cleanup;
    backend->vtable.compile_module = my_compile_module;
    
    my_init(backend);
    return backend;
}

// 4. Register the backend
backend_registry_register("my_backend", TARGET_ARCH_GENERIC,
                         my_backend_create, "My custom backend");
```

## Error Handling

All backend functions return `BackendError`:

```c
typedef enum {
    BACKEND_OK = 0,
    BACKEND_ERR_UNKNOWN,
    BACKEND_ERR_INVALID_INPUT,
    BACKEND_ERR_UNSUPPORTED_TARGET,
    BACKEND_ERR_UNSUPPORTED_FEATURE,
    BACKEND_ERR_OUT_OF_MEMORY,
    BACKEND_ERR_CODEGEN_FAILED,
    BACKEND_ERR_EMIT_FAILED,
    BACKEND_ERR_LINK_FAILED,
    BACKEND_ERR_IO_FAILED,
    BACKEND_ERR_NOT_IMPLEMENTED
} BackendError;
```

Use `backend_error_name()` to get a human-readable error string.

## Thread Safety

Backend instances are not thread-safe. For parallel compilation:
- Create a separate backend instance per thread, or
- Use BACKEND_CAP_THREADS-capable backends with proper synchronization

## Performance Tips

1. Reuse `TargetMachine` instances across compilations
2. Use appropriate optimization level for your use case
3. Pre-allocate code buffer with expected size
4. Batch multiple modules for linking

## Future Extensions

- WASM backend (WebAssembly output)
- LLVM IR backend (for LLVM integration)
- Register VM backend (alternative to stack-based bytecode)
