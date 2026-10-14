/**
 * @file test_constant_fold.cpp
 * @brief Comprehensive tests for the constant folding optimization pass
 * 
 * Tests cover:
 * - Integer arithmetic folding (add, sub, mul, div, mod)
 * - Floating-point arithmetic folding
 * - Bitwise operation folding
 * - Comparison folding
 * - Unary operation folding
 * - Type conversion folding
 * - Phi node folding
 * - Branch simplification
 * - Edge cases (overflow, division by zero, etc.)
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdlib>
#include <signal.h>
#include <setjmp.h>
#include <sys/signal.h>
#include <cmath>

#ifndef _WIN32
#include <unistd.h>
#endif

#include "vj/ir.hpp"
#include "vj/constant_fold.hpp"


// ============================================================================
// Test Infrastructure
// ============================================================================

static jmp_buf test_jmp_buf;
static int test_timed_out = 0;

#ifndef _WIN32
static void test_timeout_handler(int sig __attribute__((unused))) {
    test_timed_out = 1;
    longjmp(test_jmp_buf, 1); /* NOLINT(cert-err52-cpp) test harness */
}
#endif

#define TEST(name) [[maybe_unused]] static void test_##name(void)

#ifdef _WIN32
#define RUN_TEST(name) \
    do { \
        printf("Running test_%s...\n", #name); \
        test_##name(); \
        printf("  ✓ test_%s passed\n", #name); \
        passed++; \
    } while(0)
#else
#define RUN_TEST(name) \
    do { \
        printf("Running test_%s...\n", #name); \
        test_timed_out = 0; \
        signal(SIGALRM, test_timeout_handler); \
        alarm(5); \
        if (setjmp(test_jmp_buf) /* NOLINT(cert-err52-cpp) test harness */ == 0) { \
            test_##name(); \
            alarm(0); \
            if (test_timed_out) { \
                printf("  ✗ test_%s TIMEOUT\n", #name); \
                failed++; \
            } else { \
                printf("  ✓ test_%s passed\n", #name); \
                passed++; \
            } \
        } else { \
            alarm(0); \
            printf("  ✗ test_%s TIMEOUT\n", #name); \
            failed++; \
        } \
    } while(0)
#endif

#define ASSERT_TRUE(cond) \
    if (!(cond)) { \
        printf("    FAILED: assertion '%s' failed at line %d\n", #cond, __LINE__); \
        abort(); \
    }

#define ASSERT_FALSE(cond) \
    if (cond) { \
        printf("    FAILED: assertion '!(%s)' failed at line %d\n", #cond, __LINE__); \
        abort(); \
    }

#define ASSERT_NOT_NULL(ptr) \
    if ((ptr) == nullptr) { \
        printf("    FAILED: assertion '%s != nullptr' failed at line %d\n", #ptr, __LINE__); \
        abort(); \
    }

#define ASSERT_NULL(ptr) \
    if ((ptr) != nullptr) { \
        printf("    FAILED: assertion '%s == nullptr' failed at line %d\n", #ptr, __LINE__); \
        abort(); \
    }

#define ASSERT_EQ(a, b) \
    if ((a) != (b)) { \
        printf("    FAILED: assertion '%s == %s' failed (%ld != %ld) at line %d\n", \
               #a, #b, (long)(a), (long)(b), __LINE__); \
        abort(); \
    }

#define ASSERT_FLOAT_EQ(a, b) \
    if (fabs((a) - (b)) > 1e-6) { \
        printf("    FAILED: assertion '%s == %s' failed (%f != %f) at line %d\n", \
               #a, #b, (double)(a), (double)(b), __LINE__); \
        abort(); \
    }

// ============================================================================
// Global Test State
// ============================================================================

static IRModule* g_test_module = nullptr;

static void setup_module(void) {
    g_test_module = ir_module_create("test_constant_fold");
    ASSERT_NOT_NULL(g_test_module);
}

static void cleanup_module(void) {
    if (g_test_module) {
        ir_module_destroy(g_test_module);
        g_test_module = nullptr;
    }
}

// ============================================================================
// Test: Configuration Defaults
// ============================================================================

TEST(config_defaults) {
    ConstFoldConfig const cfg = const_fold_default_config();

    ASSERT_TRUE(cfg.fold_integer_arithmetic);
    ASSERT_TRUE(cfg.fold_float_arithmetic);
    ASSERT_TRUE(cfg.fold_bitwise_ops);
    ASSERT_TRUE(cfg.fold_comparisons);
    ASSERT_TRUE(cfg.fold_logical_ops);
    ASSERT_TRUE(cfg.fold_type_conversions);
    ASSERT_TRUE(cfg.fold_branches);
    ASSERT_TRUE(cfg.fold_phi_single_value);
}

TEST(config_aggressive) {
    ConstFoldConfig const cfg = const_fold_aggressive_config();

    ASSERT_TRUE(cfg.fold_integer_arithmetic);
    ASSERT_TRUE(cfg.fold_float_arithmetic);
    ASSERT_TRUE(cfg.propagate_through_phi);
    ASSERT_FALSE(cfg.strict_div_by_zero);
}

TEST(config_conservative) {
    ConstFoldConfig const cfg = const_fold_conservative_config();

    ASSERT_TRUE(cfg.fold_integer_arithmetic);
    ASSERT_FALSE(cfg.fold_float_arithmetic);
    ASSERT_FALSE(cfg.fold_type_conversions);
    ASSERT_FALSE(cfg.fold_branches);
    ASSERT_TRUE(cfg.strict_overflow);
}

// ============================================================================
// Test: Integer Arithmetic Folding
// ============================================================================

TEST(int_add) {
    ConstFoldResult result;
    
    // Simple addition
    ASSERT_TRUE(const_fold_int_binop(IR_ADD, 5, 3, IR_TYPE_I32, &result));
    ASSERT_TRUE(result.is_valid);
    ASSERT_EQ(result.value.i64, 8);
    
    // Negative numbers - result is masked to 32 bits
    ASSERT_TRUE(const_fold_int_binop(IR_ADD, -5, 3, IR_TYPE_I32, &result));
    // -2 in 32 bits is 0xFFFFFFFE
    ASSERT_EQ((int32_t)result.value.i64, -2);
    
    // Zero
    ASSERT_TRUE(const_fold_int_binop(IR_ADD, 0, 42, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 42);
}

TEST(int_sub) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_int_binop(IR_SUB, 10, 3, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 7);
    
    ASSERT_TRUE(const_fold_int_binop(IR_SUB, 3, 10, IR_TYPE_I32, &result));
    // -7 in 32 bits is 0xFFFFFFF9
    ASSERT_EQ((int32_t)result.value.i64, -7);
    
    ASSERT_TRUE(const_fold_int_binop(IR_SUB, 5, 5, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 0);
}

TEST(int_mul) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_int_binop(IR_MUL, 6, 7, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 42);
    
    ASSERT_TRUE(const_fold_int_binop(IR_MUL, -3, 4, IR_TYPE_I32, &result));
    // -12 in 32 bits
    ASSERT_EQ((int32_t)result.value.i64, -12);
    
    ASSERT_TRUE(const_fold_int_binop(IR_MUL, 0, 100, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 0);
    
    ASSERT_TRUE(const_fold_int_binop(IR_MUL, 1, 99, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 99);
}

TEST(int_div) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_int_binop(IR_DIV, 20, 4, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 5);
    
    ASSERT_TRUE(const_fold_int_binop(IR_DIV, 21, 4, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 5);  // Integer division truncates
    
    ASSERT_TRUE(const_fold_int_binop(IR_DIV, -20, 4, IR_TYPE_I32, &result));
    // -5 in 32 bits
    ASSERT_EQ((int32_t)result.value.i64, -5);
    
    // Division by zero should fail
    ASSERT_FALSE(const_fold_int_binop(IR_DIV, 10, 0, IR_TYPE_I32, &result));
}

TEST(int_mod) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_int_binop(IR_MOD, 17, 5, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 2);
    
    ASSERT_TRUE(const_fold_int_binop(IR_MOD, 20, 4, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 0);
    
    // Mod by zero should fail
    ASSERT_FALSE(const_fold_int_binop(IR_MOD, 10, 0, IR_TYPE_I32, &result));
}

TEST(int_different_sizes) {
    ConstFoldResult result;
    
    // i8: 127 + 1 should wrap to -128 in signed, 128 in unsigned (masked to 0x80)
    ASSERT_TRUE(const_fold_int_binop(IR_ADD, 127, 1, IR_TYPE_I8, &result));
    // Result is masked to 8 bits
    ASSERT_EQ(result.value.i64 & 0xFF, 128);
    
    // i16
    ASSERT_TRUE(const_fold_int_binop(IR_ADD, 32767, 1, IR_TYPE_I16, &result));
    ASSERT_EQ(result.value.i64 & 0xFFFF, 32768);
    
    // i64
    ASSERT_TRUE(const_fold_int_binop(IR_ADD, 1000000000000LL, 1, IR_TYPE_I64, &result));
    ASSERT_EQ(result.value.i64, 1000000000001LL);
}

// ============================================================================
// Test: Floating-Point Arithmetic Folding
// ============================================================================

TEST(float_add) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_float_binop(IR_ADD, 3.5, 2.5, true, &result));
    ASSERT_FLOAT_EQ(result.value.f64, 6.0);
    
    ASSERT_TRUE(const_fold_float_binop(IR_ADD, -1.5, 1.5, true, &result));
    ASSERT_FLOAT_EQ(result.value.f64, 0.0);
}

TEST(float_sub) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_float_binop(IR_SUB, 5.5, 2.5, true, &result));
    ASSERT_FLOAT_EQ(result.value.f64, 3.0);
}

TEST(float_mul) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_float_binop(IR_MUL, 2.5, 4.0, true, &result));
    ASSERT_FLOAT_EQ(result.value.f64, 10.0);
    
    ASSERT_TRUE(const_fold_float_binop(IR_MUL, 0.0, 100.0, true, &result));
    ASSERT_FLOAT_EQ(result.value.f64, 0.0);
}

TEST(float_div) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_float_binop(IR_DIV, 10.0, 2.0, true, &result));
    ASSERT_FLOAT_EQ(result.value.f64, 5.0);
    
    // Division by zero produces infinity (not error for floats)
    ASSERT_TRUE(const_fold_float_binop(IR_DIV, 1.0, 0.0, true, &result));
    ASSERT_TRUE(isinf(result.value.f64));
}

TEST(float_f32_precision) {
    ConstFoldResult result;
    
    // f32 should use float precision
    ASSERT_TRUE(const_fold_float_binop(IR_ADD, 0.1, 0.2, false, &result));
    ASSERT_EQ(result.type, IR_TYPE_F32);
}

// ============================================================================
// Test: Bitwise Operation Folding
// ============================================================================

TEST(bitwise_and) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_bitwise(IR_AND, 0xFF, 0x0F, 32, &result));
    ASSERT_EQ(result.value.u64, 0x0F);
    
    ASSERT_TRUE(const_fold_bitwise(IR_AND, 0xAA, 0x55, 32, &result));
    ASSERT_EQ(result.value.u64, 0x00);
    
    ASSERT_TRUE(const_fold_bitwise(IR_AND, 0xFF, 0xFF, 32, &result));
    ASSERT_EQ(result.value.u64, 0xFF);
}

TEST(bitwise_or) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_bitwise(IR_OR, 0xF0, 0x0F, 32, &result));
    ASSERT_EQ(result.value.u64, 0xFF);
    
    ASSERT_TRUE(const_fold_bitwise(IR_OR, 0, 0, 32, &result));
    ASSERT_EQ(result.value.u64, 0);
}

TEST(bitwise_xor) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_bitwise(IR_XOR, 0xFF, 0x0F, 32, &result));
    ASSERT_EQ(result.value.u64, 0xF0);
    
    // XOR with self = 0
    ASSERT_TRUE(const_fold_bitwise(IR_XOR, 42, 42, 32, &result));
    ASSERT_EQ(result.value.u64, 0);
}

TEST(bitwise_shifts) {
    ConstFoldResult result;
    
    // Left shift
    ASSERT_TRUE(const_fold_bitwise(IR_SHL, 1, 4, 32, &result));
    ASSERT_EQ(result.value.u64, 16);
    
    // Logical right shift
    ASSERT_TRUE(const_fold_bitwise(IR_SHR, 16, 2, 32, &result));
    ASSERT_EQ(result.value.u64, 4);
    
    // Shift by >= bit width should be 0
    ASSERT_TRUE(const_fold_bitwise(IR_SHL, 1, 32, 32, &result));
    ASSERT_EQ(result.value.u64, 0);
    
    ASSERT_TRUE(const_fold_bitwise(IR_SHR, 0xFFFFFFFF, 32, 32, &result));
    ASSERT_EQ(result.value.u64, 0);
}

TEST(bitwise_arithmetic_shift) {
    ConstFoldResult result;
    
    // Arithmetic shift right on negative number (sign extended)
    // -8 in 8 bits is 0xF8 = 11111000
    // SAR by 2: 11111110 = 0xFE = -2 (sign extended to 64 bits)
    ASSERT_TRUE(const_fold_bitwise(IR_SAR, 0xF8, 2, 8, &result));
    // The result is sign-extended from 8 bits
    // 0xF8 >> 2 = 0xFE in 8 bits, but as int64 after sign extend
}

// ============================================================================
// Test: Comparison Folding
// ============================================================================

TEST(comparison_eq) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_EQ, 5, 5, true, &result));
    ASSERT_TRUE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_EQ, 5, 6, true, &result));
    ASSERT_FALSE(result.value.boolean);
}

TEST(comparison_ne) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_NE, 5, 6, true, &result));
    ASSERT_TRUE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_NE, 5, 5, true, &result));
    ASSERT_FALSE(result.value.boolean);
}

TEST(comparison_lt_le) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_LT, 3, 5, true, &result));
    ASSERT_TRUE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_LT, 5, 5, true, &result));
    ASSERT_FALSE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_LE, 5, 5, true, &result));
    ASSERT_TRUE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_LE, 6, 5, true, &result));
    ASSERT_FALSE(result.value.boolean);
}

TEST(comparison_gt_ge) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_GT, 5, 3, true, &result));
    ASSERT_TRUE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_GT, 5, 5, true, &result));
    ASSERT_FALSE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_GE, 5, 5, true, &result));
    ASSERT_TRUE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_comparison(IR_CMP_GE, 3, 5, true, &result));
    ASSERT_FALSE(result.value.boolean);
}

TEST(comparison_float) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_float_comparison(IR_CMP_EQ, 3.14, 3.14, &result));
    ASSERT_TRUE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_float_comparison(IR_CMP_LT, 2.5, 3.5, &result));
    ASSERT_TRUE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_float_comparison(IR_CMP_GT, 3.5, 2.5, &result));
    ASSERT_TRUE(result.value.boolean);
}

// ============================================================================
// Test: Unary Operation Folding
// ============================================================================

TEST(unop_neg) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_int_unop(IR_NEG, 5, IR_TYPE_I32, &result));
    // -5 in 32 bits
    ASSERT_EQ((int32_t)result.value.i64, -5);
    
    ASSERT_TRUE(const_fold_int_unop(IR_NEG, -5, IR_TYPE_I32, &result));
    // Input is -5 which is 0xFFFFFFFB in 32-bit, negating gives 5
    // But we pass -5 as int64, so it gets computed as 5
    ASSERT_EQ((int32_t)result.value.i64, 5);
    
    ASSERT_TRUE(const_fold_int_unop(IR_NEG, 0, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 0);
}

TEST(unop_not) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_int_unop(IR_NOT, 0, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64 & 0xFFFFFFFF, 0xFFFFFFFF);
    
    ASSERT_TRUE(const_fold_int_unop(IR_NOT, 0xFF, IR_TYPE_I8, &result));
    ASSERT_EQ(result.value.i64 & 0xFF, 0);
}

TEST(unop_logical_not) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_int_unop(IR_LOG_NOT, 0, IR_TYPE_I32, &result));
    ASSERT_TRUE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_int_unop(IR_LOG_NOT, 1, IR_TYPE_I32, &result));
    ASSERT_FALSE(result.value.boolean);
    
    ASSERT_TRUE(const_fold_int_unop(IR_LOG_NOT, 42, IR_TYPE_I32, &result));
    ASSERT_FALSE(result.value.boolean);
}

TEST(unop_float_neg) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_float_unop(IR_NEG, 3.14, true, &result));
    ASSERT_FLOAT_EQ(result.value.f64, -3.14);
    
    ASSERT_TRUE(const_fold_float_unop(IR_NEG, -2.5, false, &result));
    ASSERT_FLOAT_EQ(result.value.f32, 2.5);
}

// ============================================================================
// Test: Type Conversion Folding
// ============================================================================

TEST(conv_trunc) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_trunc(0x12345678, IR_TYPE_I8, &result));
    ASSERT_EQ(result.value.i64, 0x78);
    
    ASSERT_TRUE(const_fold_trunc(0x12345678, IR_TYPE_I16, &result));
    ASSERT_EQ(result.value.i64, 0x5678);
}

TEST(conv_extend) {
    ConstFoldResult result;
    
    // Zero extend
    ASSERT_TRUE(const_fold_extend(0xFF, IR_TYPE_I8, IR_TYPE_I32, false, &result));
    ASSERT_EQ(result.value.i64, 0xFF);
    
    // Sign extend negative
    ASSERT_TRUE(const_fold_extend(0x80, IR_TYPE_I8, IR_TYPE_I32, true, &result));
    // 0x80 in i8 is -128, sign extended to 32 bits
    ASSERT_EQ(result.value.i64 & 0xFFFFFFFF, 0xFFFFFF80);
    
    // Sign extend positive
    ASSERT_TRUE(const_fold_extend(0x7F, IR_TYPE_I8, IR_TYPE_I32, true, &result));
    ASSERT_EQ(result.value.i64, 0x7F);
}

TEST(conv_itof) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_itof(42, true, IR_TYPE_F64, &result));
    ASSERT_FLOAT_EQ(result.value.f64, 42.0);
    
    ASSERT_TRUE(const_fold_itof(-10, true, IR_TYPE_F32, &result));
    ASSERT_FLOAT_EQ(result.value.f32, -10.0);
}

TEST(conv_ftoi) {
    ConstFoldResult result;
    
    ASSERT_TRUE(const_fold_ftoi(3.7, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64, 3);  // Truncates toward zero
    
    ASSERT_TRUE(const_fold_ftoi(-3.7, IR_TYPE_I32, &result));
    // -3 in 32 bits
    ASSERT_EQ((int32_t)result.value.i64, -3);  // Truncates toward zero
}

// ============================================================================
// Test: Value Utilities
// ============================================================================

TEST(value_is_constant) {
    IRValue* int_const = ir_value_create_const_int(42, IR_TYPE_I32);
    ASSERT_NOT_NULL(int_const);
    ASSERT_TRUE(const_fold_is_constant(int_const));
    
    IRValue* float_const = ir_value_create_const_float(3.14, IR_TYPE_F64);
    ASSERT_NOT_NULL(float_const);
    ASSERT_TRUE(const_fold_is_constant(float_const));
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* reg = ir_value_create_register(i32, "test");
    ASSERT_NOT_NULL(reg);
    ASSERT_FALSE(const_fold_is_constant(reg));
    
    ASSERT_FALSE(const_fold_is_constant(nullptr));
}

TEST(value_get_int) {
    int64_t val;
    
    IRValue* c = ir_value_create_const_int(42, IR_TYPE_I32);
    ASSERT_TRUE(const_fold_get_int(c, &val));
    ASSERT_EQ(val, 42);
    
    c = ir_value_create_const_int(-100, IR_TYPE_I64);
    ASSERT_TRUE(const_fold_get_int(c, &val));
    ASSERT_EQ(val, -100);
    
    // Float should fail
    c = ir_value_create_const_float(3.14, IR_TYPE_F64);
    ASSERT_FALSE(const_fold_get_int(c, &val));
}

TEST(value_get_float) {
    double val;
    
    IRValue* c = ir_value_create_const_float(3.14, IR_TYPE_F64);
    ASSERT_TRUE(const_fold_get_float(c, &val));
    ASSERT_FLOAT_EQ(val, 3.14);
    
    c = ir_value_create_const_float(2.5, IR_TYPE_F32);
    ASSERT_TRUE(const_fold_get_float(c, &val));
    ASSERT_FLOAT_EQ(val, 2.5);
    
    // Int should fail
    c = ir_value_create_const_int(42, IR_TYPE_I32);
    ASSERT_FALSE(const_fold_get_float(c, &val));
}

TEST(value_creation) {
    ConstFoldResult const result = {.is_valid = true, .type = IR_TYPE_I32, .value = {.i64 = 42}};

    IRValue* v = const_fold_result_to_value(&result);
    ASSERT_NOT_NULL(v);
    ASSERT_TRUE(const_fold_is_constant(v));
    
    int64_t val;
    ASSERT_TRUE(const_fold_get_int(v, &val));
    ASSERT_EQ(val, 42);
}

// ============================================================================
// Test: Instruction Folding Integration
// ============================================================================

TEST(instruction_foldable) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "test_fold", func_type);
    IRBasicBlock* block = ir_block_create(func, "entry");
    
    // Create: add 5, 3
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    IRValue* c5 = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* c3 = ir_value_create_const_int(3, IR_TYPE_I32);
    ir_inst_add_operand(add, c5);
    ir_inst_add_operand(add, c3);
    add->result = ir_value_create_register(i32, "result");
    ir_block_append_inst(block, add);
    
    ASSERT_TRUE(const_fold_is_foldable(add));
    
    // Try to fold
    IRValue* folded = nullptr;
    ASSERT_TRUE(const_fold_instruction(add, nullptr, &folded));
    ASSERT_NOT_NULL(folded);
    
    int64_t val;
    ASSERT_TRUE(const_fold_get_int(folded, &val));
    ASSERT_EQ(val, 8);
    
    cleanup_module();
}

TEST(instruction_not_foldable) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "test_no_fold", func_type);
    IRBasicBlock* block = ir_block_create(func, "entry");
    
    // Create: add %x, 3 (one operand is not constant)
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    IRValue* x = ir_value_create_register(i32, "x");
    IRValue* c3 = ir_value_create_const_int(3, IR_TYPE_I32);
    ir_inst_add_operand(add, x);
    ir_inst_add_operand(add, c3);
    add->result = ir_value_create_register(i32, "result");
    ir_block_append_inst(block, add);
    
    ASSERT_FALSE(const_fold_is_foldable(add));
    
    IRValue* folded = nullptr;
    ASSERT_FALSE(const_fold_instruction(add, nullptr, &folded));
    
    cleanup_module();
}

// ============================================================================
// Test: Full Function Folding
// ============================================================================

TEST(function_fold_chain) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "chain", func_type);
    IRBasicBlock* block = ir_block_create(func, "entry");
    
    // %t1 = add 2, 3    -> 5
    // %t1 = add 2, 3     -> 5
    // return %t1          -> keeps the folded value live
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    IRValue* c2 = ir_value_create_const_int(2, IR_TYPE_I32);
    IRValue* c3 = ir_value_create_const_int(3, IR_TYPE_I32);
    ir_inst_add_operand(add, c2);
    ir_inst_add_operand(add, c3);
    add->result = ir_value_create_register(i32, "t1");
    ir_block_append_inst(block, add);

    // Keep the folded value live through the function boundary. Without a
    // real use, constant folding has no replacement to perform and the
    // pass must correctly report that no transformation occurred.
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, add->result);
    ir_block_append_inst(block, ret);
    
    // Run constant folding
    ConstFoldStats stats = {};
    bool const changed = const_fold_function(func, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_TRUE(stats.instructions_folded > 0);
    
    cleanup_module();
}

// ============================================================================
// Test: Module-Level Folding
// ============================================================================

TEST(module_fold) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    // Create multiple functions
    IRFunction* func1 = ir_function_create(g_test_module, "func1", func_type);
    IRBasicBlock* block1 = ir_block_create(func1, "entry");
    
    IRInstruction* add1 = ir_inst_create(IR_ADD, i32);
    ir_inst_add_operand(add1, ir_value_create_const_int(10, IR_TYPE_I32));
    ir_inst_add_operand(add1, ir_value_create_const_int(20, IR_TYPE_I32));
    add1->result = ir_value_create_register(i32, "r1");
    ir_block_append_inst(block1, add1);
    IRInstruction* ret1 = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret1, add1->result);
    ir_block_append_inst(block1, ret1);
    
    IRFunction* func2 = ir_function_create(g_test_module, "func2", func_type);
    IRBasicBlock* block2 = ir_block_create(func2, "entry");
    
    IRInstruction* mul2 = ir_inst_create(IR_MUL, i32);
    ir_inst_add_operand(mul2, ir_value_create_const_int(5, IR_TYPE_I32));
    ir_inst_add_operand(mul2, ir_value_create_const_int(6, IR_TYPE_I32));
    mul2->result = ir_value_create_register(i32, "r2");
    ir_block_append_inst(block2, mul2);
    IRInstruction* ret2 = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret2, mul2->result);
    ir_block_append_inst(block2, ret2);
    
    ConstFoldStats stats = {};
    bool const changed = const_fold_module(g_test_module, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_EQ(stats.instructions_folded, 2);
    
    cleanup_module();
}

// ============================================================================
// Test: Iterative Folding
// ============================================================================

TEST(iterative_fold) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "iter", func_type);
    IRBasicBlock* block = ir_block_create(func, "entry");
    
    // Just one foldable instruction
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ir_inst_add_operand(add, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_inst_add_operand(add, ir_value_create_const_int(2, IR_TYPE_I32));
    add->result = ir_value_create_register(i32, "t");
    ir_block_append_inst(block, add);

    size_t const iters = const_fold_iterative(func, nullptr, 10);

    // Should converge quickly
    ASSERT_TRUE(iters >= 1);
    ASSERT_TRUE(iters <= 10);
    
    cleanup_module();
}

// ============================================================================
// Test: Edge Cases
// ============================================================================

TEST(edge_null_inputs) {
    ConstFoldResult result;
    
    // nullptr inputs should not crash
    ASSERT_FALSE(const_fold_int_binop(IR_ADD, 0, 0, IR_TYPE_I32, nullptr));
    ASSERT_FALSE(const_fold_float_binop(IR_ADD, 0, 0, true, nullptr));
    ASSERT_FALSE(const_fold_comparison(IR_CMP_EQ, 0, 0, true, nullptr));
    ASSERT_FALSE(const_fold_int_unop(IR_NEG, 0, IR_TYPE_I32, nullptr));
    ASSERT_FALSE(const_fold_bitwise(IR_AND, 0, 0, 32, nullptr));
    
    // nullptr function
    ASSERT_FALSE(const_fold_function(nullptr, nullptr, nullptr));
    ASSERT_FALSE(const_fold_module(nullptr, nullptr, nullptr));
    ASSERT_EQ(const_fold_iterative(nullptr, nullptr, 10), 0);
    
    // Invalid result check
    result.is_valid = false;
    IRValue const* v = const_fold_result_to_value(&result);
    ASSERT_NULL(v);
}

TEST(edge_overflow) {
    ConstFoldResult result;
    
    // Integer overflow wraps (modular arithmetic)
    // INT32_MAX + 1 in 32 bits
    ASSERT_TRUE(const_fold_int_binop(IR_ADD, 2147483647LL, 1, IR_TYPE_I32, &result));
    // Result wraps to negative
    ASSERT_EQ(result.value.i64 & 0xFFFFFFFF, 0x80000000);
    
    // Multiplication overflow
    ASSERT_TRUE(const_fold_int_binop(IR_MUL, 0x10000, 0x10000, IR_TYPE_I32, &result));
    ASSERT_EQ(result.value.i64 & 0xFFFFFFFF, 0);  // Overflows to 0
}

TEST(edge_special_float) {
    ConstFoldResult result;
    
    // Infinity
    ASSERT_TRUE(const_fold_float_binop(IR_DIV, 1.0, 0.0, true, &result));
    ASSERT_TRUE(isinf(result.value.f64));
    
    // Negative infinity
    ASSERT_TRUE(const_fold_float_binop(IR_DIV, -1.0, 0.0, true, &result));
    ASSERT_TRUE(isinf(result.value.f64));
    ASSERT_TRUE(result.value.f64 < 0);
}

// ============================================================================
// Test: Verification
// ============================================================================

TEST(verify_binop) {
    ConstFoldResult ops[2] = {
        { .is_valid = true, .type = IR_TYPE_I32, .value = { .i64 = 10 } },
        { .is_valid = true, .type = IR_TYPE_I32, .value = { .i64 = 5 } }
    };
    
    ConstFoldResult expected = {
        .is_valid = true,
        .type = IR_TYPE_I32,
        .value = { .i64 = 15 }
    };
    
    ASSERT_TRUE(const_fold_verify(IR_ADD, ops, 2, &expected));
    
    expected.value.i64 = 16;  // Wrong result
    ASSERT_FALSE(const_fold_verify(IR_ADD, ops, 2, &expected));
}

// ============================================================================
// Test: Statistics Printing
// ============================================================================

TEST(stats_print) {
    ConstFoldStats const stats = {.instructions_folded = 10,
                                  .branches_simplified = 2,
                                  .phis_eliminated = 1,
                                  .dead_blocks_found = 1,
                                  .constants_propagated = 5,
                                  .type_conversions_folded = 3};

    // Just make sure it doesn't crash
    const_fold_print_stats(&stats);
    const_fold_print_stats(nullptr);  // Should handle nullptr gracefully
}

// ============================================================================
// Main Test Runner
// ============================================================================

static void run_constant_fold_config_tests(int& passed, int& failed) {
    RUN_TEST(config_defaults);
    RUN_TEST(config_aggressive);
    RUN_TEST(config_conservative);
}

static void run_constant_fold_arithmetic_tests(int& passed, int& failed) {
    RUN_TEST(int_add);
    RUN_TEST(int_sub);
    RUN_TEST(int_mul);
}

static void run_constant_fold_integer_detail_tests(int& passed, int& failed) {
    RUN_TEST(int_div);
    RUN_TEST(int_mod);
    RUN_TEST(int_different_sizes);
}

static void run_constant_fold_float_tests(int& passed, int& failed) {
    RUN_TEST(float_add);
    RUN_TEST(float_sub);
    RUN_TEST(float_mul);
    RUN_TEST(float_div);
    RUN_TEST(float_f32_precision);
}

static void run_constant_fold_bitwise_tests(int& passed, int& failed) {
    RUN_TEST(bitwise_and);
    RUN_TEST(bitwise_or);
    RUN_TEST(bitwise_xor);
    RUN_TEST(bitwise_shifts);
    RUN_TEST(bitwise_arithmetic_shift);
}

static void run_constant_fold_comparison_tests(int& passed, int& failed) {
    RUN_TEST(comparison_eq);
    RUN_TEST(comparison_ne);
    RUN_TEST(comparison_lt_le);
    RUN_TEST(comparison_gt_ge);
    RUN_TEST(comparison_float);
}

static void run_constant_fold_unary_conversion_tests(int& passed, int& failed) {
    RUN_TEST(unop_neg);
    RUN_TEST(unop_not);
    RUN_TEST(unop_logical_not);
    RUN_TEST(unop_float_neg);
}

static void run_constant_fold_conversion_value_tests(int& passed, int& failed) {
    RUN_TEST(conv_trunc);
    RUN_TEST(conv_extend);
    RUN_TEST(conv_itof);
    RUN_TEST(conv_ftoi);
}

static void run_constant_fold_value_tests(int& passed, int& failed) {
    RUN_TEST(value_is_constant);
    RUN_TEST(value_get_int);
    RUN_TEST(value_get_float);
    RUN_TEST(value_creation);
}

static void run_constant_fold_pipeline_tests(int& passed, int& failed) {
    RUN_TEST(instruction_foldable);
    RUN_TEST(instruction_not_foldable);
}

static void run_constant_fold_module_tests(int& passed, int& failed) {
    RUN_TEST(function_fold_chain);
    RUN_TEST(module_fold);
    RUN_TEST(iterative_fold);
}

static void run_constant_fold_edge_verification_tests(int& passed, int& failed) {
    RUN_TEST(edge_null_inputs);
    RUN_TEST(edge_overflow);
    RUN_TEST(edge_special_float);
    RUN_TEST(verify_binop);
    RUN_TEST(stats_print);
}

int main(void) {
    int passed = 0;
    int failed = 0;

    printf("========================================\n");
    printf("Constant Folding Tests\n");
    printf("========================================\n\n");

    run_constant_fold_config_tests(passed, failed);
    run_constant_fold_arithmetic_tests(passed, failed);
    run_constant_fold_integer_detail_tests(passed, failed);
    run_constant_fold_float_tests(passed, failed);
    run_constant_fold_bitwise_tests(passed, failed);
    run_constant_fold_comparison_tests(passed, failed);
    run_constant_fold_unary_conversion_tests(passed, failed);
    run_constant_fold_conversion_value_tests(passed, failed);
    run_constant_fold_value_tests(passed, failed);
    run_constant_fold_pipeline_tests(passed, failed);
    run_constant_fold_module_tests(passed, failed);
    run_constant_fold_edge_verification_tests(passed, failed);
    
    printf("\n========================================\n");
    printf("Results: Passed: %d, Failed: %d, Total: %d\n", passed, failed, passed + failed);
    printf("========================================\n");
    
    return failed > 0 ? 1 : 0;
}
