/**
 * @file test_for_in_destructuring.cpp
 * @brief Runtime tests for for-in loops with destructuring patterns
 */

#include <cstdint>
#include "test.h"
#include "vj/value.hpp"
#include "vj/vm.hpp"
extern "C" {
#include "vj/bytecode.hpp"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>


// ============================================================================
// Test Infrastructure
// ============================================================================

namespace {

typedef struct {
    BCModule* module;
    VjVM* vm;
} TestContext;

TestContext* test_setup(void) {
    TestContext* ctx = static_cast<TestContext*>(malloc(sizeof(TestContext)));
    ctx->module = bc_module_create("test");
    ctx->vm = vj_vm_create();
    return ctx;
}

void test_teardown(TestContext* ctx) {
    if (ctx->vm) vj_vm_destroy(ctx->vm);
    if (ctx->module) bc_module_destroy(ctx->module);
    free(ctx);
}

// ============================================================================
// Helper: Execute bytecode and check result
// ============================================================================

bool execute_and_check(TestContext* ctx, int64_t expected) {
    VjResult result = vj_vm_load_module(ctx->vm, ctx->module);
    if (result == VJ_RESULT_OK) result = vj_vm_run(ctx->vm);
    if (result != VJ_RESULT_OK) {
        printf("VM execution failed: %d\n", result);
        return false;
    }

    VjValue const top = vj_vm_peek(ctx->vm, 0);
    if (!vj_is_int(top)) {
        printf("Result is not an integer\n");
        return false;
    }

    int64_t const actual = vj_as_int(top);
    if (actual != expected) {
        printf("Expected %lld, got %lld\n", (long long)expected, (long long)actual);
        return false;
    }
    
    return true;
}

// ============================================================================
// Tests
// ============================================================================

TEST(testSimple_for_in_array) {
    // for x in [1, 2, 3] { sum += x }
    // Expected result: 6
    
    TestContext* ctx = test_setup();
    BCModule* m = ctx->module;
    
    // Create array [1, 2, 3]
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 3);  // size
    bc_emit_op(m, BC_A_NEW);
    bc_emit_u8_raw(m, 0);       // type_idx
    bc_emit_op(m, BC_DUP);  // Keep array on stack
    
    // Set elements
    for (int i = 0; i < 3; i++) {
        bc_emit_op(m, BC_DUP);  // array
        bc_emit_op(m, BC_CONST_I8);
        bc_emit_u8_raw(m, i);  // index
        bc_emit_op(m, BC_CONST_I8);
        bc_emit_u8_raw(m, i + 1);  // value (1, 2, 3)
        bc_emit_op(m, BC_A_SET);
    }
    
    // sum = 0
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 0);  // local slot 0 = sum

    // Create iterator
    bc_emit_op(m, BC_ITER_NEW);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 1);  // local slot 1 = iterator

    // Loop start
    size_t const loop_start = m->code_size;

    // Call iter.next() -> (has_value, value)
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 1);
    bc_emit_op(m, BC_ITER_NEXT);
    
    // Check has_value
    bc_emit_op(m, BC_JUMP_IF_FALSE);
    size_t const exit_jump = m->code_size;
    bc_emit_u8_raw(m, 0);  // Will patch

    // Loop body: sum += value
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 2);  // local slot 2 = current value

    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 0);  // load sum
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 2);  // load value
    bc_emit_op(m, BC_I_ADD);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 0);  // store sum

    // Jump back to loop start
    bc_emit_op(m, BC_JUMP);
    int16_t offset = (int16_t)(loop_start - (m->code_size + 2));
    bc_emit_u16_raw(m, static_cast<uint16_t>(offset));

    // Patch exit jump
    size_t const exit_addr = m->code_size;
    offset = (int16_t)(exit_addr - exit_jump - 2);
    m->code[exit_jump] = (uint8_t)(offset & 0xFF);
    m->code[exit_jump + 1] = (uint8_t)((offset >> 8) & 0xFF);
    
    // Close iterator
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 1);
    bc_emit_op(m, BC_ITER_CLOSE);
    
    // Return sum
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_RETURN);

    bool const pass = execute_and_check(ctx, 6);
    test_teardown(ctx);
    ASSERT(pass, "Simple for-in array iteration should sum to 6");
}

void emit_tuple_array_fixture(BCModule* m) {
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 2);
    bc_emit_op(m, BC_A_NEW);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_DUP);
    
    // Create and set first tuple [1, 2]
    bc_emit_op(m, BC_DUP);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 0);  // index 0
    
    // Create tuple [1, 2]
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 2);
    bc_emit_op(m, BC_A_NEW);
    bc_emit_u16_raw(m, 0);
    bc_emit_op(m, BC_DUP);
    
    // Set [0] = 1
    bc_emit_op(m, BC_DUP);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 1);
    bc_emit_op(m, BC_A_SET);
    
    // Set [1] = 2
    bc_emit_op(m, BC_DUP);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 1);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 2);
    bc_emit_op(m, BC_A_SET);
    
    bc_emit_op(m, BC_A_SET);  // Store tuple at index 0
    
    // Create and set second tuple [3, 4]
    bc_emit_op(m, BC_DUP);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 1);  // index 1
    
    // Create tuple [3, 4]
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 2);
    bc_emit_op(m, BC_A_NEW);
    bc_emit_u16_raw(m, 0);
    bc_emit_op(m, BC_DUP);
    
    // Set [0] = 3
    bc_emit_op(m, BC_DUP);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 3);
    bc_emit_op(m, BC_A_SET);
    
    // Set [1] = 4
    bc_emit_op(m, BC_DUP);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 1);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 4);
    bc_emit_op(m, BC_A_SET);
    
    bc_emit_op(m, BC_A_SET);  // Store tuple at index 1
    
}

TEST(test_for_in_tuple_destructuring) {
    // for (a, b) in [[1, 2], [3, 4]] { sum += a + b }
    // Expected result: 10 (1+2 + 3+4)

    TestContext* ctx = test_setup();
    BCModule* m = ctx->module;
    emit_tuple_array_fixture(m);

    // sum = 0
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 0);
    
    // Create iterator
    bc_emit_op(m, BC_ITER_NEW);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 1);
    
    // Loop
    size_t const loop_start = m->code_size;

    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 1);
    bc_emit_op(m, BC_ITER_NEXT);
    
    bc_emit_op(m, BC_JUMP_IF_FALSE);
    size_t const exit_jump = m->code_size;
    bc_emit_u16_raw(m, 0);
    
    // Unpack tuple: a = value[0], b = value[1]
    bc_emit_op(m, BC_DUP);
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_ITER_UNPACK);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 2);  // a
    
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 1);
    bc_emit_op(m, BC_ITER_UNPACK);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 3);  // b
    
    // sum += a + b
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 2);
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 3);
    bc_emit_op(m, BC_I_ADD);
    bc_emit_op(m, BC_I_ADD);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 0);
    
    bc_emit_op(m, BC_JUMP);
    int16_t offset = (int16_t)(loop_start - (m->code_size + 2));
    bc_emit_u16_raw(m, (uint16_t)offset);
    
    // Patch exit
    size_t const exit_addr = m->code_size;
    offset = (int16_t)(exit_addr - exit_jump - 2);
    m->code[exit_jump] = (uint8_t)(offset & 0xFF);
    m->code[exit_jump + 1] = (uint8_t)((offset >> 8) & 0xFF);
    
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 1);
    bc_emit_op(m, BC_ITER_CLOSE);
    
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_RETURN);

    bool const pass = execute_and_check(ctx, 10);
    test_teardown(ctx);
    ASSERT(pass, "For-in tuple destructuring should sum to 10");
}

TEST(test_for_in_empty_array) {
    // for x in [] { sum += x }
    // Expected result: 0 (no iterations)
    
    TestContext* ctx = test_setup();
    BCModule* m = ctx->module;
    
    // Create empty array
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 0);  // size 0
    bc_emit_op(m, BC_A_NEW);
    bc_emit_u16_raw(m, 0);
    
    // sum = 0
    bc_emit_op(m, BC_CONST_I8);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 0);
    
    // Create iterator
    bc_emit_op(m, BC_ITER_NEW);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 1);
    
    // Loop
    size_t const loop_start = m->code_size;

    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 1);
    bc_emit_op(m, BC_ITER_NEXT);
    
    bc_emit_op(m, BC_JUMP_IF_FALSE);
    size_t const exit_jump = m->code_size;
    bc_emit_u16_raw(m, 0);
    
    // Body: sum += value (should never execute)
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 2);
    
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 2);
    bc_emit_op(m, BC_I_ADD);
    bc_emit_op(m, BC_STORE_LOCAL);
    bc_emit_u8_raw(m, 0);
    
    bc_emit_op(m, BC_JUMP);
    int16_t offset = (int16_t)(loop_start - (m->code_size + 2));
    bc_emit_u16_raw(m, (uint16_t)offset);
    
    // Patch exit
    size_t const exit_addr = m->code_size;
    offset = (int16_t)(exit_addr - exit_jump - 2);
    m->code[exit_jump] = (uint8_t)(offset & 0xFF);
    m->code[exit_jump + 1] = (uint8_t)((offset >> 8) & 0xFF);
    
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 1);
    bc_emit_op(m, BC_ITER_CLOSE);
    
    bc_emit_op(m, BC_LOAD_LOCAL);
    bc_emit_u8_raw(m, 0);
    bc_emit_op(m, BC_RETURN);

    bool const pass = execute_and_check(ctx, 0);
    test_teardown(ctx);
    ASSERT(pass, "For-in empty array should sum to 0");
}

// ============================================================================
// Main Test Runner
// ============================================================================

} // namespace

int main(void) {
    printf("Running for-in destructuring runtime tests...\n");
    
    RUN_TEST(testSimple_for_in_array);
    RUN_TEST(test_for_in_tuple_destructuring);
    RUN_TEST(test_for_in_empty_array);
    
    return test_stats.failed;
}
