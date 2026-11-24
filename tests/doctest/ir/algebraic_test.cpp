/**
 * @file algebraic_test.cpp
 * @brief Tests for Algebraic Simplifications
 */

// Keep each isolated algebraic case bounded by the suite's five-second limit.

#include <doctest/doctest.h>

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

#include "vj/ir.hpp"
#include "vj/algebraic.hpp"


class AlgebraicTestTimeout {
public:
    AlgebraicTestTimeout() : watchdog_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        changed_.wait_for(lock, stop, std::chrono::seconds(5), [] { return false; });
        if (!stop.stop_requested()) std::_Exit(124);
    }) {}

    ~AlgebraicTestTimeout() {
        watchdog_.request_stop();
        changed_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::jthread watchdog_;
};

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

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "default_config") {
    AlgebraicConfig const config = algebraic_default_config();

    REQUIRE((config.enable_identity));
    REQUIRE((config.enable_zero));
    REQUIRE((config.enable_strength));
    REQUIRE((config.enable_boolean));
    REQUIRE((config.enable_comparison));
    REQUIRE(((config.max_iterations) == (10)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "aggressive_config") {
    AlgebraicConfig const config = algebraic_aggressive_config();

    REQUIRE((config.enable_identity));
    REQUIRE((config.enable_zero));
    REQUIRE((config.enable_strength));
    REQUIRE((config.enable_boolean));
    REQUIRE((config.enable_comparison));
    REQUIRE(((config.max_iterations) == (100)));
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "is_constant_zero") {
    IRValue* zero = create_const(0);
    IRValue* one = create_const(1);
    IRValue* reg = create_reg("x");
    
    REQUIRE((is_constant_zero(zero)));
    REQUIRE((!(is_constant_zero(one))));
    REQUIRE((!(is_constant_zero(reg))));
    REQUIRE((!(is_constant_zero(nullptr))));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "is_constant_one") {
    IRValue* zero = create_const(0);
    IRValue* one = create_const(1);
    IRValue* two = create_const(2);
    
    REQUIRE((!(is_constant_one(zero))));
    REQUIRE((is_constant_one(one)));
    REQUIRE((!(is_constant_one(two))));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "is_power_of_two") {
    IRValue* v1 = create_const(1);
    IRValue* v2 = create_const(2);
    IRValue* v4 = create_const(4);
    IRValue* v8 = create_const(8);
    IRValue* v3 = create_const(3);
    IRValue* v0 = create_const(0);
    
    REQUIRE(((is_power_of_two(v1)) == (0)));  // 2^0 = 1
    REQUIRE(((is_power_of_two(v2)) == (1)));  // 2^1 = 2
    REQUIRE(((is_power_of_two(v4)) == (2)));  // 2^2 = 4
    REQUIRE(((is_power_of_two(v8)) == (3)));  // 2^3 = 8
    REQUIRE(((is_power_of_two(v3)) == (-1))); // Not power of 2
    REQUIRE(((is_power_of_two(v0)) == (-1))); // Not power of 2
}

// ============================================================================
// Add Simplification Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_add_x_plus_0") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ir_inst_add_operand(add, x);
    ir_inst_add_operand(add, zero);

    SimplifyResult const result = simplify_add(add);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_add_0_plus_x") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ir_inst_add_operand(add, zero);
    ir_inst_add_operand(add, x);

    SimplifyResult const result = simplify_add(add);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_add_no_simplify") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* y = create_reg("y");
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ir_inst_add_operand(add, x);
    ir_inst_add_operand(add, y);

    SimplifyResult const result = simplify_add(add);

    REQUIRE((!(result.simplified)));
}

// ============================================================================
// Sub Simplification Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_sub_x_minus_0") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* sub = ir_inst_create(IR_SUB, i32);
    ir_inst_add_operand(sub, x);
    ir_inst_add_operand(sub, zero);

    SimplifyResult const result = simplify_sub(sub);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_sub_x_minus_x") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* sub = ir_inst_create(IR_SUB, i32);
    ir_inst_add_operand(sub, x);
    ir_inst_add_operand(sub, x);

    SimplifyResult const result = simplify_sub(sub);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) != nullptr));
    REQUIRE((is_constant_zero(result.replacement)));
}

// ============================================================================
// Mul Simplification Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_mul_x_times_0") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    ir_inst_add_operand(mul, x);
    ir_inst_add_operand(mul, zero);

    SimplifyResult const result = simplify_mul(mul);

    REQUIRE((result.simplified));
    REQUIRE((is_constant_zero(result.replacement)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_mul_x_times_1") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* one = create_const(1);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    ir_inst_add_operand(mul, x);
    ir_inst_add_operand(mul, one);

    SimplifyResult const result = simplify_mul(mul);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_mul_1_times_x") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* one = create_const(1);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    ir_inst_add_operand(mul, one);
    ir_inst_add_operand(mul, x);

    SimplifyResult const result = simplify_mul(mul);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

// ============================================================================
// Div Simplification Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_div_x_div_1") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* one = create_const(1);
    
    IRInstruction* div = ir_inst_create(IR_DIV, i32);
    ir_inst_add_operand(div, x);
    ir_inst_add_operand(div, one);

    SimplifyResult const result = simplify_div(div);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_div_0_div_x") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* div = ir_inst_create(IR_DIV, i32);
    ir_inst_add_operand(div, zero);
    ir_inst_add_operand(div, x);

    SimplifyResult const result = simplify_div(div);

    REQUIRE((result.simplified));
    REQUIRE((is_constant_zero(result.replacement)));
}

// ============================================================================
// And Simplification Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_and_x_and_0") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* and_inst = ir_inst_create(IR_AND, i32);
    ir_inst_add_operand(and_inst, x);
    ir_inst_add_operand(and_inst, zero);

    SimplifyResult const result = simplify_and(and_inst);

    REQUIRE((result.simplified));
    REQUIRE((is_constant_zero(result.replacement)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_and_x_and_x") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* and_inst = ir_inst_create(IR_AND, i32);
    ir_inst_add_operand(and_inst, x);
    ir_inst_add_operand(and_inst, x);

    SimplifyResult const result = simplify_and(and_inst);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

// ============================================================================
// Or Simplification Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_or_x_or_0") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* or_inst = ir_inst_create(IR_OR, i32);
    ir_inst_add_operand(or_inst, x);
    ir_inst_add_operand(or_inst, zero);

    SimplifyResult const result = simplify_or(or_inst);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_or_x_or_x") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* or_inst = ir_inst_create(IR_OR, i32);
    ir_inst_add_operand(or_inst, x);
    ir_inst_add_operand(or_inst, x);

    SimplifyResult const result = simplify_or(or_inst);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

// ============================================================================
// Xor Simplification Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_xor_x_xor_0") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* xor_inst = ir_inst_create(IR_XOR, i32);
    ir_inst_add_operand(xor_inst, x);
    ir_inst_add_operand(xor_inst, zero);

    SimplifyResult const result = simplify_xor(xor_inst);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_xor_x_xor_x") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* xor_inst = ir_inst_create(IR_XOR, i32);
    ir_inst_add_operand(xor_inst, x);
    ir_inst_add_operand(xor_inst, x);

    SimplifyResult const result = simplify_xor(xor_inst);

    REQUIRE((result.simplified));
    REQUIRE((is_constant_zero(result.replacement)));
}

// ============================================================================
// Shift Simplification Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_shl_x_shl_0") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* shl = ir_inst_create(IR_SHL, i32);
    ir_inst_add_operand(shl, x);
    ir_inst_add_operand(shl, zero);

    SimplifyResult const result = simplify_shl(shl);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_shr_x_shr_0") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    IRValue* zero = create_const(0);
    
    IRInstruction* shr = ir_inst_create(IR_SHR, i32);
    ir_inst_add_operand(shr, x);
    ir_inst_add_operand(shr, zero);

    SimplifyResult const result = simplify_shr(shr);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) == (x)));
}

// ============================================================================
// Comparison Simplification Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_cmp_x_eq_x") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* cmp = ir_inst_create(IR_CMP_EQ, i32);
    ir_inst_add_operand(cmp, x);
    ir_inst_add_operand(cmp, x);

    SimplifyResult const result = simplify_cmp(cmp);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) != nullptr));
    REQUIRE((is_constant_one(result.replacement)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_cmp_x_ne_x") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* cmp = ir_inst_create(IR_CMP_NE, i32);
    ir_inst_add_operand(cmp, x);
    ir_inst_add_operand(cmp, x);

    SimplifyResult const result = simplify_cmp(cmp);

    REQUIRE((result.simplified));
    REQUIRE(((result.replacement) != nullptr));
    REQUIRE((is_constant_zero(result.replacement)));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_cmp_x_lt_x") {
    IRType* i32 = get_i32();
    IRValue* x = create_reg("x");
    
    IRInstruction* cmp = ir_inst_create(IR_CMP_LT, i32);
    ir_inst_add_operand(cmp, x);
    ir_inst_add_operand(cmp, x);

    SimplifyResult const result = simplify_cmp(cmp);

    REQUIRE((result.simplified));
    REQUIRE((is_constant_zero(result.replacement)));
}

// ============================================================================
// Function Level Tests
// ============================================================================

static IRModule* g_module = nullptr;

static void setup_module(void) {
    g_module = ir_module_create("test_algebraic");
    REQUIRE(((g_module) != nullptr));
}

static void cleanup_module(void) {
    if (g_module) {
        ir_module_destroy(g_module);
        g_module = nullptr;
    }
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_function_null") {
    REQUIRE((!(algebraic_simplify_function(nullptr, nullptr, nullptr))));
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_function_simple") {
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

    REQUIRE((changed));
    REQUIRE((stats.total_simplified > 0));
    
    cleanup_module();
}

// ============================================================================
// Module Level Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "simplify_module_null") {
    REQUIRE((!(algebraic_simplify_module(nullptr, nullptr, nullptr))));
}

// ============================================================================
// Debug Output Tests
// ============================================================================

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "print_stats_null") {
    algebraic_print_stats(nullptr);  // Should not crash
}

TEST_CASE_FIXTURE(AlgebraicTestTimeout, "print_stats") {
    AlgebraicStats const stats = {.identity_simplified = 5,
                                  .zero_simplified = 3,
                                  .strength_reduced = 2,
                                  .boolean_simplified = 1,
                                  .comparison_simplified = 4,
                                  .total_simplified = 15,
                                  .iterations_used = 2};
    algebraic_print_stats(&stats);  // Should print stats
}

