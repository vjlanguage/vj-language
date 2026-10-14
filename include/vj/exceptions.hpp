/**
 * @file exceptions.h
 * @brief Exception handling for the VJ runtime
 * 
 * Provides exception throwing, catching, and stack trace
 * functionality for error handling in VJ programs.
 */

#ifndef VJ_EXCEPTIONS_HPP
#define VJ_EXCEPTIONS_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;

// ============================================================================
// Exception Types
// ============================================================================

/**
 * Built-in exception types.
 */
enum VjExceptionType {
    VJ_EXCEPTION_NONE = 0,
    VJ_EXCEPTION_ERROR,           /**< Generic error */
    VJ_EXCEPTION_TYPE_ERROR,      /**< Type mismatch */
    VJ_EXCEPTION_VALUE_ERROR,     /**< Invalid value */
    VJ_EXCEPTION_INDEX_ERROR,     /**< Index out of bounds */
    VJ_EXCEPTION_KEY_ERROR,       /**< Key not found */
    VJ_EXCEPTION_NAME_ERROR,      /**< Undefined name */
    VJ_EXCEPTION_ATTRIBUTE_ERROR, /**< Invalid attribute */
    VJ_EXCEPTION_RUNTIME_ERROR,   /**< Runtime error */
    VJ_EXCEPTION_MEMORY_ERROR,    /**< Out of memory */
    VJ_EXCEPTION_IO_ERROR,        /**< I/O error */
    VJ_EXCEPTION_ASSERTION_ERROR, /**< Assertion failed */
    VJ_EXCEPTION_IMPORT_ERROR,    /**< Import failed */
    VJ_EXCEPTION_SYNTAX_ERROR,    /**< Syntax error */
    VJ_EXCEPTION_USER,            /**< User-defined exception */
    VJ_EXCEPTION_COUNT,
    VJ_EXCEPTION_INVALID = 999    /**< Invalid or unknown exception type */
};

/** Stable IDs for values thrown by VJ source code. */
enum VjThrownValueTypeId {
    VJ_THROWN_VALUE_STRING = 1,
    VJ_THROWN_VALUE_INT = 0x1001,
    VJ_THROWN_VALUE_FLOAT = 0x1002,
    VJ_THROWN_VALUE_BOOL = 0x1003,
    VJ_THROWN_VALUE_ARRAY = 0x1004,
    VJ_THROWN_VALUE_NULL = 0x1005,
    VJ_THROWN_VALUE_OBJECT = 0x1006,
    VJ_THROWN_VALUE_FUNCTION = 0x1007,
};

/** Source-type hints used by the native throw ABI. */
enum VjNativeThrowValueHint {
    VJ_NATIVE_THROW_HINT_DYNAMIC = 0,
    VJ_NATIVE_THROW_HINT_STRING = VJ_THROWN_VALUE_STRING,
    VJ_NATIVE_THROW_HINT_INT = VJ_THROWN_VALUE_INT,
    VJ_NATIVE_THROW_HINT_FLOAT = VJ_THROWN_VALUE_FLOAT,
    VJ_NATIVE_THROW_HINT_BOOL = VJ_THROWN_VALUE_BOOL,
    VJ_NATIVE_THROW_HINT_ARRAY = VJ_THROWN_VALUE_ARRAY,
    VJ_NATIVE_THROW_HINT_NULL = VJ_THROWN_VALUE_NULL,
    VJ_NATIVE_THROW_HINT_FUNCTION = VJ_THROWN_VALUE_FUNCTION,
    VJ_NATIVE_THROW_HINT_STRUCT = 0x2001,
    VJ_NATIVE_THROW_HINT_EXCEPTION_ARRAY = 0x2002,
};

/** Canonical ID for a user-defined named thrown type. */
static inline uint32_t vj_user_exception_type_id(const char* name, size_t length) {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < length; ++i) {
        hash ^= (uint32_t)(unsigned char)name[i];
        hash *= 16777619u;
    }
    return 0x80000000u | (hash & 0x7fffffffu);
}

/**
 * Stack frame for exception trace.
 */
struct VjStackFrame {
    const char* function_name;    /**< Function name */
    const char* file_name;        /**< Source file name */
    uint32_t line;                /**< Line number */
    uint32_t column;              /**< Column number */
};

/**
 * Exception structure.
 */
struct VjException {
    VjExceptionType type;         /**< Exception type */
    char* message;                /**< Error message */
    VjStackFrame* frames;         /**< Stack trace frames */
    size_t frame_count;           /**< Number of frames */
    struct VjException* cause;    /**< Chained exception (cause) */
};

// ============================================================================
// Exception Lifecycle
// ============================================================================

/**
 * Create a new exception.
 * @param type Exception type
 * @param message Error message
 * @return New exception or NULL
 */
VjException* vj_exception_create(VjExceptionType type, const char* message);

/**
 * Create exception with formatted message.
 * @param type Exception type
 * @param format Printf-style format
 * @param ... Format arguments
 * @return New exception or NULL
 */
VjException* vj_exception_createf(VjExceptionType type, const char* format, ...);

/**
 * Free an exception.
 * @param ex Exception to free
 */
void vj_exception_free(VjException* ex);

// ============================================================================
// Exception Throwing
// ============================================================================

/**
 * Throw an exception in the VM.
 * @param vm The VM
 * @param ex Exception to throw
 */
void vj_throw(VjVM* vm, VjException* ex);

/**
 * Throw an exception by type and message.
 * @param vm The VM
 * @param type Exception type
 * @param message Error message
 */
void vj_throw_error(VjVM* vm, VjExceptionType type, const char* message);

/**
 * Throw a formatted exception.
 * @param vm The VM
 * @param type Exception type
 * @param format Printf-style format
 * @param ... Format arguments
 */
void vj_throw_errorf(VjVM* vm, VjExceptionType type, const char* format, ...);

// ============================================================================
// Exception Handling
// ============================================================================

/**
 * Check if an exception is pending.
 * @param vm The VM
 * @return true if exception pending
 */
bool vj_exception_pending(VjVM* vm);

/**
 * Get the current exception.
 * @param vm The VM
 * @return Current exception or NULL
 */
VjException* vj_exception_get(VjVM* vm);

/**
 * Clear the current exception.
 * @param vm The VM
 * @return The cleared exception (caller owns)
 */
VjException* vj_exception_clear(VjVM* vm);

// ============================================================================
// Stack Trace
// ============================================================================

/**
 * Capture current stack trace.
 * @param vm The VM
 * @param ex Exception to add trace to
 */
void vj_exception_capture_trace(VjVM* vm, VjException* ex);

/**
 * Print exception with stack trace.
 * @param ex Exception to print
 */
void vj_exception_print(const VjException* ex);

/**
 * Get exception type name.
 * @param type Exception type
 * @return Type name string
 */
const char* vj_exception_type_name(VjExceptionType type);

// ============================================================================
// Try/Catch Support
// ============================================================================

/**
 * Exception handler registration.
 */
struct VjExceptionHandler {
    VjExceptionType type;                        /**< Type to catch (0 = all) */
    void (*handler)(VjVM*, VjException*, void*); /**< Handler function */
    void* user_data;                             /**< User data */
    struct VjExceptionHandler* next;             /**< Next handler */
};

/**
 * Push an exception handler.
 * @param vm The VM
 * @param handler Handler to push
 */
void vj_exception_push_handler(VjVM* vm, VjExceptionHandler* handler);

/**
 * Pop an exception handler.
 * @param vm The VM
 * @return Popped handler
 */
VjExceptionHandler* vj_exception_pop_handler(VjVM* vm);

#endif /* VJ_EXCEPTIONS_H */
