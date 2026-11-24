/**
 * @file cse_test.cpp
 * @brief Tests for Common Subexpression Elimination (CSE)
 */

#include <doctest/doctest.h>

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

#include "vj/ir.hpp"
#include "vj/cse.hpp"


// ============================================================================
// Global Test State
// ============================================================================

static IRModule* g_module = nullptr;

static void setup_module(void) {
    g_module = ir_module_create("test_cse");
    REQUIRE(((g_module) != nullptr));
}

static void cleanup_module(void) {
    if (g_module) {
        ir_module_destroy(g_module);
        g_module = nullptr;
    }
}

class CSETestTimeout {
public:
    CSETestTimeout() : watchdog_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        changed_.wait_for(lock, stop, std::chrono::seconds(5), [] { return false; });
        if (!stop.stop_requested()) std::_Exit(124);
    }) {}

    ~CSETestTimeout() {
        watchdog_.request_stop();
        changed_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::jthread watchdog_;
};

struct CSETestFixture {
    CSETestTimeout timeout;
    ~CSETestFixture() { cleanup_module(); }
};

// ============================================================================
// Test: Configuration
// ============================================================================

TEST_CASE_FIXTURE(CSETestFixture, "config_defaults") {
    CSEConfig const cfg = cse_default_config();

    REQUIRE((!(cfg.local_only)));
    REQUIRE((!(cfg.handle_loads)));
    REQUIRE((!(cfg.handle_calls)));
    REQUIRE((cfg.max_expressions > 0));
}

TEST_CASE_FIXTURE(CSETestFixture, "config_aggressive") {
    CSEConfig const cfg = cse_aggressive_config();

    REQUIRE((!(cfg.local_only)));
    REQUIRE((cfg.handle_loads));
    REQUIRE((cfg.handle_calls));
    REQUIRE((cfg.max_expressions > 0));
}

// ============================================================================
// Test: Expression Table
// ============================================================================

TEST_CASE_FIXTURE(CSETestFixture, "avail_expr_create_destroy") {
    AvailableExpressions* table = avail_expr_create(64);
    REQUIRE(((table) != nullptr));
    REQUIRE(((table->bucket_count) == (64)));
    REQUIRE(((table->entry_count) == (0)));
    
    avail_expr_destroy(table);
}

TEST_CASE_FIXTURE(CSETestFixture, "avail_expr_insert_lookup") {
    AvailableExpressions* table = avail_expr_create(64);
    REQUIRE(((table) != nullptr));
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* x = ir_value_create_register(i32, "x");
    IRValue* y = ir_value_create_register(i32, "y");
    IRValue* result = ir_value_create_register(i32, "result");

    ExprKey const key = {
        .opcode = IR_ADD, .operands = {x, y, nullptr, nullptr}, .operand_count = 2};

    // Should not find before insert
    REQUIRE(((avail_expr_lookup(table, &key)) == nullptr));
    
    // Insert
    REQUIRE((avail_expr_insert(table, &key, result, nullptr)));
    REQUIRE(((table->entry_count) == (1)));
    
    // Should find after insert
    ExprEntry const* entry = avail_expr_lookup(table, &key);
    REQUIRE(((entry) != nullptr));
    REQUIRE(((entry->value) == (result)));
    
    avail_expr_destroy(table);
}

TEST_CASE_FIXTURE(CSETestFixture, "avail_expr_clear") {
    AvailableExpressions* table = avail_expr_create(64);
    REQUIRE(((table) != nullptr));
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* x = ir_value_create_register(i32, "x");

    ExprKey const key = {
        .opcode = IR_NEG, .operands = {x, nullptr, nullptr, nullptr}, .operand_count = 1};

    avail_expr_insert(table, &key, x, nullptr);
    REQUIRE(((table->entry_count) == (1)));
    
    avail_expr_clear(table);
    REQUIRE(((table->entry_count) == (0)));
    REQUIRE(((avail_expr_lookup(table, &key)) == nullptr));
    
    avail_expr_destroy(table);
}

TEST_CASE_FIXTURE(CSETestFixture, "avail_expr_key_equal") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* x = ir_value_create_register(i32, "x");
    IRValue* y = ir_value_create_register(i32, "y");

    ExprKey const key1 = {.opcode = IR_ADD, .operands = {x, y}, .operand_count = 2};
    ExprKey const key2 = {.opcode = IR_ADD, .operands = {x, y}, .operand_count = 2};
    ExprKey const key3 = {.opcode = IR_SUB, .operands = {x, y}, .operand_count = 2};
    ExprKey const key4 = {.opcode = IR_ADD, .operands = {y, x}, .operand_count = 2};

    REQUIRE((avail_expr_key_equal(&key1, &key2)));
    REQUIRE((!(avail_expr_key_equal(&key1, &key3))));
    REQUIRE((!(avail_expr_key_equal(&key1, &key4))));  // Different order
}

TEST_CASE_FIXTURE(CSETestFixture, "avail_expr_make_key") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    IRValue* x = ir_value_create_const_int(10, IR_TYPE_I32);
    IRValue* y = ir_value_create_const_int(20, IR_TYPE_I32);
    ir_inst_add_operand(add, x);
    ir_inst_add_operand(add, y);

    ExprKey const key = avail_expr_make_key(add);

    REQUIRE(((key.opcode) == (IR_ADD)));
    REQUIRE(((key.operand_count) == (2)));
    REQUIRE(((key.operands[0]) == (x)));
    REQUIRE(((key.operands[1]) == (y)));
}

// ============================================================================
// Test: CSE Analysis
// ============================================================================

TEST_CASE_FIXTURE(CSETestFixture, "is_candidate") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    // Arithmetic - yes
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "r");
    REQUIRE((cse_is_candidate(add)));
    
    // Store - no
    IRInstruction* store = ir_inst_create(IR_STORE, nullptr);
    REQUIRE((!(cse_is_candidate(store))));
    
    // Return - no
    IRInstruction* ret = ir_inst_create(IR_RET, nullptr);
    REQUIRE((!(cse_is_candidate(ret))));
    
    // Without result - no
    IRInstruction* add2 = ir_inst_create(IR_ADD, i32);
    add2->result = nullptr;
    REQUIRE((!(cse_is_candidate(add2))));
}

TEST_CASE_FIXTURE(CSETestFixture, "is_commutative") {
    REQUIRE((cse_is_commutative(IR_ADD)));
    REQUIRE((cse_is_commutative(IR_MUL)));
    REQUIRE((cse_is_commutative(IR_AND)));
    REQUIRE((cse_is_commutative(IR_OR)));
    REQUIRE((cse_is_commutative(IR_CMP_EQ)));
    
    REQUIRE((!(cse_is_commutative(IR_SUB))));
    REQUIRE((!(cse_is_commutative(IR_DIV))));
    REQUIRE((!(cse_is_commutative(IR_CMP_LT))));
}

TEST_CASE_FIXTURE(CSETestFixture, "normalize_key") {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* x = ir_value_create_register(i32, "x");
    IRValue* y = ir_value_create_register(i32, "y");
    
    // Ensure x > y (pointer-wise) for test
    IRValue* larger = x > y ? x : y;
    IRValue* smaller = x < y ? x : y;
    
    // For commutative op, order should be normalized
    ExprKey key1 = {.opcode = IR_ADD, .operands = {larger, smaller}, .operand_count = 2};
    ExprKey key2 = {.opcode = IR_ADD, .operands = {smaller, larger}, .operand_count = 2};
    
    cse_normalize_key(&key1);
    cse_normalize_key(&key2);
    
    REQUIRE((avail_expr_key_equal(&key1, &key2)));
    
    // For non-commutative, order should be preserved
    ExprKey key3 = {.opcode = IR_SUB, .operands = {x, y}, .operand_count = 2};
    ExprKey key4 = {.opcode = IR_SUB, .operands = {y, x}, .operand_count = 2};
    
    cse_normalize_key(&key3);
    cse_normalize_key(&key4);
    
    REQUIRE((!(avail_expr_key_equal(&key3, &key4))));
}

// ============================================================================
// Test: Local CSE
// ============================================================================

TEST_CASE_FIXTURE(CSETestFixture, "local_cse_simple") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // Create shared operands
    IRValue* x = ir_value_create_const_int(10, IR_TYPE_I32);
    IRValue* y = ir_value_create_const_int(20, IR_TYPE_I32);
    
    // %a = add x, y
    IRInstruction* add1 = ir_inst_create(IR_ADD, i32);
    add1->result = ir_value_create_register(i32, "a");
    add1->result->id = 0;
    ir_inst_add_operand(add1, x);
    ir_inst_add_operand(add1, y);
    ir_block_append_inst(entry, add1);
    
    // %b = mul %a, 2
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = ir_value_create_register(i32, "b");
    mul->result->id = 1;
    ir_inst_add_operand(mul, add1->result);
    ir_inst_add_operand(mul, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry, mul);
    
    // %c = add x, y  (redundant!)
    IRInstruction* add2 = ir_inst_create(IR_ADD, i32);
    add2->result = ir_value_create_register(i32, "c");
    add2->result->id = 2;
    ir_inst_add_operand(add2, x);
    ir_inst_add_operand(add2, y);
    ir_block_append_inst(entry, add2);
    
    // %d = mul %c, 3
    IRInstruction* mul2 = ir_inst_create(IR_MUL, i32);
    mul2->result = ir_value_create_register(i32, "d");
    mul2->result->id = 3;
    ir_inst_add_operand(mul2, add2->result);
    ir_inst_add_operand(mul2, ir_value_create_const_int(3, IR_TYPE_I32));
    ir_block_append_inst(entry, mul2);
    
    // ret %d
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, mul2->result);
    ir_block_append_inst(entry, ret);
    
    REQUIRE(((entry->inst_count) == (5)));
    
    CSEConfig cfg = cse_default_config();
    cfg.local_only = true;
    
    CSEStats stats = {};
    bool const changed = cse_function(func, &cfg, &stats);

    REQUIRE((changed));
    REQUIRE(((stats.expressions_eliminated) == (1)));
    REQUIRE(((entry->inst_count) == (4)));
    
    cleanup_module();
}

TEST_CASE_FIXTURE(CSETestFixture, "local_cse_no_redundancy") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // %a = add 1, 2
    // %b = add 3, 4  (different expression)
    // ret %b
    
    IRInstruction* add1 = ir_inst_create(IR_ADD, i32);
    add1->result = ir_value_create_register(i32, "a");
    add1->result->id = 0;
    ir_inst_add_operand(add1, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_inst_add_operand(add1, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry, add1);
    
    IRInstruction* add2 = ir_inst_create(IR_ADD, i32);
    add2->result = ir_value_create_register(i32, "b");
    add2->result->id = 1;
    ir_inst_add_operand(add2, ir_value_create_const_int(3, IR_TYPE_I32));
    ir_inst_add_operand(add2, ir_value_create_const_int(4, IR_TYPE_I32));
    ir_block_append_inst(entry, add2);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, add2->result);
    ir_block_append_inst(entry, ret);
    
    CSEConfig cfg = cse_default_config();
    cfg.local_only = true;
    
    CSEStats stats = {};
    bool const changed = cse_function(func, &cfg, &stats);

    REQUIRE((!(changed)));
    REQUIRE(((stats.expressions_eliminated) == (0)));
    
    cleanup_module();
}

// ============================================================================
// Test: Global CSE
// ============================================================================

TEST_CASE_FIXTURE(CSETestFixture, "global_cse_across_blocks") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* block2 = ir_block_create(func, "block2");
    entry->id = 0;
    block2->id = 1;
    func->entry_block = entry;
    
    // Shared operands
    IRValue* x = ir_value_create_const_int(10, IR_TYPE_I32);
    IRValue* y = ir_value_create_const_int(20, IR_TYPE_I32);
    
    // entry:
    //   %a = add x, y
    //   jump block2
    
    IRInstruction* add1 = ir_inst_create(IR_ADD, i32);
    add1->result = ir_value_create_register(i32, "a");
    add1->result->id = 0;
    ir_inst_add_operand(add1, x);
    ir_inst_add_operand(add1, y);
    ir_block_append_inst(entry, add1);
    
    IRInstruction* jump = ir_inst_create(IR_JUMP, nullptr);
    IRValue* target = static_cast<IRValue*>(calloc(1, sizeof(IRValue)));
    target->kind = IR_VALUE_BASIC_BLOCK;
    target->bb.block = block2;
    ir_inst_add_operand(jump, target);
    ir_block_append_inst(entry, jump);
    
    // block2:
    //   %b = add x, y  (redundant!)
    //   ret %b
    
    IRInstruction* add2 = ir_inst_create(IR_ADD, i32);
    add2->result = ir_value_create_register(i32, "b");
    add2->result->id = 1;
    ir_inst_add_operand(add2, x);
    ir_inst_add_operand(add2, y);
    ir_block_append_inst(block2, add2);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, add2->result);
    ir_block_append_inst(block2, ret);
    
    CSEStats stats = {};
    bool const changed = cse_global(func, nullptr, &stats);

    REQUIRE((changed));
    REQUIRE(((stats.expressions_eliminated) == (1)));
    
    cleanup_module();
}

// ============================================================================
// Test: Module-Level CSE
// ============================================================================

TEST_CASE_FIXTURE(CSETestFixture, "cse_module") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    // Function 1 with redundant expression
    IRFunction* func1 = ir_function_create(g_module, "func1", func_type);
    IRBasicBlock* entry1 = ir_block_create(func1, "entry");
    entry1->id = 0;
    func1->entry_block = entry1;
    
    IRValue* x = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* y = ir_value_create_const_int(10, IR_TYPE_I32);
    
    IRInstruction* add1 = ir_inst_create(IR_ADD, i32);
    add1->result = ir_value_create_register(i32, "a");
    add1->result->id = 0;
    ir_inst_add_operand(add1, x);
    ir_inst_add_operand(add1, y);
    ir_block_append_inst(entry1, add1);
    
    IRInstruction* add2 = ir_inst_create(IR_ADD, i32);
    add2->result = ir_value_create_register(i32, "b");
    add2->result->id = 1;
    ir_inst_add_operand(add2, x);
    ir_inst_add_operand(add2, y);
    ir_block_append_inst(entry1, add2);
    
    IRInstruction* ret1 = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret1, add2->result);
    ir_block_append_inst(entry1, ret1);
    
    CSEStats stats = {};
    bool const changed = cse_module(g_module, nullptr, &stats);

    REQUIRE((changed));
    REQUIRE((stats.expressions_eliminated >= 1));
    
    cleanup_module();
}

// ============================================================================
// Test: Edge Cases
// ============================================================================

TEST_CASE_FIXTURE(CSETestFixture, "null_inputs") {
    REQUIRE((!(cse_function(nullptr, nullptr, nullptr))));
    REQUIRE((!(cse_module(nullptr, nullptr, nullptr))));
    REQUIRE((!(cse_local(nullptr, nullptr, nullptr))));
    REQUIRE((!(cse_global(nullptr, nullptr, nullptr))));
    REQUIRE((!(cse_local_block(nullptr, nullptr, nullptr))));
    
    // avail_expr_create(0) uses default size, should succeed
    AvailableExpressions* table = avail_expr_create(0);
    REQUIRE(((table) != nullptr));
    avail_expr_destroy(table);
    
    avail_expr_destroy(nullptr);  // Should not crash
}

TEST_CASE_FIXTURE(CSETestFixture, "empty_function") {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "empty", func_type);
    
    CSEStats stats = {};
    bool const changed = cse_function(func, nullptr, &stats);

    REQUIRE((!(changed)));
    
    cleanup_module();
}

// ============================================================================
// Test: Debug Output
// ============================================================================

TEST_CASE_FIXTURE(CSETestFixture, "print_stats") {
    CSEStats const stats = {
        .expressions_eliminated = 5, .instructions_removed = 5, .memory_ops_eliminated = 2};

    cse_print_stats(&stats);
    cse_print_stats(nullptr);  // Should not crash
}

TEST_CASE_FIXTURE(CSETestFixture, "print_available") {
    AvailableExpressions* table = avail_expr_create(64);
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* x = ir_value_create_register(i32, "x");

    ExprKey const key = {.opcode = IR_NEG, .operands = {x}, .operand_count = 1};
    avail_expr_insert(table, &key, x, nullptr);
    
    cse_print_available(table);
    cse_print_available(nullptr);  // Should not crash
    
    avail_expr_destroy(table);
}

