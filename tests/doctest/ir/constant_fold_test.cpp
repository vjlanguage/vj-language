/**
 * @file constant_fold_test.cpp
 * @brief Tests for constant-folding operations and integration.
 */

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#ifndef _WIN32
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#endif

#include "vj/ir.hpp"
#include "vj/constant_fold.hpp"

namespace {

// ============================================================================
// Global Test State
// ============================================================================

static IRModule* g_test_module = nullptr;

static void setup_module(void) {
    g_test_module = ir_module_create("test_constant_fold");
    REQUIRE(((g_test_module) != nullptr));
}

static void cleanup_module(void) {
    if (g_test_module) {
        ir_module_destroy(g_test_module);
        g_test_module = nullptr;
    }
}

#ifndef _WIN32
class ConstantFoldTestTimeout {
public:
    ConstantFoldTestTimeout() : watchdog_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        changed_.wait_for(lock, stop, std::chrono::seconds(5), [] { return false; });
        if (!stop.stop_requested()) std::_Exit(124);
    }) {}

    ~ConstantFoldTestTimeout() {
        watchdog_.request_stop();
        changed_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::jthread watchdog_;
};
#endif

struct ConstantFoldFixture {
#ifndef _WIN32
    ConstantFoldTestTimeout timeout;
#endif
    ~ConstantFoldFixture() { cleanup_module(); }
};

// ============================================================================
// Test: Configuration Defaults
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "config_defaults") {
    ConstFoldConfig const cfg = const_fold_default_config();

    REQUIRE((cfg.fold_integer_arithmetic));
    REQUIRE((cfg.fold_float_arithmetic));
    REQUIRE((cfg.fold_bitwise_ops));
    REQUIRE((cfg.fold_comparisons));
    REQUIRE((cfg.fold_logical_ops));
    REQUIRE((cfg.fold_type_conversions));
    REQUIRE((cfg.fold_branches));
    REQUIRE((cfg.fold_phi_single_value));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "config_aggressive") {
    ConstFoldConfig const cfg = const_fold_aggressive_config();

    REQUIRE((cfg.fold_integer_arithmetic));
    REQUIRE((cfg.fold_float_arithmetic));
    REQUIRE((cfg.propagate_through_phi));
    REQUIRE((!(cfg.strict_div_by_zero)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "config_conservative") {
    ConstFoldConfig const cfg = const_fold_conservative_config();

    REQUIRE((cfg.fold_integer_arithmetic));
    REQUIRE((!(cfg.fold_float_arithmetic)));
    REQUIRE((!(cfg.fold_type_conversions)));
    REQUIRE((!(cfg.fold_branches)));
    REQUIRE((cfg.strict_overflow));
}

// ============================================================================
// Test: Integer Arithmetic Folding
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "int_add") {
    ConstFoldResult result;
    
    // Simple addition
    REQUIRE((const_fold_int_binop(IR_ADD, 5, 3, IR_TYPE_I32, &result)));
    REQUIRE((result.is_valid));
    REQUIRE(((result.value.i64) == (8)));
    
    // Negative numbers - result is masked to 32 bits
    REQUIRE((const_fold_int_binop(IR_ADD, -5, 3, IR_TYPE_I32, &result)));
    // -2 in 32 bits is 0xFFFFFFFE
    REQUIRE((((int32_t)result.value.i64) == (-2)));
    
    // Zero
    REQUIRE((const_fold_int_binop(IR_ADD, 0, 42, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (42)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "int_sub") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_int_binop(IR_SUB, 10, 3, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (7)));
    
    REQUIRE((const_fold_int_binop(IR_SUB, 3, 10, IR_TYPE_I32, &result)));
    // -7 in 32 bits is 0xFFFFFFF9
    REQUIRE((((int32_t)result.value.i64) == (-7)));
    
    REQUIRE((const_fold_int_binop(IR_SUB, 5, 5, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (0)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "int_mul") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_int_binop(IR_MUL, 6, 7, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (42)));
    
    REQUIRE((const_fold_int_binop(IR_MUL, -3, 4, IR_TYPE_I32, &result)));
    // -12 in 32 bits
    REQUIRE((((int32_t)result.value.i64) == (-12)));
    
    REQUIRE((const_fold_int_binop(IR_MUL, 0, 100, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (0)));
    
    REQUIRE((const_fold_int_binop(IR_MUL, 1, 99, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (99)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "int_div") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_int_binop(IR_DIV, 20, 4, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (5)));
    
    REQUIRE((const_fold_int_binop(IR_DIV, 21, 4, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (5)));  // Integer division truncates
    
    REQUIRE((const_fold_int_binop(IR_DIV, -20, 4, IR_TYPE_I32, &result)));
    // -5 in 32 bits
    REQUIRE((((int32_t)result.value.i64) == (-5)));
    
    // Division by zero should fail
    REQUIRE((!(const_fold_int_binop(IR_DIV, 10, 0, IR_TYPE_I32, &result))));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "int_mod") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_int_binop(IR_MOD, 17, 5, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (2)));
    
    REQUIRE((const_fold_int_binop(IR_MOD, 20, 4, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (0)));
    
    // Mod by zero should fail
    REQUIRE((!(const_fold_int_binop(IR_MOD, 10, 0, IR_TYPE_I32, &result))));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "int_different_sizes") {
    ConstFoldResult result;
    
    // i8: 127 + 1 should wrap to -128 in signed, 128 in unsigned (masked to 0x80)
    REQUIRE((const_fold_int_binop(IR_ADD, 127, 1, IR_TYPE_I8, &result)));
    // Result is masked to 8 bits
    REQUIRE(((result.value.i64 & 0xFF) == (128)));
    
    // i16
    REQUIRE((const_fold_int_binop(IR_ADD, 32767, 1, IR_TYPE_I16, &result)));
    REQUIRE(((result.value.i64 & 0xFFFF) == (32768)));
    
    // i64
    REQUIRE((const_fold_int_binop(IR_ADD, 1000000000000LL, 1, IR_TYPE_I64, &result)));
    REQUIRE(((result.value.i64) == (1000000000001LL)));
}

// ============================================================================
// Test: Floating-Point Arithmetic Folding
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "float_add") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_float_binop(IR_ADD, 3.5, 2.5, true, &result)));
    REQUIRE((std::fabs((result.value.f64) - (6.0)) <= 1e-6));
    
    REQUIRE((const_fold_float_binop(IR_ADD, -1.5, 1.5, true, &result)));
    REQUIRE((std::fabs((result.value.f64) - (0.0)) <= 1e-6));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "float_sub") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_float_binop(IR_SUB, 5.5, 2.5, true, &result)));
    REQUIRE((std::fabs((result.value.f64) - (3.0)) <= 1e-6));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "float_mul") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_float_binop(IR_MUL, 2.5, 4.0, true, &result)));
    REQUIRE((std::fabs((result.value.f64) - (10.0)) <= 1e-6));
    
    REQUIRE((const_fold_float_binop(IR_MUL, 0.0, 100.0, true, &result)));
    REQUIRE((std::fabs((result.value.f64) - (0.0)) <= 1e-6));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "float_div") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_float_binop(IR_DIV, 10.0, 2.0, true, &result)));
    REQUIRE((std::fabs((result.value.f64) - (5.0)) <= 1e-6));
    
    // Division by zero produces infinity (not error for floats)
    REQUIRE((const_fold_float_binop(IR_DIV, 1.0, 0.0, true, &result)));
    REQUIRE((isinf(result.value.f64)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "float_f32_precision") {
    ConstFoldResult result;
    
    // f32 should use float precision
    REQUIRE((const_fold_float_binop(IR_ADD, 0.1, 0.2, false, &result)));
    REQUIRE(((result.type) == (IR_TYPE_F32)));
}

// ============================================================================
// Test: Bitwise Operation Folding
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "bitwise_and") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_bitwise(IR_AND, 0xFF, 0x0F, 32, &result)));
    REQUIRE(((result.value.u64) == (0x0F)));
    
    REQUIRE((const_fold_bitwise(IR_AND, 0xAA, 0x55, 32, &result)));
    REQUIRE(((result.value.u64) == (0x00)));
    
    REQUIRE((const_fold_bitwise(IR_AND, 0xFF, 0xFF, 32, &result)));
    REQUIRE(((result.value.u64) == (0xFF)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "bitwise_or") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_bitwise(IR_OR, 0xF0, 0x0F, 32, &result)));
    REQUIRE(((result.value.u64) == (0xFF)));
    
    REQUIRE((const_fold_bitwise(IR_OR, 0, 0, 32, &result)));
    REQUIRE(((result.value.u64) == (0)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "bitwise_xor") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_bitwise(IR_XOR, 0xFF, 0x0F, 32, &result)));
    REQUIRE(((result.value.u64) == (0xF0)));
    
    // XOR with self = 0
    REQUIRE((const_fold_bitwise(IR_XOR, 42, 42, 32, &result)));
    REQUIRE(((result.value.u64) == (0)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "bitwise_shifts") {
    ConstFoldResult result;
    
    // Left shift
    REQUIRE((const_fold_bitwise(IR_SHL, 1, 4, 32, &result)));
    REQUIRE(((result.value.u64) == (16)));
    
    // Logical right shift
    REQUIRE((const_fold_bitwise(IR_SHR, 16, 2, 32, &result)));
    REQUIRE(((result.value.u64) == (4)));
    
    // Shift by >= bit width should be 0
    REQUIRE((const_fold_bitwise(IR_SHL, 1, 32, 32, &result)));
    REQUIRE(((result.value.u64) == (0)));
    
    REQUIRE((const_fold_bitwise(IR_SHR, 0xFFFFFFFF, 32, 32, &result)));
    REQUIRE(((result.value.u64) == (0)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "bitwise_arithmetic_shift") {
    ConstFoldResult result;
    
    // Arithmetic shift right on negative number (sign extended)
    // -8 in 8 bits is 0xF8 = 11111000
    // SAR by 2: 11111110 = 0xFE = -2 (sign extended to 64 bits)
    REQUIRE((const_fold_bitwise(IR_SAR, 0xF8, 2, 8, &result)));
    // The result is sign-extended from 8 bits
    // 0xF8 >> 2 = 0xFE in 8 bits, but as int64 after sign extend
}

// ============================================================================
// Test: Comparison Folding
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "comparison_eq") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_comparison(IR_CMP_EQ, 5, 5, true, &result)));
    REQUIRE((result.value.boolean));
    
    REQUIRE((const_fold_comparison(IR_CMP_EQ, 5, 6, true, &result)));
    REQUIRE((!(result.value.boolean)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "comparison_ne") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_comparison(IR_CMP_NE, 5, 6, true, &result)));
    REQUIRE((result.value.boolean));
    
    REQUIRE((const_fold_comparison(IR_CMP_NE, 5, 5, true, &result)));
    REQUIRE((!(result.value.boolean)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "comparison_lt_le") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_comparison(IR_CMP_LT, 3, 5, true, &result)));
    REQUIRE((result.value.boolean));
    
    REQUIRE((const_fold_comparison(IR_CMP_LT, 5, 5, true, &result)));
    REQUIRE((!(result.value.boolean)));
    
    REQUIRE((const_fold_comparison(IR_CMP_LE, 5, 5, true, &result)));
    REQUIRE((result.value.boolean));
    
    REQUIRE((const_fold_comparison(IR_CMP_LE, 6, 5, true, &result)));
    REQUIRE((!(result.value.boolean)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "comparison_gt_ge") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_comparison(IR_CMP_GT, 5, 3, true, &result)));
    REQUIRE((result.value.boolean));
    
    REQUIRE((const_fold_comparison(IR_CMP_GT, 5, 5, true, &result)));
    REQUIRE((!(result.value.boolean)));
    
    REQUIRE((const_fold_comparison(IR_CMP_GE, 5, 5, true, &result)));
    REQUIRE((result.value.boolean));
    
    REQUIRE((const_fold_comparison(IR_CMP_GE, 3, 5, true, &result)));
    REQUIRE((!(result.value.boolean)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "comparison_float") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_float_comparison(IR_CMP_EQ, 3.14, 3.14, &result)));
    REQUIRE((result.value.boolean));
    
    REQUIRE((const_fold_float_comparison(IR_CMP_LT, 2.5, 3.5, &result)));
    REQUIRE((result.value.boolean));
    
    REQUIRE((const_fold_float_comparison(IR_CMP_GT, 3.5, 2.5, &result)));
    REQUIRE((result.value.boolean));
}

// ============================================================================
// Test: Unary Operation Folding
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "unop_neg") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_int_unop(IR_NEG, 5, IR_TYPE_I32, &result)));
    // -5 in 32 bits
    REQUIRE((((int32_t)result.value.i64) == (-5)));
    
    REQUIRE((const_fold_int_unop(IR_NEG, -5, IR_TYPE_I32, &result)));
    // Input is -5 which is 0xFFFFFFFB in 32-bit, negating gives 5
    // But we pass -5 as int64, so it gets computed as 5
    REQUIRE((((int32_t)result.value.i64) == (5)));
    
    REQUIRE((const_fold_int_unop(IR_NEG, 0, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (0)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "unop_not") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_int_unop(IR_NOT, 0, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64 & 0xFFFFFFFF) == (0xFFFFFFFF)));
    
    REQUIRE((const_fold_int_unop(IR_NOT, 0xFF, IR_TYPE_I8, &result)));
    REQUIRE(((result.value.i64 & 0xFF) == (0)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "unop_logical_not") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_int_unop(IR_LOG_NOT, 0, IR_TYPE_I32, &result)));
    REQUIRE((result.value.boolean));
    
    REQUIRE((const_fold_int_unop(IR_LOG_NOT, 1, IR_TYPE_I32, &result)));
    REQUIRE((!(result.value.boolean)));
    
    REQUIRE((const_fold_int_unop(IR_LOG_NOT, 42, IR_TYPE_I32, &result)));
    REQUIRE((!(result.value.boolean)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "unop_float_neg") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_float_unop(IR_NEG, 3.14, true, &result)));
    REQUIRE((std::fabs((result.value.f64) - (-3.14)) <= 1e-6));
    
    REQUIRE((const_fold_float_unop(IR_NEG, -2.5, false, &result)));
    REQUIRE((std::fabs((result.value.f32) - (2.5)) <= 1e-6));
}

// ============================================================================
// Test: Type Conversion Folding
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "conv_trunc") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_trunc(0x12345678, IR_TYPE_I8, &result)));
    REQUIRE(((result.value.i64) == (0x78)));
    
    REQUIRE((const_fold_trunc(0x12345678, IR_TYPE_I16, &result)));
    REQUIRE(((result.value.i64) == (0x5678)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "conv_extend") {
    ConstFoldResult result;
    
    // Zero extend
    REQUIRE((const_fold_extend(0xFF, IR_TYPE_I8, IR_TYPE_I32, false, &result)));
    REQUIRE(((result.value.i64) == (0xFF)));
    
    // Sign extend negative
    REQUIRE((const_fold_extend(0x80, IR_TYPE_I8, IR_TYPE_I32, true, &result)));
    // 0x80 in i8 is -128, sign extended to 32 bits
    REQUIRE(((result.value.i64 & 0xFFFFFFFF) == (0xFFFFFF80)));
    
    // Sign extend positive
    REQUIRE((const_fold_extend(0x7F, IR_TYPE_I8, IR_TYPE_I32, true, &result)));
    REQUIRE(((result.value.i64) == (0x7F)));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "conv_itof") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_itof(42, true, IR_TYPE_F64, &result)));
    REQUIRE((std::fabs((result.value.f64) - (42.0)) <= 1e-6));
    
    REQUIRE((const_fold_itof(-10, true, IR_TYPE_F32, &result)));
    REQUIRE((std::fabs((result.value.f32) - (-10.0)) <= 1e-6));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "conv_ftoi") {
    ConstFoldResult result;
    
    REQUIRE((const_fold_ftoi(3.7, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64) == (3)));  // Truncates toward zero
    
    REQUIRE((const_fold_ftoi(-3.7, IR_TYPE_I32, &result)));
    // -3 in 32 bits
    REQUIRE((((int32_t)result.value.i64) == (-3)));  // Truncates toward zero
}

// ============================================================================
// Test: Value Utilities
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "value_is_constant") {
    IRValue* int_const = ir_value_create_const_int(42, IR_TYPE_I32);
    REQUIRE(((int_const) != nullptr));
    REQUIRE((const_fold_is_constant(int_const)));
    
    IRValue* float_const = ir_value_create_const_float(3.14, IR_TYPE_F64);
    REQUIRE(((float_const) != nullptr));
    REQUIRE((const_fold_is_constant(float_const)));
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* reg = ir_value_create_register(i32, "test");
    REQUIRE(((reg) != nullptr));
    REQUIRE((!(const_fold_is_constant(reg))));
    
    REQUIRE((!(const_fold_is_constant(nullptr))));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "value_get_int") {
    int64_t val;
    
    IRValue* c = ir_value_create_const_int(42, IR_TYPE_I32);
    REQUIRE((const_fold_get_int(c, &val)));
    REQUIRE(((val) == (42)));
    
    c = ir_value_create_const_int(-100, IR_TYPE_I64);
    REQUIRE((const_fold_get_int(c, &val)));
    REQUIRE(((val) == (-100)));
    
    // Float should fail
    c = ir_value_create_const_float(3.14, IR_TYPE_F64);
    REQUIRE((!(const_fold_get_int(c, &val))));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "value_get_float") {
    double val;
    
    IRValue* c = ir_value_create_const_float(3.14, IR_TYPE_F64);
    REQUIRE((const_fold_get_float(c, &val)));
    REQUIRE((std::fabs((val) - (3.14)) <= 1e-6));
    
    c = ir_value_create_const_float(2.5, IR_TYPE_F32);
    REQUIRE((const_fold_get_float(c, &val)));
    REQUIRE((std::fabs((val) - (2.5)) <= 1e-6));
    
    // Int should fail
    c = ir_value_create_const_int(42, IR_TYPE_I32);
    REQUIRE((!(const_fold_get_float(c, &val))));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "value_creation") {
    ConstFoldResult const result = {.is_valid = true, .type = IR_TYPE_I32, .value = {.i64 = 42}};

    IRValue* v = const_fold_result_to_value(&result);
    REQUIRE(((v) != nullptr));
    REQUIRE((const_fold_is_constant(v)));
    
    int64_t val;
    REQUIRE((const_fold_get_int(v, &val)));
    REQUIRE(((val) == (42)));
}

// ============================================================================
// Test: Instruction Folding Integration
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "instruction_foldable") {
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
    
    REQUIRE((const_fold_is_foldable(add)));
    
    // Try to fold
    IRValue* folded = nullptr;
    REQUIRE((const_fold_instruction(add, nullptr, &folded)));
    REQUIRE(((folded) != nullptr));
    
    int64_t val;
    REQUIRE((const_fold_get_int(folded, &val)));
    REQUIRE(((val) == (8)));
    
    cleanup_module();
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "instruction_not_foldable") {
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
    
    REQUIRE((!(const_fold_is_foldable(add))));
    
    IRValue* folded = nullptr;
    REQUIRE((!(const_fold_instruction(add, nullptr, &folded))));
    
    cleanup_module();
}

// ============================================================================
// Test: Full Function Folding
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "function_fold_chain") {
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

    REQUIRE((changed));
    REQUIRE((stats.instructions_folded > 0));
    
    cleanup_module();
}

// ============================================================================
// Test: Module-Level Folding
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "module_fold") {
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

    REQUIRE((changed));
    REQUIRE(((stats.instructions_folded) == (2)));
    
    cleanup_module();
}

// ============================================================================
// Test: Iterative Folding
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "iterative_fold") {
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
    REQUIRE((iters >= 1));
    REQUIRE((iters <= 10));
    
    cleanup_module();
}

// ============================================================================
// Test: Edge Cases
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "edge_null_inputs") {
    ConstFoldResult result;
    
    // nullptr inputs should not crash
    REQUIRE((!(const_fold_int_binop(IR_ADD, 0, 0, IR_TYPE_I32, nullptr))));
    REQUIRE((!(const_fold_float_binop(IR_ADD, 0, 0, true, nullptr))));
    REQUIRE((!(const_fold_comparison(IR_CMP_EQ, 0, 0, true, nullptr))));
    REQUIRE((!(const_fold_int_unop(IR_NEG, 0, IR_TYPE_I32, nullptr))));
    REQUIRE((!(const_fold_bitwise(IR_AND, 0, 0, 32, nullptr))));
    
    // nullptr function
    REQUIRE((!(const_fold_function(nullptr, nullptr, nullptr))));
    REQUIRE((!(const_fold_module(nullptr, nullptr, nullptr))));
    REQUIRE(((const_fold_iterative(nullptr, nullptr, 10)) == (0)));
    
    // Invalid result check
    result.is_valid = false;
    IRValue const* v = const_fold_result_to_value(&result);
    REQUIRE(((v) == nullptr));
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "edge_overflow") {
    ConstFoldResult result;
    
    // Integer overflow wraps (modular arithmetic)
    // INT32_MAX + 1 in 32 bits
    REQUIRE((const_fold_int_binop(IR_ADD, 2147483647LL, 1, IR_TYPE_I32, &result)));
    // Result wraps to negative
    REQUIRE(((result.value.i64 & 0xFFFFFFFF) == (0x80000000)));
    
    // Multiplication overflow
    REQUIRE((const_fold_int_binop(IR_MUL, 0x10000, 0x10000, IR_TYPE_I32, &result)));
    REQUIRE(((result.value.i64 & 0xFFFFFFFF) == (0)));  // Overflows to 0
}

TEST_CASE_FIXTURE(ConstantFoldFixture, "edge_special_float") {
    ConstFoldResult result;
    
    // Infinity
    REQUIRE((const_fold_float_binop(IR_DIV, 1.0, 0.0, true, &result)));
    REQUIRE((isinf(result.value.f64)));
    
    // Negative infinity
    REQUIRE((const_fold_float_binop(IR_DIV, -1.0, 0.0, true, &result)));
    REQUIRE((isinf(result.value.f64)));
    REQUIRE((result.value.f64 < 0));
}

// ============================================================================
// Test: Verification
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "verify_binop") {
    ConstFoldResult ops[2] = {
        { .is_valid = true, .type = IR_TYPE_I32, .value = { .i64 = 10 } },
        { .is_valid = true, .type = IR_TYPE_I32, .value = { .i64 = 5 } }
    };
    
    ConstFoldResult expected = {
        .is_valid = true,
        .type = IR_TYPE_I32,
        .value = { .i64 = 15 }
    };
    
    REQUIRE((const_fold_verify(IR_ADD, ops, 2, &expected)));
    
    expected.value.i64 = 16;  // Wrong result
    REQUIRE((!(const_fold_verify(IR_ADD, ops, 2, &expected))));
}

// ============================================================================
// Test: Statistics Printing
// ============================================================================

TEST_CASE_FIXTURE(ConstantFoldFixture, "stats_print") {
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


} // namespace
