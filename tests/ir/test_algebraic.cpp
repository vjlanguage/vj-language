/**
 * @file test_algebraic.cpp
 * @brief Tests for Algebraic Simplifications
 */

// The suite uses a signal timeout and setjmp/longjmp to keep optimizer tests
// bounded; these are deliberate test-harness control-flow boundaries.
// NOLINTBEGIN(cert-err52-cpp)
// NOLINTBEGIN(misc-const-correctness)
// NOLINTBEGIN(readability-function-size)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <setjmp.h>
#include <signal.h>
#include <sys/signal.h>

#ifndef _WIN32
#include <unistd.h>
#endif

#include "vj/ir.hpp"
#include "vj/algebraic.hpp"


// ============================================================================
// Test Infrastructure
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;
static jmp_buf test_jump;
static volatile sig_atomic_t test_timeout = 0;

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("ASSERT FAILED: %s at %s:%d\n", #cond, __FILE__, __LINE__); \
        longjmp(test_jump, 1); /* NOLINT(cert-err52-cpp) test harness */ /* NOLINT(cert-err52-cpp) assertion escape */ \
    } \
} while(0)

#define ASSERT_EQ(a, b) do { \
    long long const _a = (long long)(a); \
    long long const _b = (long long)(b); \
    if (_a != _b) { \
        printf("ASSERT_EQ FAILED: %s == %s (%lld != %lld) at %s:%d\n", \
               #a, #b, _a, _b, __FILE__, __LINE__); \
        longjmp(test_jump, 1); /* NOLINT(cert-err52-cpp) test harness */ /* NOLINT(cert-err52-cpp) assertion escape */ \
    } \
} while(0)

#define ASSERT_TRUE(cond) ASSERT(cond)
#define ASSERT_FALSE(cond) ASSERT(!(cond))
#define ASSERT_NULL(ptr) ASSERT((ptr) == nullptr)
#define ASSERT_NOT_NULL(ptr) ASSERT((ptr) != nullptr)

#ifndef _WIN32
static void timeout_handler(int sig) {
    (void)sig;
    test_timeout = 1;
    longjmp(test_jump, 2); /* NOLINT(cert-err52-cpp) test harness */ /* NOLINT(cert-err52-cpp) signal-timeout escape */
}
#endif

#ifdef _WIN32
#define RUN_TEST(test_func) do { \
    tests_run++; \
    printf("Running %s... ", #test_func); \
    fflush(stdout); \
    int const _result = setjmp(test_jump) /* NOLINT(cert-err52-cpp) test harness */ /* NOLINT(cert-err52-cpp) timeout harness */; \
    if (_result == 0) { \
        test_func(); \
        printf("PASSED\n"); \
        tests_passed++; \
    } else { \
        printf("FAILED\n"); \
    } \
} while(0)
#else
#define RUN_TEST(test_func) do { \
    tests_run++; \
    test_timeout = 0; \
    printf("Running %s... ", #test_func); \
    fflush(stdout); \
    signal(SIGALRM, timeout_handler); \
    alarm(5); \
    int const _result = setjmp(test_jump) /* NOLINT(cert-err52-cpp) test harness */ /* NOLINT(cert-err52-cpp) timeout harness */; \
    if (_result == 0) { \
        test_func(); \
        alarm(0); \
        printf("PASSED\n"); \
        tests_passed++; \
    } else if (_result == 2) { \
        printf("TIMEOUT\n"); \
    } else { \
        alarm(0); \
        printf("FAILED\n"); \
    } \
} while(0)
#endif

// ============================================================================
// Test Helpers
// ============================================================================

static IRType* get_i32(void) {
    return ir_type_create_primitive(IR_TYPE_I32);
}

static IRValue* create_const(int value) {
    return ir_value_create_const_int(value, IR_TYPE_I32);
}

static IRValue* create_reg(const char* name) {
    return ir_value_create_register(get_i32(), name);
}

// ============================================================================
// Configuration Tests
// ============================================================================

static void test_default_config(void) {
    AlgebraicConfig const config = algebraic_default_config();

    ASSERT_TRUE(config.enable_identity);
    ASSERT_TRUE(config.enable_zero);
    ASSERT_TRUE(config.enable_strength);
    ASSERT_TRUE(config.enable_boolean);
    ASSERT_TRUE(config.enable_comparison);
    ASSERT_EQ(config.max_iterations, 10);
}

static void test_aggressive_config(void) {
    AlgebraicConfig const config = algebraic_aggressive_config();

    ASSERT_TRUE(config.enable_identity);
    ASSERT_TRUE(config.enable_zero);
    ASSERT_TRUE(config.enable_strength);
    ASSERT_TRUE(config.enable_boolean);
    ASSERT_TRUE(config.enable_comparison);
    ASSERT_EQ(config.max_iterations, 100);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

static void test_is_constant_zero(void) {
    IRValue* zero = create_const(0);
    IRValue* one = create_const(1);
    IRValue* reg = create_reg("x");
    
    ASSERT_TRUE(is_constant_zero(zero));
    ASSERT_FALSE(is_constant_zero(one));
    ASSERT_FALSE(is_constant_zero(reg));
    ASSERT_FALSE(is_constant_zero(nullptr));
}

static void test_is_constant_one(void) {
    IRValue* zero = create_const(0);
    IRValue* one = create_const(1);
    IRValue* two = create_const(2);
    
    ASSERT_FALSE(is_constant_one(zero));
    ASSERT_TRUE(is_constant_one(one));
    ASSERT_FALSE(is_constant_one(two));
}

static void test_is_power_of_two(void) {
    IRValue* v1 = create_const(1);
    IRValue* v2 = create_const(2);
    IRValue* v4 = create_const(4);
    IRValue* v8 = create_const(8);
    IRValue* v3 = create_const(3);
    IRValue* v0 = create_const(0);
    
    ASSERT_EQ(is_power_of_two(v1), 0);  // 2^0 = 1
    ASSERT_EQ(is_power_of_two(v2), 1);  // 2^1 = 2
    ASSERT_EQ(is_power_of_two(v4), 2);  // 2^2 = 4
    ASSERT_EQ(is_power_of_two(v8), 3);  // 2^3 = 8
    ASSERT_EQ(is_power_of_two(v3), -1); // Not power of 2
    ASSERT_EQ(is_power_of_two(v0), -1); // Not power of 2
}

// ============================================================================
// Add Simplification Tests
// ============================================================================

static void test_simplify_add_x_plus_0(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ir_inst_add_operand(add, x);
    ir_inst_add_operand(add, zero);

    SimplifyResult const result = simplify_add(add);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

static void test_simplify_add_0_plus_x(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ir_inst_add_operand(add, zero);
    ir_inst_add_operand(add, x);

    SimplifyResult const result = simplify_add(add);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

static void test_simplify_add_no_simplify(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* y = create_reg("y");
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ir_inst_add_operand(add, x);
    ir_inst_add_operand(add, y);

    SimplifyResult const result = simplify_add(add);

    ASSERT_FALSE(result.simplified);
}

// ============================================================================
// Sub Simplification Tests
// ============================================================================

static void test_simplify_sub_x_minus_0(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* sub = ir_inst_create(IR_SUB, i32);
    ir_inst_add_operand(sub, x);
    ir_inst_add_operand(sub, zero);

    SimplifyResult const result = simplify_sub(sub);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

static void test_simplify_sub_x_minus_x(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* sub = ir_inst_create(IR_SUB, i32);
    ir_inst_add_operand(sub, x);
    ir_inst_add_operand(sub, x);

    SimplifyResult const result = simplify_sub(sub);

    ASSERT_TRUE(result.simplified);
    ASSERT_NOT_NULL(result.replacement);
    ASSERT_TRUE(is_constant_zero(result.replacement));
}

// ============================================================================
// Mul Simplification Tests
// ============================================================================

static void test_simplify_mul_x_times_0(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    ir_inst_add_operand(mul, x);
    ir_inst_add_operand(mul, zero);

    SimplifyResult const result = simplify_mul(mul);

    ASSERT_TRUE(result.simplified);
    ASSERT_TRUE(is_constant_zero(result.replacement));
}

static void test_simplify_mul_x_times_1(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* one = create_const(1);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    ir_inst_add_operand(mul, x);
    ir_inst_add_operand(mul, one);

    SimplifyResult const result = simplify_mul(mul);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

static void test_simplify_mul_1_times_x(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* one = create_const(1);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    ir_inst_add_operand(mul, one);
    ir_inst_add_operand(mul, x);

    SimplifyResult const result = simplify_mul(mul);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

// ============================================================================
// Div Simplification Tests
// ============================================================================

static void test_simplify_div_x_div_1(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* one = create_const(1);
    
    IRInstruction* div = ir_inst_create(IR_DIV, i32);
    ir_inst_add_operand(div, x);
    ir_inst_add_operand(div, one);

    SimplifyResult const result = simplify_div(div);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

static void test_simplify_div_0_div_x(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* div = ir_inst_create(IR_DIV, i32);
    ir_inst_add_operand(div, zero);
    ir_inst_add_operand(div, x);

    SimplifyResult const result = simplify_div(div);

    ASSERT_TRUE(result.simplified);
    ASSERT_TRUE(is_constant_zero(result.replacement));
}

// ============================================================================
// And Simplification Tests
// ============================================================================

static void test_simplify_and_x_and_0(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* and_inst = ir_inst_create(IR_AND, i32);
    ir_inst_add_operand(and_inst, x);
    ir_inst_add_operand(and_inst, zero);

    SimplifyResult const result = simplify_and(and_inst);

    ASSERT_TRUE(result.simplified);
    ASSERT_TRUE(is_constant_zero(result.replacement));
}

static void test_simplify_and_x_and_x(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* and_inst = ir_inst_create(IR_AND, i32);
    ir_inst_add_operand(and_inst, x);
    ir_inst_add_operand(and_inst, x);

    SimplifyResult const result = simplify_and(and_inst);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

// ============================================================================
// Or Simplification Tests
// ============================================================================

static void test_simplify_or_x_or_0(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* or_inst = ir_inst_create(IR_OR, i32);
    ir_inst_add_operand(or_inst, x);
    ir_inst_add_operand(or_inst, zero);

    SimplifyResult const result = simplify_or(or_inst);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

static void test_simplify_or_x_or_x(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* or_inst = ir_inst_create(IR_OR, i32);
    ir_inst_add_operand(or_inst, x);
    ir_inst_add_operand(or_inst, x);

    SimplifyResult const result = simplify_or(or_inst);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

// ============================================================================
// Xor Simplification Tests
// ============================================================================

static void test_simplify_xor_x_xor_0(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* xor_inst = ir_inst_create(IR_XOR, i32);
    ir_inst_add_operand(xor_inst, x);
    ir_inst_add_operand(xor_inst, zero);

    SimplifyResult const result = simplify_xor(xor_inst);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

static void test_simplify_xor_x_xor_x(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* xor_inst = ir_inst_create(IR_XOR, i32);
    ir_inst_add_operand(xor_inst, x);
    ir_inst_add_operand(xor_inst, x);

    SimplifyResult const result = simplify_xor(xor_inst);

    ASSERT_TRUE(result.simplified);
    ASSERT_TRUE(is_constant_zero(result.replacement));
}

// ============================================================================
// Shift Simplification Tests
// ============================================================================

static void test_simplify_shl_x_shl_0(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* shl = ir_inst_create(IR_SHL, i32);
    ir_inst_add_operand(shl, x);
    ir_inst_add_operand(shl, zero);

    SimplifyResult const result = simplify_shl(shl);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

static void test_simplify_shr_x_shr_0(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* shr = ir_inst_create(IR_SHR, i32);
    ir_inst_add_operand(shr, x);
    ir_inst_add_operand(shr, zero);

    SimplifyResult const result = simplify_shr(shr);

    ASSERT_TRUE(result.simplified);
    ASSERT_EQ(result.replacement, x);
}

// ============================================================================
// Comparison Simplification Tests
// ============================================================================

static void test_simplify_cmp_x_eq_x(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* cmp = ir_inst_create(IR_CMP_EQ, i32);
    ir_inst_add_operand(cmp, x);
    ir_inst_add_operand(cmp, x);

    SimplifyResult const result = simplify_cmp(cmp);

    ASSERT_TRUE(result.simplified);
    ASSERT_NOT_NULL(result.replacement);
    ASSERT_TRUE(is_constant_one(result.replacement));
}

static void test_simplify_cmp_x_ne_x(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* cmp = ir_inst_create(IR_CMP_NE, i32);
    ir_inst_add_operand(cmp, x);
    ir_inst_add_operand(cmp, x);

    SimplifyResult const result = simplify_cmp(cmp);

    ASSERT_TRUE(result.simplified);
    ASSERT_NOT_NULL(result.replacement);
    ASSERT_TRUE(is_constant_zero(result.replacement));
}

static void test_simplify_cmp_x_lt_x(void) {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* cmp = ir_inst_create(IR_CMP_LT, i32);
    ir_inst_add_operand(cmp, x);
    ir_inst_add_operand(cmp, x);

    SimplifyResult const result = simplify_cmp(cmp);

    ASSERT_TRUE(result.simplified);
    ASSERT_TRUE(is_constant_zero(result.replacement));
}

// ============================================================================
// Function Level Tests
// ============================================================================

static IRModule* g_module = nullptr;

static void setup_module(void) {
    g_module = ir_module_create("test_algebraic");
    ASSERT_NOT_NULL(g_module);
}

static void cleanup_module(void) {
    if (g_module) {
        ir_module_destroy(g_module);
        g_module = nullptr;
    }
}

static void test_simplify_function_null(void) {
    ASSERT_FALSE(algebraic_simplify_function(nullptr, nullptr, nullptr));
}

static void test_simplify_function_simple(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x + 0 should simplify to x
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = create_reg("result");
    ir_inst_add_operand(add, x);
    ir_inst_add_operand(add, zero);
    ir_block_append_inst(entry, add);
    
    AlgebraicStats stats = {};
    bool const changed = algebraic_simplify_function(func, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_TRUE(stats.total_simplified > 0);
    
    cleanup_module();
}

// ============================================================================
// Module Level Tests
// ============================================================================

static void test_simplify_module_null(void) {
    ASSERT_FALSE(algebraic_simplify_module(nullptr, nullptr, nullptr));
}

// ============================================================================
// Debug Output Tests
// ============================================================================

static void test_print_stats_null(void) {
    algebraic_print_stats(nullptr);  // Should not crash
}

static void test_print_stats(void) {
    AlgebraicStats const stats = {.identity_simplified = 5,
                                  .zero_simplified = 3,
                                  .strength_reduced = 2,
                                  .boolean_simplified = 1,
                                  .comparison_simplified = 4,
                                  .total_simplified = 15,
                                  .iterations_used = 2};
    algebraic_print_stats(&stats);  // Should print stats
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("=== Algebraic Simplification Tests ===\n\n");
    
    // Configuration tests
    RUN_TEST(test_default_config);
    RUN_TEST(test_aggressive_config);
    
    // Utility function tests
    RUN_TEST(test_is_constant_zero);
    RUN_TEST(test_is_constant_one);
    RUN_TEST(test_is_power_of_two);
    
    // Add simplification tests
    RUN_TEST(test_simplify_add_x_plus_0);
    RUN_TEST(test_simplify_add_0_plus_x);
    RUN_TEST(test_simplify_add_no_simplify);
    
    // Sub simplification tests
    RUN_TEST(test_simplify_sub_x_minus_0);
    RUN_TEST(test_simplify_sub_x_minus_x);
    
    // Mul simplification tests
    RUN_TEST(test_simplify_mul_x_times_0);
    RUN_TEST(test_simplify_mul_x_times_1);
    RUN_TEST(test_simplify_mul_1_times_x);
    
    // Div simplification tests
    RUN_TEST(test_simplify_div_x_div_1);
    RUN_TEST(test_simplify_div_0_div_x);
    
    // And simplification tests
    RUN_TEST(test_simplify_and_x_and_0);
    RUN_TEST(test_simplify_and_x_and_x);
    
    // Or simplification tests
    RUN_TEST(test_simplify_or_x_or_0);
    RUN_TEST(test_simplify_or_x_or_x);
    
    // Xor simplification tests
    RUN_TEST(test_simplify_xor_x_xor_0);
    RUN_TEST(test_simplify_xor_x_xor_x);
    
    // Shift simplification tests
    RUN_TEST(test_simplify_shl_x_shl_0);
    RUN_TEST(test_simplify_shr_x_shr_0);
    
    // Comparison simplification tests
    RUN_TEST(test_simplify_cmp_x_eq_x);
    RUN_TEST(test_simplify_cmp_x_ne_x);
    RUN_TEST(test_simplify_cmp_x_lt_x);
    
    // Function level tests
    RUN_TEST(test_simplify_function_null);
    RUN_TEST(test_simplify_function_simple);
    
    // Module level tests
    RUN_TEST(test_simplify_module_null);
    
    // Debug output tests
    RUN_TEST(test_print_stats_null);
    RUN_TEST(test_print_stats);
    
    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    
    return tests_passed == tests_run ? 0 : 1;
}

// NOLINTEND(readability-function-size)
// NOLINTEND(misc-const-correctness)
// NOLINTEND(cert-err52-cpp)
