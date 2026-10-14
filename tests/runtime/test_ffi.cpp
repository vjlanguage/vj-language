/**
 * @file test_ffi.cpp
 * @brief Tests for Foreign Function Interface
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <cmath>

#include "vj/ffi.hpp"
#include "vj/ffi_view.hpp"
#include "vj/value.hpp"
#include "vj/vm.hpp"



// ============================================================================
static int test_c_abs(int n) { return n < 0 ? -n : n; }
static int test_c_add_four(int a, int b, int c, int d) { return a + b + c + d; }
static VjValue test_c_identity_vj_value(VjValue value) { return value; }

// Test Macros
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Running %s...", #name); \
    fflush(stdout); \
    test_##name(); \
    printf(" PASSED\n"); \
    tests_run++; \
    tests_passed++; \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("\n    ASSERTION FAILED: %s\n    at %s:%d\n", #cond, __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_TRUE(a) ASSERT((a))
#define ASSERT_FALSE(a) ASSERT(!(a))

// ============================================================================
// Type System Tests
// ============================================================================

TEST(type_primitives) {
    // Test getting primitive types
    const FFIType* t_void = ffi_type_get(FFI_TYPE_VOID);
    ASSERT_NE(t_void, nullptr);
    ASSERT_EQ(t_void->kind, FFI_TYPE_VOID);
    ASSERT_EQ(t_void->size, 0);
    
    const FFIType* t_int = ffi_type_get(FFI_TYPE_INT);
    ASSERT_NE(t_int, nullptr);
    ASSERT_EQ(t_int->kind, FFI_TYPE_INT);
    ASSERT_EQ(t_int->size, 4);
    ASSERT_EQ(t_int->alignment, 4);
    
    const FFIType* t_double = ffi_type_get(FFI_TYPE_DOUBLE);
    ASSERT_NE(t_double, nullptr);
    ASSERT_EQ(t_double->kind, FFI_TYPE_DOUBLE);
    ASSERT_EQ(t_double->size, 8);
    
    const FFIType* t_ptr = ffi_type_get(FFI_TYPE_POINTER);
    ASSERT_NE(t_ptr, nullptr);
    ASSERT_EQ(t_ptr->kind, FFI_TYPE_POINTER);
    ASSERT_EQ(t_ptr->size, sizeof(void*));
}

TEST(type_size) {
    ASSERT_EQ(ffi_type_size(FFI_VOID), 0);
    ASSERT_EQ(ffi_type_size(FFI_BOOL), 1);
    ASSERT_EQ(ffi_type_size(FFI_INT), 4);
    ASSERT_EQ(ffi_type_size(FFI_INT64), 8);
    ASSERT_EQ(ffi_type_size(FFI_FLOAT), 4);
    ASSERT_EQ(ffi_type_size(FFI_DOUBLE), 8);
    ASSERT_EQ(ffi_type_size(FFI_POINTER), sizeof(void*));
    ASSERT_EQ(ffi_type_size(FFI_STRING), sizeof(char*));
}

TEST(type_alignment) {
    ASSERT_EQ(ffi_type_alignment(FFI_INT), 4);
    ASSERT_EQ(ffi_type_alignment(FFI_DOUBLE), 8);
    ASSERT_EQ(ffi_type_alignment(FFI_POINTER), sizeof(void*));
}

TEST(type_vj_value) {
    const FFIType* type = ffi_type_get(FFI_TYPE_VJ_VALUE);
    ASSERT_NE(type, nullptr);
    ASSERT_EQ(type->kind, FFI_TYPE_VJ_VALUE);
    ASSERT_EQ(type->size, sizeof(VjValue));
    ASSERT_EQ(type->alignment, alignof(VjValue));
    ffi_type_free(const_cast<FFIType*>(type));
}

TEST(type_pointer) {
    FFIType* ptr_int = ffi_type_pointer(FFI_INT);
    ASSERT_NE(ptr_int, nullptr);
    ASSERT_EQ(ptr_int->kind, FFI_TYPE_POINTER);
    ASSERT_EQ(ptr_int->size, sizeof(void*));
    ffi_type_free(ptr_int);
}

TEST(type_struct) {
    FFIType* fields[] = {
        (FFIType*)FFI_INT,
        (FFIType*)FFI_DOUBLE
    };
    const char* names[] = { "x", "y" };
    
    FFIType* point = ffi_type_struct("Point", fields, names, 2);
    ASSERT_NE(point, nullptr);
    ASSERT_EQ(point->kind, FFI_TYPE_STRUCT);
    ASSERT_EQ(point->as.struct_info.field_count, 2);
    
    // Check offsets (int is at 0, double at 8 due to alignment)
    ASSERT_EQ(point->as.struct_info.field_offsets[0], 0);
    ASSERT_EQ(point->as.struct_info.field_offsets[1], 8);
    
    // Size should be 16 (4 bytes int + 4 padding + 8 bytes double)
    ASSERT_EQ(point->size, 16);
    
    ffi_type_free(point);
}

TEST(type_array) {
    FFIType* arr = ffi_type_array(FFI_INT, 10);
    ASSERT_NE(arr, nullptr);
    ASSERT_EQ(arr->kind, FFI_TYPE_ARRAY);
    ASSERT_EQ(arr->size, 40);  // 10 * 4
    ASSERT_EQ(arr->as.array_info.element_count, 10);
    ffi_type_free(arr);
}

TEST(type_callback) {
    FFIType* params[] = { (FFIType*)FFI_INT, (FFIType*)FFI_INT };
    FFIType* cb = ffi_type_callback(FFI_INT, params, 2, false);
    ASSERT_NE(cb, nullptr);
    ASSERT_EQ(cb->kind, FFI_TYPE_CALLBACK);
    ASSERT_EQ(cb->as.callback_info.param_count, 2);
    ASSERT_FALSE(cb->as.callback_info.is_variadic);
    ffi_type_free(cb);
}

// ============================================================================
// Signature Tests
// ============================================================================

TEST(signature_create) {
    FFIType* params[] = { (FFIType*)FFI_INT, (FFIType*)FFI_DOUBLE };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 2, false, "test_func");
    
    ASSERT_NE(sig, nullptr);
    ASSERT_EQ(sig->param_count, 2);
    ASSERT_FALSE(sig->is_variadic);
    ASSERT_NE(sig->name, nullptr);
    ASSERT_EQ(strcmp(sig->name, "test_func"), 0);
    
    ffi_signature_free(sig);
}

TEST(signature_parse) {
    // Simple function
    FFISignature* sig1 = ffi_signature_parse("int(int, int)");
    ASSERT_NE(sig1, nullptr);
    ASSERT_EQ(sig1->param_count, 2);
    ASSERT_EQ(sig1->return_type->kind, FFI_TYPE_INT);
    ffi_signature_free(sig1);
    
    // Void function
    FFISignature* sig2 = ffi_signature_parse("void()");
    ASSERT_NE(sig2, nullptr);
    ASSERT_EQ(sig2->param_count, 0);
    ASSERT_EQ(sig2->return_type->kind, FFI_TYPE_VOID);
    ffi_signature_free(sig2);
    
    // Function with pointer
    FFISignature* sig3 = ffi_signature_parse("int(const char*, int)");
    ASSERT_NE(sig3, nullptr);
    ASSERT_EQ(sig3->param_count, 2);
    ffi_signature_free(sig3);
    
    // Variadic function
    FFISignature* sig4 = ffi_signature_parse("int(const char*, ...)");
    ASSERT_NE(sig4, nullptr);
    ASSERT_TRUE(sig4->is_variadic);
    ffi_signature_free(sig4);

    FFISignature* sig5 = ffi_signature_parse("vj_value(vj_value)");
    ASSERT_NE(sig5, nullptr);
    ASSERT_EQ(sig5->return_type->kind, FFI_TYPE_VJ_VALUE);
    ASSERT_EQ(sig5->param_types[0]->kind, FFI_TYPE_VJ_VALUE);
    ffi_signature_free(sig5);
}

// ============================================================================
// Marshalling Tests
// ============================================================================

TEST(marshal_int) {
    VjValue const vj_val = vj_value_int(42);
    FFIValue ffi_val;
    
    FFIResult res = ffi_marshal_to_c(vj_val, FFI_INT, &ffi_val);
    ASSERT_EQ(res, FFI_OK);
    ASSERT_EQ(ffi_val.i, 42);
    
    // Convert back
    VjValue vj_back;
    res = ffi_marshal_to_vj(ffi_val, FFI_INT, &vj_back);
    ASSERT_EQ(res, FFI_OK);
    ASSERT_TRUE(vj_is_int(vj_back));
    ASSERT_EQ(vj_as_int(vj_back), 42);
}

TEST(marshal_double) {
    VjValue const vj_val = vj_value_double(3.14159);
    FFIValue ffi_val;
    
    FFIResult res = ffi_marshal_to_c(vj_val, FFI_DOUBLE, &ffi_val);
    ASSERT_EQ(res, FFI_OK);
    ASSERT_TRUE(fabs(ffi_val.d - 3.14159) < 0.0001);
    
    // Convert back
    VjValue vj_back;
    res = ffi_marshal_to_vj(ffi_val, FFI_DOUBLE, &vj_back);
    ASSERT_EQ(res, FFI_OK);
    ASSERT_TRUE(vj_is_double(vj_back));
}

TEST(marshal_bool) {
    VjValue const vj_true = vj_value_bool(true);
    VjValue const vj_false = vj_value_bool(false);
    FFIValue ffi_val;
    
    ASSERT_EQ(ffi_marshal_to_c(vj_true, FFI_BOOL, &ffi_val), FFI_OK);
    ASSERT_TRUE(ffi_val.b);
    
    ASSERT_EQ(ffi_marshal_to_c(vj_false, FFI_BOOL, &ffi_val), FFI_OK);
    ASSERT_FALSE(ffi_val.b);
}

TEST(marshal_string) {
    VjString* str = vj_string_new("hello", 5);
    VjValue const vj_val = vj_value_string(str);
    FFIValue ffi_val;
    
    FFIResult res = ffi_marshal_to_c(vj_val, FFI_STRING, &ffi_val);
    ASSERT_EQ(res, FFI_OK);
    ASSERT_NE(ffi_val.ptr, nullptr);
    ASSERT_EQ(strcmp((const char*)ffi_val.ptr, "hello"), 0);
    
    // Convert back
    VjValue vj_back;
    res = ffi_marshal_to_vj(ffi_val, FFI_STRING, &vj_back);
    ASSERT_EQ(res, FFI_OK);
    ASSERT_TRUE(vj_is_string(vj_back));
}

TEST(marshal_null) {
    VjValue const vj_null = vj_value_null();
    FFIValue ffi_val;
    
    ASSERT_EQ(ffi_marshal_to_c(vj_null, FFI_POINTER, &ffi_val), FFI_OK);
    ASSERT_EQ(ffi_val.ptr, nullptr);
    
    ASSERT_EQ(ffi_marshal_to_c(vj_null, FFI_STRING, &ffi_val), FFI_OK);
    ASSERT_EQ(ffi_val.ptr, nullptr);
}

TEST(marshal_vj_value) {
    VjString* payload = vj_string_new("option-payload", 14);
    VjValue const input = vj_value_string(payload);
    FFIValue ffi_value;

    ASSERT_EQ(ffi_marshal_to_c(input, FFI_VJ_VALUE, &ffi_value), FFI_OK);
    ASSERT_EQ(ffi_value.vj_value.bits, input.bits);

    VjValue output;
    ASSERT_EQ(ffi_marshal_to_vj(ffi_value, FFI_VJ_VALUE, &output), FFI_OK);
    ASSERT_EQ(output.bits, input.bits);
    ASSERT_TRUE(vj_is_string(output));
    ASSERT_EQ(vj_as_string(output), payload);
}

TEST(reject_raw_struct_option_abi) {
    FFIType* fields[] = { (FFIType*)FFI_INT };
    FFIType* raw_option = ffi_type_struct("RawOption", fields, nullptr, 1);
    ASSERT_NE(raw_option, nullptr);

    FFIValue ffi_value;
    ASSERT_EQ(ffi_marshal_to_c(vj_value_int(7), raw_option, &ffi_value),
              FFI_ERROR_NOT_SUPPORTED);
    ffi_type_free(raw_option);
}

TEST(marshal_int_to_double) {
    VjValue const vj_val = vj_value_int(42);
    FFIValue ffi_val;

    FFIResult const res = ffi_marshal_to_c(vj_val, FFI_DOUBLE, &ffi_val);
    ASSERT_EQ(res, FFI_OK);
    ASSERT_TRUE(fabs(ffi_val.d - 42.0) < 0.0001);
}

// ============================================================================
// Struct Operations Tests
// ============================================================================

TEST(struct_alloc_free) {
    FFIType* fields[] = {
        (FFIType*)FFI_INT,
        (FFIType*)FFI_DOUBLE
    };
    FFIType* point = ffi_type_struct("Point", fields, nullptr, 2);
    
    void* ptr = ffi_struct_alloc(point);
    ASSERT_NE(ptr, nullptr);
    
    ffi_struct_free(point, ptr);
    ffi_type_free(point);
}

TEST(struct_get_set) {
    FFIType* fields[] = {
        (FFIType*)FFI_INT,
        (FFIType*)FFI_DOUBLE
    };
    FFIType* point = ffi_type_struct("Point", fields, nullptr, 2);
    void* ptr = ffi_struct_alloc(point);
    
    // Set fields
    FFIValue const val_x = {.i = 10};
    FFIValue const val_y = {.d = 20.5};
    ASSERT_EQ(ffi_struct_set(point, ptr, 0, val_x), FFI_OK);
    ASSERT_EQ(ffi_struct_set(point, ptr, 1, val_y), FFI_OK);
    
    // Get fields
    FFIValue out_x;
    FFIValue out_y;
    ASSERT_EQ(ffi_struct_get(point, ptr, 0, &out_x), FFI_OK);
    ASSERT_EQ(ffi_struct_get(point, ptr, 1, &out_y), FFI_OK);
    
    ASSERT_EQ(out_x.i, 10);
    ASSERT_TRUE(fabs(out_y.d - 20.5) < 0.0001);
    
    ffi_struct_free(point, ptr);
    ffi_type_free(point);
}

// ============================================================================
// Context Tests
// ============================================================================

TEST(context_create_destroy) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);
    
    FFIContext* ctx = ffi_context_create(vm);
    ASSERT_NE(ctx, nullptr);
    ASSERT_EQ(ctx->vm, vm);
    ASSERT_EQ(ctx->library_count, 0);
    ASSERT_EQ(ctx->function_count, 0);
    
    ffi_context_destroy(ctx);
    vj_vm_destroy(vm);
}

TEST(context_register_type) {
    VjVM* vm = vj_vm_create();
    FFIContext* ctx = ffi_context_create(vm);
    
    FFIType* fields[] = { (FFIType*)FFI_INT, (FFIType*)FFI_INT };
    FFIType* point = ffi_type_struct("Point", fields, nullptr, 2);
    
    ASSERT_EQ(ffi_context_register_type(ctx, "Point", point), FFI_OK);
    
    const FFIType* found = ffi_context_get_type(ctx, "Point");
    ASSERT_EQ(found, point);
    
    const FFIType* not_found = ffi_context_get_type(ctx, "NotExists");
    ASSERT_EQ(not_found, nullptr);
    
    ffi_context_destroy(ctx);
    vj_vm_destroy(vm);
}

// ============================================================================
// Error Message Tests
// ============================================================================

TEST(error_messages) {
    ASSERT_EQ(strcmp(ffi_result_message(FFI_OK), "Success"), 0);
    ASSERT_EQ(strcmp(ffi_result_message(FFI_ERROR_LIBRARY_NOT_FOUND), 
                     "Library not found"), 0);
    ASSERT_EQ(strcmp(ffi_result_message(FFI_ERROR_TYPE_MISMATCH), 
                     "Type mismatch"), 0);
    ASSERT_EQ(strcmp(ffi_result_message(FFI_ERROR_NOT_SUPPORTED), 
                     "Not supported"), 0);

    const vj::FfiResultView ok(FFI_OK);
    ASSERT(ok.success());
    ASSERT_EQ(ok.code(), vj::FfiResultCode::Ok);
    ASSERT_EQ(ok.message(), "Success");

    const vj::FfiResultView mismatch(FFI_ERROR_TYPE_MISMATCH);
    ASSERT(!mismatch.success());
    ASSERT_EQ(mismatch.code(), vj::FfiResultCode::TypeMismatch);
}

// ============================================================================
// Function Call Tests (with C standard library)
// ============================================================================

// Test calling abs()
TEST(call_abs) {
    // Create signature for abs(int) -> int
    FFIType* params[] = { (FFIType*)FFI_INT };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 1, false, "test_c_abs");
    
    // Bind to C abs function
    FFIFunction* func = ffi_function_bind((void*)test_c_abs, sig, "test_c_abs");
    ASSERT_NE(func, nullptr);
    
    // Call with positive
    FFIValue args1[] = { { .i = 42 } };
    FFIValue result1;
    ASSERT_EQ(ffi_call(func, args1, 1, &result1), FFI_OK);
    ASSERT_EQ(result1.i, 42);
    
    // Call with negative
    FFIValue args2[] = { { .i = -42 } };
    FFIValue result2;
    ASSERT_EQ(ffi_call(func, args2, 1, &result2), FFI_OK);
    ASSERT_EQ(result2.i, 42);
    
    ffi_function_free(func);
    ffi_signature_free(sig);
}

// Test calling strlen()
TEST(call_strlen) {
    // Create signature for strlen(const char*) -> int (simplified)
    FFIType* params[] = { (FFIType*)FFI_STRING };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 1, false, "strlen");
    
    FFIFunction* func = ffi_function_bind((void*)strlen, sig, "strlen");
    ASSERT_NE(func, nullptr);
    
    FFIValue args[] = { { .ptr = (void*)"hello world" } };
    FFIValue result;
    ASSERT_EQ(ffi_call(func, args, 1, &result), FFI_OK);
    ASSERT_EQ(result.i, 11);
    
    ffi_function_free(func);
    ffi_signature_free(sig);
}

// Test calling with VJ values
TEST(call_vj_abs) {
    FFIType* params[] = { (FFIType*)FFI_INT };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 1, false, "test_c_abs");
    
    FFIFunction* func = ffi_function_bind((void*)test_c_abs, sig, "test_c_abs");
    
    VjValue vj_args[] = { vj_value_int(-100) };
    VjValue vj_result;
    ASSERT_EQ(ffi_call_vj(func, vj_args, 1, &vj_result), FFI_OK);
    ASSERT_TRUE(vj_is_int(vj_result));
    ASSERT_EQ(vj_as_int(vj_result), 100);
    
    ffi_function_free(func);
    ffi_signature_free(sig);
}

TEST(call_vj_value_identity) {
    FFIType* params[] = { (FFIType*)FFI_VJ_VALUE };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_VJ_VALUE, params, 1, false, "test_c_identity_vj_value");
    FFIFunction* func = ffi_function_bind(
        (void*)test_c_identity_vj_value, sig, "test_c_identity_vj_value");
    ASSERT_NE(func, nullptr);

    VjString* payload = vj_string_new("result-payload", 14);
    VjValue vj_args[] = { vj_value_string(payload) };
    VjValue vj_result;
    // FFI_TYPE_VJ_VALUE copies one borrowed NaN-boxed word for the call; it
    // never transfers ownership of the VJ string to the foreign function.
    ASSERT_EQ(ffi_call_vj(func, vj_args, 1, &vj_result), FFI_OK);
    ASSERT_EQ(vj_result.bits, vj_args[0].bits);
    ASSERT_EQ(vj_as_string(vj_result), payload);

    ffi_function_free(func);
    ffi_signature_free(sig);
}

TEST(call_dynamic_library) {
    FFILibrary* lib = ffi_library_open_system("m");
    ASSERT_NE(lib, nullptr);
    ASSERT_TRUE(lib->is_loaded);

    FFIType* params[] = { (FFIType*)FFI_DOUBLE };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_DOUBLE, params, 1, false, "cos");
    FFIFunction* func = ffi_function_bind_lib(lib, "cos", sig);
    ASSERT_NE(func, nullptr);

    FFIValue args[] = { { .d = 0.0 } };
    FFIValue result;
    ASSERT_EQ(ffi_call(func, args, 1, &result), FFI_OK);
    ASSERT_TRUE(fabs(result.d - 1.0) < 0.0001);

    ffi_function_free(func);
    ffi_signature_free(sig);
    ffi_library_close(lib);
}

TEST(reject_unsupported_signature) {
    FFIType* params[] = {
        (FFIType*)FFI_INT, (FFIType*)FFI_INT, (FFIType*)FFI_INT, (FFIType*)FFI_INT
    };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 4, false, "test_c_add_four");
    FFIFunction* func = ffi_function_bind((void*)test_c_add_four, sig, "test_c_add_four");
    ASSERT_NE(func, nullptr);

    FFIValue args[] = { { .i = 1 }, { .i = 2 }, { .i = 3 }, { .i = 4 } };
    FFIValue result;
    ASSERT_EQ(ffi_call(func, args, 4, &result), FFI_ERROR_NOT_SUPPORTED);

    ffi_function_free(func);
    ffi_signature_free(sig);
}

TEST(reject_variadic_signature) {
    FFIType* params[] = { (FFIType*)FFI_INT };
    FFISignature* sig = ffi_signature_create(
        (FFIType*)FFI_INT, params, 1, true, "test_c_abs");
    FFIFunction* func = ffi_function_bind((void*)test_c_abs, sig, "test_c_abs");
    ASSERT_NE(func, nullptr);

    FFIValue args[] = { { .i = -8 } };
    FFIValue result;
    ASSERT_EQ(ffi_call(func, args, 1, &result), FFI_ERROR_NOT_SUPPORTED);

    ffi_function_free(func);
    ffi_signature_free(sig);
}

// ============================================================================
// VM Integration Tests
// ============================================================================

TEST(vm_get_ffi) {
    VjVM* vm = vj_vm_create();
    ASSERT_NE(vm, nullptr);

    FFIContext const* ctx1 = vj_vm_get_ffi(vm);
    ASSERT_NE(ctx1, nullptr);
    
    // Getting again should return same context
    FFIContext const* ctx2 = vj_vm_get_ffi(vm);
    ASSERT_EQ(ctx1, ctx2);
    
    vj_vm_destroy(vm);
}

// ============================================================================
// Main
// ============================================================================

static void run_ffi_type_signature_tests(void) {
    printf("Type system tests:\n");
    RUN_TEST(type_primitives);
    RUN_TEST(type_size);
    RUN_TEST(type_alignment);
    RUN_TEST(type_vj_value);
    RUN_TEST(type_pointer);
    RUN_TEST(type_struct);
    RUN_TEST(type_array);
    RUN_TEST(type_callback);
    
    printf("\nSignature tests:\n");
    RUN_TEST(signature_create);
    RUN_TEST(signature_parse);
}

static void run_ffi_marshalling_tests(void) {
    printf("\nMarshalling tests:\n");
    RUN_TEST(marshal_int);
    RUN_TEST(marshal_double);
    RUN_TEST(marshal_bool);
    RUN_TEST(marshal_string);
    RUN_TEST(marshal_null);
    RUN_TEST(marshal_vj_value);
    RUN_TEST(reject_raw_struct_option_abi);
    RUN_TEST(marshal_int_to_double);
}

static void run_ffi_context_tests(void) {
    printf("\nStruct tests:\n");
    RUN_TEST(struct_alloc_free);
    RUN_TEST(struct_get_set);
    
    printf("\nContext tests:\n");
    RUN_TEST(context_create_destroy);
    RUN_TEST(context_register_type);
    
    printf("\nError message tests:\n");
    RUN_TEST(error_messages);
}

static void run_ffi_call_tests(void) {
    printf("\nFunction call tests:\n");
    RUN_TEST(call_abs);
    RUN_TEST(call_strlen);
    RUN_TEST(call_vj_abs);
    RUN_TEST(call_vj_value_identity);
    RUN_TEST(call_dynamic_library);
    RUN_TEST(reject_unsupported_signature);
    RUN_TEST(reject_variadic_signature);
}

int main(void) {
    printf("=== FFI Tests ===\n\n");
    run_ffi_type_signature_tests();
    run_ffi_marshalling_tests();
    run_ffi_context_tests();
    run_ffi_call_tests();
    printf("\nVM integration tests:\n");
    RUN_TEST(vm_get_ffi);
    
    printf("\n=================================\n");
    printf("Tests passed: %d/%d\n", tests_passed, tests_run);
    
    return tests_passed == tests_run ? 0 : 1;
}
