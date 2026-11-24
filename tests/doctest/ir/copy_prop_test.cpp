/**
 * @file copy_prop_test.cpp
 * @brief Tests for Copy Propagation
 */

#include <doctest/doctest.h>

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

#include "vj/ir.hpp"
#include "vj/copy_prop.hpp"


class CopyPropTestTimeout {
public:
    CopyPropTestTimeout() : watchdog_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        changed_.wait_for(lock, stop, std::chrono::seconds(5), [] { return false; });
        if (!stop.stop_requested()) std::_Exit(124);
    }) {}

    ~CopyPropTestTimeout() {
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

static IRValue* create_int_constant(int value) {
    return ir_value_create_const_int(value, IR_TYPE_I32);
}

// ============================================================================
// Configuration Tests
// ============================================================================

TEST_CASE_FIXTURE(CopyPropTestTimeout, "default_config") {
    CopyPropConfig const config = copy_prop_default_config();

    REQUIRE((!(config.propagate_through_phi)));
    REQUIRE((config.propagate_constants));
    REQUIRE(((config.max_iterations) == (10)));
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "aggressive_config") {
    CopyPropConfig const config = copy_prop_aggressive_config();

    REQUIRE((config.propagate_through_phi));
    REQUIRE((config.propagate_constants));
    REQUIRE(((config.max_iterations) == (100)));
}

// ============================================================================
// Copy Table Tests
// ============================================================================

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_table_create") {
    CopyTable* table = copy_table_create(32);
    REQUIRE(((table) != nullptr));
    REQUIRE(((table->entry_count) == (0)));
    copy_table_destroy(table);
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_table_create_default_size") {
    CopyTable* table = copy_table_create(0);
    REQUIRE(((table) != nullptr));
    REQUIRE(((table->entry_count) == (0)));
    copy_table_destroy(table);
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_table_add_lookup") {
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    REQUIRE(((v1) != nullptr));
    REQUIRE(((v2) != nullptr));
    
    CopyTable* table = copy_table_create(16);
    REQUIRE(((table) != nullptr));
    
    REQUIRE((copy_table_add(table, v1, v2)));
    REQUIRE(((table->entry_count) == (1)));

    IRValue const* found = copy_table_lookup(table, v1);
    REQUIRE(((found) == (v2)));
    
    copy_table_destroy(table);
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_table_lookup_not_found") {
    IRValue* v1 = create_int_constant(1);
    REQUIRE(((v1) != nullptr));
    
    CopyTable* table = copy_table_create(16);
    REQUIRE(((table) != nullptr));

    IRValue const* found = copy_table_lookup(table, v1);
    REQUIRE(((found) == nullptr));
    
    copy_table_destroy(table);
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_table_update") {
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    IRValue* v3 = create_int_constant(3);
    
    CopyTable* table = copy_table_create(16);
    REQUIRE(((table) != nullptr));
    
    REQUIRE((copy_table_add(table, v1, v2)));
    REQUIRE(((copy_table_lookup(table, v1)) == (v2)));
    
    REQUIRE((copy_table_add(table, v1, v3)));
    REQUIRE(((copy_table_lookup(table, v1)) == (v3)));
    REQUIRE(((table->entry_count) == (1)));  // Same entry updated
    
    copy_table_destroy(table);
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_table_clear") {
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    
    CopyTable* table = copy_table_create(16);
    REQUIRE(((table) != nullptr));
    
    copy_table_add(table, v1, v2);
    REQUIRE(((table->entry_count) == (1)));
    
    copy_table_clear(table);
    REQUIRE(((table->entry_count) == (0)));
    REQUIRE(((copy_table_lookup(table, v1)) == nullptr));
    
    copy_table_destroy(table);
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_table_get_root_direct") {
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    
    CopyTable* table = copy_table_create(16);
    REQUIRE(((table) != nullptr));
    
    copy_table_add(table, v1, v2);

    IRValue const* root = copy_table_get_root(table, v1);
    REQUIRE(((root) == (v2)));
    
    copy_table_destroy(table);
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_table_get_root_chain") {
    IRType* i32 = get_i32();
    IRValue* v1 = ir_value_create_register(i32, "v1");
    IRValue* v2 = ir_value_create_register(i32, "v2");
    IRValue* v3 = ir_value_create_register(i32, "v3");
    
    CopyTable* table = copy_table_create(16);
    REQUIRE(((table) != nullptr));
    
    // v1 -> v2 -> v3
    copy_table_add(table, v1, v2);
    copy_table_add(table, v2, v3);

    IRValue const* root = copy_table_get_root(table, v1);
    REQUIRE(((root) == (v3)));
    
    copy_table_destroy(table);
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_table_get_root_no_copy") {
    IRValue* v1 = create_int_constant(1);
    
    CopyTable* table = copy_table_create(16);
    REQUIRE(((table) != nullptr));

    IRValue const* root = copy_table_get_root(table, v1);
    REQUIRE(((root) == (v1)));  // Returns self if not in table
    
    copy_table_destroy(table);
}

// ============================================================================
// Copy Detection Tests
// ============================================================================

TEST_CASE_FIXTURE(CopyPropTestTimeout, "is_copy_null") {
    REQUIRE((!(copy_prop_is_copy(nullptr))));
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "is_copy_instruction") {
    IRType* i32 = get_i32();
    IRValue* v1 = create_int_constant(42);
    
    IRInstruction* copy_inst = ir_inst_create(IR_COPY, i32);
    REQUIRE(((copy_inst) != nullptr));
    ir_inst_add_operand(copy_inst, v1);
    
    REQUIRE((copy_prop_is_copy(copy_inst)));
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "is_not_copy") {
    IRType* i32 = get_i32();
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    
    IRInstruction* add_inst = ir_inst_create(IR_ADD, i32);
    REQUIRE(((add_inst) != nullptr));
    ir_inst_add_operand(add_inst, v1);
    ir_inst_add_operand(add_inst, v2);
    
    REQUIRE((!(copy_prop_is_copy(add_inst))));
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "get_source") {
    IRType* i32 = get_i32();
    IRValue* v1 = create_int_constant(42);
    
    IRInstruction* copy_inst = ir_inst_create(IR_COPY, i32);
    REQUIRE(((copy_inst) != nullptr));
    ir_inst_add_operand(copy_inst, v1);

    IRValue const* source = copy_prop_get_source(copy_inst);
    REQUIRE(((source) == (v1)));
}

// ============================================================================
// Copy Propagation Tests
// ============================================================================

static IRModule* g_module = nullptr;

static void setup_module(void) {
    g_module = ir_module_create("test_copy_prop");
    REQUIRE(((g_module) != nullptr));
}

static void cleanup_module(void) {
    if (g_module) {
        ir_module_destroy(g_module);
        g_module = nullptr;
    }
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_prop_function_null") {
    REQUIRE((!(copy_prop_function(nullptr, nullptr, nullptr))));
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_prop_empty_function") {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "empty", func_type);
    REQUIRE(((func) != nullptr));
    
    CopyPropStats stats = {};
    bool const changed = copy_prop_function(func, nullptr, &stats);

    REQUIRE((!(changed)));
    REQUIRE(((stats.copies_propagated) == (0)));
    
    cleanup_module();
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_prop_simple") {
    // Create function: y = copy x; z = add y, 1
    // After propagation: z = add x, 1
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "simple_copy", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x = 10
    IRValue* x = ir_value_create_const_int(10, IR_TYPE_I32);
    
    // y = copy x
    IRInstruction* copy_inst = ir_inst_create(IR_COPY, i32);
    copy_inst->result = ir_value_create_register(i32, "y");
    ir_inst_add_operand(copy_inst, x);
    ir_block_append_inst(entry, copy_inst);
    IRValue* y = copy_inst->result;
    
    // z = add y, 1
    IRValue* one = ir_value_create_const_int(1, IR_TYPE_I32);
    IRInstruction* add_inst = ir_inst_create(IR_ADD, i32);
    add_inst->result = ir_value_create_register(i32, "z");
    ir_inst_add_operand(add_inst, y);
    ir_inst_add_operand(add_inst, one);
    ir_block_append_inst(entry, add_inst);
    
    // Run copy propagation
    CopyPropStats stats = {};
    bool const changed = copy_prop_function(func, nullptr, &stats);

    REQUIRE((changed));
    REQUIRE((stats.copies_propagated > 0));
    
    // Check that add now uses x directly
    REQUIRE(((add_inst->operands[0]) == (x)));
    
    cleanup_module();
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_prop_chain") {
    // Create function: y = copy x; z = copy y; w = add z, 1
    // After propagation: w = add x, 1
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "copy_chain", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // x = 10
    IRValue* x = ir_value_create_const_int(10, IR_TYPE_I32);
    
    // y = copy x
    IRInstruction* copy1 = ir_inst_create(IR_COPY, i32);
    copy1->result = ir_value_create_register(i32, "y");
    ir_inst_add_operand(copy1, x);
    ir_block_append_inst(entry, copy1);
    IRValue* y = copy1->result;
    
    // z = copy y
    IRInstruction* copy2 = ir_inst_create(IR_COPY, i32);
    copy2->result = ir_value_create_register(i32, "z");
    ir_inst_add_operand(copy2, y);
    ir_block_append_inst(entry, copy2);
    IRValue* z = copy2->result;
    
    // w = add z, 1
    IRValue* one = ir_value_create_const_int(1, IR_TYPE_I32);
    IRInstruction* add_inst = ir_inst_create(IR_ADD, i32);
    add_inst->result = ir_value_create_register(i32, "w");
    ir_inst_add_operand(add_inst, z);
    ir_inst_add_operand(add_inst, one);
    ir_block_append_inst(entry, add_inst);
    
    // Run copy propagation
    CopyPropStats stats = {};
    bool const changed = copy_prop_function(func, nullptr, &stats);

    REQUIRE((changed));
    
    // Check that add now uses x directly (through the chain)
    REQUIRE(((add_inst->operands[0]) == (x)));
    
    cleanup_module();
}

// ============================================================================
// Module Level Tests
// ============================================================================

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_prop_module_null") {
    REQUIRE((!(copy_prop_module(nullptr, nullptr, nullptr))));
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "copy_prop_module_multiple_functions") {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    // Function 1: y = copy x; z = add y, 1
    IRFunction* func1 = ir_function_create(g_module, "func1", func_type);
    IRBasicBlock* entry1 = ir_block_create(func1, "entry");
    func1->entry_block = entry1;
    
    IRValue* x1 = ir_value_create_const_int(10, IR_TYPE_I32);
    IRInstruction* copy1 = ir_inst_create(IR_COPY, i32);
    copy1->result = ir_value_create_register(i32, "y1");
    ir_inst_add_operand(copy1, x1);
    ir_block_append_inst(entry1, copy1);
    IRValue* y1 = copy1->result;
    
    IRInstruction* add1 = ir_inst_create(IR_ADD, i32);
    add1->result = ir_value_create_register(i32, "z1");
    ir_inst_add_operand(add1, y1);
    ir_inst_add_operand(add1, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_block_append_inst(entry1, add1);
    
    // Function 2: y = copy x; z = sub y, 1
    IRFunction* func2 = ir_function_create(g_module, "func2", func_type);
    IRBasicBlock* entry2 = ir_block_create(func2, "entry");
    func2->entry_block = entry2;
    
    IRValue* x2 = ir_value_create_const_int(20, IR_TYPE_I32);
    IRInstruction* copy2 = ir_inst_create(IR_COPY, i32);
    copy2->result = ir_value_create_register(i32, "y2");
    ir_inst_add_operand(copy2, x2);
    ir_block_append_inst(entry2, copy2);
    IRValue* y2 = copy2->result;
    
    IRInstruction* sub2 = ir_inst_create(IR_SUB, i32);
    sub2->result = ir_value_create_register(i32, "z2");
    ir_inst_add_operand(sub2, y2);
    ir_inst_add_operand(sub2, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_block_append_inst(entry2, sub2);
    
    // Run copy propagation on module
    CopyPropStats stats = {};
    bool const changed = copy_prop_module(g_module, nullptr, &stats);

    REQUIRE((changed));
    
    // Check both functions propagated
    REQUIRE(((add1->operands[0]) == (x1)));
    REQUIRE(((sub2->operands[0]) == (x2)));
    
    cleanup_module();
}

// ============================================================================
// Debug Output Tests
// ============================================================================

TEST_CASE_FIXTURE(CopyPropTestTimeout, "print_stats_null") {
    copy_prop_print_stats(nullptr);  // Should not crash
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "print_stats") {
    CopyPropStats const stats = {
        .copies_propagated = 5, .phi_copies_propagated = 2, .iterations_used = 3};
    copy_prop_print_stats(&stats);  // Should print stats
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "print_table_null") {
    copy_prop_print_table(nullptr);  // Should not crash
}

TEST_CASE_FIXTURE(CopyPropTestTimeout, "print_table") {
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    
    CopyTable* table = copy_table_create(16);
    REQUIRE(((table) != nullptr));
    copy_table_add(table, v1, v2);
    
    copy_prop_print_table(table);  // Should print table
    
    copy_table_destroy(table);
}

