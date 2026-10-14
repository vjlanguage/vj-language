#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/ffi.hpp"
#include "vj/value.hpp"
struct VjVM;
namespace vj::runtime {
const FFIType* ffi_type_get_impl(FFITypeKind kind);
FFIType* ffi_type_pointer_impl(const FFIType* pointee);
FFIType* ffi_type_struct_impl(const char* name, FFIType** fields, const char** field_names, size_t field_count);
FFIType* ffi_type_array_impl(const FFIType* element, size_t count);
FFIType* ffi_type_callback_impl(const FFIType* return_type, FFIType** param_types, size_t param_count, bool is_variadic);
void ffi_type_free_impl(FFIType* type);
size_t ffi_type_size_impl(const FFIType* type);
size_t ffi_type_alignment_impl(const FFIType* type);
FFISignature* ffi_signature_create_impl(FFIType* return_type, FFIType** param_types, size_t param_count, bool is_variadic, const char* name);
FFISignature* ffi_signature_parse_impl(const char* description);
void ffi_signature_free_impl(FFISignature* sig);
FFILibrary* ffi_library_open_impl(const char* path);
FFILibrary* ffi_library_open_system_impl(const char* name);
void ffi_library_close_impl(FFILibrary* lib);
void* ffi_library_symbol_impl(FFILibrary* lib, const char* name);
const char* ffi_library_error_impl(FFILibrary* lib);
FFIFunction* ffi_function_bind_impl(void* address, FFISignature* signature, const char* name);
FFIFunction* ffi_function_bind_lib_impl(FFILibrary* lib, const char* name, FFISignature* signature);
void ffi_function_free_impl(FFIFunction* func);
FFIResult ffi_call_impl(FFIFunction* func, FFIValue* args, size_t arg_count, FFIValue* result);
FFIResult ffi_call_vj_impl(FFIFunction* func, VjValue* args, size_t arg_count, VjValue* result);
FFIResult ffi_marshal_to_c_impl(VjValue vj_value, const FFIType* target_type, FFIValue* ffi_value);
FFIResult ffi_marshal_to_vj_impl(FFIValue ffi_value, const FFIType* source_type, VjValue* vj_value);
void* ffi_struct_alloc_impl(const FFIType* type);
void ffi_struct_free_impl(const FFIType* type, void* ptr);
FFIResult ffi_struct_set_impl(const FFIType* type, void* ptr, size_t field_index, FFIValue value);
FFIResult ffi_struct_get_impl(const FFIType* type, const void* ptr, size_t field_index, FFIValue* value);
FFIContext* ffi_context_create_impl(VjVM* vm);
void ffi_context_destroy_impl(FFIContext* ctx);
FFIResult ffi_context_register_type_impl(FFIContext* ctx, const char* name, FFIType* type);
const FFIType* ffi_context_get_type_impl(FFIContext* ctx, const char* name);
FFIResult ffi_context_register_global_impl(FFIContext* ctx, FFIFunction* func, const char* vj_name);
const char* ffi_result_message_impl(FFIResult result);
FFIResult ffi_context_last_error_impl(FFIContext* ctx);
}  // namespace vj::runtime
