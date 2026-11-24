/**
 * @file test_ffi.cpp
 * @brief Tests for Foreign Function Interface
 */

#include <cstring>
#include <doctest/doctest.h>
#include <cmath>

#include "vj/ffi.hpp"
#include "vj/ffi_view.hpp"
#include "vj/value.hpp"
#include "vj/vm.hpp"



// ============================================================================
static int test_c_abs(int n) { return n < 0 ? -n : n; }
static int test_c_add_four(int a, int b, int c, int d) { return a + b + c + d; }
static VjValue test_c_identity_vj_value(VjValue value) { return value; }


// ============================================================================
// Type System Tests
// ============================================================================

TEST_CASE("type_primitives") {
    // Test getting primitive types
    const FFIType* t_void = ffi_type_get(FFI_TYPE_VOID);
    CHECK((t_void) != (nullptr));
    CHECK((t_void->kind) == (FFI_TYPE_VOID));
    CHECK((t_void->size) == (0));
    
    const FFIType* t_int = ffi_type_get(FFI_TYPE_INT);
    CHECK((t_int) != (nullptr));
    CHECK((t_int->kind) == (FFI_TYPE_INT));
    CHECK((t_int->size) == (4));
    CHECK((t_int->alignment) == (4));
    
    const FFIType* t_double = ffi_type_get(FFI_TYPE_DOUBLE);
    CHECK((t_double) != (nullptr));
    CHECK((t_double->kind) == (FFI_TYPE_DOUBLE));
    CHECK((t_double->size) == (8));
    
    const FFIType* t_ptr = ffi_type_get(FFI_TYPE_POINTER);
    CHECK((t_ptr) != (nullptr));
    CHECK((t_ptr->kind) == (FFI_TYPE_POINTER));
    CHECK((t_ptr->size) == (sizeof(void*)));
}

TEST_CASE("type_size") {
    CHECK((ffi_type_size(FFI_VOID)) == (0));
    CHECK((ffi_type_size(FFI_BOOL)) == (1));
    CHECK((ffi_type_size(FFI_INT)) == (4));
    CHECK((ffi_type_size(FFI_INT64)) == (8));
    CHECK((ffi_type_size(FFI_FLOAT)) == (4));
    CHECK((ffi_type_size(FFI_DOUBLE)) == (8));
    CHECK((ffi_type_size(FFI_POINTER)) == (sizeof(void*)));
    CHECK((ffi_type_size(FFI_STRING)) == (sizeof(char*)));
}

TEST_CASE("type_alignment") {
    CHECK((ffi_type_alignment(FFI_INT)) == (4));
    CHECK((ffi_type_alignment(FFI_DOUBLE)) == (8));
    CHECK((ffi_type_alignment(FFI_POINTER)) == (sizeof(void*)));
}

TEST_CASE("type_vj_value") {
    const FFIType* type = ffi_type_get(FFI_TYPE_VJ_VALUE);
    CHECK((type) != (nullptr));
    CHECK((type->kind) == (FFI_TYPE_VJ_VALUE));
    CHECK((type->size) == (sizeof(VjValue)));
    CHECK((type->alignment) == (alignof(VjValue)));
    ffi_type_free(const_cast<FFIType*>(type));
}

TEST_CASE("type_pointer") {
    FFIType* ptr_int = ffi_type_pointer(FFI_INT);
    CHECK((ptr_int) != (nullptr));
    CHECK((ptr_int->kind) == (FFI_TYPE_POINTER));
    CHECK((ptr_int->size) == (sizeof(void*)));
    ffi_type_free(ptr_int);
}

TEST_CASE("type_struct") {
    FFIType* fields[] = {
        (FFIType*)FFI_INT,
        (FFIType*)FFI_DOUBLE
    };
    const char* names[] = { "x", "y" };
    
    FFIType* point = ffi_type_struct("Point", fields, names, 2);
    CHECK((point) != (nullptr));
    CHECK((point->kind) == (FFI_TYPE_STRUCT));
    CHECK((point->as.struct_info.field_count) == (2));
    
    // Check offsets (int is at 0, double at 8 due to alignment)
    CHECK((point->as.struct_info.field_offsets[0]) == (0));
    CHECK((point->as.struct_info.field_offsets[1]) == (8));
    
    // Size should be 16 (4 bytes int + 4 padding + 8 bytes double)
    CHECK((point->size) == (16));
    
    ffi_type_free(point);
}

TEST_CASE("type_array") {
    FFIType* arr = ffi_type_array(FFI_INT, 10);
    CHECK((arr) != (nullptr));
    CHECK((arr->kind) == (FFI_TYPE_ARRAY));
    CHECK((arr->size) == (40));  // 10 * 4
    CHECK((arr->as.array_info.element_count) == (10));
    ffi_type_free(arr);
}

TEST_CASE("type_callback") {
    FFIType* params[] = { (FFIType*)FFI_INT, (FFIType*)FFI_INT };
    FFIType* cb = ffi_type_callback(FFI_INT, params, 2, false);
    CHECK((cb) != (nullptr));
    CHECK((cb->kind) == (FFI_TYPE_CALLBACK));
    CHECK((cb->as.callback_info.param_count) == (2));
    CHECK_FALSE(cb->as.callback_info.is_variadic);
    ffi_type_free(cb);
}

// ============================================================================
// Signature Tests
// ============================================================================

TEST_CASE("signature_create") {
    FFIType* params[] = { (FFIType*)FFI_INT, (FFIType*)FFI_DOUBLE };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 2, false, "test_func");
    
    CHECK((sig) != (nullptr));
    CHECK((sig->param_count) == (2));
    CHECK_FALSE(sig->is_variadic);
    CHECK((sig->name) != (nullptr));
    CHECK(strcmp(sig->name, "test_func") == 0);
    
    ffi_signature_free(sig);
}

TEST_CASE("signature_parse") {
    // Simple function
    FFISignature* sig1 = ffi_signature_parse("int(int, int)");
    CHECK((sig1) != (nullptr));
    CHECK((sig1->param_count) == (2));
    CHECK((sig1->return_type->kind) == (FFI_TYPE_INT));
    ffi_signature_free(sig1);
    
    // Void function
    FFISignature* sig2 = ffi_signature_parse("void()");
    CHECK((sig2) != (nullptr));
    CHECK((sig2->param_count) == (0));
    CHECK((sig2->return_type->kind) == (FFI_TYPE_VOID));
    ffi_signature_free(sig2);
    
    // Function with pointer
    FFISignature* sig3 = ffi_signature_parse("int(const char*, int)");
    CHECK((sig3) != (nullptr));
    CHECK((sig3->param_count) == (2));
    ffi_signature_free(sig3);
    
    // Variadic function
    FFISignature* sig4 = ffi_signature_parse("int(const char*, ...)");
    CHECK((sig4) != (nullptr));
    CHECK(sig4->is_variadic);
    ffi_signature_free(sig4);

    FFISignature* sig5 = ffi_signature_parse("vj_value(vj_value)");
    CHECK((sig5) != (nullptr));
    CHECK((sig5->return_type->kind) == (FFI_TYPE_VJ_VALUE));
    CHECK((sig5->param_types[0]->kind) == (FFI_TYPE_VJ_VALUE));
    ffi_signature_free(sig5);
}

// ============================================================================
// Marshalling Tests
// ============================================================================

TEST_CASE("marshal_int") {
    VjValue const vj_val = vj_value_int(42);
    FFIValue ffi_val;
    
    FFIResult res = ffi_marshal_to_c(vj_val, FFI_INT, &ffi_val);
    CHECK((res) == (FFI_OK));
    CHECK((ffi_val.i) == (42));
    
    // Convert back
    VjValue vj_back;
    res = ffi_marshal_to_vj(ffi_val, FFI_INT, &vj_back);
    CHECK((res) == (FFI_OK));
    CHECK(vj_is_int(vj_back));
    CHECK((vj_as_int(vj_back)) == (42));
}

TEST_CASE("marshal_double") {
    VjValue const vj_val = vj_value_double(3.14159);
    FFIValue ffi_val;
    
    FFIResult res = ffi_marshal_to_c(vj_val, FFI_DOUBLE, &ffi_val);
    CHECK((res) == (FFI_OK));
    CHECK(fabs(ffi_val.d - 3.14159) < 0.0001);
    
    // Convert back
    VjValue vj_back;
    res = ffi_marshal_to_vj(ffi_val, FFI_DOUBLE, &vj_back);
    CHECK((res) == (FFI_OK));
    CHECK(vj_is_double(vj_back));
}

TEST_CASE("marshal_bool") {
    VjValue const vj_true = vj_value_bool(true);
    VjValue const vj_false = vj_value_bool(false);
    FFIValue ffi_val;
    
    CHECK(ffi_marshal_to_c(vj_true, FFI_BOOL, &ffi_val) == FFI_OK);
    CHECK(ffi_val.b);
    
    CHECK(ffi_marshal_to_c(vj_false, FFI_BOOL, &ffi_val) == FFI_OK);
    CHECK_FALSE(ffi_val.b);
}

TEST_CASE("marshal_string") {
    VjString* str = vj_string_new("hello", 5);
    VjValue const vj_val = vj_value_string(str);
    FFIValue ffi_val;
    
    FFIResult res = ffi_marshal_to_c(vj_val, FFI_STRING, &ffi_val);
    CHECK((res) == (FFI_OK));
    CHECK((ffi_val.ptr) != (nullptr));
    CHECK(strcmp((const char*)ffi_val.ptr, "hello") == 0);
    
    // Convert back
    VjValue vj_back;
    res = ffi_marshal_to_vj(ffi_val, FFI_STRING, &vj_back);
    CHECK((res) == (FFI_OK));
    CHECK(vj_is_string(vj_back));
}

TEST_CASE("marshal_null") {
    VjValue const vj_null = vj_value_null();
    FFIValue ffi_val;
    
    CHECK(ffi_marshal_to_c(vj_null, FFI_POINTER, &ffi_val) == FFI_OK);
    CHECK((ffi_val.ptr) == (nullptr));
    
    CHECK(ffi_marshal_to_c(vj_null, FFI_STRING, &ffi_val) == FFI_OK);
    CHECK((ffi_val.ptr) == (nullptr));
}

TEST_CASE("marshal_vj_value") {
    VjString* payload = vj_string_new("option-payload", 14);
    VjValue const input = vj_value_string(payload);
    FFIValue ffi_value;

    CHECK(ffi_marshal_to_c(input, FFI_VJ_VALUE, &ffi_value) == FFI_OK);
    CHECK((ffi_value.vj_value.bits) == (input.bits));

    VjValue output;
    CHECK(ffi_marshal_to_vj(ffi_value, FFI_VJ_VALUE, &output) == FFI_OK);
    CHECK((output.bits) == (input.bits));
    CHECK(vj_is_string(output));
    CHECK((vj_as_string(output)) == (payload));
}

TEST_CASE("reject_raw_struct_option_abi") {
    FFIType* fields[] = { (FFIType*)FFI_INT };
    FFIType* raw_option = ffi_type_struct("RawOption", fields, nullptr, 1);
    CHECK((raw_option) != (nullptr));

    FFIValue ffi_value;
    CHECK((ffi_marshal_to_c(vj_value_int(7), raw_option, &ffi_value)) == (FFI_ERROR_NOT_SUPPORTED));
    ffi_type_free(raw_option);
}

TEST_CASE("marshal_int_to_double") {
    VjValue const vj_val = vj_value_int(42);
    FFIValue ffi_val;

    FFIResult const res = ffi_marshal_to_c(vj_val, FFI_DOUBLE, &ffi_val);
    CHECK((res) == (FFI_OK));
    CHECK(fabs(ffi_val.d - 42.0) < 0.0001);
}

// ============================================================================
// Struct Operations Tests
// ============================================================================

TEST_CASE("struct_alloc_free") {
    FFIType* fields[] = {
        (FFIType*)FFI_INT,
        (FFIType*)FFI_DOUBLE
    };
    FFIType* point = ffi_type_struct("Point", fields, nullptr, 2);
    
    void* ptr = ffi_struct_alloc(point);
    CHECK((ptr) != (nullptr));
    
    ffi_struct_free(point, ptr);
    ffi_type_free(point);
}

TEST_CASE("struct_get_set") {
    FFIType* fields[] = {
        (FFIType*)FFI_INT,
        (FFIType*)FFI_DOUBLE
    };
    FFIType* point = ffi_type_struct("Point", fields, nullptr, 2);
    void* ptr = ffi_struct_alloc(point);
    
    // Set fields
    FFIValue const val_x = {.i = 10};
    FFIValue const val_y = {.d = 20.5};
    CHECK(ffi_struct_set(point, ptr, 0, val_x) == FFI_OK);
    CHECK(ffi_struct_set(point, ptr, 1, val_y) == FFI_OK);
    
    // Get fields
    FFIValue out_x;
    FFIValue out_y;
    CHECK(ffi_struct_get(point, ptr, 0, &out_x) == FFI_OK);
    CHECK(ffi_struct_get(point, ptr, 1, &out_y) == FFI_OK);
    
    CHECK((out_x.i) == (10));
    CHECK(fabs(out_y.d - 20.5) < 0.0001);
    
    ffi_struct_free(point, ptr);
    ffi_type_free(point);
}

// ============================================================================
// Context Tests
// ============================================================================

TEST_CASE("context_create_destroy") {
    VjVM* vm = vj_vm_create();
    CHECK((vm) != (nullptr));
    
    FFIContext* ctx = ffi_context_create(vm);
    CHECK((ctx) != (nullptr));
    CHECK((ctx->vm) == (vm));
    CHECK((ctx->library_count) == (0));
    CHECK((ctx->function_count) == (0));
    
    ffi_context_destroy(ctx);
    vj_vm_destroy(vm);
}

TEST_CASE("context_register_type") {
    VjVM* vm = vj_vm_create();
    FFIContext* ctx = ffi_context_create(vm);
    
    FFIType* fields[] = { (FFIType*)FFI_INT, (FFIType*)FFI_INT };
    FFIType* point = ffi_type_struct("Point", fields, nullptr, 2);
    
    CHECK(ffi_context_register_type(ctx, "Point", point) == FFI_OK);
    
    const FFIType* found = ffi_context_get_type(ctx, "Point");
    CHECK((found) == (point));
    
    const FFIType* not_found = ffi_context_get_type(ctx, "NotExists");
    CHECK((not_found) == (nullptr));
    
    ffi_context_destroy(ctx);
    vj_vm_destroy(vm);
}

// ============================================================================
// Error Message Tests
// ============================================================================

TEST_CASE("error_messages") {
    CHECK(strcmp(ffi_result_message(FFI_OK), "Success") == 0);
    CHECK(strcmp(ffi_result_message(FFI_ERROR_LIBRARY_NOT_FOUND), "Library not found") == 0);
    CHECK(strcmp(ffi_result_message(FFI_ERROR_TYPE_MISMATCH), "Type mismatch") == 0);
    CHECK(strcmp(ffi_result_message(FFI_ERROR_NOT_SUPPORTED), "Not supported") == 0);

    const vj::FfiResultView ok(FFI_OK);
    CHECK(ok.success());
    CHECK((ok.code()) == (vj::FfiResultCode::Ok));
    CHECK((ok.message()) == ("Success"));

    const vj::FfiResultView mismatch(FFI_ERROR_TYPE_MISMATCH);
    CHECK(!mismatch.success());
    CHECK((mismatch.code()) == (vj::FfiResultCode::TypeMismatch));
}

// ============================================================================
// Function Call Tests (with C standard library)
// ============================================================================

// Test calling abs()
TEST_CASE("call_abs") {
    // Create signature for abs(int) -> int
    FFIType* params[] = { (FFIType*)FFI_INT };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 1, false, "test_c_abs");
    
    // Bind to C abs function
    FFIFunction* func = ffi_function_bind((void*)test_c_abs, sig, "test_c_abs");
    CHECK((func) != (nullptr));
    
    // Call with positive
    FFIValue args1[] = { { .i = 42 } };
    FFIValue result1;
    CHECK(ffi_call(func, args1, 1, &result1) == FFI_OK);
    CHECK((result1.i) == (42));
    
    // Call with negative
    FFIValue args2[] = { { .i = -42 } };
    FFIValue result2;
    CHECK(ffi_call(func, args2, 1, &result2) == FFI_OK);
    CHECK((result2.i) == (42));
    
    ffi_function_free(func);
    ffi_signature_free(sig);
}

// Test calling strlen()
TEST_CASE("call_strlen") {
    // Create signature for strlen(const char*) -> int (simplified)
    FFIType* params[] = { (FFIType*)FFI_STRING };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 1, false, "strlen");
    
    FFIFunction* func = ffi_function_bind((void*)strlen, sig, "strlen");
    CHECK((func) != (nullptr));
    
    FFIValue args[] = { { .ptr = (void*)"hello world" } };
    FFIValue result;
    CHECK(ffi_call(func, args, 1, &result) == FFI_OK);
    CHECK((result.i) == (11));
    
    ffi_function_free(func);
    ffi_signature_free(sig);
}

// Test calling with VJ values
TEST_CASE("call_vj_abs") {
    FFIType* params[] = { (FFIType*)FFI_INT };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 1, false, "test_c_abs");
    
    FFIFunction* func = ffi_function_bind((void*)test_c_abs, sig, "test_c_abs");
    
    VjValue vj_args[] = { vj_value_int(-100) };
    VjValue vj_result;
    CHECK(ffi_call_vj(func, vj_args, 1, &vj_result) == FFI_OK);
    CHECK(vj_is_int(vj_result));
    CHECK((vj_as_int(vj_result)) == (100));
    
    ffi_function_free(func);
    ffi_signature_free(sig);
}

TEST_CASE("call_vj_value_identity") {
    FFIType* params[] = { (FFIType*)FFI_VJ_VALUE };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_VJ_VALUE, params, 1, false, "test_c_identity_vj_value");
    FFIFunction* func = ffi_function_bind(
        (void*)test_c_identity_vj_value, sig, "test_c_identity_vj_value");
    CHECK((func) != (nullptr));

    VjString* payload = vj_string_new("result-payload", 14);
    VjValue vj_args[] = { vj_value_string(payload) };
    VjValue vj_result;
    // FFI_TYPE_VJ_VALUE copies one borrowed NaN-boxed word for the call; it
    // never transfers ownership of the VJ string to the foreign function.
    CHECK(ffi_call_vj(func, vj_args, 1, &vj_result) == FFI_OK);
    CHECK((vj_result.bits) == (vj_args[0].bits));
    CHECK((vj_as_string(vj_result)) == (payload));

    ffi_function_free(func);
    ffi_signature_free(sig);
}

TEST_CASE("call_dynamic_library") {
    FFILibrary* lib = ffi_library_open_system("m");
    CHECK((lib) != (nullptr));
    CHECK(lib->is_loaded);

    FFIType* params[] = { (FFIType*)FFI_DOUBLE };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_DOUBLE, params, 1, false, "cos");
    FFIFunction* func = ffi_function_bind_lib(lib, "cos", sig);
    CHECK((func) != (nullptr));

    FFIValue args[] = { { .d = 0.0 } };
    FFIValue result;
    CHECK(ffi_call(func, args, 1, &result) == FFI_OK);
    CHECK(fabs(result.d - 1.0) < 0.0001);

    ffi_function_free(func);
    ffi_signature_free(sig);
    ffi_library_close(lib);
}

TEST_CASE("reject_unsupported_signature") {
    FFIType* params[] = {
        (FFIType*)FFI_INT, (FFIType*)FFI_INT, (FFIType*)FFI_INT, (FFIType*)FFI_INT
    };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 4, false, "test_c_add_four");
    FFIFunction* func = ffi_function_bind((void*)test_c_add_four, sig, "test_c_add_four");
    CHECK((func) != (nullptr));

    FFIValue args[] = { { .i = 1 }, { .i = 2 }, { .i = 3 }, { .i = 4 } };
    FFIValue result;
    CHECK(ffi_call(func, args, 4, &result) == FFI_ERROR_NOT_SUPPORTED);

    ffi_function_free(func);
    ffi_signature_free(sig);
}

TEST_CASE("reject_variadic_signature") {
    FFIType* params[] = { (FFIType*)FFI_INT };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 1, true, "test_c_abs");
    FFIFunction* func = ffi_function_bind((void*)test_c_abs, sig, "test_c_abs");
    CHECK((func) != (nullptr));

    FFIValue args[] = { { .i = -8 } };
    FFIValue result;
    CHECK(ffi_call(func, args, 1, &result) == FFI_ERROR_NOT_SUPPORTED);

    ffi_function_free(func);
    ffi_signature_free(sig);
}

// ============================================================================
// VM Integration Tests
// ============================================================================

TEST_CASE("vm_get_ffi") {
    VjVM* vm = vj_vm_create();
    CHECK((vm) != (nullptr));

    FFIContext const* ctx1 = vj_vm_get_ffi(vm);
    CHECK((ctx1) != (nullptr));
    
    // Getting again should return same context
    FFIContext const* ctx2 = vj_vm_get_ffi(vm);
    CHECK((ctx1) == (ctx2));
    
    vj_vm_destroy(vm);
}

