/**
 * @file stdlib.h
 * @brief Standard library core for VJ language
 * 
 * Provides initialization and management of the VJ standard library,
 * as well as common utility functions.
 */

#ifndef VJ_STDLIB_HPP
#define VJ_STDLIB_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/value.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;

// ============================================================================
// Standard Library Initialization
// ============================================================================

/**
 * Initialize the standard library.
 * Registers all built-in functions with the VM.
 * @param vm The VM
 * @return true on success
 */
bool vj_stdlib_init(VjVM* vm);

/**
 * Shutdown the standard library.
 * @param vm The VM
 */
void vj_stdlib_shutdown(VjVM* vm);

// ============================================================================
// Library Registration
// ============================================================================

/**
 * Register string library functions.
 * @param vm The VM
 * @return true on success
 */
bool vj_stdlib_register_string(VjVM* vm);

/**
 * Register array library functions.
 * @param vm The VM
 * @return true on success
 */
bool vj_stdlib_register_array(VjVM* vm);

/**
 * Register math library functions.
 * @param vm The VM
 * @return true on success
 */
bool vj_stdlib_register_math(VjVM* vm);

/**
 * Register I/O library functions.
 * @param vm The VM
 * @return true on success
 */
bool vj_stdlib_register_io(VjVM* vm);

/**
 * Register time library functions.
 * @param vm The VM
 * @return true on success
 */
bool vj_stdlib_register_time(VjVM* vm);

// ============================================================================
// Built-in Function Type
// ============================================================================

/**
 * Stdlib function signature (with VM context).
 * @param vm The VM
 * @param args Arguments array
 * @param arg_count Number of arguments
 * @return Return value
 */
using VjStdlibFn = VjValue(VjVM* vm, VjValue* args, int arg_count);

/**
 * Native function descriptor.
 */
struct VjNativeDesc {
    const char* name;        /**< Function name */
    VjStdlibFn* func;        /**< Function pointer */
    int min_args;            /**< Minimum arguments */
    int max_args;            /**< Maximum arguments (-1 = variadic) */
    const char* doc;         /**< Documentation string */
};

/**
 * Register a native function with the VM.
 * @param vm The VM
 * @param desc Function descriptor
 * @return true on success
 */
bool vj_register_native(VjVM* vm, const VjNativeDesc* desc);

/**
 * Register multiple native functions.
 * @param vm The VM
 * @param descs Array of descriptors (NULL-terminated)
 * @return Number registered
 */
int vj_register_natives(VjVM* vm, const VjNativeDesc* descs);

// ============================================================================
// Core Built-in Functions
// ============================================================================

/**
 * print(value...) - Print values to stdout
 */
VjValue vj_builtin_print(VjVM* vm, VjValue* args, int arg_count);

/**
 * println(value...) - Print values with newline
 */
VjValue vj_builtin_println(VjVM* vm, VjValue* args, int arg_count);

/**
 * type(value) - Get type name of value
 */
VjValue vj_builtin_type(VjVM* vm, VjValue* args, int arg_count);

/**
 * len(value) - Get length of string/array
 */
VjValue vj_builtin_len(VjVM* vm, VjValue* args, int arg_count);

/**
 * str(value) - Convert to string
 */
VjValue vj_builtin_str(VjVM* vm, VjValue* args, int arg_count);

/**
 * int(value) - Convert to integer
 */
VjValue vj_builtin_int(VjVM* vm, VjValue* args, int arg_count);

/**
 * float(value) - Convert to float
 */
VjValue vj_builtin_float(VjVM* vm, VjValue* args, int arg_count);

/**
 * bool(value) - Convert to boolean
 */
VjValue vj_builtin_bool(VjVM* vm, VjValue* args, int arg_count);

/**
 * assert(condition, message?) - Assert condition is true
 */
VjValue vj_builtin_assert(VjVM* vm, VjValue* args, int arg_count);

/**
 * error(message) - Raise an error
 */
VjValue vj_builtin_error(VjVM* vm, VjValue* args, int arg_count);

#endif /* VJ_STDLIB_H */
