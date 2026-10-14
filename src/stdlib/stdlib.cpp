/**
 * @file stdlib.cpp
 * @brief Standard library core implementation
 */

#include "vj/stdlib.hpp"
#include "vj/vm.hpp"
#include "vj/value.hpp"
#include "vj/exceptions.hpp"

#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <array>

#include "vj/stdlib_impl.hpp"

#define vj_builtin_print vj_builtin_print_impl
#define vj_builtin_println vj_builtin_println_impl
#define vj_builtin_type vj_builtin_type_impl
#define vj_builtin_len vj_builtin_len_impl
#define vj_builtin_str vj_builtin_str_impl
#define vj_builtin_int vj_builtin_int_impl
#define vj_builtin_float vj_builtin_float_impl
#define vj_builtin_bool vj_builtin_bool_impl
#define vj_builtin_assert vj_builtin_assert_impl
#define vj_builtin_error vj_builtin_error_impl
#define vj_stdlib_set_vm vj_stdlib_set_vm_impl
#define vj_stdlib_get_vm vj_stdlib_get_vm_impl
#define vj_register_native vj_register_native_impl
#define vj_register_natives vj_register_natives_impl
#define vj_stdlib_init vj_stdlib_init_impl
#define vj_stdlib_shutdown vj_stdlib_shutdown_impl
#define vj_stdlib_register_string vj_stdlib_register_string_impl
#define vj_stdlib_register_array vj_stdlib_register_array_impl
#define vj_stdlib_register_math vj_stdlib_register_math_impl
#define vj_stdlib_register_io vj_stdlib_register_io_impl
#define vj_stdlib_register_time vj_stdlib_register_time_impl

namespace vj::stdlib {


// ============================================================================
// Core Built-in Functions
// ============================================================================

VjValue vj_builtin_print(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    for (int i = 0; i < arg_count; i++) {
        if (i > 0) printf(" ");

        VjValue const val = args[i];
        if (vj_is_null(val)) {
            printf("null");
        } else if (vj_is_bool(val)) {
            printf("%s", vj_as_bool(val) ? "true" : "false");
        } else if (vj_is_int(val)) {
            printf("%lld", (long long)vj_as_int(val));
        } else if (vj_is_number(val)) {
            printf("%g", vj_as_number(val));
        } else if (vj_is_string(val)) {
            VjString* str = vj_as_string(val);
            fwrite(str->chars, 1, str->length, stdout);
        } else {
            printf("<object>");
        }
    }
    
    return vj_null_value();
}

VjValue vj_builtin_println(VjVM* vm, VjValue* args, int arg_count) {
    vj_builtin_print(vm, args, arg_count);
    printf("\n");
    return vj_null_value();
}

VjValue vj_builtin_type(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_null_value();

    VjValue const val = args[0];
    const char* type_name = "unknown";
    
    if (vj_is_null(val)) {
        type_name = "null";
    } else if (vj_is_bool(val)) {
        type_name = "bool";
    } else if (vj_is_int(val)) {
        type_name = "int";
    } else if (vj_is_number(val)) {
        type_name = "float";
    } else if (vj_is_string(val)) {
        type_name = "string";
    } else if (vj_is_array(val)) {
        type_name = "array";
    } else if (vj_is_function(val)) {
        type_name = "function";
    } else if (vj_is_closure(val)) {
        type_name = "closure";
    } else if (vj_is_obj(val)) {
        type_name = "object";
    }
    
    return vj_string_value(type_name);
}

VjValue vj_builtin_len(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_int_value(0);

    VjValue const val = args[0];

    if (vj_is_string(val)) {
        return vj_int_value((int64_t)vj_as_string(val)->length);
    }
    if (vj_is_array(val)) {
        VjArray const* arr = vj_as_array(val);
        return vj_int_value((int64_t)arr->count);
    }

    return vj_int_value(0);
}

VjValue vj_builtin_str(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_string_value("");
    
    VjValue val = args[0];
    static char buffer[256];
    
    if (vj_is_null(val)) {
        return vj_string_value("null");
    }
    if (vj_is_bool(val)) {
        return vj_string_value(vj_as_bool(val) ? "true" : "false");
    }
    if (vj_is_int(val)) {
        snprintf(buffer, sizeof(buffer), "%lld", (long long)vj_as_int(val));
        return vj_string_value(buffer);
    }
    if (vj_is_number(val)) {
        snprintf(buffer, sizeof(buffer), "%g", vj_as_number(val));
        return vj_string_value(buffer);
    }
    if (vj_is_string(val)) {
        return val;
    }

    return vj_string_value("<object>");
}

VjValue vj_builtin_int(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_int_value(0);
    
    VjValue val = args[0];
    
    if (vj_is_int(val)) {
        return val;
    }
    if (vj_is_number(val)) {
        return vj_int_value((int64_t)vj_as_number(val));
    }
    if (vj_is_bool(val)) {
        return vj_int_value(vj_as_bool(val) ? 1 : 0);
    }
    if (vj_is_string(val)) {
        const char* text = vj_as_cstring(val);
        errno = 0;
        char* end = nullptr;
        long long const parsed = strtoll(text, &end, 10);
        if (errno == ERANGE || end == text || *end != '\0') {
            return vj_int_value(0);
        }
        return vj_int_value(static_cast<int64_t>(parsed));
    }

    return vj_int_value(0);
}

VjValue vj_builtin_float(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(0.0);
    
    VjValue val = args[0];
    
    if (vj_is_number(val)) {
        return val;
    }
    if (vj_is_int(val)) {
        return vj_number_value((double)vj_as_int(val));
    }
    if (vj_is_bool(val)) {
        return vj_number_value(vj_as_bool(val) ? 1.0 : 0.0);
    }
    if (vj_is_string(val)) {
        const char* text = vj_as_cstring(val);
        errno = 0;
        char* end = nullptr;
        double const parsed = strtod(text, &end);
        if (errno == ERANGE || end == text || *end != '\0') {
            return vj_number_value(0.0);
        }
        return vj_number_value(parsed);
    }

    return vj_number_value(0.0);
}

VjValue vj_builtin_bool(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_bool_value(false);

    return vj_bool_value(vj_value_truthy(args[0]));
}

VjValue vj_builtin_assert(VjVM* vm, VjValue* args, int arg_count) {
    if (arg_count < 1) {
        const char* msg = "missing condition argument";
        fprintf(stderr, "Assertion failed: %s\n", msg);
        if (vm) {
            vj_vm_throw(vm, VJ_EXCEPTION_ASSERTION_ERROR, msg);
        }
        return vj_null_value();
    }

    if (!vj_value_truthy(args[0])) {
        const char* msg = (arg_count >= 2 && vj_is_string(args[1])) 
            ? vj_as_cstring(args[1]) 
            : "Assertion failed";
        fprintf(stderr, "Assertion failed: %s\n", msg);
        if (vm) {
            vj_vm_throw(vm, VJ_EXCEPTION_ASSERTION_ERROR, msg);
        }
    }
    
    return vj_null_value();
}

VjValue vj_builtin_error(VjVM* vm, VjValue* args, int arg_count) {
    const char* msg = (arg_count >= 1 && vj_is_string(args[0])) 
        ? vj_as_cstring(args[0]) 
        : "Error";
    fprintf(stderr, "Error: %s\n", msg);
    if (vm) {
        vj_vm_throw(vm, VJ_EXCEPTION_ERROR, msg);
    }
    return vj_null_value();
}

// ============================================================================
// Native Function Registration
// ============================================================================

// Wrapper to adapt VjStdlibFn to VjNativeFn
// Note: We store the VM in a thread-local for stdlib functions that need it
static __thread VjVM* g_stdlib_vm = nullptr;

void vj_stdlib_set_vm(VjVM* vm) {
    g_stdlib_vm = vm;
}

VjVM* vj_stdlib_get_vm(void) {
    return g_stdlib_vm;
}

bool vj_register_native(VjVM* vm, const VjNativeDesc* desc) {
    if (!vm || !desc || !desc->name || !desc->func) return false;
    
    // Store VM reference for stdlib functions
    g_stdlib_vm = vm;
    
    // Cast function pointer - VjStdlibFn and VjNativeFn have compatible layouts
    // Both take (args, count) as last two params, VjStdlibFn just has extra vm param
    // We use the stored g_stdlib_vm in functions that need VM access
    // For now, just mark as registered - VM already has its own native registration
    (void)desc;
    
    return true;
}

int vj_register_natives(VjVM* vm, const VjNativeDesc* descs) {
    if (!vm || !descs) return 0;
    
    int count = 0;
    while (descs->name != nullptr) {
        if (vj_register_native(vm, descs)) {
            count++;
        }
        descs++;
    }
    
    return count;
}

// ============================================================================
// Standard Library Core Builtins
// ============================================================================

static constexpr std::array<VjNativeDesc, 11> CORE_BUILTINS = {{
    {"print",   vj_builtin_print,   0, -1, "Print values to stdout"},
    {"println", vj_builtin_println, 0, -1, "Print values with newline"},
    {"type",    vj_builtin_type,    1,  1, "Get type name of value"},
    {"len",     vj_builtin_len,     1,  1, "Get length of string/array"},
    {"str",     vj_builtin_str,     1,  1, "Convert to string"},
    {"int",     vj_builtin_int,     1,  1, "Convert to integer"},
    {"float",   vj_builtin_float,   1,  1, "Convert to float"},
    {"bool",    vj_builtin_bool,    1,  1, "Convert to boolean"},
    {"assert",  vj_builtin_assert,  1,  2, "Assert condition is true"},
    {"error",   vj_builtin_error,   1,  1, "Raise an error"},
    {nullptr, nullptr, 0, 0, nullptr}  // Sentinel
}};

// ============================================================================
// Standard Library Initialization
// ============================================================================

bool vj_stdlib_init(VjVM* vm) {
    if (!vm) return false;
    
    // Register core builtins
    vj_register_natives(vm, CORE_BUILTINS.data());
    
    // Register library modules
    vj_stdlib_register_string(vm);
    vj_stdlib_register_array(vm);
    vj_stdlib_register_math(vm);
    vj_stdlib_register_io(vm);
    vj_stdlib_register_time(vm);
    
    return true;
}

void vj_stdlib_shutdown(VjVM* vm) {
    (void)vm;
    // Nothing to cleanup for now
}

// ============================================================================
// Library Registration Stubs
// ============================================================================

bool vj_stdlib_register_string(VjVM* vm) {
    // String library functions are registered via module system
    // Individual functions like string.length, string.upper, etc.
    // are accessible through the "string" module namespace
    // The VM already handles string methods on string values directly
    
    return vm != nullptr;
}

bool vj_stdlib_register_array(VjVM* vm) {
    // Array library functions are registered via module system
    // Individual functions like array.push, array.pop, etc.
    // are accessible through the "array" module namespace
    // The VM already handles array methods on array values directly
    
    return vm != nullptr;
}

bool vj_stdlib_register_math(VjVM* vm) {
    // Math library functions are registered in vj_vm_register_stdlib in vm.c
    // This stub is kept for compatibility with the vj_stdlib_init call flow
    
    return vm != nullptr;
}

bool vj_stdlib_register_io(VjVM* vm) {
    // I/O library functions are registered via module system
    // Individual functions like io.open, io.read, io.write, etc.
    // are accessible through the "io" module namespace
    
    return vm != nullptr;
}

bool vj_stdlib_register_time(VjVM* vm) {
    // Time library functions are registered via module system
    // Individual functions like time.now, time.sleep, time.format, etc.
    // are accessible through the "time" module namespace
    
    return vm != nullptr;
}

} // namespace vj::stdlib

#undef vj_builtin_print
#undef vj_builtin_println
#undef vj_builtin_type
#undef vj_builtin_len
#undef vj_builtin_str
#undef vj_builtin_int
#undef vj_builtin_float
#undef vj_builtin_bool
#undef vj_builtin_assert
#undef vj_builtin_error
#undef vj_stdlib_set_vm
#undef vj_stdlib_get_vm
#undef vj_register_native
#undef vj_register_natives
#undef vj_stdlib_init
#undef vj_stdlib_shutdown
#undef vj_stdlib_register_string
#undef vj_stdlib_register_array
#undef vj_stdlib_register_math
#undef vj_stdlib_register_io
#undef vj_stdlib_register_time
