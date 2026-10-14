/**
 * @file test_copy_prop.cpp
 * @brief Tests for Copy Propagation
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
#include "vj/copy_prop.hpp"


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

#define ASSERT_NE(a, b) do { \
    long long const _a = (long long)(a); \
    long long const _b = (long long)(b); \
    if (_a == _b) { \
        printf("ASSERT_NE FAILED: %s != %s (both %lld) at %s:%d\n", \
               #a, #b, _a, __FILE__, __LINE__); \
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

static IRValue* create_int_constant(int value) {
    return ir_value_create_const_int(value, IR_TYPE_I32);
}

// ============================================================================
// Configuration Tests
// ============================================================================

static void test_default_config(void) {
    CopyPropConfig const config = copy_prop_default_config();

    ASSERT_FALSE(config.propagate_through_phi);
    ASSERT_TRUE(config.propagate_constants);
    ASSERT_EQ(config.max_iterations, 10);
}

static void test_aggressive_config(void) {
    CopyPropConfig const config = copy_prop_aggressive_config();

    ASSERT_TRUE(config.propagate_through_phi);
    ASSERT_TRUE(config.propagate_constants);
    ASSERT_EQ(config.max_iterations, 100);
}

// ============================================================================
// Copy Table Tests
// ============================================================================

static void test_copy_table_create(void) {
    CopyTable* table = copy_table_create(32);
    ASSERT_NOT_NULL(table);
    ASSERT_EQ(table->entry_count, 0);
    copy_table_destroy(table);
}

static void test_copy_table_create_default_size(void) {
    CopyTable* table = copy_table_create(0);
    ASSERT_NOT_NULL(table);
    ASSERT_EQ(table->entry_count, 0);
    copy_table_destroy(table);
}

static void test_copy_table_add_lookup(void) {
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    ASSERT_NOT_NULL(v1);
    ASSERT_NOT_NULL(v2);
    
    CopyTable* table = copy_table_create(16);
    ASSERT_NOT_NULL(table);
    
    ASSERT_TRUE(copy_table_add(table, v1, v2));
    ASSERT_EQ(table->entry_count, 1);

    IRValue const* found = copy_table_lookup(table, v1);
    ASSERT_EQ(found, v2);
    
    copy_table_destroy(table);
}

static void test_copy_table_lookup_not_found(void) {
    IRValue* v1 = create_int_constant(1);
    ASSERT_NOT_NULL(v1);
    
    CopyTable* table = copy_table_create(16);
    ASSERT_NOT_NULL(table);

    IRValue const* found = copy_table_lookup(table, v1);
    ASSERT_NULL(found);
    
    copy_table_destroy(table);
}

static void test_copy_table_update(void) {
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    IRValue* v3 = create_int_constant(3);
    
    CopyTable* table = copy_table_create(16);
    ASSERT_NOT_NULL(table);
    
    ASSERT_TRUE(copy_table_add(table, v1, v2));
    ASSERT_EQ(copy_table_lookup(table, v1), v2);
    
    ASSERT_TRUE(copy_table_add(table, v1, v3));
    ASSERT_EQ(copy_table_lookup(table, v1), v3);
    ASSERT_EQ(table->entry_count, 1);  // Same entry updated
    
    copy_table_destroy(table);
}

static void test_copy_table_clear(void) {
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    
    CopyTable* table = copy_table_create(16);
    ASSERT_NOT_NULL(table);
    
    copy_table_add(table, v1, v2);
    ASSERT_EQ(table->entry_count, 1);
    
    copy_table_clear(table);
    ASSERT_EQ(table->entry_count, 0);
    ASSERT_NULL(copy_table_lookup(table, v1));
    
    copy_table_destroy(table);
}

static void test_copy_table_get_root_direct(void) {
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    
    CopyTable* table = copy_table_create(16);
    ASSERT_NOT_NULL(table);
    
    copy_table_add(table, v1, v2);

    IRValue const* root = copy_table_get_root(table, v1);
    ASSERT_EQ(root, v2);
    
    copy_table_destroy(table);
}

static void test_copy_table_get_root_chain(void) {
    IRType* i32 = get_i32();
    IRValue* v1 = ir_value_create_register(i32, "v1");
    IRValue* v2 = ir_value_create_register(i32, "v2");
    IRValue* v3 = ir_value_create_register(i32, "v3");
    
    CopyTable* table = copy_table_create(16);
    ASSERT_NOT_NULL(table);
    
    // v1 -> v2 -> v3
    copy_table_add(table, v1, v2);
    copy_table_add(table, v2, v3);

    IRValue const* root = copy_table_get_root(table, v1);
    ASSERT_EQ(root, v3);
    
    copy_table_destroy(table);
}

static void test_copy_table_get_root_no_copy(void) {
    IRValue* v1 = create_int_constant(1);
    
    CopyTable* table = copy_table_create(16);
    ASSERT_NOT_NULL(table);

    IRValue const* root = copy_table_get_root(table, v1);
    ASSERT_EQ(root, v1);  // Returns self if not in table
    
    copy_table_destroy(table);
}

// ============================================================================
// Copy Detection Tests
// ============================================================================

static void test_is_copy_null(void) {
    ASSERT_FALSE(copy_prop_is_copy(nullptr));
}

static void test_is_copy_instruction(void) {
    IRType* i32 = get_i32();
    IRValue* v1 = create_int_constant(42);
    
    IRInstruction* copy_inst = ir_inst_create(IR_COPY, i32);
    ASSERT_NOT_NULL(copy_inst);
    ir_inst_add_operand(copy_inst, v1);
    
    ASSERT_TRUE(copy_prop_is_copy(copy_inst));
}

static void test_is_not_copy(void) {
    IRType* i32 = get_i32();
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    
    IRInstruction* add_inst = ir_inst_create(IR_ADD, i32);
    ASSERT_NOT_NULL(add_inst);
    ir_inst_add_operand(add_inst, v1);
    ir_inst_add_operand(add_inst, v2);
    
    ASSERT_FALSE(copy_prop_is_copy(add_inst));
}

static void test_get_source(void) {
    IRType* i32 = get_i32();
    IRValue* v1 = create_int_constant(42);
    
    IRInstruction* copy_inst = ir_inst_create(IR_COPY, i32);
    ASSERT_NOT_NULL(copy_inst);
    ir_inst_add_operand(copy_inst, v1);

    IRValue const* source = copy_prop_get_source(copy_inst);
    ASSERT_EQ(source, v1);
}

// ============================================================================
// Copy Propagation Tests
// ============================================================================

static IRModule* g_module = nullptr;

static void setup_module(void) {
    g_module = ir_module_create("test_copy_prop");
    ASSERT_NOT_NULL(g_module);
}

static void cleanup_module(void) {
    if (g_module) {
        ir_module_destroy(g_module);
        g_module = nullptr;
    }
}

static void test_copy_prop_function_null(void) {
    ASSERT_FALSE(copy_prop_function(nullptr, nullptr, nullptr));
}

static void test_copy_prop_empty_function(void) {
    setup_module();
    
    IRType* i32 = get_i32();
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "empty", func_type);
    ASSERT_NOT_NULL(func);
    
    CopyPropStats stats = {};
    bool const changed = copy_prop_function(func, nullptr, &stats);

    ASSERT_FALSE(changed);
    ASSERT_EQ(stats.copies_propagated, 0);
    
    cleanup_module();
}

static void test_copy_prop_simple(void) {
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

    ASSERT_TRUE(changed);
    ASSERT_TRUE(stats.copies_propagated > 0);
    
    // Check that add now uses x directly
    ASSERT_EQ(add_inst->operands[0], x);
    
    cleanup_module();
}

static void test_copy_prop_chain(void) {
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

    ASSERT_TRUE(changed);
    
    // Check that add now uses x directly (through the chain)
    ASSERT_EQ(add_inst->operands[0], x);
    
    cleanup_module();
}

// ============================================================================
// Module Level Tests
// ============================================================================

static void test_copy_prop_module_null(void) {
    ASSERT_FALSE(copy_prop_module(nullptr, nullptr, nullptr));
}

static void test_copy_prop_module_multiple_functions(void) {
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

    ASSERT_TRUE(changed);
    
    // Check both functions propagated
    ASSERT_EQ(add1->operands[0], x1);
    ASSERT_EQ(sub2->operands[0], x2);
    
    cleanup_module();
}

// ============================================================================
// Debug Output Tests
// ============================================================================

static void test_print_stats_null(void) {
    copy_prop_print_stats(nullptr);  // Should not crash
}

static void test_print_stats(void) {
    CopyPropStats const stats = {
        .copies_propagated = 5, .phi_copies_propagated = 2, .iterations_used = 3};
    copy_prop_print_stats(&stats);  // Should print stats
}

static void test_print_table_null(void) {
    copy_prop_print_table(nullptr);  // Should not crash
}

static void test_print_table(void) {
    IRValue* v1 = create_int_constant(1);
    IRValue* v2 = create_int_constant(2);
    
    CopyTable* table = copy_table_create(16);
    ASSERT_NOT_NULL(table);
    copy_table_add(table, v1, v2);
    
    copy_prop_print_table(table);  // Should print table
    
    copy_table_destroy(table);
}

// ============================================================================
// Main
// ============================================================================

static void run_copy_prop_config_tests(void) {
    // Configuration tests
    RUN_TEST(test_default_config);
    RUN_TEST(test_aggressive_config);
}

static void run_copy_prop_table_tests(void) {
    // Copy table tests
    RUN_TEST(test_copy_table_create);
    RUN_TEST(test_copy_table_create_default_size);
    RUN_TEST(test_copy_table_add_lookup);
}

static void run_copy_prop_table_lookup_tests(void) {
    RUN_TEST(test_copy_table_lookup_not_found);
    RUN_TEST(test_copy_table_update);
    RUN_TEST(test_copy_table_clear);
}

static void run_copy_prop_table_root_tests(void) {
    RUN_TEST(test_copy_table_get_root_direct);
    RUN_TEST(test_copy_table_get_root_chain);
    RUN_TEST(test_copy_table_get_root_no_copy);
}

static void run_copy_prop_detection_tests(void) {
    // Copy detection tests
    RUN_TEST(test_is_copy_null);
    RUN_TEST(test_is_copy_instruction);
    RUN_TEST(test_is_not_copy);
    RUN_TEST(test_get_source);
}

static void run_copy_prop_function_tests(void) {
    // Copy propagation tests
    RUN_TEST(test_copy_prop_function_null);
    RUN_TEST(test_copy_prop_empty_function);
    RUN_TEST(test_copy_prop_simple);
    RUN_TEST(test_copy_prop_chain);
}

static void run_copy_prop_module_tests(void) {
    // Module level tests
    RUN_TEST(test_copy_prop_module_null);
    RUN_TEST(test_copy_prop_module_multiple_functions);
}

static void run_copy_prop_debug_tests(void) {
    // Debug output tests
    RUN_TEST(test_print_stats_null);
    RUN_TEST(test_print_stats);
    RUN_TEST(test_print_table_null);
    RUN_TEST(test_print_table);
}

int main(void) {
    printf("=== Copy Propagation Tests ===\n\n");
    run_copy_prop_config_tests();
    run_copy_prop_table_tests();
    run_copy_prop_table_lookup_tests();
    run_copy_prop_table_root_tests();
    run_copy_prop_detection_tests();
    run_copy_prop_function_tests();
    run_copy_prop_module_tests();
    run_copy_prop_debug_tests();
    
    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    
    return tests_passed == tests_run ? 0 : 1;
}
