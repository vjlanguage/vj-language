/**
 * @file strength_reduce_test.cpp
 * @brief Tests for strength reduction.
 */

#include <doctest/doctest.h>

#include <cstdlib>
#ifndef _WIN32
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#endif

#include "vj/ir.hpp"
#include "vj/strength_reduce.hpp"

static IRModule* g_module = nullptr;

static IRType* get_i32(void) {
    return ir_type_create_primitive(IR_TYPE_I32);
}

static IRValue* create_const(int value) {
    return ir_value_create_const_int(value, IR_TYPE_I32);
}

static IRValue* create_reg(const char* name) {
    return ir_value_create_register(get_i32(), name);
}

static void setup_module(void) {
    g_module = ir_module_create("test_strength_reduce");
    REQUIRE(((g_module) != nullptr));
}

static void cleanup_module(void) {
    if (g_module) {
        ir_module_destroy(g_module);
        g_module = nullptr;
    }
}

#ifndef _WIN32
class StrengthReduceTestTimeout {
public:
    StrengthReduceTestTimeout() : watchdog_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        changed_.wait_for(lock, stop, std::chrono::seconds(5), [] { return false; });
        if (!stop.stop_requested()) std::_Exit(124);
    }) {}

    ~StrengthReduceTestTimeout() {
        watchdog_.request_stop();
        changed_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::jthread watchdog_;
};
#endif

struct StrengthReduceTestFixture {
#ifndef _WIN32
    StrengthReduceTestTimeout timeout;
#endif
    ~StrengthReduceTestFixture() { cleanup_module(); }
};

// ============================================================================
// Configuration Tests
// ============================================================================

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "default_config") {
    StrengthReduceConfig const config = strength_reduce_default_config();

    REQUIRE((config.reduce_multiply));
    REQUIRE((config.reduce_divide));
    REQUIRE((config.reduce_modulo));
    REQUIRE((!(config.reduce_induction)));
    REQUIRE((static_cast<long long>(config.max_shift_sequence) == static_cast<long long>(3)));
    REQUIRE((static_cast<long long>(config.max_iterations) == static_cast<long long>(10)));
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "aggressive_config") {
    StrengthReduceConfig const config = strength_reduce_aggressive_config();

    REQUIRE((config.reduce_multiply));
    REQUIRE((config.reduce_divide));
    REQUIRE((config.reduce_modulo));
    REQUIRE((config.reduce_induction));
    REQUIRE((static_cast<long long>(config.max_shift_sequence) == static_cast<long long>(5)));
    REQUIRE((static_cast<long long>(config.max_iterations) == static_cast<long long>(100)));
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "is_power_of_two") {
    IRValue* v1 = create_const(1);
    IRValue* v2 = create_const(2);
    IRValue* v4 = create_const(4);
    IRValue* v8 = create_const(8);
    IRValue* v16 = create_const(16);
    IRValue* v3 = create_const(3);
    IRValue* v0 = create_const(0);
    
    REQUIRE((static_cast<long long>(sr_is_power_of_two(v1)) == static_cast<long long>(0)));   // 2^0 = 1
    REQUIRE((static_cast<long long>(sr_is_power_of_two(v2)) == static_cast<long long>(1)));   // 2^1 = 2
    REQUIRE((static_cast<long long>(sr_is_power_of_two(v4)) == static_cast<long long>(2)));   // 2^2 = 4
    REQUIRE((static_cast<long long>(sr_is_power_of_two(v8)) == static_cast<long long>(3)));   // 2^3 = 8
    REQUIRE((static_cast<long long>(sr_is_power_of_two(v16)) == static_cast<long long>(4)));  // 2^4 = 16
    REQUIRE((static_cast<long long>(sr_is_power_of_two(v3)) == static_cast<long long>(-1)));  // Not power of 2
    REQUIRE((static_cast<long long>(sr_is_power_of_two(v0)) == static_cast<long long>(-1)));  // Not power of 2
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "get_shift_amount") {
    REQUIRE((static_cast<long long>(sr_get_shift_amount(1)) == static_cast<long long>(0)));
    REQUIRE((static_cast<long long>(sr_get_shift_amount(2)) == static_cast<long long>(1)));
    REQUIRE((static_cast<long long>(sr_get_shift_amount(4)) == static_cast<long long>(2)));
    REQUIRE((static_cast<long long>(sr_get_shift_amount(8)) == static_cast<long long>(3)));
    REQUIRE((static_cast<long long>(sr_get_shift_amount(16)) == static_cast<long long>(4)));
    REQUIRE((static_cast<long long>(sr_get_shift_amount(32)) == static_cast<long long>(5)));
    REQUIRE((static_cast<long long>(sr_get_shift_amount(3)) == static_cast<long long>(-1)));
    REQUIRE((static_cast<long long>(sr_get_shift_amount(0)) == static_cast<long long>(-1)));
    REQUIRE((static_cast<long long>(sr_get_shift_amount(-1)) == static_cast<long long>(-1)));
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "can_reduce_multiply") {
    // Powers of 2 (1 operation)
    REQUIRE((sr_can_reduce_multiply(2, 1)));
    REQUIRE((sr_can_reduce_multiply(4, 1)));
    REQUIRE((sr_can_reduce_multiply(8, 1)));
    
    // 2^n + 1 (2 operations)
    REQUIRE((sr_can_reduce_multiply(3, 2)));   // 2 + 1 = 3
    REQUIRE((sr_can_reduce_multiply(5, 2)));   // 4 + 1 = 5
    REQUIRE((sr_can_reduce_multiply(9, 2)));   // 8 + 1 = 9
    
    // 2^n - 1 (2 operations)
    REQUIRE((sr_can_reduce_multiply(7, 2)));   // 8 - 1 = 7
    REQUIRE((sr_can_reduce_multiply(15, 2)));  // 16 - 1 = 15
    
    // Invalid
    REQUIRE((!(sr_can_reduce_multiply(0, 3))));
    REQUIRE((!(sr_can_reduce_multiply(-1, 3))));
}

// ============================================================================
// Multiply Reduction Tests
// ============================================================================

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_mul_power_of_2") {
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

    REQUIRE((result.reduced));
    REQUIRE(((result.replacement) != nullptr));
    REQUIRE((static_cast<long long>(result.replacement->opcode) == static_cast<long long>(IR_SHL)));
    
    cleanup_module();
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_mul_power_of_2_plus_1") {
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

    REQUIRE((result.reduced));
    REQUIRE(((result.replacement) != nullptr));
    REQUIRE(((result.replacement_end) != nullptr));
    REQUIRE((static_cast<long long>(result.replacement->opcode) == static_cast<long long>(IR_SHL)));
    REQUIRE((static_cast<long long>(result.replacement_end->opcode) == static_cast<long long>(IR_ADD)));
    
    cleanup_module();
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_mul_power_of_2_minus_1") {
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

    REQUIRE((result.reduced));
    REQUIRE(((result.replacement) != nullptr));
    REQUIRE(((result.replacement_end) != nullptr));
    REQUIRE((static_cast<long long>(result.replacement->opcode) == static_cast<long long>(IR_SHL)));
    REQUIRE((static_cast<long long>(result.replacement_end->opcode) == static_cast<long long>(IR_SUB)));
    
    cleanup_module();
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_mul_no_reduction") {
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

    REQUIRE((!(result.reduced)));
    
    cleanup_module();
}

// ============================================================================
// Divide Reduction Tests
// ============================================================================

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_div_power_of_2") {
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

    REQUIRE((result.reduced));
    REQUIRE(((result.replacement) != nullptr));
    REQUIRE((static_cast<long long>(result.replacement->opcode) == static_cast<long long>(IR_SHR)));
    
    cleanup_module();
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_div_non_power_of_2") {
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

    REQUIRE((!(result.reduced)));
    
    cleanup_module();
}

// ============================================================================
// Modulo Reduction Tests
// ============================================================================

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_mod_power_of_2") {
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

    REQUIRE((result.reduced));
    REQUIRE(((result.replacement) != nullptr));
    REQUIRE((static_cast<long long>(result.replacement->opcode) == static_cast<long long>(IR_AND)));
    
    cleanup_module();
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_mod_non_power_of_2") {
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

    REQUIRE((!(result.reduced)));
    
    cleanup_module();
}

// ============================================================================
// Function/Module Level Tests
// ============================================================================

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_function_null") {
    REQUIRE((!(strength_reduce_function(nullptr, nullptr, nullptr))));
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_module_null") {
    REQUIRE((!(strength_reduce_module(nullptr, nullptr, nullptr))));
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "reduce_function_simple") {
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

    REQUIRE((changed));
    REQUIRE((stats.total_reduced > 0));
    
    cleanup_module();
}

// ============================================================================
// Debug Output Tests
// ============================================================================

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "print_stats_null") {
    strength_reduce_print_stats(nullptr);  // Should not crash
}

TEST_CASE_FIXTURE(StrengthReduceTestFixture, "print_stats") {
    StrengthReduceStats const stats = {.mul_to_shift = 5,
                                       .mul_expanded = 2,
                                       .div_to_shift = 3,
                                       .mod_to_and = 4,
                                       .induction_reduced = 0,
                                       .total_reduced = 14,
                                       .iterations_used = 2};
    strength_reduce_print_stats(&stats);  // Should print stats
}

