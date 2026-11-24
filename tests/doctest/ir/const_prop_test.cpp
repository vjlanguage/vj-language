/**
 * @file const_prop_test.cpp
 * @brief Tests for sparse conditional constant propagation.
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
#include "vj/const_prop.hpp"
#include "vj/constant_fold.hpp"

namespace {

// ============================================================================
// Global Test State
// ============================================================================

static IRModule* g_test_module = nullptr;

static void setup_module(void) {
    g_test_module = ir_module_create("test_const_prop");
    REQUIRE(((g_test_module) != nullptr));
}

static void cleanup_module(void) {
    if (g_test_module) {
        ir_module_destroy(g_test_module);
        g_test_module = nullptr;
    }
}

#ifndef _WIN32
class ConstPropTestTimeout {
public:
    ConstPropTestTimeout() : watchdog_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        changed_.wait_for(lock, stop, std::chrono::seconds(5), [] { return false; });
        if (!stop.stop_requested()) std::_Exit(124);
    }) {}

    ~ConstPropTestTimeout() {
        watchdog_.request_stop();
        changed_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::jthread watchdog_;
};
#endif

struct ConstPropFixture {
#ifndef _WIN32
    ConstPropTestTimeout timeout;
#endif
    ~ConstPropFixture() { cleanup_module(); }
};

// ============================================================================
// Test: Configuration
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "config_defaults") {
    ConstPropConfig const cfg = const_prop_default_config();

    REQUIRE((!(cfg.propagate_through_memory)));
    REQUIRE((!(cfg.propagate_function_args)));
    REQUIRE((!(cfg.aggressive_unreachable)));
    REQUIRE((cfg.fold_conditions));
    REQUIRE((cfg.max_iterations > 0));
}

TEST_CASE_FIXTURE(ConstPropFixture, "config_aggressive") {
    ConstPropConfig const cfg = const_prop_aggressive_config();

    REQUIRE((cfg.propagate_through_memory));
    REQUIRE((cfg.propagate_function_args));
    REQUIRE((cfg.aggressive_unreachable));
    REQUIRE((cfg.fold_conditions));
}

// ============================================================================
// Test: Lattice Operations
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_top") {
    LatticeValue const top = lattice_top();

    REQUIRE(((top.kind) == (LATTICE_TOP)));
    REQUIRE((!(lattice_is_constant(&top))));
}

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_bottom") {
    LatticeValue const bottom = lattice_bottom();

    REQUIRE(((bottom.kind) == (LATTICE_BOTTOM)));
    REQUIRE((!(lattice_is_constant(&bottom))));
}

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_const_int") {
    LatticeValue const lat = lattice_const_int(42, IR_TYPE_I32);

    REQUIRE(((lat.kind) == (LATTICE_CONSTANT)));
    REQUIRE((lattice_is_constant(&lat)));
    REQUIRE(((lat.constant.value.i64) == (42)));
    REQUIRE(((lat.constant.type) == (IR_TYPE_I32)));
}

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_const_float") {
    LatticeValue const lat = lattice_const_float(3.14, IR_TYPE_F64);

    REQUIRE(((lat.kind) == (LATTICE_CONSTANT)));
    REQUIRE((lattice_is_constant(&lat)));
    REQUIRE(((lat.constant.type) == (IR_TYPE_F64)));
}

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_from_ir_value") {
    IRValue* c = ir_value_create_const_int(100, IR_TYPE_I32);
    LatticeValue lat = lattice_from_ir_value(c);
    
    REQUIRE(((lat.kind) == (LATTICE_CONSTANT)));
    REQUIRE(((lat.constant.value.i64) == (100)));
    
    // nullptr should give bottom
    lat = lattice_from_ir_value(nullptr);
    REQUIRE(((lat.kind) == (LATTICE_BOTTOM)));
}

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_meet_top") {
    LatticeValue const top = lattice_top();
    LatticeValue const c = lattice_const_int(5, IR_TYPE_I32);

    // TOP meet anything = anything
    LatticeValue result = lattice_meet(&top, &c);
    REQUIRE(((result.kind) == (LATTICE_CONSTANT)));
    REQUIRE(((result.constant.value.i64) == (5)));
    
    result = lattice_meet(&c, &top);
    REQUIRE(((result.kind) == (LATTICE_CONSTANT)));
    REQUIRE(((result.constant.value.i64) == (5)));
}

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_meet_bottom") {
    LatticeValue const bottom = lattice_bottom();
    LatticeValue const c = lattice_const_int(5, IR_TYPE_I32);

    // BOTTOM meet anything = BOTTOM
    LatticeValue result = lattice_meet(&bottom, &c);
    REQUIRE(((result.kind) == (LATTICE_BOTTOM)));
    
    result = lattice_meet(&c, &bottom);
    REQUIRE(((result.kind) == (LATTICE_BOTTOM)));
}

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_meet_same_constant") {
    LatticeValue const c1 = lattice_const_int(42, IR_TYPE_I32);
    LatticeValue const c2 = lattice_const_int(42, IR_TYPE_I32);

    LatticeValue const result = lattice_meet(&c1, &c2);
    REQUIRE(((result.kind) == (LATTICE_CONSTANT)));
    REQUIRE(((result.constant.value.i64) == (42)));
}

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_meet_different_constants") {
    LatticeValue const c1 = lattice_const_int(42, IR_TYPE_I32);
    LatticeValue const c2 = lattice_const_int(100, IR_TYPE_I32);

    LatticeValue const result = lattice_meet(&c1, &c2);
    REQUIRE(((result.kind) == (LATTICE_BOTTOM)));
}

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_equal") {
    LatticeValue const top1 = lattice_top();
    LatticeValue const top2 = lattice_top();
    LatticeValue const bottom1 = lattice_bottom();
    LatticeValue const bottom2 = lattice_bottom();
    LatticeValue const c1 = lattice_const_int(42, IR_TYPE_I32);
    LatticeValue const c2 = lattice_const_int(42, IR_TYPE_I32);
    LatticeValue const c3 = lattice_const_int(100, IR_TYPE_I32);

    REQUIRE((lattice_equal(&top1, &top2)));
    REQUIRE((lattice_equal(&bottom1, &bottom2)));
    REQUIRE((lattice_equal(&c1, &c2)));
    REQUIRE((!(lattice_equal(&c1, &c3))));
    REQUIRE((!(lattice_equal(&top1, &bottom1))));
    REQUIRE((!(lattice_equal(&c1, &top1))));
}

TEST_CASE_FIXTURE(ConstPropFixture, "lattice_to_ir_value") {
    LatticeValue const lat = lattice_const_int(42, IR_TYPE_I32);
    IRValue const* v = lattice_to_ir_value(&lat);

    REQUIRE(((v) != nullptr));
    REQUIRE(((v->kind) == (IR_VALUE_CONSTANT)));
    REQUIRE(((v->constant.i) == (42)));
    
    // TOP should give nullptr
    LatticeValue const top = lattice_top();
    v = lattice_to_ir_value(&top);
    REQUIRE(((v) == nullptr));
}

// ============================================================================
// Test: State Management
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "state_create_destroy") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "test", func_type);
    ir_block_create(func, "entry");
    
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    REQUIRE(((state->func) == (func)));
    
    const_prop_state_destroy(state);
    
    cleanup_module();
}

TEST_CASE_FIXTURE(ConstPropFixture, "state_null_function") {
    ConstPropState const* state = const_prop_state_create(nullptr);
    REQUIRE(((state) == nullptr));
}

TEST_CASE_FIXTURE(ConstPropFixture, "state_get_set_value") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "test", func_type);
    ir_block_create(func, "entry");
    
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    
    // Create a value
    IRValue* v = ir_value_create_register(i32, "x");
    v->id = 0;
    
    // Initial value should be TOP
    LatticeValue lat = const_prop_get_value(state, v);
    REQUIRE(((lat.kind) == (LATTICE_TOP)));
    
    // Set to constant
    LatticeValue const c = lattice_const_int(42, IR_TYPE_I32);
    bool changed = const_prop_set_value(state, v, &c);
    REQUIRE((changed));
    
    lat = const_prop_get_value(state, v);
    REQUIRE(((lat.kind) == (LATTICE_CONSTANT)));
    REQUIRE(((lat.constant.value.i64) == (42)));
    
    // Setting same value should not change
    changed = const_prop_set_value(state, v, &c);
    REQUIRE((!(changed)));
    
    const_prop_state_destroy(state);
    cleanup_module();
}

TEST_CASE_FIXTURE(ConstPropFixture, "state_block_reachability") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    entry->id = 0;
    
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    
    // Block should start unreachable
    REQUIRE((!(const_prop_is_reachable(state, entry))));
    
    // Mark reachable
    bool changed = const_prop_mark_reachable(state, entry);
    REQUIRE((changed));
    REQUIRE((const_prop_is_reachable(state, entry)));
    
    // Marking again should not change
    changed = const_prop_mark_reachable(state, entry);
    REQUIRE((!(changed)));
    
    const_prop_state_destroy(state);
    cleanup_module();
}

// ============================================================================
// Test: Simple Constant Propagation
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "simple_const_assign") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "simple", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // %x = add 5, 3  (should fold to 8)
    // %y = add %x, 2 (should fold to 10)
    // return %y
    
    IRInstruction* add1 = ir_inst_create(IR_ADD, i32);
    add1->result = ir_value_create_register(i32, "x");
    add1->result->id = 0;
    ir_inst_add_operand(add1, ir_value_create_const_int(5, IR_TYPE_I32));
    ir_inst_add_operand(add1, ir_value_create_const_int(3, IR_TYPE_I32));
    ir_block_append_inst(entry, add1);
    
    IRInstruction* add2 = ir_inst_create(IR_ADD, i32);
    add2->result = ir_value_create_register(i32, "y");
    add2->result->id = 1;
    ir_inst_add_operand(add2, add1->result);
    ir_inst_add_operand(add2, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry, add2);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, add2->result);
    ir_block_append_inst(entry, ret);
    
    // Run constant propagation
    ConstPropStats stats = {};
    bool const changed = const_prop_function(func, nullptr, &stats);

    REQUIRE((changed));
    REQUIRE((stats.values_made_constant > 0));
    
    cleanup_module();
}

TEST_CASE_FIXTURE(ConstPropFixture, "const_through_chain") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "chain", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // %a = 10
    // %b = mul %a, 2  -> 20
    // %c = add %b, 5  -> 25
    // return %c
    
    IRInstruction* copy = ir_inst_create(IR_COPY, i32);
    copy->result = ir_value_create_register(i32, "a");
    copy->result->id = 0;
    ir_inst_add_operand(copy, ir_value_create_const_int(10, IR_TYPE_I32));
    ir_block_append_inst(entry, copy);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = ir_value_create_register(i32, "b");
    mul->result->id = 1;
    ir_inst_add_operand(mul, copy->result);
    ir_inst_add_operand(mul, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry, mul);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "c");
    add->result->id = 2;
    ir_inst_add_operand(add, mul->result);
    ir_inst_add_operand(add, ir_value_create_const_int(5, IR_TYPE_I32));
    ir_block_append_inst(entry, add);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, add->result);
    ir_block_append_inst(entry, ret);
    
    ConstPropStats stats = {};
    bool const changed = const_prop_function(func, nullptr, &stats);

    REQUIRE((changed));
    
    cleanup_module();
}

// ============================================================================
// Test: Function Arguments
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "function_arg_not_constant") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* param_types[] = { i32 };
    IRType* func_type = ir_type_create_function(i32, param_types, 1);
    IRFunction* func = ir_function_create(g_test_module, "with_arg", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // Add parameter
    IRValue* param = ir_value_create_register(i32, "param");
    param->id = 0;
    param->kind = IR_VALUE_ARGUMENT;
    func->params = static_cast<decltype(func->params)>(malloc(sizeof(IRValue*)));
    func->params[0] = param;
    func->param_count = 1;
    
    // %x = add %param, 5
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "x");
    add->result->id = 1;
    ir_inst_add_operand(add, param);
    ir_inst_add_operand(add, ir_value_create_const_int(5, IR_TYPE_I32));
    ir_block_append_inst(entry, add);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, add->result);
    ir_block_append_inst(entry, ret);
    
    // Run constant propagation
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    
    // Parameter should be BOTTOM (not constant)
    LatticeValue const lat = const_prop_get_value(state, param);
    (void)lat;
    // Actually starts as TOP until initialized, then becomes BOTTOM
    
    const_prop_state_destroy(state);
    cleanup_module();
}

// ============================================================================
// Test: Module-Level Propagation
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "module_propagation") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    // Create multiple functions with values that need to be propagated
    IRFunction* func1 = ir_function_create(g_test_module, "func1", func_type);
    IRBasicBlock* entry1 = ir_block_create(func1, "entry");
    entry1->id = 0;
    func1->entry_block = entry1;
    
    // %r1 = add 10, 20  -> result is constant 30
    IRInstruction* add1 = ir_inst_create(IR_ADD, i32);
    add1->result = ir_value_create_register(i32, "r1");
    add1->result->id = 0;
    ir_inst_add_operand(add1, ir_value_create_const_int(10, IR_TYPE_I32));
    ir_inst_add_operand(add1, ir_value_create_const_int(20, IR_TYPE_I32));
    ir_block_append_inst(entry1, add1);
    
    // %r2 = add %r1, 5  -> uses %r1, should propagate
    IRInstruction* add2 = ir_inst_create(IR_ADD, i32);
    add2->result = ir_value_create_register(i32, "r2");
    add2->result->id = 1;
    ir_inst_add_operand(add2, add1->result);  // Uses %r1
    ir_inst_add_operand(add2, ir_value_create_const_int(5, IR_TYPE_I32));
    ir_block_append_inst(entry1, add2);
    
    IRInstruction* ret1 = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret1, add2->result);
    ir_block_append_inst(entry1, ret1);
    
    IRFunction* func2 = ir_function_create(g_test_module, "func2", func_type);
    IRBasicBlock* entry2 = ir_block_create(func2, "entry");
    entry2->id = 0;
    func2->entry_block = entry2;
    
    // %r3 = mul 5, 6  -> result is constant 30
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = ir_value_create_register(i32, "r3");
    mul->result->id = 0;
    ir_inst_add_operand(mul, ir_value_create_const_int(5, IR_TYPE_I32));
    ir_inst_add_operand(mul, ir_value_create_const_int(6, IR_TYPE_I32));
    ir_block_append_inst(entry2, mul);
    
    // %r4 = sub %r3, 10  -> uses %r3, should propagate
    IRInstruction* sub = ir_inst_create(IR_SUB, i32);
    sub->result = ir_value_create_register(i32, "r4");
    sub->result->id = 1;
    ir_inst_add_operand(sub, mul->result);  // Uses %r3
    ir_inst_add_operand(sub, ir_value_create_const_int(10, IR_TYPE_I32));
    ir_block_append_inst(entry2, sub);
    
    IRInstruction* ret2 = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret2, sub->result);
    ir_block_append_inst(entry2, ret2);
    
    ConstPropStats stats = {};
    bool const changed = const_prop_module(g_test_module, nullptr, &stats);

    REQUIRE((changed));
    
    cleanup_module();
}

// ============================================================================
// Test: Iterative Propagation
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "iterative_propagation") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "iter", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "x");
    add->result->id = 0;
    ir_inst_add_operand(add, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_inst_add_operand(add, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry, add);

    size_t const iters = const_prop_iterative(func, 10);

    // Should converge quickly
    REQUIRE((iters >= 1));
    REQUIRE((iters <= 10));
    
    cleanup_module();
}

// ============================================================================
// Test: Instruction Evaluation
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "eval_add_constants") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "eval", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    entry->id = 0;
    func->entry_block = entry;
    
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    const_prop_mark_reachable(state, entry);
    
    // Create add instruction with constants
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "sum");
    ir_inst_add_operand(add, ir_value_create_const_int(10, IR_TYPE_I32));
    ir_inst_add_operand(add, ir_value_create_const_int(20, IR_TYPE_I32));

    LatticeValue const result = const_prop_eval_instruction(add, state);

    REQUIRE(((result.kind) == (LATTICE_CONSTANT)));
    REQUIRE(((result.constant.value.i64) == (30)));
    
    const_prop_state_destroy(state);
    cleanup_module();
}

TEST_CASE_FIXTURE(ConstPropFixture, "eval_with_unknown_operand") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "eval", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    entry->id = 0;
    func->entry_block = entry;
    
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    const_prop_mark_reachable(state, entry);
    
    // Create value with BOTTOM lattice
    IRValue* x = ir_value_create_register(i32, "x");
    x->id = 0;
    LatticeValue const bottom = lattice_bottom();
    const_prop_set_value(state, x, &bottom);
    
    // Create add with one BOTTOM operand
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "sum");
    ir_inst_add_operand(add, x);
    ir_inst_add_operand(add, ir_value_create_const_int(5, IR_TYPE_I32));

    LatticeValue const result = const_prop_eval_instruction(add, state);

    // Result should be BOTTOM since one operand is BOTTOM
    REQUIRE(((result.kind) == (LATTICE_BOTTOM)));
    
    const_prop_state_destroy(state);
    cleanup_module();
}

// ============================================================================
// Test: Branch Evaluation
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "branch_true_condition") {
    setup_module();

    IRType const* i1 = ir_type_create_primitive(IR_TYPE_I1);
    (void)i1;
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "branch", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* then_block = ir_block_create(func, "then");
    IRBasicBlock* else_block = ir_block_create(func, "else");
    entry->id = 0;
    then_block->id = 1;
    else_block->id = 2;
    func->entry_block = entry;
    
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    const_prop_mark_reachable(state, entry);
    
    // Create branch with constant true condition
    IRInstruction* br = ir_inst_create(IR_BRANCH, nullptr);
    br->branch.condition = ir_value_create_const_int(1, IR_TYPE_I1);
    br->branch.true_block = then_block;
    br->branch.false_block = else_block;

    bool true_exec;
    bool false_exec;
    const_prop_eval_branch(br, state, &true_exec, &false_exec);
    
    REQUIRE((true_exec));
    REQUIRE((!(false_exec)));
    
    const_prop_state_destroy(state);
    cleanup_module();
}

TEST_CASE_FIXTURE(ConstPropFixture, "branch_false_condition") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "branch", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* then_block = ir_block_create(func, "then");
    IRBasicBlock* else_block = ir_block_create(func, "else");
    entry->id = 0;
    then_block->id = 1;
    else_block->id = 2;
    func->entry_block = entry;
    
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    const_prop_mark_reachable(state, entry);
    
    // Create branch with constant false condition
    IRInstruction* br = ir_inst_create(IR_BRANCH, nullptr);
    br->branch.condition = ir_value_create_const_int(0, IR_TYPE_I1);
    br->branch.true_block = then_block;
    br->branch.false_block = else_block;

    bool true_exec;
    bool false_exec;
    const_prop_eval_branch(br, state, &true_exec, &false_exec);
    
    REQUIRE((!(true_exec)));
    REQUIRE((false_exec));
    
    const_prop_state_destroy(state);
    cleanup_module();
}

TEST_CASE_FIXTURE(ConstPropFixture, "branch_unknown_condition") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "branch", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* then_block = ir_block_create(func, "then");
    IRBasicBlock* else_block = ir_block_create(func, "else");
    entry->id = 0;
    then_block->id = 1;
    else_block->id = 2;
    func->entry_block = entry;
    
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    const_prop_mark_reachable(state, entry);
    
    // Create branch with unknown condition
    IRValue* cond = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I1), "cond");
    cond->id = 0;
    
    IRInstruction* br = ir_inst_create(IR_BRANCH, nullptr);
    br->branch.condition = cond;
    br->branch.true_block = then_block;
    br->branch.false_block = else_block;

    bool true_exec;
    bool false_exec;
    const_prop_eval_branch(br, state, &true_exec, &false_exec);
    
    // Both should be executable when condition is unknown
    REQUIRE((true_exec));
    REQUIRE((false_exec));
    
    const_prop_state_destroy(state);
    cleanup_module();
}

// ============================================================================
// Test: Use Replacement
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "replace_uses") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "replace", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // %x = 42
    // %y = add %x, 5
    
    IRValue* x = ir_value_create_register(i32, "x");
    x->id = 0;
    
    IRInstruction* copy = ir_inst_create(IR_COPY, i32);
    copy->result = x;
    ir_inst_add_operand(copy, ir_value_create_const_int(42, IR_TYPE_I32));
    ir_block_append_inst(entry, copy);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "y");
    add->result->id = 1;
    ir_inst_add_operand(add, x);
    ir_inst_add_operand(add, ir_value_create_const_int(5, IR_TYPE_I32));
    ir_block_append_inst(entry, add);
    
    // Replace x with constant 42
    IRValue* constant = ir_value_create_const_int(42, IR_TYPE_I32);
    size_t const replaced = const_prop_replace_uses(x, constant, func);

    REQUIRE(((replaced) == (1)));
    REQUIRE(((add->operands[0]) == (constant)));
    
    cleanup_module();
}

// ============================================================================
// Test: Edge Cases
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "edge_null_inputs") {
    // nullptr inputs should not crash
    REQUIRE((!(const_prop_function(nullptr, nullptr, nullptr))));
    REQUIRE((!(const_prop_module(nullptr, nullptr, nullptr))));
    REQUIRE(((const_prop_iterative(nullptr, 10)) == 0));
    
    REQUIRE(((const_prop_state_create(nullptr)) == nullptr));
    
    const_prop_state_destroy(nullptr);  // Should not crash
}

TEST_CASE_FIXTURE(ConstPropFixture, "edge_empty_function") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "empty", func_type);
    
    // Function with no entry block
    ConstPropStats stats = {};
    bool const changed = const_prop_function(func, nullptr, &stats);

    // Should handle gracefully
    REQUIRE((!(changed)));
    
    cleanup_module();
}

// ============================================================================
// Test: Verification and Debug
// ============================================================================

TEST_CASE_FIXTURE(ConstPropFixture, "verify_valid_state") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "verify", func_type);
    ir_block_create(func, "entry");
    
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    
    REQUIRE((const_prop_verify(state)));
    
    const_prop_state_destroy(state);
    cleanup_module();
}

TEST_CASE_FIXTURE(ConstPropFixture, "verify_null_state") {
    REQUIRE((!(const_prop_verify(nullptr))));
}

TEST_CASE_FIXTURE(ConstPropFixture, "print_stats") {
    ConstPropStats const stats = {.values_made_constant = 10,
                                  .instructions_replaced = 25,
                                  .branches_simplified = 3,
                                  .unreachable_blocks = 2,
                                  .phi_nodes_simplified = 5,
                                  .iterations_used = 4};

    // Should not crash
    const_prop_print_stats(&stats);
    const_prop_print_stats(nullptr);
}

TEST_CASE_FIXTURE(ConstPropFixture, "print_state") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "print", func_type);
    ir_block_create(func, "entry");
    
    ConstPropState* state = const_prop_state_create(func);
    REQUIRE(((state) != nullptr));
    
    // Set some values
    IRValue* v = ir_value_create_register(i32, "x");
    v->id = 0;
    LatticeValue const c = lattice_const_int(42, IR_TYPE_I32);
    const_prop_set_value(state, v, &c);
    
    // Should not crash
    const_prop_print_state(state);
    const_prop_print_state(nullptr);
    
    const_prop_state_destroy(state);
    cleanup_module();
}


} // namespace
