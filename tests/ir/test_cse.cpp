/**
 * @file test_cse.cpp
 * @brief Tests for Common Subexpression Elimination (CSE)
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdlib>
#include <signal.h>
#include <setjmp.h>
#include <sys/signal.h>

#ifndef _WIN32
#include <unistd.h>
#endif

#include "vj/ir.hpp"
#include "vj/cse.hpp"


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
            printf("  ✓ test_%s passed\n", #name); \
            passed++; \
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

#define ASSERT_FALSE(cond) ASSERT_TRUE(!(cond))
#define ASSERT_NOT_NULL(ptr) ASSERT_TRUE((ptr) != nullptr)
#define ASSERT_NULL(ptr) ASSERT_TRUE((ptr) == nullptr)
#define ASSERT_EQ(a, b) ASSERT_TRUE((a) == (b))

// ============================================================================
// Global Test State
// ============================================================================

static IRModule* g_module = nullptr;

static void setup_module(void) {
    g_module = ir_module_create("test_cse");
    ASSERT_NOT_NULL(g_module);
}

static void cleanup_module(void) {
    if (g_module) {
        ir_module_destroy(g_module);
        g_module = nullptr;
    }
}

// ============================================================================
// Test: Configuration
// ============================================================================

TEST(config_defaults) {
    CSEConfig const cfg = cse_default_config();

    ASSERT_FALSE(cfg.local_only);
    ASSERT_FALSE(cfg.handle_loads);
    ASSERT_FALSE(cfg.handle_calls);
    ASSERT_TRUE(cfg.max_expressions > 0);
}

TEST(config_aggressive) {
    CSEConfig const cfg = cse_aggressive_config();

    ASSERT_FALSE(cfg.local_only);
    ASSERT_TRUE(cfg.handle_loads);
    ASSERT_TRUE(cfg.handle_calls);
    ASSERT_TRUE(cfg.max_expressions > 0);
}

// ============================================================================
// Test: Expression Table
// ============================================================================

TEST(avail_expr_create_destroy) {
    AvailableExpressions* table = avail_expr_create(64);
    ASSERT_NOT_NULL(table);
    ASSERT_EQ(table->bucket_count, 64);
    ASSERT_EQ(table->entry_count, 0);
    
    avail_expr_destroy(table);
}

TEST(avail_expr_insert_lookup) {
    AvailableExpressions* table = avail_expr_create(64);
    ASSERT_NOT_NULL(table);
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* x = ir_value_create_register(i32, "x");
    IRValue* y = ir_value_create_register(i32, "y");
    IRValue* result = ir_value_create_register(i32, "result");

    ExprKey const key = {
        .opcode = IR_ADD, .operands = {x, y, nullptr, nullptr}, .operand_count = 2};

    // Should not find before insert
    ASSERT_NULL(avail_expr_lookup(table, &key));
    
    // Insert
    ASSERT_TRUE(avail_expr_insert(table, &key, result, nullptr));
    ASSERT_EQ(table->entry_count, 1);
    
    // Should find after insert
    ExprEntry const* entry = avail_expr_lookup(table, &key);
    ASSERT_NOT_NULL(entry);
    ASSERT_EQ(entry->value, result);
    
    avail_expr_destroy(table);
}

TEST(avail_expr_clear) {
    AvailableExpressions* table = avail_expr_create(64);
    ASSERT_NOT_NULL(table);
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* x = ir_value_create_register(i32, "x");

    ExprKey const key = {
        .opcode = IR_NEG, .operands = {x, nullptr, nullptr, nullptr}, .operand_count = 1};

    avail_expr_insert(table, &key, x, nullptr);
    ASSERT_EQ(table->entry_count, 1);
    
    avail_expr_clear(table);
    ASSERT_EQ(table->entry_count, 0);
    ASSERT_NULL(avail_expr_lookup(table, &key));
    
    avail_expr_destroy(table);
}

TEST(avail_expr_key_equal) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* x = ir_value_create_register(i32, "x");
    IRValue* y = ir_value_create_register(i32, "y");

    ExprKey const key1 = {.opcode = IR_ADD, .operands = {x, y}, .operand_count = 2};
    ExprKey const key2 = {.opcode = IR_ADD, .operands = {x, y}, .operand_count = 2};
    ExprKey const key3 = {.opcode = IR_SUB, .operands = {x, y}, .operand_count = 2};
    ExprKey const key4 = {.opcode = IR_ADD, .operands = {y, x}, .operand_count = 2};

    ASSERT_TRUE(avail_expr_key_equal(&key1, &key2));
    ASSERT_FALSE(avail_expr_key_equal(&key1, &key3));
    ASSERT_FALSE(avail_expr_key_equal(&key1, &key4));  // Different order
}

TEST(avail_expr_make_key) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    IRValue* x = ir_value_create_const_int(10, IR_TYPE_I32);
    IRValue* y = ir_value_create_const_int(20, IR_TYPE_I32);
    ir_inst_add_operand(add, x);
    ir_inst_add_operand(add, y);

    ExprKey const key = avail_expr_make_key(add);

    ASSERT_EQ(key.opcode, IR_ADD);
    ASSERT_EQ(key.operand_count, 2);
    ASSERT_EQ(key.operands[0], x);
    ASSERT_EQ(key.operands[1], y);
}

// ============================================================================
// Test: CSE Analysis
// ============================================================================

TEST(is_candidate) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    // Arithmetic - yes
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "r");
    ASSERT_TRUE(cse_is_candidate(add));
    
    // Store - no
    IRInstruction* store = ir_inst_create(IR_STORE, nullptr);
    ASSERT_FALSE(cse_is_candidate(store));
    
    // Return - no
    IRInstruction* ret = ir_inst_create(IR_RET, nullptr);
    ASSERT_FALSE(cse_is_candidate(ret));
    
    // Without result - no
    IRInstruction* add2 = ir_inst_create(IR_ADD, i32);
    add2->result = nullptr;
    ASSERT_FALSE(cse_is_candidate(add2));
}

TEST(is_commutative) {
    ASSERT_TRUE(cse_is_commutative(IR_ADD));
    ASSERT_TRUE(cse_is_commutative(IR_MUL));
    ASSERT_TRUE(cse_is_commutative(IR_AND));
    ASSERT_TRUE(cse_is_commutative(IR_OR));
    ASSERT_TRUE(cse_is_commutative(IR_CMP_EQ));
    
    ASSERT_FALSE(cse_is_commutative(IR_SUB));
    ASSERT_FALSE(cse_is_commutative(IR_DIV));
    ASSERT_FALSE(cse_is_commutative(IR_CMP_LT));
}

TEST(normalize_key) {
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
    
    ASSERT_TRUE(avail_expr_key_equal(&key1, &key2));
    
    // For non-commutative, order should be preserved
    ExprKey key3 = {.opcode = IR_SUB, .operands = {x, y}, .operand_count = 2};
    ExprKey key4 = {.opcode = IR_SUB, .operands = {y, x}, .operand_count = 2};
    
    cse_normalize_key(&key3);
    cse_normalize_key(&key4);
    
    ASSERT_FALSE(avail_expr_key_equal(&key3, &key4));
}

// ============================================================================
// Test: Local CSE
// ============================================================================

TEST(local_cse_simple) {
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
    
    ASSERT_EQ(entry->inst_count, 5);
    
    CSEConfig cfg = cse_default_config();
    cfg.local_only = true;
    
    CSEStats stats = {};
    bool const changed = cse_function(func, &cfg, &stats);

    ASSERT_TRUE(changed);
    ASSERT_EQ(stats.expressions_eliminated, 1);
    ASSERT_EQ(entry->inst_count, 4);
    
    cleanup_module();
}

TEST(local_cse_no_redundancy) {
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

    ASSERT_FALSE(changed);
    ASSERT_EQ(stats.expressions_eliminated, 0);
    
    cleanup_module();
}

// ============================================================================
// Test: Global CSE
// ============================================================================

TEST(global_cse_across_blocks) {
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

    ASSERT_TRUE(changed);
    ASSERT_EQ(stats.expressions_eliminated, 1);
    
    cleanup_module();
}

// ============================================================================
// Test: Module-Level CSE
// ============================================================================

TEST(cse_module) {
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

    ASSERT_TRUE(changed);
    ASSERT_TRUE(stats.expressions_eliminated >= 1);
    
    cleanup_module();
}

// ============================================================================
// Test: Edge Cases
// ============================================================================

TEST(null_inputs) {
    ASSERT_FALSE(cse_function(nullptr, nullptr, nullptr));
    ASSERT_FALSE(cse_module(nullptr, nullptr, nullptr));
    ASSERT_FALSE(cse_local(nullptr, nullptr, nullptr));
    ASSERT_FALSE(cse_global(nullptr, nullptr, nullptr));
    ASSERT_FALSE(cse_local_block(nullptr, nullptr, nullptr));
    
    // avail_expr_create(0) uses default size, should succeed
    AvailableExpressions* table = avail_expr_create(0);
    ASSERT_NOT_NULL(table);
    avail_expr_destroy(table);
    
    avail_expr_destroy(nullptr);  // Should not crash
}

TEST(empty_function) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "empty", func_type);
    
    CSEStats stats = {};
    bool const changed = cse_function(func, nullptr, &stats);

    ASSERT_FALSE(changed);
    
    cleanup_module();
}

// ============================================================================
// Test: Debug Output
// ============================================================================

TEST(print_stats) {
    CSEStats const stats = {
        .expressions_eliminated = 5, .instructions_removed = 5, .memory_ops_eliminated = 2};

    cse_print_stats(&stats);
    cse_print_stats(nullptr);  // Should not crash
}

TEST(print_available) {
    AvailableExpressions* table = avail_expr_create(64);
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRValue* x = ir_value_create_register(i32, "x");

    ExprKey const key = {.opcode = IR_NEG, .operands = {x}, .operand_count = 1};
    avail_expr_insert(table, &key, x, nullptr);
    
    cse_print_available(table);
    cse_print_available(nullptr);  // Should not crash
    
    avail_expr_destroy(table);
}

// ============================================================================
// Main
// ============================================================================

static void run_cse_config_table_tests(int& passed, int& failed) {
    printf("--- Configuration Tests ---\n");
    RUN_TEST(config_defaults);
    RUN_TEST(config_aggressive);
    
    printf("\n--- Expression Table Tests ---\n");
    RUN_TEST(avail_expr_create_destroy);
    RUN_TEST(avail_expr_insert_lookup);
    RUN_TEST(avail_expr_clear);
}

static void run_cse_table_detail_tests(int& passed, int& failed) {
    RUN_TEST(avail_expr_key_equal);
    RUN_TEST(avail_expr_make_key);
}

static void run_cse_analysis_tests(int& passed, int& failed) {
    printf("\n--- CSE Analysis Tests ---\n");
    RUN_TEST(is_candidate);
    RUN_TEST(is_commutative);
    RUN_TEST(normalize_key);
}

static void run_cse_local_global_tests(int& passed, int& failed) {
    printf("\n--- Local CSE Tests ---\n");
    RUN_TEST(local_cse_simple);
    RUN_TEST(local_cse_no_redundancy);
    
    printf("\n--- Global CSE Tests ---\n");
    RUN_TEST(global_cse_across_blocks);
    
    printf("\n--- Module-Level Tests ---\n");
    RUN_TEST(cse_module);
}

static void run_cse_edge_debug_tests(int& passed, int& failed) {
    printf("\n--- Edge Case Tests ---\n");
    RUN_TEST(null_inputs);
    RUN_TEST(empty_function);
    
    printf("\n--- Debug Output Tests ---\n");
    RUN_TEST(print_stats);
    RUN_TEST(print_available);
}

int main(void) {
    int passed = 0;
    int failed = 0;
    printf("========================================\n");
    printf("Common Subexpression Elimination Tests\n");
    printf("========================================\n\n");
    run_cse_config_table_tests(passed, failed);
    run_cse_table_detail_tests(passed, failed);
    run_cse_analysis_tests(passed, failed);
    run_cse_local_global_tests(passed, failed);
    run_cse_edge_debug_tests(passed, failed);
    
    printf("\n========================================\n");
    printf("Results: Passed: %d, Failed: %d, Total: %d\n", passed, failed, passed + failed);
    printf("========================================\n");
    
    return failed > 0 ? 1 : 0;
}
