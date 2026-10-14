/**
 * @file ffi.h
 * @brief Foreign Function Interface for VJ Language
 * 
 * Provides a bounded C-function binding API for VJ.
 * Supports dynamic library loading and scalar type marshalling. It does not
 * expose native VJ-to-C callback trampolines.
 */

#ifndef VJ_FFI_HPP
#define VJ_FFI_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/value.hpp"

// Forward declarations
struct VjVM;

// ============================================================================
// FFI Types
// ============================================================================

/**
 * FFI type identifiers for type marshalling.
 * Maps between VJ types and C types.
 */
enum FFITypeKind {
    FFI_TYPE_VOID,          // void
    FFI_TYPE_BOOL,          // bool / _Bool
    FFI_TYPE_CHAR,          // char (8-bit signed)
    FFI_TYPE_UCHAR,         // unsigned char
    FFI_TYPE_SHORT,         // short (16-bit signed)
    FFI_TYPE_USHORT,        // unsigned short
    FFI_TYPE_INT,           // int (32-bit signed)
    FFI_TYPE_UINT,          // unsigned int
    FFI_TYPE_LONG,          // long (platform-dependent)
    FFI_TYPE_ULONG,         // unsigned long
    FFI_TYPE_INT64,         // int64_t
    FFI_TYPE_UINT64,        // uint64_t
    FFI_TYPE_FLOAT,         // float (32-bit)
    FFI_TYPE_DOUBLE,        // double (64-bit)
    FFI_TYPE_POINTER,       // void* (generic pointer)
    FFI_TYPE_STRING,        // const char* (null-terminated)
    FFI_TYPE_BUFFER,        // void* with size (for byte arrays)
    FFI_TYPE_STRUCT,        // Struct by value
    FFI_TYPE_CALLBACK,      // Opaque C function-pointer type descriptor
    FFI_TYPE_ARRAY,         // Fixed-size array
    // One borrowed VJ NaN-boxed value word. The foreign function may inspect
    // it only for the duration of the call and must not retain it.
    FFI_TYPE_VJ_VALUE,
};

struct FFITypeStructInfo {
    const char* name;
    struct FFIType** fields;
    const char** field_names;
    size_t* field_offsets;
    size_t field_count;
};

struct FFITypeCallbackInfo {
    struct FFIType* return_type;
    struct FFIType** param_types;
    size_t param_count;
    bool is_variadic;
};

struct FFITypeArrayInfo {
    struct FFIType* element_type;
    size_t element_count;
};

struct FFITypeBufferInfo {
    size_t buffer_size;
};

/**
 * FFI type descriptor.
 * Describes the layout and semantics of a C type.
 */
struct FFIType {
    FFITypeKind kind;       // Type kind
    size_t size;            // Size in bytes
    size_t alignment;       // Alignment requirement
    
    union {
        // For FFI_TYPE_STRUCT
        FFITypeStructInfo struct_info;
        
        // For FFI_TYPE_CALLBACK
        FFITypeCallbackInfo callback_info;
        
        // For FFI_TYPE_ARRAY
        FFITypeArrayInfo array_info;
        
        // For FFI_TYPE_BUFFER
        FFITypeBufferInfo buffer_info;
    } as;
};

// ============================================================================
// FFI Function Signature
// ============================================================================

/**
 * FFI function signature.
 * Describes the calling convention and type signature of a C function.
 */
struct FFISignature {
    FFIType* return_type;       // Return type
    FFIType** param_types;      // Parameter types
    size_t param_count;         // Number of parameters
    bool is_variadic;           // Variadic function (like printf)
    const char* name;           // Function name (for debugging)
};

// ============================================================================
// FFI Value
// ============================================================================

/**
 * FFI value union.
 * Holds a C value of any supported type.
 */
union FFIValue {
    bool b;                 // FFI_TYPE_BOOL
    char c;                 // FFI_TYPE_CHAR
    unsigned char uc;       // FFI_TYPE_UCHAR
    short s;                // FFI_TYPE_SHORT
    unsigned short us;      // FFI_TYPE_USHORT
    int i;                  // FFI_TYPE_INT
    unsigned int ui;        // FFI_TYPE_UINT
    long l;                 // FFI_TYPE_LONG
    unsigned long ul;       // FFI_TYPE_ULONG
    int64_t i64;            // FFI_TYPE_INT64
    uint64_t u64;           // FFI_TYPE_UINT64
    float f;                // FFI_TYPE_FLOAT
    double d;               // FFI_TYPE_DOUBLE
    void* ptr;              // FFI_TYPE_POINTER, FFI_TYPE_STRING, FFI_TYPE_BUFFER
    void* struct_data;      // FFI_TYPE_STRUCT (pointer to struct data)
    VjValue vj_value;       // FFI_TYPE_VJ_VALUE (borrowed for this call only)
};

// ============================================================================
// Dynamic Library Handle
// ============================================================================

/**
 * Handle to a dynamically loaded library.
 */
struct FFILibrary {
    void* handle;           // Platform-specific library handle
    const char* path;       // Library path
    const char* name;       // Library name
    bool is_loaded;         // Load status
    char* error;            // Last error message
};

// ============================================================================
// FFI Function Binding
// ============================================================================

/**
 * Bound foreign function.
 * Represents a C function that can be called from VJ.
 */
struct FFIFunction {
    const char* name;           // Function name
    void* address;              // Function address
    FFISignature* signature;    // Function signature
    FFILibrary* library;        // Parent library (NULL for static)
    void* closure;              // Platform-specific closure data
};

// ============================================================================
// FFI Context
// ============================================================================

/**
 * FFI context.
 * Manages loaded libraries, type definitions, and bindings.
 */
struct FFIContext {
    // Loaded libraries
    FFILibrary** libraries;
    size_t library_count;
    size_t library_capacity;
    
    // Type registry
    FFIType** types;
    const char** type_names;
    size_t type_count;
    size_t type_capacity;
    
    // Bound functions
    FFIFunction** functions;
    size_t function_count;
    size_t function_capacity;
    
    // Parent VM
    VjVM* vm;
    
    // Configuration
    bool auto_convert_strings;  // Auto convert VjString to/from char*
    bool check_null_pointers;   // Validate pointers before use
    bool allow_raw_pointers;    // Allow raw pointer manipulation
};

// ============================================================================
// FFI Result
// ============================================================================

/**
 * FFI operation result codes.
 */
enum FFIResult {
    FFI_OK = 0,                     // Success
    FFI_ERROR_LIBRARY_NOT_FOUND,    // Library file not found
    FFI_ERROR_LIBRARY_LOAD,         // Failed to load library
    FFI_ERROR_SYMBOL_NOT_FOUND,     // Symbol not found in library
    FFI_ERROR_TYPE_MISMATCH,        // Type mismatch during conversion
    FFI_ERROR_INVALID_SIGNATURE,    // Invalid function signature
    FFI_ERROR_NULL_POINTER,         // Unexpected NULL pointer
    FFI_ERROR_CALLBACK_FAILED,      // Callback execution failed
    FFI_ERROR_OUT_OF_MEMORY,        // Memory allocation failed
    FFI_ERROR_NOT_SUPPORTED,        // Feature not supported on platform
    FFI_ERROR_INVALID_ARGUMENT,     // Invalid argument
};

// ============================================================================
// Type System API
// ============================================================================

/**
 * Get a built-in FFI type.
 * @param kind Type kind
 * @return Static type descriptor (do not free)
 */
const FFIType* ffi_type_get(FFITypeKind kind);

/**
 * Create a pointer type.
 * @param pointee The type being pointed to
 * @return New pointer type (caller owns it until registration transfers it)
 */
FFIType* ffi_type_pointer(const FFIType* pointee);

/**
 * Create a struct type.
 * @param name Struct name
 * @param fields Array of field types
 * @param field_names Array of field names (can be NULL)
 * @param field_count Number of fields
 * @return New struct type (caller owns it until registration transfers it)
 */
FFIType* ffi_type_struct(const char* name,
                         FFIType** fields,
                         const char** field_names,
                         size_t field_count);

/**
 * Create an array type.
 * @param element Element type
 * @param count Number of elements
 * @return New array type (caller must free)
 */
FFIType* ffi_type_array(const FFIType* element, size_t count);

/**
 * Create a callback (function pointer) type.
 * @param return_type Return type
 * @param param_types Parameter types
 * @param param_count Number of parameters
 * @param is_variadic Is variadic function
 * @return New callback type (caller owns it until registration transfers it)
 */
FFIType* ffi_type_callback(const FFIType* return_type,
                           FFIType** param_types,
                           size_t param_count,
                           bool is_variadic);

/**
 * Free an FFI type descriptor.
 * @param type Type to free
 */
void ffi_type_free(FFIType* type);

/**
 * Get the size of an FFI type in bytes.
 * @param type Type descriptor
 * @return Size in bytes
 */
size_t ffi_type_size(const FFIType* type);

/**
 * Get the alignment of an FFI type.
 * @param type Type descriptor
 * @return Alignment in bytes
 */
size_t ffi_type_alignment(const FFIType* type);

// ============================================================================
// Signature API
// ============================================================================

/**
 * Create a function signature.
 * @param return_type Return type
 * @param param_types Parameter types
 * @param param_count Number of parameters
 * @param is_variadic Is variadic function
 * @param name Function name (optional)
 * @return New signature (caller must free)
 */
FFISignature* ffi_signature_create(FFIType* return_type,
                                   FFIType** param_types,
                                   size_t param_count,
                                   bool is_variadic,
                                   const char* name);

/**
 * Create a signature from a string description.
 * Format: "return_type(param1, param2, ...)"
 * Example: "int(const char*, int)"
 * @param description Signature description
 * @return New signature or NULL on error; caller retains signature ownership
 */
FFISignature* ffi_signature_parse(const char* description);

/**
 * Free a signature.
 * @param sig Signature to free
 */
void ffi_signature_free(FFISignature* sig);

// ============================================================================
// Library Loading API
// ============================================================================

/**
 * Load a dynamic library.
 * @param path Path to library file
 * @return Library handle or NULL on error
 */
FFILibrary* ffi_library_open(const char* path);

/**
 * Load a system library by name.
 * Handles platform-specific naming (lib*.so, *.dylib, *.dll).
 * @param name Library name without extension
 * @return Library handle or NULL on error
 */
FFILibrary* ffi_library_open_system(const char* name);

/**
 * Close a library and free resources.
 * @param lib Library to close
 */
void ffi_library_close(FFILibrary* lib);

/**
 * Get a symbol from a library.
 * @param lib Library handle
 * @param name Symbol name
 * @return Symbol address or NULL if not found
 */
void* ffi_library_symbol(FFILibrary* lib, const char* name);

/**
 * Get the last error message.
 * @param lib Library handle
 * @return Error message (do not free)
 */
const char* ffi_library_error(FFILibrary* lib);

// ============================================================================
// Function Binding API
// ============================================================================

/**
 * Bind a C function by address.
 * @param address Function address
 * @param signature Function signature
 * @param name Function name (for debugging)
 * @return Function binding or NULL on error; its signature remains caller-owned
 */
FFIFunction* ffi_function_bind(void* address,
                               FFISignature* signature,
                               const char* name);

/**
 * Bind a function from a library.
 * @param lib Library handle
 * @param name Function name
 * @param signature Function signature
 * @return Function binding or NULL on error; its signature remains caller-owned
 */
FFIFunction* ffi_function_bind_lib(FFILibrary* lib,
                                   const char* name,
                                   FFISignature* signature);

/**
 * Free a function binding.
 * @param func Function to free
 */
void ffi_function_free(FFIFunction* func);

// ============================================================================
// Function Call API
// ============================================================================

/**
 * Call a bound function with FFI values.
 * @param func Function to call
 * @param args Arguments (array of FFIValue)
 * @param arg_count Number of arguments
 * @param result Output parameter for return value
 * @return FFI_OK on success; arguments are borrowed for the duration of the call
 */
FFIResult ffi_call(FFIFunction* func,
                   FFIValue* args,
                   size_t arg_count,
                   FFIValue* result);

/**
 * Call a bound function with VJ values.
 * Handles type marshalling automatically.
 * @param func Function to call
 * @param args VJ value arguments
 * @param arg_count Number of arguments
 * @param result Output parameter for VJ return value
 * @return FFI_OK on success; VJ arguments are borrowed for the duration of the call
 */
FFIResult ffi_call_vj(FFIFunction* func,
                      VjValue* args,
                      size_t arg_count,
                      VjValue* result);

// ============================================================================
// Type Marshalling API
// ============================================================================

/**
 * Convert a VJ value to an FFI value.
 * @param vj_value VJ value to convert
 * @param target_type Target FFI type
 * @param ffi_value Output parameter
 * @return FFI_OK on success
 */
FFIResult ffi_marshal_to_c(VjValue vj_value,
                           const FFIType* target_type,
                           FFIValue* ffi_value);

/**
 * Convert an FFI value to a VJ value.
 * @param ffi_value FFI value to convert
 * @param source_type Source FFI type
 * @param vj_value Output parameter
 * @return FFI_OK on success
 */
FFIResult ffi_marshal_to_vj(FFIValue ffi_value,
                            const FFIType* source_type,
                            VjValue* vj_value);

/**
 * Allocate a buffer for struct marshalling.
 * @param type Struct type
 * @return Pointer to allocated memory
 */
void* ffi_struct_alloc(const FFIType* type);

/**
 * Free a marshalled struct.
 * @param type Struct type
 * @param ptr Struct pointer
 */
void ffi_struct_free(const FFIType* type, void* ptr);

/**
 * Set a struct field.
 * @param type Struct type
 * @param ptr Struct pointer
 * @param field_index Field index
 * @param value Value to set
 * @return FFI_OK on success
 */
FFIResult ffi_struct_set(const FFIType* type,
                         void* ptr,
                         size_t field_index,
                         FFIValue value);

/**
 * Get a struct field.
 * @param type Struct type
 * @param ptr Struct pointer
 * @param field_index Field index
 * @param value Output parameter
 * @return FFI_OK on success
 */
FFIResult ffi_struct_get(const FFIType* type,
                         const void* ptr,
                         size_t field_index,
                         FFIValue* value);

// ============================================================================
// Context API
// ============================================================================

/**
 * Create a new FFI context.
 * @param vm Parent VM
 * @return New context or NULL on error
 */
FFIContext* ffi_context_create(VjVM* vm);

/**
 * Destroy an FFI context.
 * Closes all libraries and frees all resources.
 * @param ctx Context to destroy
 */
void ffi_context_destroy(FFIContext* ctx);

/**
 * Register a type with a name.
 * @param ctx Context
 * @param name Type name
 * @param type Type descriptor; registration transfers descriptor ownership to ctx
 * @return FFI_OK on success; the registered type is released by ctx destruction
 */
FFIResult ffi_context_register_type(FFIContext* ctx,
                                    const char* name,
                                    FFIType* type);

/**
 * Look up a registered type by name.
 * @param ctx Context
 * @param name Type name
 * @return Type or NULL if not found
 */
const FFIType* ffi_context_get_type(FFIContext* ctx, const char* name);

/**
 * Register a function as a VJ global.
 * @param ctx Context
 * @param func FFI function; registration transfers binding ownership to ctx
 * @param vj_name VJ global name
 * @return FFI_OK on success; the registered function is released by ctx destruction
 */
FFIResult ffi_context_register_global(FFIContext* ctx,
                                      FFIFunction* func,
                                      const char* vj_name);

// ============================================================================
// Convenience Macros
// ============================================================================

/** Create void type */
#define FFI_VOID    ffi_type_get(FFI_TYPE_VOID)

/** Create bool type */
#define FFI_BOOL    ffi_type_get(FFI_TYPE_BOOL)

/** Create int type */
#define FFI_INT     ffi_type_get(FFI_TYPE_INT)

/** Create unsigned int type */
#define FFI_UINT    ffi_type_get(FFI_TYPE_UINT)

/** Create int64 type */
#define FFI_INT64   ffi_type_get(FFI_TYPE_INT64)

/** Create uint64 type */
#define FFI_UINT64  ffi_type_get(FFI_TYPE_UINT64)

/** Create float type */
#define FFI_FLOAT   ffi_type_get(FFI_TYPE_FLOAT)

/** Create double type */
#define FFI_DOUBLE  ffi_type_get(FFI_TYPE_DOUBLE)

/** Create pointer type */
#define FFI_POINTER ffi_type_get(FFI_TYPE_POINTER)

/** Create string (const char*) type */
#define FFI_STRING  ffi_type_get(FFI_TYPE_STRING)

/** Create the borrowed opaque VJ value type */
#define FFI_VJ_VALUE ffi_type_get(FFI_TYPE_VJ_VALUE)

// ============================================================================
// Error Handling
// ============================================================================

/**
 * Get error message for result code.
 * @param result Result code
 * @return Error message
 */
const char* ffi_result_message(FFIResult result);

/**
 * Get last FFI error for context.
 * @param ctx Context
 * @return Last error code
 */
FFIResult ffi_context_last_error(FFIContext* ctx);

#endif /* VJ_FFI_H */
