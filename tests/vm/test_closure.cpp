/**
 * @file test_closure.cpp
 * @brief Tests for closure runtime support
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "vj/stack.hpp"
#include "vj/value.hpp"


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
// Upvalue Tests
// ============================================================================

TEST(upvalue_creation) {
    VjValue val = vj_value_int(42);
    VjUpvalue const* upvalue = vj_upvalue_new(&val);

    ASSERT_NE(upvalue, nullptr);
    ASSERT_EQ(upvalue->location, &val);
    ASSERT_FALSE(upvalue->is_closed);
    
    // Access through upvalue should give the value
    VjValue const read = *upvalue->location;
    ASSERT_TRUE(vj_is_int(read));
    ASSERT_EQ(vj_as_int(read), 42);
}

TEST(upvalue_close) {
    VjValue val = vj_value_int(100);
    VjUpvalue* upvalue = vj_upvalue_new(&val);
    
    ASSERT_NE(upvalue, nullptr);
    ASSERT_FALSE(upvalue->is_closed);
    
    // Manually close the upvalue
    upvalue->closed = *upvalue->location;
    upvalue->location = &upvalue->closed;
    upvalue->is_closed = true;
    
    // Now modify the original value - upvalue should still have old value
    val = vj_value_int(999);

    VjValue const read = upvalue->is_closed ? upvalue->closed : *upvalue->location;
    ASSERT_TRUE(vj_is_int(read));
    ASSERT_EQ(vj_as_int(read), 100);
}

// ============================================================================
// Closure Tests
// ============================================================================

TEST(closure_creation) {
    VjFunction* func = vj_function_new();
    ASSERT_NE(func, nullptr);
    func->arity = 1;

    VjClosure const* closure = vj_closure_new(func);
    ASSERT_NE(closure, nullptr);
    ASSERT_EQ(closure->function, func);
    ASSERT_EQ(closure->upvalue_count, 0);
    ASSERT_EQ(closure->upvalues, nullptr);
}

TEST(closure_with_upvalues) {
    VjFunction* func = vj_function_new();
    ASSERT_NE(func, nullptr);
    func->arity = 0;
    
    VjClosure* closure = vj_closure_new(func);
    ASSERT_NE(closure, nullptr);
    
    // Add upvalues manually
    closure->upvalue_count = 2;
    closure->upvalues = static_cast<decltype(closure->upvalues)>(malloc(2 * sizeof(VjUpvalue*)));
    ASSERT_NE(closure->upvalues, nullptr);
    
    VjValue val1 = vj_value_int(10);
    VjValue val2 = vj_value_int(20);
    
    closure->upvalues[0] = vj_upvalue_new(&val1);
    closure->upvalues[1] = vj_upvalue_new(&val2);
    
    ASSERT_NE(closure->upvalues[0], nullptr);
    ASSERT_NE(closure->upvalues[1], nullptr);
    
    // Read through upvalues
    VjValue const r1 = *closure->upvalues[0]->location;
    VjValue const r2 = *closure->upvalues[1]->location;

    ASSERT_EQ(vj_as_int(r1), 10);
    ASSERT_EQ(vj_as_int(r2), 20);
}

// ============================================================================
// Stack Upvalue Capture Tests
// ============================================================================

TEST(stack_capture_upvalue) {
    VjStack stack;
    vj_stack_init(&stack);
    
    // Push a value onto the stack
    VjValue const val = vj_value_int(42);
    vj_stack_push(&stack, val);
    
    // Get pointer to the value on stack
    VjValue* slot = stack.value_stack.top - 1;
    
    // Capture it as an upvalue
    VjUpvalue const* upvalue = vj_stack_capture_upvalue(&stack, slot);
    ASSERT_NE(upvalue, nullptr);
    ASSERT_EQ(upvalue->location, slot);
    
    // Capturing same slot again should return same upvalue
    VjUpvalue const* upvalue2 = vj_stack_capture_upvalue(&stack, slot);
    ASSERT_EQ(upvalue, upvalue2);
    
    vj_stack_destroy(&stack);
}

TEST(stack_close_upvalues) {
    VjStack stack;
    vj_stack_init(&stack);
    
    // Push some values
    vj_stack_push(&stack, vj_value_int(1));
    vj_stack_push(&stack, vj_value_int(2));
    vj_stack_push(&stack, vj_value_int(3));
    
    // Capture the second and third values
    VjValue* slot1 = stack.value_stack.values + 1;
    VjValue* slot2 = stack.value_stack.values + 2;

    VjUpvalue const* uv1 = vj_stack_capture_upvalue(&stack, slot1);
    VjUpvalue const* uv2 = vj_stack_capture_upvalue(&stack, slot2);

    ASSERT_NE(uv1, nullptr);
    ASSERT_NE(uv2, nullptr);
    ASSERT_FALSE(uv1->is_closed);
    ASSERT_FALSE(uv2->is_closed);
    
    // Close upvalues from slot2 onwards
    vj_stack_close_upvalues(&stack, slot2);
    
    // uv2 should be closed, uv1 should still be open
    ASSERT_TRUE(uv2->is_closed);
    ASSERT_FALSE(uv1->is_closed);
    
    // uv2's closed value should be 3
    ASSERT_EQ(vj_as_int(uv2->closed), 3);
    
    vj_stack_destroy(&stack);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("Running closure tests...\n\n");
    
    printf("Upvalue tests:\n");
    RUN_TEST(upvalue_creation);
    RUN_TEST(upvalue_close);
    
    printf("\nClosure tests:\n");
    RUN_TEST(closure_creation);
    RUN_TEST(closure_with_upvalues);
    
    printf("\nStack upvalue tests:\n");
    RUN_TEST(stack_capture_upvalue);
    RUN_TEST(stack_close_upvalues);
    
    printf("\n%d/%d tests passed\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}
