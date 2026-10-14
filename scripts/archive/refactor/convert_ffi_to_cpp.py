#!/usr/bin/env python3
"""One-shot converter: src/runtime/ffi.c -> src/runtime/ffi.cpp (Day 57 migration)."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
src = (ROOT / "src/runtime/ffi.c").read_text()

header = '''/**
 * @file ffi.cpp
 * @brief Foreign Function Interface implementation (C++20 migration, Day 57)
 *
 * Production build still uses ffi.c until Week 12 validation completes.
 * Gate: zig build test-cpp20-runtime -Dcpp20_runtime=true
 */

extern "C" {
#include "vj/ffi.hpp"
#include "vj/value.hpp"
}

struct VjVM;
extern "C" bool vj_vm_register_native(VjVM* vm, const char* name, VjNativeFn function, int arity);

#include <cstdlib>
#include <cstring>
#include <cstdio>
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

inline const FFIType* lookup_registered_type(FFIContext* ctx, std::string_view name) {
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

} // namespace vj::ffi

'''

prefix = "// ============================================================================\n// Static Type Descriptors"
if prefix not in src:
    raise SystemExit("unexpected ffi.c layout")

body = src.split(prefix, 1)[1]
body = body.replace(
    '#include "vj/ffi.hpp"\n'
    '#include "vj/vm.hpp"\n'
    '#include <stdlib.h>\n'
    '#include <string.h>\n'
    '#include <stdio.h>\n\n'
    '// Platform-specific includes for dynamic loading\n'
    '#ifdef _WIN32\n'
    '    #include <windows.h>\n'
    '    #define FFI_PLATFORM_WINDOWS 1\n'
    '#else\n'
    '    #include <dlfcn.h>\n'
    '    #define FFI_PLATFORM_POSIX 1\n'
    '#endif\n\n',
    "",
    1,
)

old_get_type = """const FFIType* ffi_context_get_type(FFIContext* ctx, const char* name) {
    if (!ctx || !name) return NULL;
    
    for (size_t i = 0; i < ctx->type_count; i++) {
        if (strcmp(ctx->type_names[i], name) == 0) {
            return ctx->types[i];
        }
    }
    
    return NULL;
}"""

new_get_type = """const FFIType* ffi_context_get_type(FFIContext* ctx, const char* name) {
    if (!ctx || !name) return nullptr;
    return vj::ffi::lookup_registered_type(ctx, std::string_view{name});
}"""

if old_get_type not in body:
    raise SystemExit("ffi_context_get_type block not found")

body = body.replace(old_get_type, new_get_type)
body = re.sub(r"\bNULL\b", "nullptr", body)

# C++20: zero-initialize anonymous union tail
body = body.replace(", {{0}} };", ", {} };")

malloc_casts = [
    ("FFIType* type = malloc(sizeof(FFIType));", "FFIType* type = static_cast<FFIType*>(std::malloc(sizeof(FFIType)));"),
    ("FFISignature* sig = malloc(sizeof(FFISignature));", "FFISignature* sig = static_cast<FFISignature*>(std::malloc(sizeof(FFISignature)));"),
    ("FFILibrary* lib = malloc(sizeof(FFILibrary));", "FFILibrary* lib = static_cast<FFILibrary*>(std::malloc(sizeof(FFILibrary)));"),
    ("FFIFunction* func = malloc(sizeof(FFIFunction));", "FFIFunction* func = static_cast<FFIFunction*>(std::malloc(sizeof(FFIFunction)));"),
    ("FFIContext* ctx = malloc(sizeof(FFIContext));", "FFIContext* ctx = static_cast<FFIContext*>(std::malloc(sizeof(FFIContext)));"),
    ("type->as.struct_info.fields = malloc(sizeof(FFIType*) * field_count);",
     "type->as.struct_info.fields = static_cast<FFIType**>(std::malloc(sizeof(FFIType*) * field_count));"),
    ("type->as.struct_info.field_offsets = malloc(sizeof(size_t) * field_count);",
     "type->as.struct_info.field_offsets = static_cast<size_t*>(std::malloc(sizeof(size_t) * field_count));"),
    ("type->as.struct_info.field_names = malloc(sizeof(char*) * field_count);",
     "type->as.struct_info.field_names = static_cast<const char**>(std::malloc(sizeof(char*) * field_count));"),
    ("type->as.callback_info.param_types = malloc(sizeof(FFIType*) * param_count);",
     "type->as.callback_info.param_types = static_cast<FFIType**>(std::malloc(sizeof(FFIType*) * param_count));"),
    ("sig->param_types = malloc(sizeof(FFIType*) * param_count);",
     "sig->param_types = static_cast<FFIType**>(std::malloc(sizeof(FFIType*) * param_count));"),
    ("ctx->libraries = malloc(sizeof(FFILibrary*) * ctx->library_capacity);",
     "ctx->libraries = static_cast<FFILibrary**>(std::malloc(sizeof(FFILibrary*) * ctx->library_capacity));"),
    ("ctx->types = malloc(sizeof(FFIType*) * ctx->type_capacity);",
     "ctx->types = static_cast<FFIType**>(std::malloc(sizeof(FFIType*) * ctx->type_capacity));"),
    ("ctx->type_names = malloc(sizeof(char*) * ctx->type_capacity);",
     "ctx->type_names = static_cast<const char**>(std::malloc(sizeof(char*) * ctx->type_capacity));"),
    ("ctx->functions = malloc(sizeof(FFIFunction*) * ctx->function_capacity);",
     "ctx->functions = static_cast<FFIFunction**>(std::malloc(sizeof(FFIFunction*) * ctx->function_capacity));"),
    ("FFIType** new_types = realloc(ctx->types, sizeof(FFIType*) * new_cap);",
     "FFIType** new_types = static_cast<FFIType**>(std::realloc(ctx->types, sizeof(FFIType*) * new_cap));"),
    ("const char** new_names = realloc(ctx->type_names, sizeof(char*) * new_cap);",
     "const char** new_names = static_cast<const char**>(std::realloc(ctx->type_names, sizeof(char*) * new_cap));"),
    ("FFIFunction** new_funcs = realloc(ctx->functions, sizeof(FFIFunction*) * new_cap);",
     "FFIFunction** new_funcs = static_cast<FFIFunction**>(std::realloc(ctx->functions, sizeof(FFIFunction*) * new_cap));"),
    ("result->i = ((int (*)(const char*, const char*))addr)(a0.ptr, a1.ptr);",
     "result->i = ((int (*)(const char*, const char*))addr)(static_cast<const char*>(a0.ptr), static_cast<const char*>(a1.ptr));"),
    ("return calloc(1, type->size);", "return std::calloc(1, type->size);"),
]
for old, new in malloc_casts:
    if old not in body:
        raise SystemExit(f"missing expected ffi.c fragment: {old!r}")
    body = body.replace(old, new)

body = re.sub(r"(?<![\w])free\(", "std::free(", body)
body = body.replace("std::std::free(", "std::free(")

out = header + "extern \"C\" {\n\n" + prefix + body + "\n} // extern \"C\"\n"
(ROOT / "src/runtime/ffi.cpp").write_text(out)
print(f"wrote src/runtime/ffi.cpp ({len(out.splitlines())} lines)")
