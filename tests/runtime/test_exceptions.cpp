/**
 * @file testExceptions.cpp
 * @brief Tests for exception handling system
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include "vj/exceptions.hpp"

#include "vj/value.hpp"
#include "vj/vm.hpp"



// ============================================================================
// Test Counters
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) \
    static void test_##name(void); \
    static void run_##name(void) { \
        tests_run++; \
        printf("  Running %s... ", #name); \
        test_##name(); \
        tests_passed++; \
        printf("PASSED\n"); \
    } \
    static void test_##name(void)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n    Assertion failed: %s\n", #cond); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("FAILED\n    Expected %d, got %d\n", (int)(b), (int)(a)); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_STR(a, b) do { \
    if (strcmp((a), (b)) != 0) { \
        printf("FAILED\n    Expected '%s', got '%s'\n", (b), (a)); \
        std::abort(); \
    } \
} while(0)

// ============================================================================
// Exception Lifecycle Tests
// ============================================================================

TEST(exception_create) {
    VjException* ex = vj_exception_create(VJ_EXCEPTION_ERROR, "Test error");
    ASSERT(ex != nullptr);
    ASSERT_EQ(ex->type, VJ_EXCEPTION_ERROR);
    ASSERT_STR(ex->message, "Test error");
    ASSERT(ex->cause == nullptr);
    ASSERT_EQ(ex->frame_count, 0);
    vj_exception_free(ex);
}

TEST(exception_create_null_message) {
    VjException* ex = vj_exception_create(VJ_EXCEPTION_TYPE_ERROR, nullptr);
    ASSERT(ex != nullptr);
    ASSERT_EQ(ex->type, VJ_EXCEPTION_TYPE_ERROR);
    ASSERT(ex->message == nullptr);
    vj_exception_free(ex);
}

TEST(exception_createf) {
    VjException* ex = vj_exception_createf(VJ_EXCEPTION_VALUE_ERROR, 
                                           "Value %d is invalid", 42);
    ASSERT(ex != nullptr);
    ASSERT_EQ(ex->type, VJ_EXCEPTION_VALUE_ERROR);
    ASSERT_STR(ex->message, "Value 42 is invalid");
    vj_exception_free(ex);
}

TEST(exception_free_null) {
    // Should not crash
    vj_exception_free(nullptr);
}

// ============================================================================
// Exception Type Name Tests
// ============================================================================

TEST(exception_type_names) {
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_NONE), "None");
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_ERROR), "Error");
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_TYPE_ERROR), "TypeError");
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_VALUE_ERROR), "ValueError");
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_INDEX_ERROR), "IndexError");
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_KEY_ERROR), "KeyError");
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_NAME_ERROR), "NameError");
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_RUNTIME_ERROR), "RuntimeError");
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_MEMORY_ERROR), "MemoryError");
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_IO_ERROR), "IOError");
    ASSERT_STR(vj_exception_type_name(VJ_EXCEPTION_ASSERTION_ERROR), "AssertionError");
}

TEST(exception_type_name_invalid) {
    const char* name = vj_exception_type_name(VJ_EXCEPTION_INVALID);
    ASSERT_STR(name, "UnknownException");
}

// ============================================================================
// VM Exception Handling Tests
// ============================================================================

TEST(vm_exception_initial_state) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    
    ASSERT(!vj_vm_has_exception(vm));
    ASSERT(vj_vm_get_exception(vm) == nullptr);
    
    vj_vm_destroy(vm);
}

TEST(vm_exception_throw_uncaught) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    
    // Throw without handler - should result in uncaught exception
    VjResult const result = vj_vm_throw(vm, VJ_EXCEPTION_ERROR, "Test error");
    ASSERT_EQ(result, VJ_RESULT_UNCAUGHT_EXCEPTION);
    
    // Exception should still be set
    ASSERT(vj_vm_has_exception(vm));

    VjRuntimeException const* ex = vj_vm_get_exception(vm);
    ASSERT(ex != nullptr);
    ASSERT_EQ(ex->type, VJ_EXCEPTION_ERROR);
    ASSERT_STR(ex->message, "Test error");
    
    vj_vm_destroy(vm);
}

TEST(vm_gc_preserves_pending_exception_payload) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);

    VjArray* inner = vj_array_new(1);
    ASSERT(inner != nullptr);
    vj_array_push(inner, vj_value_int(17));

    VjArray* payload = vj_array_new(1);
    ASSERT(payload != nullptr);
    vj_array_push(payload, vj_value_array(inner));

    VjResult const result =
        vj_vm_throw_value(vm, VJ_EXCEPTION_ERROR, "aggregate payload", vj_value_array(payload));
    ASSERT_EQ(result, VJ_RESULT_UNCAUGHT_EXCEPTION);

    vj_vm_collect_garbage(vm);

    VjRuntimeException const* ex = vj_vm_get_exception(vm);
    ASSERT(ex != nullptr);
    ASSERT(ex->value_valid);
    ASSERT(vj_is_array(ex->value));
    VjArray const* retained_payload = vj_as_array(ex->value);
    ASSERT_EQ(retained_payload->count, 1);
    ASSERT(vj_is_array(retained_payload->elements[0]));
    VjArray const* retained_inner = vj_as_array(retained_payload->elements[0]);
    ASSERT_EQ(retained_inner->count, 1);
    ASSERT_EQ(vj_as_int(retained_inner->elements[0]), 17);

    vj_vm_destroy(vm);
}

TEST(vm_exception_clear) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    
    vj_vm_throw(vm, VJ_EXCEPTION_ERROR, "Test error");
    ASSERT(vj_vm_has_exception(vm));
    
    vj_vm_clear_exception(vm);
    ASSERT(!vj_vm_has_exception(vm));
    ASSERT(vj_vm_get_exception(vm) == nullptr);
    
    vj_vm_destroy(vm);
}

TEST(vm_exception_throwf) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    
    vj_vm_throwf(vm, VJ_EXCEPTION_INDEX_ERROR, "Index %d out of bounds", 10);
    
    ASSERT(vj_vm_has_exception(vm));
    VjRuntimeException const* ex = vj_vm_get_exception(vm);
    ASSERT(ex != nullptr);
    ASSERT_EQ(ex->type, VJ_EXCEPTION_INDEX_ERROR);
    ASSERT_STR(ex->message, "Index 10 out of bounds");
    
    vj_vm_destroy(vm);
}

TEST(vm_exception_handler_push_pop) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    
    uint8_t dummy_code[10] = {};
    
    // Push handler (catch only, no finally)
    ASSERT(vj_vm_push_exception_handler(vm, dummy_code + 5, nullptr));
    
    // Pop handler
    VjExceptionFrame* frame = vj_vm_pop_exception_handler(vm);
    ASSERT(frame != nullptr);
    ASSERT(frame->catch_ip == dummy_code + 5);
    ASSERT(frame->finally_ip == nullptr);
    
    free(frame);
    vj_vm_destroy(vm);
}

TEST(vm_exception_handler_stack) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    
    uint8_t dummy_code[20] = {};
    
    // Push multiple handlers (catch only)
    ASSERT(vj_vm_push_exception_handler(vm, dummy_code + 5, nullptr));
    ASSERT(vj_vm_push_exception_handler(vm, dummy_code + 10, nullptr));
    ASSERT(vj_vm_push_exception_handler(vm, dummy_code + 15, nullptr));
    
    // Pop in LIFO order
    VjExceptionFrame* frame3 = vj_vm_pop_exception_handler(vm);
    ASSERT(frame3 != nullptr);
    ASSERT(frame3->catch_ip == dummy_code + 15);
    free(frame3);
    
    VjExceptionFrame* frame2 = vj_vm_pop_exception_handler(vm);
    ASSERT(frame2 != nullptr);
    ASSERT(frame2->catch_ip == dummy_code + 10);
    free(frame2);
    
    VjExceptionFrame* frame1 = vj_vm_pop_exception_handler(vm);
    ASSERT(frame1 != nullptr);
    ASSERT(frame1->catch_ip == dummy_code + 5);
    free(frame1);
    
    // Stack should be empty
    VjExceptionFrame const* frame0 = vj_vm_pop_exception_handler(vm);
    ASSERT(frame0 == nullptr);
    
    vj_vm_destroy(vm);
}

// ============================================================================
// Exception Value Tests
// ============================================================================

TEST(exception_value_creation) {
    VjValue const val = vj_exception_value(VJ_EXCEPTION_TYPE_ERROR, "Type mismatch");

    // Catch lowering always reads slot 3, even without a user payload.
    ASSERT(vj_is_array(val));
    VjArray const* exception = vj_as_array(val);
    ASSERT(exception != nullptr);
    ASSERT_EQ(exception->count, 4);
    ASSERT(vj_is_int(exception->elements[0]));
    ASSERT_EQ(vj_as_int(exception->elements[0]), VJ_EXCEPTION_TYPE_ERROR);
    ASSERT(vj_is_string(exception->elements[1]));
    ASSERT_STR(vj_as_string(exception->elements[1])->chars, "Type mismatch");
    ASSERT(vj_is_string(exception->elements[2]));
    ASSERT_STR(vj_as_string(exception->elements[2])->chars, "vj.exception");
    ASSERT(vj_is_null(exception->elements[3]));
}

TEST(exception_value_null_message) {
    VjValue const val = vj_exception_value(VJ_EXCEPTION_ERROR, nullptr);

    ASSERT(vj_is_array(val));
    VjArray const* exception = vj_as_array(val);
    ASSERT(exception != nullptr);
    ASSERT_EQ(exception->count, 4);
    ASSERT(vj_is_string(exception->elements[1]));
    ASSERT_STR(vj_as_string(exception->elements[1])->chars, "");
    ASSERT(vj_is_null(exception->elements[3]));
}

// ============================================================================
// Legacy API Tests
// ============================================================================

TEST(exception_pending_without_vm) {
    // Should return false for nullptr vm
    ASSERT(!vj_exception_pending(nullptr));
}

TEST(exception_get_without_vm) {
    // Should return nullptr for nullptr vm
    ASSERT(vj_exception_get(nullptr) == nullptr);
}

TEST(exception_clear_without_vm) {
    // Should return nullptr for nullptr vm
    ASSERT(vj_exception_clear(nullptr) == nullptr);
}

TEST(exception_api_integration) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    
    // Use legacy throw API
    vj_throw_error(vm, VJ_EXCEPTION_RUNTIME_ERROR, "Runtime failure");
    
    // Check with both APIs
    ASSERT(vj_exception_pending(vm));
    ASSERT(vj_vm_has_exception(vm));
    
    // Get using legacy API (creates a copy)
    VjException* ex = vj_exception_get(vm);
    ASSERT(ex != nullptr);
    ASSERT_EQ(ex->type, VJ_EXCEPTION_RUNTIME_ERROR);
    ASSERT_STR(ex->message, "Runtime failure");
    vj_exception_free(ex);
    
    // Clear using legacy API
    VjException* cleared = vj_exception_clear(vm);
    ASSERT(cleared != nullptr);
    ASSERT_EQ(cleared->type, VJ_EXCEPTION_RUNTIME_ERROR);
    vj_exception_free(cleared);
    
    // Should be cleared now
    ASSERT(!vj_exception_pending(vm));
    ASSERT(!vj_vm_has_exception(vm));
    
    vj_vm_destroy(vm);
}

// ============================================================================
// Finally Block Tests
// ============================================================================

TEST(vm_exception_handler_with_finally) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    
    uint8_t dummy_code[20] = {};
    
    // Push handler with both catch and finally
    ASSERT(vj_vm_push_exception_handler(vm, dummy_code + 5, dummy_code + 10));
    
    VjExceptionFrame* frame = vj_vm_pop_exception_handler(vm);
    ASSERT(frame != nullptr);
    ASSERT(frame->catch_ip == dummy_code + 5);
    ASSERT(frame->finally_ip == dummy_code + 10);
    ASSERT(frame->in_finally == false);
    ASSERT(frame->rethrow_after_finally == false);
    
    free(frame);
    vj_vm_destroy(vm);
}

TEST(vm_exception_handler_finally_only) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    
    uint8_t dummy_code[20] = {};
    
    // Push handler with only finally (no catch)
    ASSERT(vj_vm_push_exception_handler(vm, nullptr, dummy_code + 10));
    
    VjExceptionFrame* frame = vj_vm_pop_exception_handler(vm);
    ASSERT(frame != nullptr);
    ASSERT(frame->catch_ip == nullptr);
    ASSERT(frame->finally_ip == dummy_code + 10);
    
    free(frame);
    vj_vm_destroy(vm);
}

TEST(vm_finally_complete_no_exception) {
    VjVM* vm = vj_vm_create();
    ASSERT(vm != nullptr);
    
    uint8_t dummy_code[20] = {};
    
    // Push handler with finally
    ASSERT(vj_vm_push_exception_handler(vm, dummy_code + 5, dummy_code + 10));
    
    // Simulate entering finally
    VjExceptionFrame* handler = vm->exception_stack;
    handler->in_finally = true;
    
    // Complete finally (no exception pending)
    VjResult const result = vj_vm_finally_complete(vm);
    ASSERT_EQ(result, VJ_RESULT_OK);
    
    // Handler should be popped
    ASSERT(vm->exception_stack == nullptr);
    
    vj_vm_destroy(vm);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("\n=== Exception System Tests ===\n\n");
    
    printf("Exception Lifecycle:\n");
    run_exception_create();
    run_exception_create_null_message();
    run_exception_createf();
    run_exception_free_null();
    
    printf("\nException Type Names:\n");
    run_exception_type_names();
    run_exception_type_name_invalid();
    
    printf("\nVM Exception Handling:\n");
    run_vm_exception_initial_state();
    run_vm_exception_throw_uncaught();
    run_vm_gc_preserves_pending_exception_payload();
    run_vm_exception_clear();
    run_vm_exception_throwf();
    run_vm_exception_handler_push_pop();
    run_vm_exception_handler_stack();
    
    printf("\nException Values:\n");
    run_exception_value_creation();
    run_exception_value_null_message();
    
    printf("\nLegacy API:\n");
    run_exception_pending_without_vm();
    run_exception_get_without_vm();
    run_exception_clear_without_vm();
    run_exception_api_integration();
    
    printf("\nFinally Blocks:\n");
    run_vm_exception_handler_with_finally();
    run_vm_exception_handler_finally_only();
    run_vm_finally_complete_no_exception();
    
    printf("\n=== Results: %d/%d tests passed ===\n\n", tests_passed, tests_run);
    
    return tests_passed == tests_run ? 0 : 1;
}
