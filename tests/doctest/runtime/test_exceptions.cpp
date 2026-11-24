/**
 * @file testExceptions.cpp
 * @brief Tests for exception handling system
 */

#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>
#include "vj/exceptions.hpp"

#include "vj/value.hpp"
#include "vj/vm.hpp"



// ============================================================================
// Exception Lifecycle Tests
// ============================================================================

TEST_CASE("exception_create") {
    VjException* ex = vj_exception_create(VJ_EXCEPTION_ERROR, "Test error");
    CHECK(ex != nullptr);
    CHECK((ex->type) == (VJ_EXCEPTION_ERROR));
    CHECK(std::strcmp(ex->message, "Test error") == 0);
    CHECK(ex->cause == nullptr);
    CHECK((ex->frame_count) == (0));
    vj_exception_free(ex);
}

TEST_CASE("exception_create_null_message") {
    VjException* ex = vj_exception_create(VJ_EXCEPTION_TYPE_ERROR, nullptr);
    CHECK(ex != nullptr);
    CHECK((ex->type) == (VJ_EXCEPTION_TYPE_ERROR));
    CHECK(ex->message == nullptr);
    vj_exception_free(ex);
}

TEST_CASE("exception_createf") {
    VjException* ex = vj_exception_createf(VJ_EXCEPTION_VALUE_ERROR, 
                                           "Value %d is invalid", 42);
    CHECK(ex != nullptr);
    CHECK((ex->type) == (VJ_EXCEPTION_VALUE_ERROR));
    CHECK(std::strcmp(ex->message, "Value 42 is invalid") == 0);
    vj_exception_free(ex);
}

TEST_CASE("exception_free_null") {
    // Should not crash
    vj_exception_free(nullptr);
}

// ============================================================================
// Exception Type Name Tests
// ============================================================================

TEST_CASE("exception_type_names") {
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_NONE), "None") == 0);
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_ERROR), "Error") == 0);
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_TYPE_ERROR), "TypeError") == 0);
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_VALUE_ERROR), "ValueError") == 0);
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_INDEX_ERROR), "IndexError") == 0);
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_KEY_ERROR), "KeyError") == 0);
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_NAME_ERROR), "NameError") == 0);
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_RUNTIME_ERROR), "RuntimeError") == 0);
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_MEMORY_ERROR), "MemoryError") == 0);
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_IO_ERROR), "IOError") == 0);
    CHECK(std::strcmp(vj_exception_type_name(VJ_EXCEPTION_ASSERTION_ERROR), "AssertionError") == 0);
}

TEST_CASE("exception_type_name_invalid") {
    const char* name = vj_exception_type_name(VJ_EXCEPTION_INVALID);
    CHECK(std::strcmp(name, "UnknownException") == 0);
}

// ============================================================================
// VM Exception Handling Tests
// ============================================================================

TEST_CASE("vm_exception_initial_state") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);
    
    CHECK(!vj_vm_has_exception(vm));
    CHECK(vj_vm_get_exception(vm) == nullptr);
    
    vj_vm_destroy(vm);
}

TEST_CASE("vm_exception_throw_uncaught") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);
    
    // Throw without handler - should result in uncaught exception
    VjResult const result = vj_vm_throw(vm, VJ_EXCEPTION_ERROR, "Test error");
    CHECK((result) == (VJ_RESULT_UNCAUGHT_EXCEPTION));
    
    // Exception should still be set
    CHECK(vj_vm_has_exception(vm));

    VjRuntimeException const* ex = vj_vm_get_exception(vm);
    CHECK(ex != nullptr);
    CHECK((ex->type) == (VJ_EXCEPTION_ERROR));
    CHECK(std::strcmp(ex->message, "Test error") == 0);
    
    vj_vm_destroy(vm);
}

TEST_CASE("vm_gc_preserves_pending_exception_payload") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);

    VjArray* inner = vj_array_new(1);
    CHECK(inner != nullptr);
    vj_array_push(inner, vj_value_int(17));

    VjArray* payload = vj_array_new(1);
    CHECK(payload != nullptr);
    vj_array_push(payload, vj_value_array(inner));

    VjResult const result =
        vj_vm_throw_value(vm, VJ_EXCEPTION_ERROR, "aggregate payload", vj_value_array(payload));
    CHECK((result) == (VJ_RESULT_UNCAUGHT_EXCEPTION));

    vj_vm_collect_garbage(vm);

    VjRuntimeException const* ex = vj_vm_get_exception(vm);
    CHECK(ex != nullptr);
    CHECK(ex->value_valid);
    CHECK(vj_is_array(ex->value));
    VjArray const* retained_payload = vj_as_array(ex->value);
    CHECK((retained_payload->count) == (1));
    CHECK(vj_is_array(retained_payload->elements[0]));
    VjArray const* retained_inner = vj_as_array(retained_payload->elements[0]);
    CHECK((retained_inner->count) == (1));
    CHECK((vj_as_int(retained_inner->elements[0])) == (17));

    vj_vm_destroy(vm);
}

TEST_CASE("vm_exception_clear") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);
    
    vj_vm_throw(vm, VJ_EXCEPTION_ERROR, "Test error");
    CHECK(vj_vm_has_exception(vm));
    
    vj_vm_clear_exception(vm);
    CHECK(!vj_vm_has_exception(vm));
    CHECK(vj_vm_get_exception(vm) == nullptr);
    
    vj_vm_destroy(vm);
}

TEST_CASE("vm_exception_throwf") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);
    
    vj_vm_throwf(vm, VJ_EXCEPTION_INDEX_ERROR, "Index %d out of bounds", 10);
    
    CHECK(vj_vm_has_exception(vm));
    VjRuntimeException const* ex = vj_vm_get_exception(vm);
    CHECK(ex != nullptr);
    CHECK((ex->type) == (VJ_EXCEPTION_INDEX_ERROR));
    CHECK(std::strcmp(ex->message, "Index 10 out of bounds") == 0);
    
    vj_vm_destroy(vm);
}

TEST_CASE("vm_exception_handler_push_pop") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);
    
    uint8_t dummy_code[10] = {};
    
    // Push handler (catch only, no finally)
    CHECK(vj_vm_push_exception_handler(vm, dummy_code + 5, nullptr));
    
    // Pop handler
    VjExceptionFrame* frame = vj_vm_pop_exception_handler(vm);
    CHECK(frame != nullptr);
    CHECK(frame->catch_ip == dummy_code + 5);
    CHECK(frame->finally_ip == nullptr);
    
    free(frame);
    vj_vm_destroy(vm);
}

TEST_CASE("vm_exception_handler_stack") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);
    
    uint8_t dummy_code[20] = {};
    
    // Push multiple handlers (catch only)
    CHECK(vj_vm_push_exception_handler(vm, dummy_code + 5, nullptr));
    CHECK(vj_vm_push_exception_handler(vm, dummy_code + 10, nullptr));
    CHECK(vj_vm_push_exception_handler(vm, dummy_code + 15, nullptr));
    
    // Pop in LIFO order
    VjExceptionFrame* frame3 = vj_vm_pop_exception_handler(vm);
    CHECK(frame3 != nullptr);
    CHECK(frame3->catch_ip == dummy_code + 15);
    free(frame3);
    
    VjExceptionFrame* frame2 = vj_vm_pop_exception_handler(vm);
    CHECK(frame2 != nullptr);
    CHECK(frame2->catch_ip == dummy_code + 10);
    free(frame2);
    
    VjExceptionFrame* frame1 = vj_vm_pop_exception_handler(vm);
    CHECK(frame1 != nullptr);
    CHECK(frame1->catch_ip == dummy_code + 5);
    free(frame1);
    
    // Stack should be empty
    VjExceptionFrame const* frame0 = vj_vm_pop_exception_handler(vm);
    CHECK(frame0 == nullptr);
    
    vj_vm_destroy(vm);
}

// ============================================================================
// Exception Value Tests
// ============================================================================

TEST_CASE("exception_value_creation") {
    VjValue const val = vj_exception_value(VJ_EXCEPTION_TYPE_ERROR, "Type mismatch");

    // Catch lowering always reads slot 3, even without a user payload.
    CHECK(vj_is_array(val));
    VjArray const* exception = vj_as_array(val);
    CHECK(exception != nullptr);
    CHECK((exception->count) == (4));
    CHECK(vj_is_int(exception->elements[0]));
    CHECK((vj_as_int(exception->elements[0])) == (VJ_EXCEPTION_TYPE_ERROR));
    CHECK(vj_is_string(exception->elements[1]));
    CHECK(std::strcmp(vj_as_string(exception->elements[1])->chars, "Type mismatch") == 0);
    CHECK(vj_is_string(exception->elements[2]));
    CHECK(std::strcmp(vj_as_string(exception->elements[2])->chars, "vj.exception") == 0);
    CHECK(vj_is_null(exception->elements[3]));
}

TEST_CASE("exception_value_null_message") {
    VjValue const val = vj_exception_value(VJ_EXCEPTION_ERROR, nullptr);

    CHECK(vj_is_array(val));
    VjArray const* exception = vj_as_array(val);
    CHECK(exception != nullptr);
    CHECK((exception->count) == (4));
    CHECK(vj_is_string(exception->elements[1]));
    CHECK(std::strcmp(vj_as_string(exception->elements[1])->chars, "") == 0);
    CHECK(vj_is_null(exception->elements[3]));
}

// ============================================================================
// Legacy API Tests
// ============================================================================

TEST_CASE("exception_pending_without_vm") {
    // Should return false for nullptr vm
    CHECK(!vj_exception_pending(nullptr));
}

TEST_CASE("exception_get_without_vm") {
    // Should return nullptr for nullptr vm
    CHECK(vj_exception_get(nullptr) == nullptr);
}

TEST_CASE("exception_clear_without_vm") {
    // Should return nullptr for nullptr vm
    CHECK(vj_exception_clear(nullptr) == nullptr);
}

TEST_CASE("exception_api_integration") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);
    
    // Use legacy throw API
    vj_throw_error(vm, VJ_EXCEPTION_RUNTIME_ERROR, "Runtime failure");
    
    // Check with both APIs
    CHECK(vj_exception_pending(vm));
    CHECK(vj_vm_has_exception(vm));
    
    // Get using legacy API (creates a copy)
    VjException* ex = vj_exception_get(vm);
    CHECK(ex != nullptr);
    CHECK((ex->type) == (VJ_EXCEPTION_RUNTIME_ERROR));
    CHECK(std::strcmp(ex->message, "Runtime failure") == 0);
    vj_exception_free(ex);
    
    // Clear using legacy API
    VjException* cleared = vj_exception_clear(vm);
    CHECK(cleared != nullptr);
    CHECK((cleared->type) == (VJ_EXCEPTION_RUNTIME_ERROR));
    vj_exception_free(cleared);
    
    // Should be cleared now
    CHECK(!vj_exception_pending(vm));
    CHECK(!vj_vm_has_exception(vm));
    
    vj_vm_destroy(vm);
}

// ============================================================================
// Finally Block Tests
// ============================================================================

TEST_CASE("vm_exception_handler_with_finally") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);
    
    uint8_t dummy_code[20] = {};
    
    // Push handler with both catch and finally
    CHECK(vj_vm_push_exception_handler(vm, dummy_code + 5, dummy_code + 10));
    
    VjExceptionFrame* frame = vj_vm_pop_exception_handler(vm);
    CHECK(frame != nullptr);
    CHECK(frame->catch_ip == dummy_code + 5);
    CHECK(frame->finally_ip == dummy_code + 10);
    CHECK(frame->in_finally == false);
    CHECK(frame->rethrow_after_finally == false);
    
    free(frame);
    vj_vm_destroy(vm);
}

TEST_CASE("vm_exception_handler_finally_only") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);
    
    uint8_t dummy_code[20] = {};
    
    // Push handler with only finally (no catch)
    CHECK(vj_vm_push_exception_handler(vm, nullptr, dummy_code + 10));
    
    VjExceptionFrame* frame = vj_vm_pop_exception_handler(vm);
    CHECK(frame != nullptr);
    CHECK(frame->catch_ip == nullptr);
    CHECK(frame->finally_ip == dummy_code + 10);
    
    free(frame);
    vj_vm_destroy(vm);
}

TEST_CASE("vm_finally_complete_no_exception") {
    VjVM* vm = vj_vm_create();
    CHECK(vm != nullptr);
    
    uint8_t dummy_code[20] = {};
    
    // Push handler with finally
    CHECK(vj_vm_push_exception_handler(vm, dummy_code + 5, dummy_code + 10));
    
    // Simulate entering finally
    VjExceptionFrame* handler = vm->exception_stack;
    handler->in_finally = true;
    
    // Complete finally (no exception pending)
    VjResult const result = vj_vm_finally_complete(vm);
    CHECK((result) == (VJ_RESULT_OK));
    
    // Handler should be popped
    CHECK(vm->exception_stack == nullptr);
    
    vj_vm_destroy(vm);
}

