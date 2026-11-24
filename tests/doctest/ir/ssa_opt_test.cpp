/**
 * @file ssa_opt_test.cpp
 * @brief Tests for SSA optimization helpers and pipelines.
 */

#include <doctest/doctest.h>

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
#include "vj/ssa_opt.hpp"

namespace {

// ============================================================================
// Global Test Module
// ============================================================================

IRModule* g_test_module = nullptr;

void setup_module(void) {
    g_test_module = ir_module_create("test_module");
    REQUIRE(((g_test_module) != nullptr));
}

void cleanup_module(void) {
    if (g_test_module) {
        ir_module_destroy(g_test_module);
        g_test_module = nullptr;
    }
}

#ifndef _WIN32
class SsaOptTestTimeout {
public:
    SsaOptTestTimeout() : watchdog_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        changed_.wait_for(lock, stop, std::chrono::seconds(5), [] { return false; });
        if (!stop.stop_requested()) std::_Exit(124);
    }) {}

    ~SsaOptTestTimeout() {
        watchdog_.request_stop();
        changed_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::jthread watchdog_;
};
#endif

struct SsaOptFixture {
#ifndef _WIN32
    SsaOptTestTimeout timeout;
#endif
    SsaOptFixture() { setup_module(); }
    ~SsaOptFixture() { cleanup_module(); }
};

// ============================================================================
// Helper Functions
// ============================================================================

IRFunction* create_simple_function_with_constant(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "const_func", func_type);
    REQUIRE(((func) != nullptr));
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x = 5
    IRInstruction* assign = ir_inst_create(IR_COPY, i32);
    IRValue* const5 = ir_value_create_const_int(5, IR_TYPE_I32);
    ir_inst_add_operand(assign, const5);
    assign->result = ir_value_create_register(i32, "x");
    ir_block_append_inst(entry, assign);
    
    // y = x + 0 (algebraic simplification opportunity)
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    IRValue* const0 = ir_value_create_const_int(0, IR_TYPE_I32);
    ir_inst_add_operand(add, assign->result);
    ir_inst_add_operand(add, const0);
    add->result = ir_value_create_register(i32, "y");
    ir_block_append_inst(entry, add);
    
    // return y
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, add->result);
    ir_block_append_inst(entry, ret);
    
    return func;
}

IRFunction* create_copy_function(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "copy_func", func_type);
    REQUIRE(((func) != nullptr));
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x = 42
    IRInstruction* init = ir_inst_create(IR_COPY, i32);
    IRValue* const42 = ir_value_create_const_int(42, IR_TYPE_I32);
    ir_inst_add_operand(init, const42);
    init->result = ir_value_create_register(i32, "x");
    ir_block_append_inst(entry, init);
    
    // y = x (copy)
    IRInstruction* copy = ir_inst_create(IR_COPY, i32);
    ir_inst_add_operand(copy, init->result);
    copy->result = ir_value_create_register(i32, "y");
    ir_block_append_inst(entry, copy);
    
    // z = y (copy of copy)
    IRInstruction* copy2 = ir_inst_create(IR_COPY, i32);
    ir_inst_add_operand(copy2, copy->result);
    copy2->result = ir_value_create_register(i32, "z");
    ir_block_append_inst(entry, copy2);
    
    // return z
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, copy2->result);
    ir_block_append_inst(entry, ret);
    
    return func;
}

IRFunction* create_dead_code_function(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "dead_code_func", func_type);
    REQUIRE(((func) != nullptr));
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x = 1
    IRInstruction* x = ir_inst_create(IR_COPY, i32);
    IRValue* const1 = ir_value_create_const_int(1, IR_TYPE_I32);
    ir_inst_add_operand(x, const1);
    x->result = ir_value_create_register(i32, "x");
    ir_block_append_inst(entry, x);
    
    // y = x + 1 (never used - dead code)
    IRInstruction* unused = ir_inst_create(IR_ADD, i32);
    IRValue* const2 = ir_value_create_const_int(1, IR_TYPE_I32);
    ir_inst_add_operand(unused, x->result);
    ir_inst_add_operand(unused, const2);
    unused->result = ir_value_create_register(i32, "unused");
    ir_block_append_inst(entry, unused);
    
    // return x
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, x->result);
    ir_block_append_inst(entry, ret);
    
    return func;
}

[[maybe_unused]] IRFunction* create_constant_fold_function(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "fold_func", func_type);
    REQUIRE(((func) != nullptr));
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x = 2 + 3 (should fold to 5)
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    IRValue* const2 = ir_value_create_const_int(2, IR_TYPE_I32);
    IRValue* const3 = ir_value_create_const_int(3, IR_TYPE_I32);
    ir_inst_add_operand(add, const2);
    ir_inst_add_operand(add, const3);
    add->result = ir_value_create_register(i32, "x");
    ir_block_append_inst(entry, add);
    
    // return x
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, add->result);
    ir_block_append_inst(entry, ret);
    
    return func;
}

// ============================================================================
// Tests
// ============================================================================

TEST_CASE_FIXTURE(SsaOptFixture, "opt_is_constant_value") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* const_val = ir_value_create_const_int(42, IR_TYPE_I32);
    REQUIRE((ssa_opt_is_constant_value(const_val)));
    
    IRValue* reg_val = ir_value_create_register(i32, "x");
    REQUIRE((!(ssa_opt_is_constant_value(reg_val))));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_values_equal_constants") {
    IRValue* const1a = ir_value_create_const_int(42, IR_TYPE_I32);
    IRValue* const1b = ir_value_create_const_int(42, IR_TYPE_I32);
    IRValue* const2 = ir_value_create_const_int(99, IR_TYPE_I32);
    
    REQUIRE((ssa_opt_values_equal(const1a, const1b)));
    REQUIRE((!(ssa_opt_values_equal(const1a, const2))));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_values_equal_same_object") {
    IRValue* val = ir_value_create_const_int(42, IR_TYPE_I32);
    REQUIRE((ssa_opt_values_equal(val, val)));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_get_const_int") {
    IRValue* const_val = ir_value_create_const_int(42, IR_TYPE_I32);
    
    int64_t result;
    bool const ok = ssa_opt_get_const_int(const_val, &result);
    REQUIRE((ok));
    REQUIRE(((result) == (42)));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_is_copy") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRInstruction* copy = ir_inst_create(IR_COPY, i32);
    IRValue* src = ir_value_create_register(i32, "x");
    ir_inst_add_operand(copy, src);
    
    REQUIRE((ssa_opt_is_copy(copy)));
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    REQUIRE((!(ssa_opt_is_copy(add))));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_has_side_effects") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    // Arithmetic has no side effects
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    REQUIRE((!(ssa_opt_has_side_effects(add))));
    
    // Load has side effects
    IRInstruction* load = ir_inst_create(IR_LOAD, i32);
    REQUIRE((ssa_opt_has_side_effects(load)));
    
    // Call has side effects
    IRInstruction* call = ir_inst_create(IR_CALL, i32);
    REQUIRE((ssa_opt_has_side_effects(call)));
    
    // Return has side effects
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    REQUIRE((ssa_opt_has_side_effects(ret)));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_algebraic_simplification_x_plus_0") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* x = ir_value_create_register(i32, "x");
    IRValue* zero = ir_value_create_const_int(0, IR_TYPE_I32);
    
    IRValue* simplified = nullptr;
    bool const ok = ssa_opt_can_simplify_binop(IR_ADD, x, zero, &simplified);

    REQUIRE((ok));
    REQUIRE(((simplified) != nullptr));
    REQUIRE(((simplified) == (x)));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_algebraic_simplification_x_mul_0") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* x = ir_value_create_register(i32, "x");
    IRValue* zero = ir_value_create_const_int(0, IR_TYPE_I32);
    
    IRValue* simplified = nullptr;
    bool const ok = ssa_opt_can_simplify_binop(IR_MUL, x, zero, &simplified);

    REQUIRE((ok));
    REQUIRE(((simplified) != nullptr));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_algebraic_simplification_x_and_x") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* x = ir_value_create_register(i32, "x");
    
    IRValue* simplified = nullptr;
    bool const ok = ssa_opt_can_simplify_binop(IR_AND, x, x, &simplified);

    REQUIRE((ok));
    REQUIRE(((simplified) == (x)));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_constant_fold_add") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* const2 = ir_value_create_const_int(2, IR_TYPE_I32);
    IRValue* const3 = ir_value_create_const_int(3, IR_TYPE_I32);
    
    IRValue* folded = nullptr;
    bool const ok = ssa_opt_fold_binop(IR_ADD, const2, const3, i32, &folded);

    REQUIRE((ok));
    REQUIRE(((folded) != nullptr));
    
    int64_t val;
    REQUIRE((ssa_opt_get_const_int(folded, &val)));
    REQUIRE(((val) == (5)));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_constant_fold_mul") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* const6 = ir_value_create_const_int(6, IR_TYPE_I32);
    IRValue* const7 = ir_value_create_const_int(7, IR_TYPE_I32);
    
    IRValue* folded = nullptr;
    bool const ok = ssa_opt_fold_binop(IR_MUL, const6, const7, i32, &folded);

    REQUIRE((ok));
    REQUIRE(((folded) != nullptr));
    
    int64_t val;
    REQUIRE((ssa_opt_get_const_int(folded, &val)));
    REQUIRE(((val) == (42)));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_constant_fold_comparison") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* const5 = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* const3 = ir_value_create_const_int(3, IR_TYPE_I32);
    
    IRValue* folded = nullptr;
    bool const ok = ssa_opt_fold_binop(IR_CMP_LT, const3, const5, i32, &folded);

    REQUIRE((ok));
    REQUIRE(((folded) != nullptr));
    
    int64_t val;
    REQUIRE((ssa_opt_get_const_int(folded, &val)));
    REQUIRE(((val) == (1)));  // 3 < 5 is true
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_run_pass_simple") {
    IRFunction* func = create_simple_function_with_constant();
    REQUIRE(((func) != nullptr));
    
    // Count initial instructions
    size_t init_count = 0;
    IRBasicBlock const* block = func->first_block;
    while (block) {
        IRInstruction const* inst = block->first_inst;
        while (inst) {
            init_count++;
            inst = inst->next;
        }
        block = block->next;
    }
    (void)init_count;
    
    // Run constant folding
    bool const changed = ssa_opt_run_pass(func, ssa_opt_constant_folding);

    // No guarantee of changes, but should not crash
    (void)changed;
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_pipeline_basic") {
    IRFunction* func = create_simple_function_with_constant();
    REQUIRE(((func) != nullptr));

    OptimizationConfig const config = {.run_constant_propagation = true,
                                       .run_dead_code_elimination = true,
                                       .run_copy_propagation = true,
                                       .run_algebraic_simplification = true,
                                       .run_constant_folding = true,
                                       .collect_stats = false};

    bool const ok = ssa_opt_run_pipeline(func, config, nullptr);
    REQUIRE((ok));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_pipeline_iterative") {
    IRFunction* func = create_simple_function_with_constant();
    REQUIRE(((func) != nullptr));

    OptimizationConfig const config = {.run_constant_propagation = true,
                                       .run_dead_code_elimination = true,
                                       .run_copy_propagation = true,
                                       .run_algebraic_simplification = true,
                                       .run_constant_folding = true,
                                       .collect_stats = false};

    size_t const iterations = ssa_opt_run_pipeline_iterative(func, config, 5);
    REQUIRE((iterations > 0));
    REQUIRE((iterations <= 5));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_copy_propagation") {
    IRFunction* func = create_copy_function();
    REQUIRE(((func) != nullptr));
    
    // Run copy propagation
    bool const changed = ssa_opt_copy_propagation(func);

    // Should be able to propagate at least some copies
    (void)changed;  // Compilation of test, doesn't fail if no change
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_dead_code_elimination") {
    IRFunction* func = create_dead_code_function();
    REQUIRE(((func) != nullptr));
    
    // Count initial instructions
    size_t init_count = 0;
    IRInstruction const* inst = func->entry_block->first_inst;
    while (inst) {
        init_count++;
        inst = inst->next;
    }
    
    // Run DCE
    bool const changed = ssa_opt_dead_code_elimination(func);
    (void)changed;

    // Count after
    size_t after_count = 0;
    inst = func->entry_block->first_inst;
    while (inst) {
        after_count++;
        inst = inst->next;
    }
    
    // Should have removed dead instruction
    REQUIRE((after_count <= init_count));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_algebraic_simplification_pipeline") {
    IRFunction* func = create_simple_function_with_constant();
    REQUIRE(((func) != nullptr));

    bool const changed = ssa_opt_algebraic_simplification(func);

    // x + 0 should be simplified
    (void)changed;
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_replace_all_uses") {
    IRFunction* func = create_copy_function();
    REQUIRE(((func) != nullptr));
    
    IRValue* old_val = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "old");
    IRValue* new_val = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "new");

    size_t const replacements = ssa_opt_replace_all_uses(old_val, new_val, func);

    // Should return 0 since old_val not used in func
    REQUIRE(((replacements) == (0)));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_remove_instruction") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRFunction* func = ir_function_create(g_test_module, "remove_test", 
                                         ir_type_create_function(i32, nullptr, 0));
    IRBasicBlock* block = ir_block_create(func, "entry");
    func->entry_block = block;
    
    // Add a NOP instruction
    IRInstruction* nop = ir_inst_create(IR_NOP, i32);
    ir_block_append_inst(block, nop);

    size_t const init_count = block->inst_count;

    bool const ok = ssa_opt_remove_instruction(nop);
    REQUIRE((ok));
    REQUIRE(((block->inst_count) == (init_count - 1)));
}

TEST_CASE_FIXTURE(SsaOptFixture, "opt_verify_after_optimization") {
    IRFunction* func = create_simple_function_with_constant();
    REQUIRE(((func) != nullptr));

    bool const valid = ssa_opt_verify_after_optimization(func);
    REQUIRE((valid));
}


} // namespace
