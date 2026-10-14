/**
 * @file ffi.cpp
 * @brief Foreign Function Interface implementation (C++20 migration, Day 57)
 *
 * Production build still uses ffi.c until Week 12 validation completes.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/runtime/ffi_impl.hpp"

#include "vj/ffi.hpp"
#include "vj/vm.hpp"
#include "vj/value.hpp"

#include <algorithm>
#include <cstdlib>
#include <bit>
#include <cstring>
#include <cstdio>
#include <cstdint>
#include <string_view>

// Platform-specific includes for dynamic loading
#ifdef _WIN32
#include <windows.h>
#define FFI_PLATFORM_WINDOWS 1
#else
#include <dlfcn.h>
#define FFI_PLATFORM_POSIX 1
#endif

namespace vj::ffi {

static inline const FFIType* lookup_registered_type(FFIContext* ctx, std::string_view name) {
    if (!ctx || name.empty()) {
        return nullptr;
    }
    for (size_t i = 0; i < ctx->type_count; ++i) {
        if (ctx->type_names[i] && std::string_view{ctx->type_names[i]} == name) {
            return ctx->types[i];
        }
    }
    return nullptr;
}

}  // namespace vj::ffi

namespace {

// ============================================================================
// Static Type Descriptors
// ============================================================================

static FFIType g_ffi_type_void = {FFI_TYPE_VOID, 0, 1, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_bool = {FFI_TYPE_BOOL, 1, 1, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_char = {FFI_TYPE_CHAR, 1, 1, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_uchar = {FFI_TYPE_UCHAR, 1, 1, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_short = {FFI_TYPE_SHORT, 2, 2, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_ushort = {FFI_TYPE_USHORT, 2, 2, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_int = {FFI_TYPE_INT, 4, 4, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_uint = {FFI_TYPE_UINT, 4, 4, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_int64 = {FFI_TYPE_INT64, 8, 8, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_uint64 = {FFI_TYPE_UINT64, 8, 8, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_float = {FFI_TYPE_FLOAT, 4, 4, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_double = {FFI_TYPE_DOUBLE, 8, 8, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_pointer = {FFI_TYPE_POINTER, sizeof(void*), sizeof(void*), {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_string = {FFI_TYPE_STRING, sizeof(char*), sizeof(char*), {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_vj_value = {FFI_TYPE_VJ_VALUE, sizeof(VjValue), alignof(VjValue), {}}; // NOLINT(misc-use-anonymous-namespace)

// Platform-specific long size
#if defined(_WIN64) || defined(__LP64__)
static FFIType g_ffi_type_long = {FFI_TYPE_LONG, 8, 8, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_ulong = {FFI_TYPE_ULONG, 8, 8, {}}; // NOLINT(misc-use-anonymous-namespace)
#else
static FFIType g_ffi_type_long = {FFI_TYPE_LONG, 4, 4, {}}; // NOLINT(misc-use-anonymous-namespace)
static FFIType g_ffi_type_ulong = {FFI_TYPE_ULONG, 4, 4, {}}; // NOLINT(misc-use-anonymous-namespace)
#endif

}  // namespace

namespace vj::runtime {

// ============================================================================
// Type System Implementation
// ============================================================================

const FFIType* ffi_type_get_impl(FFITypeKind kind) {
    switch (kind) {
        case FFI_TYPE_VOID:
            return &g_ffi_type_void;
        case FFI_TYPE_BOOL:
            return &g_ffi_type_bool;
        case FFI_TYPE_CHAR:
            return &g_ffi_type_char;
        case FFI_TYPE_UCHAR:
            return &g_ffi_type_uchar;
        case FFI_TYPE_SHORT:
            return &g_ffi_type_short;
        case FFI_TYPE_USHORT:
            return &g_ffi_type_ushort;
        case FFI_TYPE_INT:
            return &g_ffi_type_int;
        case FFI_TYPE_UINT:
            return &g_ffi_type_uint;
        case FFI_TYPE_LONG:
            return &g_ffi_type_long;
        case FFI_TYPE_ULONG:
            return &g_ffi_type_ulong;
        case FFI_TYPE_INT64:
            return &g_ffi_type_int64;
        case FFI_TYPE_UINT64:
            return &g_ffi_type_uint64;
        case FFI_TYPE_FLOAT:
            return &g_ffi_type_float;
        case FFI_TYPE_DOUBLE:
            return &g_ffi_type_double;
        case FFI_TYPE_POINTER:
            return &g_ffi_type_pointer;
        case FFI_TYPE_STRING:
            return &g_ffi_type_string;
        case FFI_TYPE_VJ_VALUE:
            return &g_ffi_type_vj_value;
        default:
            return nullptr;
    }
}

FFIType* ffi_type_pointer_impl(const FFIType* pointee) {
    FFIType* type = static_cast<FFIType*>(vj_heap_alloc(sizeof(FFIType)));
    if (!type) {
        return nullptr;
    }

    type->kind = FFI_TYPE_POINTER;
    type->size = sizeof(void*);
    type->alignment = sizeof(void*);
    // Store pointee info if needed in future
    (void)pointee;

    return type;
}

static size_t align_to(size_t size, size_t alignment) // NOLINT(misc-use-anonymous-namespace)
{
    return (size + alignment - 1) & ~(alignment - 1);
}

FFIType* ffi_type_struct_impl(const char* name, FFIType** fields, const char** field_names,
                         size_t field_count) {
    FFIType* type = static_cast<FFIType*>(vj_heap_alloc(sizeof(FFIType)));
    if (!type) {
        return nullptr;
    }

    type->kind = FFI_TYPE_STRUCT;
    type->as.struct_info.name = name ? vj_heap_strdup(name) : nullptr;
    type->as.struct_info.field_count = field_count;

    // Allocate field arrays
    type->as.struct_info.fields =
        static_cast<FFIType**>(vj_heap_alloc(sizeof(FFIType*) * field_count));
    type->as.struct_info.field_offsets =
        static_cast<size_t*>(vj_heap_alloc(sizeof(size_t) * field_count));
    type->as.struct_info.field_names = nullptr;

    if (!type->as.struct_info.fields || !type->as.struct_info.field_offsets) {
        ffi_type_free_impl(type);
        return nullptr;
    }

    // Copy field names if provided
    if (field_names) {
        type->as.struct_info.field_names =
            static_cast<const char**>(vj_heap_alloc(sizeof(char*) * field_count));
        if (type->as.struct_info.field_names) {
            for (size_t i = 0; i < field_count; i++) {
                type->as.struct_info.field_names[i] =
                    field_names[i] ? vj_heap_strdup(field_names[i]) : nullptr;
            }
        }
    }

    // Calculate offsets and total size
    size_t offset = 0;
    size_t max_align = 1;

    for (size_t i = 0; i < field_count; i++) {
        type->as.struct_info.fields[i] = fields[i];

        size_t const field_align = ffi_type_alignment_impl(fields[i]);
        offset = align_to(offset, field_align);
        type->as.struct_info.field_offsets[i] = offset;
        offset += ffi_type_size_impl(fields[i]);

        max_align = std::max(field_align, max_align);
    }

    type->size = align_to(offset, max_align);
    type->alignment = max_align;

    return type;
}

FFIType* ffi_type_array_impl(const FFIType* element, size_t count) {
    FFIType* type = static_cast<FFIType*>(vj_heap_alloc(sizeof(FFIType)));
    if (!type) {
        return nullptr;
    }

    type->kind = FFI_TYPE_ARRAY;
    type->as.array_info.element_type = (FFIType*)element;
    type->as.array_info.element_count = count;
    type->size = ffi_type_size_impl(element) * count;
    type->alignment = ffi_type_alignment_impl(element);

    return type;
}

FFIType* ffi_type_callback_impl(const FFIType* return_type, FFIType** param_types, size_t param_count,
                           bool is_variadic) {
    FFIType* type = static_cast<FFIType*>(vj_heap_alloc(sizeof(FFIType)));
    if (!type) {
        return nullptr;
    }

    type->kind = FFI_TYPE_CALLBACK;
    type->size = sizeof(void*);
    type->alignment = sizeof(void*);
    type->as.callback_info.return_type = (FFIType*)return_type;
    type->as.callback_info.param_count = param_count;
    type->as.callback_info.is_variadic = is_variadic;

    if (param_count > 0) {
        type->as.callback_info.param_types =
            static_cast<FFIType**>(vj_heap_alloc(sizeof(FFIType*) * param_count));
        if (!type->as.callback_info.param_types) {
            vj_heap_free(type);
            return nullptr;
        }
        memcpy(reinterpret_cast<void*>(type->as.callback_info.param_types),
               reinterpret_cast<const void*>(param_types), sizeof(FFIType*) * param_count);
    } else {
        type->as.callback_info.param_types = nullptr;
    }

    return type;
}

void ffi_type_free_impl(FFIType* type) {
    if (!type) {
        return;
    }

    // Don't free static types
    if (type == &g_ffi_type_void || type == &g_ffi_type_bool || type == &g_ffi_type_int ||
        type == &g_ffi_type_double || type == &g_ffi_type_pointer || type == &g_ffi_type_string ||
        type == &g_ffi_type_vj_value) {
        return;
    }

    if (type->kind == FFI_TYPE_STRUCT) {
        vj_heap_free((void*)type->as.struct_info.name);
        vj_heap_free(reinterpret_cast<void*>(type->as.struct_info.fields));
        vj_heap_free(type->as.struct_info.field_offsets);
        if (type->as.struct_info.field_names) {
            for (size_t i = 0; i < type->as.struct_info.field_count; i++) {
                vj_heap_free((void*)type->as.struct_info.field_names[i]);
            }
            vj_heap_free(const_cast<void*>(reinterpret_cast<const void*>(type->as.struct_info.field_names)));
        }
    } else if (type->kind == FFI_TYPE_CALLBACK) {
        vj_heap_free(reinterpret_cast<void*>(type->as.callback_info.param_types));
    }

    vj_heap_free(type);
}

size_t ffi_type_size_impl(const FFIType* type) {
    return type ? type->size : 0;
}

size_t ffi_type_alignment_impl(const FFIType* type) {
    return type ? type->alignment : 1;
}

// ============================================================================
// Signature Implementation
// ============================================================================

FFISignature* ffi_signature_create_impl(FFIType* return_type, FFIType** param_types, size_t param_count,
                                   bool is_variadic, const char* name) {
    FFISignature* sig = static_cast<FFISignature*>(vj_heap_alloc(sizeof(FFISignature)));
    if (!sig) {
        return nullptr;
    }

    sig->return_type = return_type;
    sig->param_count = param_count;
    sig->is_variadic = is_variadic;
    sig->name = name ? vj_heap_strdup(name) : nullptr;

    if (param_count > 0) {
        sig->param_types = static_cast<FFIType**>(vj_heap_alloc(sizeof(FFIType*) * param_count));
        if (!sig->param_types) {
            vj_heap_free(sig);
            return nullptr;
        }
        memcpy(reinterpret_cast<void*>(sig->param_types), reinterpret_cast<const void*>(param_types),
               sizeof(FFIType*) * param_count);
    } else {
        sig->param_types = nullptr;
    }

    return sig;
}

// Simple signature parser - format: "type(type, type, ...)"
FFISignature* ffi_signature_parse_impl(const char* description) {
    if (!description) {
        return nullptr;
    }

    // Find return type (before '(')
    const char* paren = strchr(description, '(');
    if (!paren) {
        return nullptr;
    }

    // Parse return type
    char return_name[64];
    size_t return_len = (size_t)(paren - description);
    if (return_len >= sizeof(return_name)) {
        return nullptr;
    }
    strncpy(return_name, description, return_len);
    return_name[return_len] = '\0';

    // Trim whitespace
    while (return_len > 0 && return_name[return_len - 1] == ' ') {
        return_name[--return_len] = '\0';
    }

    FFIType* return_type = (FFIType*)FFI_INT;
    if (strcmp(return_name, "void") == 0) {
        return_type = (FFIType*)FFI_VOID;
    } else if (strcmp(return_name, "int") == 0) {
        return_type = (FFIType*)FFI_INT;
    } else if (strcmp(return_name, "double") == 0) {
        return_type = (FFIType*)FFI_DOUBLE;
    } else if (strcmp(return_name, "bool") == 0) {
        return_type = (FFIType*)FFI_BOOL;
    } else if (strcmp(return_name, "vj_value") == 0) {
        return_type = (FFIType*)FFI_VJ_VALUE;
    } else if (strstr(return_name, "*")) {
        return_type = (FFIType*)FFI_POINTER;
    }

    // Parse parameters
    FFIType* params[32];
    size_t param_count = 0;
    bool is_variadic = false;

    const char* p = paren + 1;
    while (*p && *p != ')' && param_count < 32) {
        // Skip whitespace
        while (*p == ' ' || *p == ',') {
            p++;
        }
        if (*p == ')' || !*p) {
            break;
        }

        // Check for variadic
        if (strncmp(p, "...", 3) == 0) {
            is_variadic = true;
            break;
        }

        // Read type name
        char param_name[64];
        size_t i = 0;
        while (*p && *p != ',' && *p != ')' && i < sizeof(param_name) - 1) {
            param_name[i++] = *p++;
        }
        param_name[i] = '\0';

        // Trim
        while (i > 0 && param_name[i - 1] == ' ') {
            param_name[--i] = '\0';
        }

        if (i > 0) {
            FFIType* param_type = (FFIType*)FFI_INT;
            if (strcmp(param_name, "double") == 0) {
                param_type = (FFIType*)FFI_DOUBLE;
            } else if (strcmp(param_name, "bool") == 0) {
                param_type = (FFIType*)FFI_BOOL;
            } else if (strcmp(param_name, "vj_value") == 0) {
                param_type = (FFIType*)FFI_VJ_VALUE;
            } else if (strstr(param_name, "char*") || strstr(param_name, "char *")) {
                param_type = (FFIType*)FFI_STRING;
            } else if (strstr(param_name, "*")) {
                param_type = (FFIType*)FFI_POINTER;
            }
            params[param_count++] = param_type;
        }
    }

    return ffi_signature_create_impl(return_type, params, param_count, is_variadic, nullptr);
}

void ffi_signature_free_impl(FFISignature* sig) {
    if (!sig) {
        return;
    }
    vj_heap_free((void*)sig->name);
    vj_heap_free(reinterpret_cast<void*>(sig->param_types));
    vj_heap_free(sig);
}

// ============================================================================
// Library Loading Implementation
// ============================================================================

FFILibrary* ffi_library_open_impl(const char* path) {
    if (!path) {
        return nullptr;
    }

    FFILibrary* lib = static_cast<FFILibrary*>(vj_heap_alloc(sizeof(FFILibrary)));
    if (!lib) {
        return nullptr;
    }

    lib->path = vj_heap_strdup(path);
    lib->name = vj_heap_strdup(path);
    lib->error = nullptr;
    lib->is_loaded = false;

#ifdef FFI_PLATFORM_WINDOWS
    lib->handle = LoadLibraryA(path);
    if (!lib->handle) {
        lib->error = vj_heap_strdup("Failed to load library");
    }
#else
    lib->handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!lib->handle) {
        // POSIX specifies dlerror state per thread; this is the only portable
        // API for retrieving the loader diagnostic on this platform.
        // NOLINTNEXTLINE(concurrency-mt-unsafe)
        const char* err = dlerror();
        lib->error = err ? vj_heap_strdup(err) : vj_heap_strdup("Unknown error");
    }
#endif

    lib->is_loaded = (lib->handle != nullptr);
    return lib;
}

FFILibrary* ffi_library_open_system_impl(const char* name) {
    if (!name) {
        return nullptr;
    }

    char path[512];

#ifdef FFI_PLATFORM_WINDOWS
    snprintf(path, sizeof(path), "%s.dll", name);
#elif defined(__APPLE__)
    // Try dylib first, then so
    snprintf(path, sizeof(path), "lib%s.dylib", name);
    FFILibrary* lib = ffi_library_open_impl(path);
    if (lib && lib->is_loaded) {
        return lib;
    }
    ffi_library_close_impl(lib);
    snprintf(path, sizeof(path), "lib%s.so", name);
#else
    snprintf(path, sizeof(path), "lib%s.so", name);
#endif

    return ffi_library_open_impl(path);
}

void ffi_library_close_impl(FFILibrary* lib) {
    if (!lib) {
        return;
    }

    if (lib->handle) {
#ifdef FFI_PLATFORM_WINDOWS
        FreeLibrary((HMODULE)lib->handle);
#else
        dlclose(lib->handle);
#endif
    }

    vj_heap_free((void*)lib->path);
    vj_heap_free((void*)lib->name);
    vj_heap_free(lib->error);
    vj_heap_free(lib);
}

void* ffi_library_symbol_impl(FFILibrary* lib, const char* name) {
    if (!lib || !lib->handle || !name) {
        return nullptr;
    }

    void* sym = nullptr;

#ifdef FFI_PLATFORM_WINDOWS
    sym = (void*)GetProcAddress((HMODULE)lib->handle, name);
    if (!sym) {
        vj_heap_free(lib->error);
        lib->error = vj_heap_strdup("Symbol not found");
    }
#else
    // NOLINTNEXTLINE(concurrency-mt-unsafe): POSIX loader error state is per thread.
    dlerror();  // Clear error
    sym = dlsym(lib->handle, name);
    // NOLINTNEXTLINE(concurrency-mt-unsafe): POSIX loader error state is per thread.
    const char* err = dlerror();
    if (err) {
        vj_heap_free(lib->error);
        lib->error = vj_heap_strdup(err);
    }
#endif

    return sym;
}

const char* ffi_library_error_impl(FFILibrary* lib) {
    return lib ? lib->error : "nullptr library";
}

// ============================================================================
// Function Binding Implementation
// ============================================================================

FFIFunction* ffi_function_bind_impl(void* address, FFISignature* signature, const char* name) {
    if (!address || !signature) {
        return nullptr;
    }

    FFIFunction* func = static_cast<FFIFunction*>(vj_heap_alloc(sizeof(FFIFunction)));
    if (!func) {
        return nullptr;
    }

    func->name = name ? vj_heap_strdup(name) : nullptr;
    func->address = address;
    func->signature = signature;
    func->library = nullptr;
    func->closure = nullptr;

    return func;
}

FFIFunction* ffi_function_bind_lib_impl(FFILibrary* lib, const char* name, FFISignature* signature) {
    if (!lib || !name || !signature) {
        return nullptr;
    }

    void* address = ffi_library_symbol_impl(lib, name);
    if (!address) {
        return nullptr;
    }

    FFIFunction* func = ffi_function_bind_impl(address, signature, name);
    if (func) {
        func->library = lib;
    }

    return func;
}

void ffi_function_free_impl(FFIFunction* func) {
    if (!func) {
        return;
    }
    vj_heap_free((void*)func->name);
    vj_heap_free(func->closure);
    vj_heap_free(func);
}

// ============================================================================
// Function Call Implementation
// ============================================================================

// Bounded direct-call dispatcher. Its supported ABI matrix is deliberately
// explicit; arbitrary C signatures require a separately verified ABI engine.
FFIResult ffi_call_impl(FFIFunction* func, FFIValue* args, size_t arg_count, FFIValue* result) { // NOLINT(readability-function-size): the ABI matrix is one atomic dispatch contract; splitting individual signature cases would obscure its coverage.
    if (!func || !func->address) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    FFISignature const* sig = func->signature;
    if (!sig) {
        return FFI_ERROR_INVALID_SIGNATURE;
    }

    // The direct dispatcher has no varargs ABI implementation. Reject before
    // any function-pointer cast so a parsed variadic signature cannot be
    // mistaken for a callable one.
    if (sig->is_variadic) {
        return FFI_ERROR_NOT_SUPPORTED;
    }

    // Validate argument count
    if (arg_count != sig->param_count) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    // Simple call dispatcher based on signature
    // This handles common cases; complex signatures need libffi
    void* addr = func->address;

    // Dispatch based on return type and common parameter patterns
    FFITypeKind const ret_kind = sig->return_type ? sig->return_type->kind : FFI_TYPE_VOID;

    if (arg_count == 0) {
        // No arguments
        switch (ret_kind) {
            case FFI_TYPE_VOID:
                ((void (*)(void))addr)();
                break;
            case FFI_TYPE_INT:
            case FFI_TYPE_BOOL:
            case FFI_TYPE_CHAR:
                if (result) {
                    result->i = ((int (*)(void))addr)();
                }
                break;
            case FFI_TYPE_INT64:
                if (result) {
                    result->i64 = ((int64_t(*)(void))addr)();
                }
                break;
            case FFI_TYPE_DOUBLE:
                if (result) {
                    result->d = ((double (*)(void))addr)();
                }
                break;
            case FFI_TYPE_FLOAT:
                if (result) {
                    result->f = ((float (*)(void))addr)();
                }
                break;
            case FFI_TYPE_POINTER:
            case FFI_TYPE_STRING:
                if (result) {
                    result->ptr = ((void* (*)(void))addr)();
                }
                break;
            case FFI_TYPE_VJ_VALUE:
                if (result) {
                    result->vj_value = ((VjValue (*)(void))addr)();
                }
                break;
            default:
                return FFI_ERROR_NOT_SUPPORTED;
        }
    } else if (arg_count == 1) {
        // One argument - handle common types
        FFIValue const a = args[0];
        FFITypeKind const p0 = sig->param_types[0]->kind;

        if (ret_kind == FFI_TYPE_VOID) {
            if (p0 == FFI_TYPE_INT) {
                ((void (*)(int))addr)(a.i);
            } else if (p0 == FFI_TYPE_DOUBLE) {
                ((void (*)(double))addr)(a.d);
            } else if (p0 == FFI_TYPE_POINTER || p0 == FFI_TYPE_STRING) {
                ((void (*)(void*))addr)(a.ptr);
            } else if (p0 == FFI_TYPE_VJ_VALUE) {
                ((void (*)(VjValue))addr)(a.vj_value);
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else if (ret_kind == FFI_TYPE_INT) {
            if (p0 == FFI_TYPE_INT) {
                result->i = ((int (*)(int))addr)(a.i);
            } else if (p0 == FFI_TYPE_DOUBLE) {
                result->i = ((int (*)(double))addr)(a.d);
            } else if (p0 == FFI_TYPE_POINTER || p0 == FFI_TYPE_STRING) {
                result->i = ((int (*)(void*))addr)(a.ptr);
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else if (ret_kind == FFI_TYPE_DOUBLE) {
            if (p0 == FFI_TYPE_INT) {
                result->d = ((double (*)(int))addr)(a.i);
            } else if (p0 == FFI_TYPE_DOUBLE) {
                result->d = ((double (*)(double))addr)(a.d);
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else if (ret_kind == FFI_TYPE_POINTER || ret_kind == FFI_TYPE_STRING) {
            if (p0 == FFI_TYPE_INT) {
                result->ptr = ((void* (*)(int))addr)(a.i);
            } else if (p0 == FFI_TYPE_POINTER || p0 == FFI_TYPE_STRING) {
                result->ptr = ((void* (*)(void*))addr)(a.ptr);
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else if (ret_kind == FFI_TYPE_VJ_VALUE) {
            if (p0 == FFI_TYPE_VJ_VALUE) {
                result->vj_value = ((VjValue (*)(VjValue))addr)(a.vj_value);
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else {
            return FFI_ERROR_NOT_SUPPORTED;
        }
    } else if (arg_count == 2) {
        // Two arguments
        FFIValue const a0 = args[0];
        FFIValue const a1 = args[1];
        FFITypeKind const p0 = sig->param_types[0]->kind;
        FFITypeKind const p1 = sig->param_types[1]->kind;

        if (ret_kind == FFI_TYPE_INT) {
            if (p0 == FFI_TYPE_INT && p1 == FFI_TYPE_INT) {
                result->i = ((int (*)(int, int))addr)(a0.i, a1.i);
            } else if (p0 == FFI_TYPE_POINTER && p1 == FFI_TYPE_INT) {
                result->i = ((int (*)(void*, int))addr)(a0.ptr, a1.i);
            } else if (p0 == FFI_TYPE_STRING && p1 == FFI_TYPE_STRING) {
                result->i = ((int (*)(const char*, const char*))addr)(
                    static_cast<const char*>(a0.ptr), static_cast<const char*>(a1.ptr));
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else if (ret_kind == FFI_TYPE_DOUBLE) {
            if (p0 == FFI_TYPE_DOUBLE && p1 == FFI_TYPE_DOUBLE) {
                result->d = ((double (*)(double, double))addr)(a0.d, a1.d);
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else if (ret_kind == FFI_TYPE_POINTER) {
            if (p0 == FFI_TYPE_POINTER && p1 == FFI_TYPE_INT) {
                result->ptr = ((void* (*)(void*, int))addr)(a0.ptr, a1.i);
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else if (ret_kind == FFI_TYPE_VOID) {
            if (p0 == FFI_TYPE_INT && p1 == FFI_TYPE_INT) {
                ((void (*)(int, int))addr)(a0.i, a1.i);
            } else if (p0 == FFI_TYPE_POINTER && p1 == FFI_TYPE_INT) {
                ((void (*)(void*, int))addr)(a0.ptr, a1.i);
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else {
            return FFI_ERROR_NOT_SUPPORTED;
        }
    } else if (arg_count == 3) {
        // Three arguments - common for memcpy-like functions
        FFIValue const a0 = args[0];
        FFIValue const a1 = args[1];
        FFIValue a2 = args[2];
        FFITypeKind const p0 = sig->param_types[0]->kind;
        FFITypeKind const p1 = sig->param_types[1]->kind;
        FFITypeKind const p2 = sig->param_types[2]->kind;
        auto arg2_size = [&]() -> size_t {
            if (p2 == FFI_TYPE_INT) return (size_t)a2.i;
            if (p2 == FFI_TYPE_INT64) return (size_t)a2.i64;
            return (size_t)a2.u64;
        };

        if (ret_kind == FFI_TYPE_POINTER) {
            if (p0 == FFI_TYPE_POINTER && p1 == FFI_TYPE_POINTER &&
                (p2 == FFI_TYPE_INT || p2 == FFI_TYPE_INT64 || p2 == FFI_TYPE_UINT64)) {
                result->ptr = ((void* (*)(void*, const void*, size_t))addr)(
                    a0.ptr, a1.ptr, arg2_size());
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else if (ret_kind == FFI_TYPE_INT) {
            if (p0 == FFI_TYPE_POINTER && p1 == FFI_TYPE_POINTER &&
                (p2 == FFI_TYPE_INT || p2 == FFI_TYPE_INT64 || p2 == FFI_TYPE_UINT64)) {
                result->i = ((int (*)(const void*, const void*, size_t))addr)(
                    a0.ptr, a1.ptr, arg2_size());
            } else {
                return FFI_ERROR_NOT_SUPPORTED;
            }
        } else {
            return FFI_ERROR_NOT_SUPPORTED;
        }
    } else {
        // For more complex cases, recommend using libffi
        return FFI_ERROR_NOT_SUPPORTED;
    }

    return FFI_OK;
}

// ============================================================================
// Type Marshalling Implementation
// ============================================================================

FFIResult ffi_marshal_to_c_impl(VjValue vj_value, const FFIType* target_type, FFIValue* ffi_value) {
    if (!target_type || !ffi_value) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    switch (target_type->kind) {
        case FFI_TYPE_BOOL:
            ffi_value->b = vj_value_truthy(vj_value);
            break;

        case FFI_TYPE_CHAR:
        case FFI_TYPE_INT:
            if (vj_is_int(vj_value)) {
                ffi_value->i = (int)vj_as_int(vj_value);
            } else if (vj_is_double(vj_value)) {
                ffi_value->i = (int)vj_as_double(vj_value);
            } else if (vj_is_bool(vj_value)) {
                ffi_value->i = vj_as_bool(vj_value) ? 1 : 0;
            } else {
                return FFI_ERROR_TYPE_MISMATCH;
            }
            break;

        case FFI_TYPE_INT64:
            if (vj_is_int(vj_value)) {
                ffi_value->i64 = vj_as_int(vj_value);
            } else if (vj_is_double(vj_value)) {
                ffi_value->i64 = (int64_t)vj_as_double(vj_value);
            } else {
                return FFI_ERROR_TYPE_MISMATCH;
            }
            break;

        case FFI_TYPE_FLOAT:
            if (vj_is_double(vj_value)) {
                ffi_value->f = (float)vj_as_double(vj_value);
            } else if (vj_is_int(vj_value)) {
                ffi_value->f = (float)vj_as_int(vj_value);
            } else {
                return FFI_ERROR_TYPE_MISMATCH;
            }
            break;

        case FFI_TYPE_DOUBLE:
            if (vj_is_double(vj_value)) {
                ffi_value->d = vj_as_double(vj_value);
            } else if (vj_is_int(vj_value)) {
                ffi_value->d = (double)vj_as_int(vj_value);
            } else {
                return FFI_ERROR_TYPE_MISMATCH;
            }
            break;

        case FFI_TYPE_STRING:
            if (vj_is_string(vj_value)) {
                VjString* str = vj_as_string(vj_value);
                ffi_value->ptr = str ? (void*)str->chars : nullptr;
            } else if (vj_is_null(vj_value)) {
                ffi_value->ptr = nullptr;
            } else {
                return FFI_ERROR_TYPE_MISMATCH;
            }
            break;

        case FFI_TYPE_POINTER:
            if (vj_is_null(vj_value)) {
                ffi_value->ptr = nullptr;
            } else if (vj_is_obj(vj_value)) {
                // Pass object pointer directly (unsafe but useful)
                ffi_value->ptr = vj_as_obj(vj_value);
            } else if (vj_is_int(vj_value)) {
                // Allow integer to pointer conversion
                ffi_value->ptr = std::bit_cast<void*>(static_cast<uintptr_t>(vj_as_int(vj_value)));
            } else {
                return FFI_ERROR_TYPE_MISMATCH;
            }
            break;

        case FFI_TYPE_VJ_VALUE:
            // VjValue is already the canonical one-word representation. It
            // is borrowed by the foreign call and never transferred as an
            // owning pointer.
            ffi_value->vj_value = vj_value;
            break;

        case FFI_TYPE_VOID:
            // Nothing to convert
            break;

        default:
            return FFI_ERROR_NOT_SUPPORTED;
    }

    return FFI_OK;
}

FFIResult ffi_marshal_to_vj_impl(FFIValue ffi_value, const FFIType* source_type, VjValue* vj_value) {
    if (!source_type || !vj_value) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    switch (source_type->kind) {
        case FFI_TYPE_VOID:
            *vj_value = vj_value_null();
            break;

        case FFI_TYPE_BOOL:
            *vj_value = vj_value_bool(ffi_value.b);
            break;

        case FFI_TYPE_CHAR:
        case FFI_TYPE_UCHAR:
        case FFI_TYPE_SHORT:
        case FFI_TYPE_USHORT:
        case FFI_TYPE_INT:
            *vj_value = vj_value_int(ffi_value.i);
            break;

        case FFI_TYPE_UINT:
            *vj_value = vj_value_int((int64_t)ffi_value.ui);
            break;

        case FFI_TYPE_INT64:
            *vj_value = vj_value_int(ffi_value.i64);
            break;

        case FFI_TYPE_UINT64:
            // May lose precision for very large values
            *vj_value = vj_value_int((int64_t)ffi_value.u64);
            break;

        case FFI_TYPE_FLOAT:
            *vj_value = vj_value_double((double)ffi_value.f);
            break;

        case FFI_TYPE_DOUBLE:
            *vj_value = vj_value_double(ffi_value.d);
            break;

        case FFI_TYPE_STRING:
            if (ffi_value.ptr) {
                const char* str = (const char*)ffi_value.ptr;
                VjString* vj_str = vj_string_new(str, strlen(str));
                *vj_value = vj_value_string(vj_str);
            } else {
                *vj_value = vj_value_null();
            }
            break;

        case FFI_TYPE_POINTER:
            if (ffi_value.ptr) {
                // Return as integer (pointer value)
                *vj_value = vj_value_int((int64_t)(uintptr_t)ffi_value.ptr);
            } else {
                *vj_value = vj_value_null();
            }
            break;

        case FFI_TYPE_VJ_VALUE:
            *vj_value = ffi_value.vj_value;
            break;

        default:
            return FFI_ERROR_NOT_SUPPORTED;
    }

    return FFI_OK;
}

FFIResult ffi_call_vj_impl(FFIFunction* func, VjValue* args, size_t arg_count, VjValue* result) {
    if (!func || !func->signature) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    FFISignature const* sig = func->signature;

    // Marshall VJ values to FFI values
    FFIValue ffi_args[32];
    if (arg_count > 32) {
        return FFI_ERROR_NOT_SUPPORTED;
    }

    for (size_t i = 0; i < arg_count && i < sig->param_count; i++) {
        FFIResult const res = ffi_marshal_to_c_impl(args[i], sig->param_types[i], &ffi_args[i]);
        if (res != FFI_OK) {
            return res;
        }
    }

    // Call function
    FFIValue ffi_result;
    FFIResult const call_res = ffi_call_impl(func, ffi_args, arg_count, &ffi_result);
    if (call_res != FFI_OK) {
        return call_res;
    }

    // Marshall result back to VJ
    if (result) {
        return ffi_marshal_to_vj_impl(ffi_result, sig->return_type, result);
    }

    return FFI_OK;
}

// ============================================================================
// Struct Operations
// ============================================================================

void* ffi_struct_alloc_impl(const FFIType* type) {
    if (!type || type->kind != FFI_TYPE_STRUCT) {
        return nullptr;
    }
    return vj_heap_calloc(1, type->size);
}

void ffi_struct_free_impl(const FFIType* type, void* ptr) {
    (void)type;
    vj_heap_free(ptr);
}

FFIResult ffi_struct_set_impl(const FFIType* type, void* ptr, size_t field_index, FFIValue value) {
    if (!type || !ptr || type->kind != FFI_TYPE_STRUCT) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    if (field_index >= type->as.struct_info.field_count) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    size_t const offset = type->as.struct_info.field_offsets[field_index];
    FFIType const* field_type = type->as.struct_info.fields[field_index];
    char* dest = (char*)ptr + offset;

    switch (field_type->kind) {
        case FFI_TYPE_BOOL:
            *(bool*)dest = value.b;
            break;
        case FFI_TYPE_CHAR:
            *dest = value.c;
            break;
        case FFI_TYPE_SHORT:
            *(short*)dest = value.s;
            break;
        case FFI_TYPE_INT:
            *(int*)dest = value.i;
            break;
        case FFI_TYPE_INT64:
            *(int64_t*)dest = value.i64;
            break;
        case FFI_TYPE_FLOAT:
            *(float*)dest = value.f;
            break;
        case FFI_TYPE_DOUBLE:
            *(double*)dest = value.d;
            break;
        case FFI_TYPE_POINTER:
        case FFI_TYPE_STRING:
            *(void**)dest = value.ptr;
            break;
        default:
            return FFI_ERROR_NOT_SUPPORTED;
    }

    return FFI_OK;
}

FFIResult ffi_struct_get_impl(const FFIType* type, const void* ptr, size_t field_index,
                         FFIValue* value) {
    if (!type || !ptr || !value || type->kind != FFI_TYPE_STRUCT) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    if (field_index >= type->as.struct_info.field_count) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    size_t const offset = type->as.struct_info.field_offsets[field_index];
    FFIType const* field_type = type->as.struct_info.fields[field_index];
    const char* src = (const char*)ptr + offset;

    switch (field_type->kind) {
        case FFI_TYPE_BOOL:
            value->b = *(const bool*)src;
            break;
        case FFI_TYPE_CHAR:
            value->c = *src;
            break;
        case FFI_TYPE_SHORT:
            value->s = *(const short*)src;
            break;
        case FFI_TYPE_INT:
            value->i = *(const int*)src;
            break;
        case FFI_TYPE_INT64:
            value->i64 = *(const int64_t*)src;
            break;
        case FFI_TYPE_FLOAT:
            value->f = *(const float*)src;
            break;
        case FFI_TYPE_DOUBLE:
            value->d = *(const double*)src;
            break;
        case FFI_TYPE_POINTER:
        case FFI_TYPE_STRING:
            value->ptr = *(void* const*)src;
            break;
        default:
            return FFI_ERROR_NOT_SUPPORTED;
    }

    return FFI_OK;
}

// ============================================================================
// Context Implementation
// ============================================================================

FFIContext* ffi_context_create_impl(VjVM* vm) {
    FFIContext* ctx = static_cast<FFIContext*>(vj_heap_alloc(sizeof(FFIContext)));
    if (!ctx) {
        return nullptr;
    }

    ctx->vm = vm;

    // Initialize libraries
    ctx->library_capacity = 8;
    ctx->library_count = 0;
    ctx->libraries =
        static_cast<FFILibrary**>(vj_heap_alloc(sizeof(FFILibrary*) * ctx->library_capacity));

    // Initialize types
    ctx->type_capacity = 32;
    ctx->type_count = 0;
    ctx->types = static_cast<FFIType**>(vj_heap_alloc(sizeof(FFIType*) * ctx->type_capacity));
    ctx->type_names = static_cast<const char**>(vj_heap_alloc(sizeof(char*) * ctx->type_capacity));

    // Initialize functions
    ctx->function_capacity = 32;
    ctx->function_count = 0;
    ctx->functions =
        static_cast<FFIFunction**>(vj_heap_alloc(sizeof(FFIFunction*) * ctx->function_capacity));

    // Configuration defaults
    ctx->auto_convert_strings = true;
    ctx->check_null_pointers = true;
    ctx->allow_raw_pointers = false;

    if (!ctx->libraries || !ctx->types || !ctx->type_names || !ctx->functions) {
        ffi_context_destroy_impl(ctx);
        return nullptr;
    }

    return ctx;
}

void ffi_context_destroy_impl(FFIContext* ctx) {
    if (!ctx) {
        return;
    }

    // Close libraries
    for (size_t i = 0; i < ctx->library_count; i++) {
        ffi_library_close_impl(ctx->libraries[i]);
    }
    vj_heap_free(reinterpret_cast<void*>(ctx->libraries));

    // Free types
    for (size_t i = 0; i < ctx->type_count; i++) {
        ffi_type_free_impl(ctx->types[i]);
        vj_heap_free((void*)ctx->type_names[i]);
    }
    vj_heap_free(reinterpret_cast<void*>(ctx->types));
    vj_heap_free(const_cast<void*>(reinterpret_cast<const void*>(ctx->type_names)));

    // Free functions
    for (size_t i = 0; i < ctx->function_count; i++) {
        ffi_function_free_impl(ctx->functions[i]);
    }
    vj_heap_free(reinterpret_cast<void*>(ctx->functions));

    vj_heap_free(ctx);
}

FFIResult ffi_context_register_type_impl(FFIContext* ctx, const char* name, FFIType* type) {
    if (!ctx || !name || !type) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    // Grow if needed
    if (ctx->type_count >= ctx->type_capacity) {
        size_t const new_cap = ctx->type_capacity * 2;
        FFIType** new_types =
            static_cast<FFIType**>(vj_heap_alloc(sizeof(FFIType*) * new_cap));
        const char** new_names =
            static_cast<const char**>(vj_heap_alloc(sizeof(char*) * new_cap));
        if (!new_types || !new_names) {
            vj_heap_free(reinterpret_cast<void*>(new_types));
            vj_heap_free(const_cast<void*>(reinterpret_cast<const void*>(new_names)));
            return FFI_ERROR_OUT_OF_MEMORY;
        }
        memcpy(reinterpret_cast<void*>(new_types), reinterpret_cast<const void*>(ctx->types),
               sizeof(FFIType*) * ctx->type_count);
        memcpy(reinterpret_cast<void*>(new_names), reinterpret_cast<const void*>(ctx->type_names),
               sizeof(char*) * ctx->type_count);
        vj_heap_free(reinterpret_cast<void*>(ctx->types));
        vj_heap_free(const_cast<void*>(reinterpret_cast<const void*>(ctx->type_names)));
        ctx->types = new_types;
        ctx->type_names = new_names;
        ctx->type_capacity = new_cap;
    }

    ctx->types[ctx->type_count] = type;
    ctx->type_names[ctx->type_count] = vj_heap_strdup(name);
    ctx->type_count++;

    return FFI_OK;
}

const FFIType* ffi_context_get_type_impl(FFIContext* ctx, const char* name) {
    if (!ctx || !name) {
        return nullptr;
    }
    return vj::ffi::lookup_registered_type(ctx, std::string_view{name});
}

// Native wrapper for FFI functions
static VjValue ffi_native_wrapper(int arg_count, VjValue* args) // NOLINT(misc-use-anonymous-namespace)
{
    // Get the FFI function from the first argument (hidden)
    // This is a simplified approach - a real implementation would
    // store the FFI function reference differently
    (void)arg_count;
    (void)args;
    return vj_value_null();
}

FFIResult ffi_context_register_global_impl(FFIContext* ctx, FFIFunction* func, const char* vj_name) {
    if (!ctx || !func || !vj_name || !ctx->vm) {
        return FFI_ERROR_INVALID_ARGUMENT;
    }

    // Store function
    if (ctx->function_count >= ctx->function_capacity) {
        size_t const new_cap = ctx->function_capacity * 2;
        FFIFunction** new_funcs = static_cast<FFIFunction**>(
            vj_heap_realloc(reinterpret_cast<void*>(ctx->functions), sizeof(FFIFunction*) * new_cap));
        if (!new_funcs) {
            return FFI_ERROR_OUT_OF_MEMORY;
        }
        ctx->functions = new_funcs;
        ctx->function_capacity = new_cap;
    }
    ctx->functions[ctx->function_count++] = func;

    // Register as native function
    int arity = (int)func->signature->param_count;
    if (func->signature->is_variadic) {
        arity = -1;
    }

    vj_vm_register_native(ctx->vm, vj_name, ffi_native_wrapper, arity);

    return FFI_OK;
}

// ============================================================================
// Error Messages
// ============================================================================

const char* ffi_result_message_impl(FFIResult result) {
    switch (result) {
        case FFI_OK:
            return "Success";
        case FFI_ERROR_LIBRARY_NOT_FOUND:
            return "Library not found";
        case FFI_ERROR_LIBRARY_LOAD:
            return "Failed to load library";
        case FFI_ERROR_SYMBOL_NOT_FOUND:
            return "Symbol not found";
        case FFI_ERROR_TYPE_MISMATCH:
            return "Type mismatch";
        case FFI_ERROR_INVALID_SIGNATURE:
            return "Invalid signature";
        case FFI_ERROR_NULL_POINTER:
            return "nullptr pointer";
        case FFI_ERROR_CALLBACK_FAILED:
            return "Callback failed";
        case FFI_ERROR_OUT_OF_MEMORY:
            return "Out of memory";
        case FFI_ERROR_NOT_SUPPORTED:
            return "Not supported";
        case FFI_ERROR_INVALID_ARGUMENT:
            return "Invalid argument";
        default:
            return "Unknown error";
    }
}

FFIResult ffi_context_last_error_impl(FFIContext* ctx) {
    (void)ctx;
    return FFI_OK;
}

}  // namespace vj::runtime
