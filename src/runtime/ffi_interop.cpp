/** @file ffi_interop.cpp */
#include "vj/runtime/ffi_impl.hpp"
#include "vj/ffi.hpp"
const FFIType* ffi_type_get(FFITypeKind kind) {
    return vj::runtime::ffi_type_get_impl(kind);
}

FFIType* ffi_type_pointer(const FFIType* pointee) {
    return vj::runtime::ffi_type_pointer_impl(pointee);
}

FFIType* ffi_type_struct(const char* name, FFIType** fields, const char** field_names, size_t field_count) {
    return vj::runtime::ffi_type_struct_impl(name, fields, field_names, field_count);
}

FFIType* ffi_type_array(const FFIType* element, size_t count) {
    return vj::runtime::ffi_type_array_impl(element, count);
}

FFIType* ffi_type_callback(const FFIType* return_type, FFIType** param_types, size_t param_count, bool is_variadic) {
    return vj::runtime::ffi_type_callback_impl(return_type, param_types, param_count, is_variadic);
}

void ffi_type_free(FFIType* type) {
    vj::runtime::ffi_type_free_impl(type);
}

size_t ffi_type_size(const FFIType* type) {
    return vj::runtime::ffi_type_size_impl(type);
}

size_t ffi_type_alignment(const FFIType* type) {
    return vj::runtime::ffi_type_alignment_impl(type);
}

FFISignature* ffi_signature_create(FFIType* return_type, FFIType** param_types, size_t param_count, bool is_variadic, const char* name) {
    return vj::runtime::ffi_signature_create_impl(return_type, param_types, param_count, is_variadic, name);
}

FFISignature* ffi_signature_parse(const char* description) {
    return vj::runtime::ffi_signature_parse_impl(description);
}

void ffi_signature_free(FFISignature* sig) {
    vj::runtime::ffi_signature_free_impl(sig);
}

FFILibrary* ffi_library_open(const char* path) {
    return vj::runtime::ffi_library_open_impl(path);
}

FFILibrary* ffi_library_open_system(const char* name) {
    return vj::runtime::ffi_library_open_system_impl(name);
}

void ffi_library_close(FFILibrary* lib) {
    vj::runtime::ffi_library_close_impl(lib);
}

void* ffi_library_symbol(FFILibrary* lib, const char* name) {
    return vj::runtime::ffi_library_symbol_impl(lib, name);
}

const char* ffi_library_error(FFILibrary* lib) {
    return vj::runtime::ffi_library_error_impl(lib);
}

FFIFunction* ffi_function_bind(void* address, FFISignature* signature, const char* name) {
    return vj::runtime::ffi_function_bind_impl(address, signature, name);
}

FFIFunction* ffi_function_bind_lib(FFILibrary* lib, const char* name, FFISignature* signature) {
    return vj::runtime::ffi_function_bind_lib_impl(lib, name, signature);
}

void ffi_function_free(FFIFunction* func) {
    vj::runtime::ffi_function_free_impl(func);
}

FFIResult ffi_call(FFIFunction* func, FFIValue* args, size_t arg_count, FFIValue* result) {
    return vj::runtime::ffi_call_impl(func, args, arg_count, result);
}

FFIResult ffi_call_vj(FFIFunction* func, VjValue* args, size_t arg_count, VjValue* result) {
    return vj::runtime::ffi_call_vj_impl(func, args, arg_count, result);
}

FFIResult ffi_marshal_to_c(VjValue vj_value, const FFIType* target_type, FFIValue* ffi_value) {
    return vj::runtime::ffi_marshal_to_c_impl(vj_value, target_type, ffi_value);
}

FFIResult ffi_marshal_to_vj(FFIValue ffi_value, const FFIType* source_type, VjValue* vj_value) {
    return vj::runtime::ffi_marshal_to_vj_impl(ffi_value, source_type, vj_value);
}

void* ffi_struct_alloc(const FFIType* type) {
    return vj::runtime::ffi_struct_alloc_impl(type);
}

void ffi_struct_free(const FFIType* type, void* ptr) {
    vj::runtime::ffi_struct_free_impl(type, ptr);
}

FFIResult ffi_struct_set(const FFIType* type, void* ptr, size_t field_index, FFIValue value) {
    return vj::runtime::ffi_struct_set_impl(type, ptr, field_index, value);
}

FFIResult ffi_struct_get(const FFIType* type, const void* ptr, size_t field_index, FFIValue* value) {
    return vj::runtime::ffi_struct_get_impl(type, ptr, field_index, value);
}

FFIContext* ffi_context_create(VjVM* vm) {
    return vj::runtime::ffi_context_create_impl(vm);
}

void ffi_context_destroy(FFIContext* ctx) {
    vj::runtime::ffi_context_destroy_impl(ctx);
}

FFIResult ffi_context_register_type(FFIContext* ctx, const char* name, FFIType* type) {
    return vj::runtime::ffi_context_register_type_impl(ctx, name, type);
}

const FFIType* ffi_context_get_type(FFIContext* ctx, const char* name) {
    return vj::runtime::ffi_context_get_type_impl(ctx, name);
}

FFIResult ffi_context_register_global(FFIContext* ctx, FFIFunction* func, const char* vj_name) {
    return vj::runtime::ffi_context_register_global_impl(ctx, func, vj_name);
}

const char* ffi_result_message(FFIResult result) {
    return vj::runtime::ffi_result_message_impl(result);
}

FFIResult ffi_context_last_error(FFIContext* ctx) {
    return vj::runtime::ffi_context_last_error_impl(ctx);
}
