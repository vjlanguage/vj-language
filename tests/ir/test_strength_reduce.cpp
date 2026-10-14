/**
 * @file test_strength_reduce.cpp
 * @brief Tests for Strength Reduction
 */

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
#include "vj/strength_reduce.hpp"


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

static IRModule* g_module = nullptr;

static void setup_module(void) {
    g_module = ir_module_create("test_strength_reduce");
    ASSERT_NOT_NULL(g_module);
}

static void cleanup_module(void) {
    if (g_module) {
        ir_module_destroy(g_module);
        g_module = nullptr;
    }
}

// ============================================================================
// Configuration Tests
// ============================================================================

static void test_default_config(void) {
    StrengthReduceConfig const config = strength_reduce_default_config();

    ASSERT_TRUE(config.reduce_multiply);
    ASSERT_TRUE(config.reduce_divide);
    ASSERT_TRUE(config.reduce_modulo);
    ASSERT_FALSE(config.reduce_induction);
    ASSERT_EQ(config.max_shift_sequence, 3);
    ASSERT_EQ(config.max_iterations, 10);
}

static void test_aggressive_config(void) {
    StrengthReduceConfig const config = strength_reduce_aggressive_config();

    ASSERT_TRUE(config.reduce_multiply);
    ASSERT_TRUE(config.reduce_divide);
    ASSERT_TRUE(config.reduce_modulo);
    ASSERT_TRUE(config.reduce_induction);
    ASSERT_EQ(config.max_shift_sequence, 5);
    ASSERT_EQ(config.max_iterations, 100);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

static void test_is_power_of_two(void) {
    IRValue* v1 = create_const(1);
    IRValue* v2 = create_const(2);
    IRValue* v4 = create_const(4);
    IRValue* v8 = create_const(8);
    IRValue* v16 = create_const(16);
    IRValue* v3 = create_const(3);
    IRValue* v0 = create_const(0);
    
    ASSERT_EQ(sr_is_power_of_two(v1), 0);   // 2^0 = 1
    ASSERT_EQ(sr_is_power_of_two(v2), 1);   // 2^1 = 2
    ASSERT_EQ(sr_is_power_of_two(v4), 2);   // 2^2 = 4
    ASSERT_EQ(sr_is_power_of_two(v8), 3);   // 2^3 = 8
    ASSERT_EQ(sr_is_power_of_two(v16), 4);  // 2^4 = 16
    ASSERT_EQ(sr_is_power_of_two(v3), -1);  // Not power of 2
    ASSERT_EQ(sr_is_power_of_two(v0), -1);  // Not power of 2
}

static void test_get_shift_amount(void) {
    ASSERT_EQ(sr_get_shift_amount(1), 0);
    ASSERT_EQ(sr_get_shift_amount(2), 1);
    ASSERT_EQ(sr_get_shift_amount(4), 2);
    ASSERT_EQ(sr_get_shift_amount(8), 3);
    ASSERT_EQ(sr_get_shift_amount(16), 4);
    ASSERT_EQ(sr_get_shift_amount(32), 5);
    ASSERT_EQ(sr_get_shift_amount(3), -1);
    ASSERT_EQ(sr_get_shift_amount(0), -1);
    ASSERT_EQ(sr_get_shift_amount(-1), -1);
}

static void test_can_reduce_multiply(void) {
    // Powers of 2 (1 operation)
    ASSERT_TRUE(sr_can_reduce_multiply(2, 1));
    ASSERT_TRUE(sr_can_reduce_multiply(4, 1));
    ASSERT_TRUE(sr_can_reduce_multiply(8, 1));
    
    // 2^n + 1 (2 operations)
    ASSERT_TRUE(sr_can_reduce_multiply(3, 2));   // 2 + 1 = 3
    ASSERT_TRUE(sr_can_reduce_multiply(5, 2));   // 4 + 1 = 5
    ASSERT_TRUE(sr_can_reduce_multiply(9, 2));   // 8 + 1 = 9
    
    // 2^n - 1 (2 operations)
    ASSERT_TRUE(sr_can_reduce_multiply(7, 2));   // 8 - 1 = 7
    ASSERT_TRUE(sr_can_reduce_multiply(15, 2));  // 16 - 1 = 15
    
    // Invalid
    ASSERT_FALSE(sr_can_reduce_multiply(0, 3));
    ASSERT_FALSE(sr_can_reduce_multiply(-1, 3));
}

// ============================================================================
// Multiply Reduction Tests
// ============================================================================

static void test_reduce_mul_power_of_2(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x * 8 should become x << 3
    IRValue* x = create_reg("x");
    IRValue* eight = create_const(8);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = create_reg("result");
    ir_inst_add_operand(mul, x);
    ir_inst_add_operand(mul, eight);

    ReductionResult const result = reduce_multiply(mul, entry, nullptr);

    ASSERT_TRUE(result.reduced);
    ASSERT_NOT_NULL(result.replacement);
    ASSERT_EQ(result.replacement->opcode, IR_SHL);
    
    cleanup_module();
}

static void test_reduce_mul_power_of_2_plus_1(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x * 3 should become (x << 1) + x
    IRValue* x = create_reg("x");
    IRValue* three = create_const(3);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = create_reg("result");
    ir_inst_add_operand(mul, x);
    ir_inst_add_operand(mul, three);

    ReductionResult const result = reduce_multiply(mul, entry, nullptr);

    ASSERT_TRUE(result.reduced);
    ASSERT_NOT_NULL(result.replacement);
    ASSERT_NOT_NULL(result.replacement_end);
    ASSERT_EQ(result.replacement->opcode, IR_SHL);
    ASSERT_EQ(result.replacement_end->opcode, IR_ADD);
    
    cleanup_module();
}

static void test_reduce_mul_power_of_2_minus_1(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x * 7 should become (x << 3) - x
    IRValue* x = create_reg("x");
    IRValue* seven = create_const(7);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = create_reg("result");
    ir_inst_add_operand(mul, x);
    ir_inst_add_operand(mul, seven);

    ReductionResult const result = reduce_multiply(mul, entry, nullptr);

    ASSERT_TRUE(result.reduced);
    ASSERT_NOT_NULL(result.replacement);
    ASSERT_NOT_NULL(result.replacement_end);
    ASSERT_EQ(result.replacement->opcode, IR_SHL);
    ASSERT_EQ(result.replacement_end->opcode, IR_SUB);
    
    cleanup_module();
}

static void test_reduce_mul_no_reduction(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x * y (both variables) - can't reduce
    IRValue* x = create_reg("x");
    IRValue* y = create_reg("y");
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = create_reg("result");
    ir_inst_add_operand(mul, x);
    ir_inst_add_operand(mul, y);

    ReductionResult const result = reduce_multiply(mul, entry, nullptr);

    ASSERT_FALSE(result.reduced);
    
    cleanup_module();
}

// ============================================================================
// Divide Reduction Tests
// ============================================================================

static void test_reduce_div_power_of_2(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x / 4 should become x >> 2
    IRValue* x = create_reg("x");
    IRValue* four = create_const(4);
    
    IRInstruction* div = ir_inst_create(IR_DIV, i32);
    div->result = create_reg("result");
    ir_inst_add_operand(div, x);
    ir_inst_add_operand(div, four);

    ReductionResult const result = reduce_divide(div, entry, nullptr);

    ASSERT_TRUE(result.reduced);
    ASSERT_NOT_NULL(result.replacement);
    ASSERT_EQ(result.replacement->opcode, IR_SHR);
    
    cleanup_module();
}

static void test_reduce_div_non_power_of_2(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x / 3 - can't reduce
    IRValue* x = create_reg("x");
    IRValue* three = create_const(3);
    
    IRInstruction* div = ir_inst_create(IR_DIV, i32);
    div->result = create_reg("result");
    ir_inst_add_operand(div, x);
    ir_inst_add_operand(div, three);

    ReductionResult const result = reduce_divide(div, entry, nullptr);

    ASSERT_FALSE(result.reduced);
    
    cleanup_module();
}

// ============================================================================
// Modulo Reduction Tests
// ============================================================================

static void test_reduce_mod_power_of_2(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x % 8 should become x & 7
    IRValue* x = create_reg("x");
    IRValue* eight = create_const(8);
    
    IRInstruction* mod = ir_inst_create(IR_MOD, i32);
    mod->result = create_reg("result");
    ir_inst_add_operand(mod, x);
    ir_inst_add_operand(mod, eight);

    ReductionResult const result = reduce_modulo(mod, entry, nullptr);

    ASSERT_TRUE(result.reduced);
    ASSERT_NOT_NULL(result.replacement);
    ASSERT_EQ(result.replacement->opcode, IR_AND);
    
    cleanup_module();
}

static void test_reduce_mod_non_power_of_2(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x % 5 - can't reduce
    IRValue* x = create_reg("x");
    IRValue* five = create_const(5);
    
    IRInstruction* mod = ir_inst_create(IR_MOD, i32);
    mod->result = create_reg("result");
    ir_inst_add_operand(mod, x);
    ir_inst_add_operand(mod, five);

    ReductionResult const result = reduce_modulo(mod, entry, nullptr);

    ASSERT_FALSE(result.reduced);
    
    cleanup_module();
}

// ============================================================================
// Function/Module Level Tests
// ============================================================================

static void test_reduce_function_null(void) {
    ASSERT_FALSE(strength_reduce_function(nullptr, nullptr, nullptr));
}

static void test_reduce_module_null(void) {
    ASSERT_FALSE(strength_reduce_module(nullptr, nullptr, nullptr));
}

static void test_reduce_function_simple(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x * 8
    IRValue* x = create_reg("x");
    IRValue* eight = create_const(8);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = create_reg("result");
    ir_inst_add_operand(mul, x);
    ir_inst_add_operand(mul, eight);
    ir_block_append_inst(entry, mul);
    
    StrengthReduceStats stats = {};
    bool const changed = strength_reduce_function(func, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_TRUE(stats.total_reduced > 0);
    
    cleanup_module();
}

// ============================================================================
// Debug Output Tests
// ============================================================================

static void test_print_stats_null(void) {
    strength_reduce_print_stats(nullptr);  // Should not crash
}

static void test_print_stats(void) {
    StrengthReduceStats const stats = {.mul_to_shift = 5,
                                       .mul_expanded = 2,
                                       .div_to_shift = 3,
                                       .mod_to_and = 4,
                                       .induction_reduced = 0,
                                       .total_reduced = 14,
                                       .iterations_used = 2};
    strength_reduce_print_stats(&stats);  // Should print stats
}

// ============================================================================
// Main
// ============================================================================

static void run_strength_config_tests(void) {
    // Configuration tests
    RUN_TEST(test_default_config);
    RUN_TEST(test_aggressive_config);
    
    // Utility function tests
    RUN_TEST(test_is_power_of_two);
    RUN_TEST(test_get_shift_amount);
    RUN_TEST(test_can_reduce_multiply);
}

static void run_strength_multiply_tests(void) {
    // Multiply reduction tests
    RUN_TEST(test_reduce_mul_power_of_2);
    RUN_TEST(test_reduce_mul_power_of_2_plus_1);
    RUN_TEST(test_reduce_mul_power_of_2_minus_1);
    RUN_TEST(test_reduce_mul_no_reduction);
}

static void run_strength_division_tests(void) {
    // Divide reduction tests
    RUN_TEST(test_reduce_div_power_of_2);
    RUN_TEST(test_reduce_div_non_power_of_2);
}

static void run_strength_modulo_tests(void) {
    // Modulo reduction tests
    RUN_TEST(test_reduce_mod_power_of_2);
    RUN_TEST(test_reduce_mod_non_power_of_2);
}

static void run_strength_function_tests(void) {
    // Function/Module level tests
    RUN_TEST(test_reduce_function_null);
    RUN_TEST(test_reduce_module_null);
    RUN_TEST(test_reduce_function_simple);
    
    // Debug output tests
    RUN_TEST(test_print_stats_null);
    RUN_TEST(test_print_stats);
}

int main(void) {
    printf("=== Strength Reduction Tests ===\n\n");
    run_strength_config_tests();
    run_strength_multiply_tests();
    run_strength_division_tests();
    run_strength_modulo_tests();
    run_strength_function_tests();
    
    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    
    return tests_passed == tests_run ? 0 : 1;
}
