# VJ Language Foreign Function Interface (FFI)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

The FFI module provides a bounded C-function binding API. It can load a
dynamic library, bind a symbol, marshal supported scalar values, and call the
documented direct-call ABI matrix. It does not provide arbitrary C ABI calls
or native callbacks from C into VJ.

## Overview

The FFI system provides:
- **Type System**: Mapping between VJ and C types
- **Library Loading**: Dynamic loading of shared libraries (.so, .dylib, .dll)
- **Function Binding**: Binding C functions whose signatures match the
  documented direct-call ABI matrix
- **Type Marshalling**: Automatic conversion between VJ and C values
- **Explicit rejection**: Unsupported signatures fail with
  `FFI_ERROR_NOT_SUPPORTED` before a function-pointer cast is attempted
- **Struct Support**: Creating and manipulating C structs

## Quick Start

### Loading a Library and Calling a C Function

```c
#include "vj/ffi.hpp"
#include "vj/vm.hpp"

int main() {
    VjVM* vm = vj_vm_create();
    
    // Load libc
    VjResult res = vj_vm_load_library(vm, "libc.so.6", NULL);
    
    // Bind strlen function
    res = vj_vm_bind_function(vm, "libc.so.6", "strlen", 
                               "int(const char*)", "c_strlen");
    
    // Now c_strlen is available as a VJ global function
    vj_vm_destroy(vm);
}
```

### Low-Level API

```c
#include "vj/ffi.hpp"

// Create signature for: int add(int a, int b)
FFIType* params[] = { (FFIType*)FFI_INT, (FFIType*)FFI_INT };
FFISignature* sig = ffi_signature_create(
    (FFIType*)FFI_INT, params, 2, false, "add");

// Bind to function address
extern int add(int, int);
FFIFunction* func = ffi_function_bind((void*)add, sig, "add");

// Call with FFI values
FFIValue args[] = { {.i = 10}, {.i = 20} };
FFIValue result;
ffi_call(func, args, 2, &result);
printf("Result: %d\n", result.i);  // 30

// Clean up
ffi_function_free(func);
ffi_signature_free(sig);
```

## Type System

### Primitive Types

| FFI Type | C Type | Size | VJ Type |
|----------|--------|------|---------|
| `FFI_TYPE_VOID` | `void` | 0 | `null` |
| `FFI_TYPE_BOOL` | `bool` | 1 | `bool` |
| `FFI_TYPE_CHAR` | `char` | 1 | `int` |
| `FFI_TYPE_SHORT` | `short` | 2 | `int` |
| `FFI_TYPE_INT` | `int` | 4 | `int` |
| `FFI_TYPE_INT64` | `int64_t` | 8 | `int` |
| `FFI_TYPE_FLOAT` | `float` | 4 | `double` |
| `FFI_TYPE_DOUBLE` | `double` | 8 | `double` |
| `FFI_TYPE_POINTER` | `void*` | 8 | `int` (address) |
| `FFI_TYPE_STRING` | `char*` | 8 | `string` |

### Convenience Macros

```c
FFI_VOID    // void
FFI_BOOL    // bool  
FFI_INT     // int
FFI_UINT    // unsigned int
FFI_INT64   // int64_t
FFI_DOUBLE  // double
FFI_POINTER // void*
FFI_STRING  // const char*
```

### Creating Complex Types

#### Pointer Types
```c
FFIType* ptr_int = ffi_type_pointer(FFI_INT);  // int*
// Don't forget to free: ffi_type_free(ptr_int);
```

#### Struct Types
```c
FFIType* fields[] = {
    (FFIType*)FFI_INT,     // x
    (FFIType*)FFI_INT,     // y
    (FFIType*)FFI_DOUBLE   // z
};
const char* names[] = { "x", "y", "z" };

FFIType* point3d = ffi_type_struct("Point3D", fields, names, 3);
// point3d->size contains total size with padding
// point3d->as.struct_info.field_offsets[i] has each offset
```

#### Array Types
```c
FFIType* int_array = ffi_type_array(FFI_INT, 10);  // int[10]
```

#### Callback Types
```c
FFIType* params[] = { (FFIType*)FFI_INT, (FFIType*)FFI_INT };
FFIType* callback = ffi_type_callback(FFI_INT, params, 2, false);
// Represents: int (*)(int, int)
```

## Loading Libraries

### Platform-Specific Paths
```c
FFILibrary* lib = ffi_library_open("/path/to/library.so");
```

### System Library (Auto-Names)
```c
// Automatically handles lib prefix and extension
FFILibrary* lib = ffi_library_open_system("m");  // libm.so/.dylib
```

### Getting Symbols
```c
void* sym = ffi_library_symbol(lib, "function_name");
if (!sym) {
    printf("Error: %s\n", ffi_library_error(lib));
}
```

### Closing
```c
ffi_library_close(lib);
```

## Function Signatures

### Creating Manually
```c
FFIType* params[] = { (FFIType*)FFI_STRING, (FFIType*)FFI_INT };
FFISignature* sig = ffi_signature_create(
    (FFIType*)FFI_POINTER,  // return type
    params,                  // parameter types
    2,                       // param count
    false,                   // is variadic
    "strncpy"               // name (optional)
);
```

### Parsing from String
```c
FFISignature* sig = ffi_signature_parse("int(int, int)");
FFISignature* sig2 = ffi_signature_parse("void(const char*, ...)");
```

Supported parsing format:
- `return_type(param1, param2, ...)`
- Types: `void`, `int`, `double`, `bool`, `char*`, `*` (pointer)
- Variadic: `...`

## Type Marshalling

### VJ to C
```c
VjValue vj_val = vj_value_int(42);
FFIValue ffi_val;

FFIResult res = ffi_marshal_to_c(vj_val, FFI_INT, &ffi_val);
if (res == FFI_OK) {
    printf("C int: %d\n", ffi_val.i);
}
```

### C to VJ
```c
FFIValue ffi_val = { .d = 3.14159 };
VjValue vj_val;

FFIResult res = ffi_marshal_to_vj(ffi_val, FFI_DOUBLE, &vj_val);
if (res == FFI_OK) {
    // vj_val is now a VJ double
}
```

### Automatic Conversions
- `int` ↔ `double` (with possible precision loss)
- `bool` ↔ `int`
- `string` ↔ `char*`
- `null` → `NULL` pointer

## Calling Functions

### Direct-Call ABI Matrix

The bundled dispatcher is intentionally bounded and does not attempt to guess
an arbitrary platform ABI. Calls outside this matrix return
`FFI_ERROR_NOT_SUPPORTED`.

- Zero arguments: returns `void`, `int`/`bool`/`char`, `int64`, `float`,
  `double`, or pointer/string.
- One argument: `int`, `double`, pointer, or string parameters for the
  matching documented scalar/pointer return combinations.
- Two arguments: `int(int, int)`, `int(pointer, int)`,
  `int(string, string)`, `double(double, double)`,
  `pointer(pointer, int)`, `void(int, int)`, and `void(pointer, int)`.
- Three arguments: `pointer(pointer, pointer, int|int64|uint64)` and
  `int(pointer, pointer, int|int64|uint64)` for memcpy/memcmp-style calls.

Variadic functions, four-or-more argument calls, struct-by-value calls,
arrays/buffers as ABI values, and calling conventions outside this matrix are
not supported. Parsing or constructing an `FFISignature` does not make that
signature callable.

### With FFI Values
```c
FFIFunction* func = ffi_function_bind(addr, sig, "name");

FFIValue args[] = { {.i = 10}, {.i = 20} };
FFIValue result;
FFIResult res = ffi_call(func, args, 2, &result);
```

### With VJ Values
```c
VjValue vj_args[] = { vj_value_int(10), vj_value_int(20) };
VjValue vj_result;

FFIResult res = ffi_call_vj(func, vj_args, 2, &vj_result);
```

## Struct Operations

### Allocating
```c
void* instance = ffi_struct_alloc(point_type);
```

### Setting Fields
```c
FFIValue val = { .i = 100 };
ffi_struct_set(point_type, instance, 0, val);  // Set field 0
```

### Getting Fields
```c
FFIValue out;
ffi_struct_get(point_type, instance, 0, &out);
```

### Freeing
```c
ffi_struct_free(point_type, instance);
```

## Callbacks

VJ-to-C native callbacks are not part of the current FFI API. A callback
requires a verified target ABI trampoline and lifecycle contract; VJ does not
ship one, and no callback wrapper or fake function pointer is exposed.

## FFI Context

The context manages libraries, types, and bindings:

```c
FFIContext* ctx = ffi_context_create(vm);

// Register custom types
FFIType* my_struct = ffi_type_struct(...);
ffi_context_register_type(ctx, "MyStruct", my_struct);

// Look up types
const FFIType* found = ffi_context_get_type(ctx, "MyStruct");

// Clean up everything
ffi_context_destroy(ctx);
```

## VM Integration

### Get/Create FFI Context
```c
FFIContext* ctx = vj_vm_get_ffi(vm);
```

### Load Library
```c
VjResult res = vj_vm_load_library(vm, "/path/to/lib.so", "prefix_");
```

### Bind Function as Global
```c
VjResult res = vj_vm_bind_function(vm, 
    "/path/to/lib.so",   // library path
    "c_function_name",   // C function name  
    "int(int, int)",     // signature
    "vj_function_name"   // VJ global name (or NULL for same name)
);
```

## Error Handling

### Result Codes
| Code | Meaning |
|------|---------|
| `FFI_OK` | Success |
| `FFI_ERROR_LIBRARY_NOT_FOUND` | Library file not found |
| `FFI_ERROR_LIBRARY_LOAD` | Failed to load library |
| `FFI_ERROR_SYMBOL_NOT_FOUND` | Symbol not in library |
| `FFI_ERROR_TYPE_MISMATCH` | Type conversion failed |
| `FFI_ERROR_INVALID_SIGNATURE` | Bad signature |
| `FFI_ERROR_NULL_POINTER` | Unexpected NULL |
| `FFI_ERROR_CALLBACK_FAILED` | Callback error |
| `FFI_ERROR_OUT_OF_MEMORY` | Allocation failed |
| `FFI_ERROR_NOT_SUPPORTED` | Feature not available |
| `FFI_ERROR_INVALID_ARGUMENT` | Invalid argument |

### Getting Error Messages
```c
const char* msg = ffi_result_message(result);
const char* lib_err = ffi_library_error(lib);
```

## Limitations

1. **ABI scope**: Only the direct-call matrix above is supported. The API
   rejects variadic calls, four-or-more arguments, arbitrary calling
   conventions, and struct-by-value calls.

2. **Callbacks**: VJ-to-C native callbacks are unavailable. A future callback
   feature must ship a target-matched trampoline implementation and lifecycle
   tests.

3. **Structs**: Struct descriptors support layout, allocation, and field
   access only; they are not passed by value to foreign functions.

## Example: Calling Math Functions

```c
#include "vj/ffi.hpp"
#include <math.h>

void setup_math_ffi(VjVM* vm) {
    FFIContext* ctx = vj_vm_get_ffi(vm);
    
    // Bind sqrt
    FFIType* params1[] = { (FFIType*)FFI_DOUBLE };
    FFISignature* sqrt_sig = ffi_signature_create(
        (FFIType*)FFI_DOUBLE, params1, 1, false, "sqrt");
    FFIFunction* sqrt_fn = ffi_function_bind((void*)sqrt, sqrt_sig, "sqrt");
    ffi_context_register_global(ctx, sqrt_fn, "math_sqrt");
    
    // Bind pow  
    FFIType* params2[] = { (FFIType*)FFI_DOUBLE, (FFIType*)FFI_DOUBLE };
    FFISignature* pow_sig = ffi_signature_create(
        (FFIType*)FFI_DOUBLE, params2, 2, false, "pow");
    FFIFunction* pow_fn = ffi_function_bind((void*)pow, pow_sig, "pow");
    ffi_context_register_global(ctx, pow_fn, "math_pow");
}
```

## See Also

- [include/vj/ffi.hpp](../../include/vj/ffi.hpp) - Full API reference
- [tests/runtime/test_ffi.cpp](../../tests/runtime/test_ffi.cpp) - Usage examples
- [src/runtime/ffi.cpp](../../src/runtime/ffi.cpp) - Implementation
