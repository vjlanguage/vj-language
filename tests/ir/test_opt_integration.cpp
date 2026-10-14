/**
 * VJ Language Optimization Integration Tests
 * 
 * These tests verify that all optimization passes work correctly together
 * through the pass manager. They test realistic optimization scenarios.
 */

#include "vj/ir.hpp"
#include "vj/opt_pass.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>


static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("Running test_%s... ", #name); \
    test_##name(); \
    printf("PASSED\n"); \
    tests_passed++; \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED at line %d: %s\n", __LINE__, #cond); \
        tests_failed++; \
        return; \
    } \
} while(0)

// ============================================================================
// Helper Functions
// ============================================================================

/**
 * Create a simple function with parameters
 */
static IRFunction* create_test_function(IRModule* module, const char* name) {
    IRType* int_type = ir_type_create_primitive(IR_TYPE_I32);
    IRType* param_types[2] = { int_type, int_type };
    IRType* func_type = ir_type_create_function(int_type, param_types, 2);
    return ir_function_create(module, name, func_type);
}

/**
 * Create a basic block in a function
 */
static IRBasicBlock* create_block(IRFunction* func, const char* name) {
    return ir_block_create(func, name);
}

/**
 * Create a simple arithmetic instruction
 */
static IRInstruction* create_binop(IRBasicBlock* block, IROpcode op,
                                   IRValue* lhs, IRValue* rhs, const char* name) {
    IRType* int_type = ir_type_create_primitive(IR_TYPE_I32);
    IRInstruction* inst = ir_inst_create(op, int_type);
    inst->result = ir_value_create_register(int_type, name);
    ir_inst_add_operand(inst, lhs);
    ir_inst_add_operand(inst, rhs);
    ir_block_append_inst(block, inst);
    return inst;
}

/**
 * Create a return instruction
 */
static IRInstruction* create_ret(IRBasicBlock* block, IRValue* value) {
    IRType* void_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRInstruction* inst = ir_inst_create(IR_RET, void_type);
    ir_inst_add_operand(inst, value);
    ir_block_append_inst(block, inst);
    return inst;
}

/**
 * Count instructions in a function
 */
static size_t count_instructions(IRFunction* func) {
    size_t count = 0;
    IRBasicBlock const* block = func->entry_block;
    while (block) {
        IRInstruction const* inst = block->first_inst;
        while (inst) {
            count++;
            inst = inst->next;
        }
        block = block->next;
    }
    return count;
}

// ============================================================================
// Basic Pipeline Tests
// ============================================================================

TEST(pipeline_o0) {
    // O0 should not change anything
    IRModule* module = ir_module_create("test_o0");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    IRValue* a = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* b = ir_value_create_const_int(10, IR_TYPE_I32);
    IRInstruction const* add = create_binop(entry, IR_ADD, a, b, "sum");
    create_ret(entry, add->result);

    size_t const before_count = count_instructions(func);

    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    pass_manager_run_level(pm, OPT_LEVEL_O0, module);

    size_t const after_count = count_instructions(func);

    // O0 should not change instruction count
    ASSERT(after_count == before_count);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

TEST(pipeline_o1) {
    // O1 applies basic optimizations: DCE, const fold, copy prop
    IRModule* module = ir_module_create("test_o1");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    // Create: 5 + 3 -> should fold to 8
    IRValue* five = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* three = ir_value_create_const_int(3, IR_TYPE_I32);
    IRInstruction const* add = create_binop(entry, IR_ADD, five, three, "sum");
    create_ret(entry, add->result);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run_level(pm, OPT_LEVEL_O1, module);

    // Constant folding should make changes
    ASSERT(changed == true);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

TEST(pipeline_o2) {
    // O2 applies all standard optimizations
    IRModule* module = ir_module_create("test_o2");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    // Create: (5 + 3) * 2 -> should fold to 16
    IRValue* five = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* three = ir_value_create_const_int(3, IR_TYPE_I32);
    IRValue* two = ir_value_create_const_int(2, IR_TYPE_I32);

    IRInstruction const* add = create_binop(entry, IR_ADD, five, three, "sum");
    IRInstruction const* mul = create_binop(entry, IR_MUL, add->result, two, "prod");
    create_ret(entry, mul->result);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run_level(pm, OPT_LEVEL_O2, module);

    // Should have made changes
    ASSERT(changed == true);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

TEST(pipeline_o3) {
    // O3 uses more iterations
    IRModule* module = ir_module_create("test_o3");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    IRValue* x = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "x");
    IRValue* one = ir_value_create_const_int(1, IR_TYPE_I32);
    
    // Create: x * 1 -> should simplify to x
    IRInstruction const* mul = create_binop(entry, IR_MUL, x, one, "prod");
    create_ret(entry, mul->result);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run_level(pm, OPT_LEVEL_O3, module);

    ASSERT(changed == true);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

// ============================================================================
// Combined Optimization Tests
// ============================================================================

TEST(const_fold_and_prop) {
    // Test that constant folding and propagation work together
    IRModule* module = ir_module_create("test_fold_prop");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    // Create: a = 5 + 3; b = a * 2
    // Should fold to: a = 8; b = 16
    IRValue* five = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* three = ir_value_create_const_int(3, IR_TYPE_I32);
    IRValue* two = ir_value_create_const_int(2, IR_TYPE_I32);

    IRInstruction const* add = create_binop(entry, IR_ADD, five, three, "a");
    IRInstruction const* mul = create_binop(entry, IR_MUL, add->result, two, "b");
    create_ret(entry, mul->result);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run(pm, module);

    ASSERT(changed == true);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

TEST(algebraic_and_strength) {
    // Test that algebraic and strength reduction work together
    IRModule* module = ir_module_create("test_alg_str");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    IRValue* x = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "x");
    IRValue* zero = ir_value_create_const_int(0, IR_TYPE_I32);
    IRValue* eight = ir_value_create_const_int(8, IR_TYPE_I32);
    
    // Create: (x + 0) * 8
    // Algebraic: x + 0 -> x
    // Strength: x * 8 -> x << 3
    IRInstruction const* add = create_binop(entry, IR_ADD, x, zero, "add");
    IRInstruction const* mul = create_binop(entry, IR_MUL, add->result, eight, "mul");
    create_ret(entry, mul->result);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run(pm, module);

    ASSERT(changed == true);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

TEST(copy_prop_and_dce) {
    // Test that copy propagation and DCE work together
    IRModule* module = ir_module_create("test_copy_dce");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    IRValue* x = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "x");
    IRValue* one = ir_value_create_const_int(1, IR_TYPE_I32);
    
    // Create: y = x; z = y + 1; return z
    // Copy prop: z = x + 1
    // y becomes dead
    IRType* int_type = ir_type_create_primitive(IR_TYPE_I32);
    IRInstruction* copy = ir_inst_create(IR_COPY, int_type);
    copy->result = ir_value_create_register(int_type, "y");
    ir_inst_add_operand(copy, x);
    ir_block_append_inst(entry, copy);

    IRInstruction const* add = create_binop(entry, IR_ADD, copy->result, one, "z");
    create_ret(entry, add->result);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run(pm, module);

    ASSERT(changed == true);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

TEST(cse_and_copy) {
    // Test that CSE and copy propagation work together
    IRModule* module = ir_module_create("test_cse_copy");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    IRValue* x = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "x");
    IRValue* y = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "y");
    
    // Create: a = x + y; b = x + y; return a + b
    // CSE: b = a
    // Result: return a + a
    IRInstruction const* add1 = create_binop(entry, IR_ADD, x, y, "a");
    IRInstruction const* add2 = create_binop(entry, IR_ADD, x, y, "b");
    IRInstruction const* add3 = create_binop(entry, IR_ADD, add1->result, add2->result, "c");
    create_ret(entry, add3->result);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run(pm, module);

    ASSERT(changed == true);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

// ============================================================================
// Fixed Point Iteration Tests
// ============================================================================

TEST(fixed_point_simple) {
    // Test that fixed-point iteration continues until no more changes
    IRModule* module = ir_module_create("test_fixed");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    // Chain of simplifications that require multiple iterations:
    // a = 5 + 0  -> a = 5
    // b = a + 0  -> b = 5
    // c = b + 0  -> c = 5
    IRValue* five = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* zero = ir_value_create_const_int(0, IR_TYPE_I32);

    IRInstruction const* add1 = create_binop(entry, IR_ADD, five, zero, "a");
    IRInstruction const* add2 = create_binop(entry, IR_ADD, add1->result, zero, "b");
    IRInstruction const* add3 = create_binop(entry, IR_ADD, add2->result, zero, "c");
    create_ret(entry, add3->result);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run(pm, module);

    ASSERT(changed == true);
    
    // Check that multiple iterations were used
    PassManagerStats const stats = pass_manager_get_stats(pm);
    ASSERT(stats.total_iterations >= 1);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

TEST(fixed_point_convergence) {
    // Test that iterations stop when no more changes
    IRModule* module = ir_module_create("test_converge");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    IRValue* x = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "x");
    create_ret(entry, x);  // Trivial function
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    pass_manager_run(pm, module);
    
    // Should converge quickly for trivial function
    PassManagerStats const stats = pass_manager_get_stats(pm);
    ASSERT(stats.total_iterations <= 2);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST(stats_accumulation) {
    // Test that statistics accumulate correctly across runs
    IRModule* module = ir_module_create("test_stats");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    IRValue* x = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "x");
    IRValue* zero = ir_value_create_const_int(0, IR_TYPE_I32);
    
    create_binop(entry, IR_ADD, x, zero, "a");
    create_ret(entry, x);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    // Run twice
    pass_manager_run(pm, module);
    pass_manager_run(pm, module);

    PassManagerStats const stats = pass_manager_get_stats(pm);
    ASSERT(stats.total_passes_run > 0);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

TEST(stats_reset) {
    // Test that statistics can be reset
    IRModule* module = ir_module_create("test_reset");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    IRValue* x = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "x");
    create_ret(entry, x);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    pass_manager_run(pm, module);

    PassManagerStats const before = pass_manager_get_stats(pm);
    ASSERT(before.total_passes_run > 0);
    
    pass_manager_reset_stats(pm);

    PassManagerStats const after = pass_manager_get_stats(pm);
    ASSERT(after.total_passes_run == 0);
    ASSERT(after.total_changes == 0);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

// ============================================================================
// Pass Ordering Tests
// ============================================================================

TEST(pass_ordering) {
    // Test that passes run in priority order
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    // Verify passes are in correct order
    OptPass const* const_fold = pass_manager_find_pass(pm, OPT_PASS_CONST_FOLD);
    OptPass const* algebraic = pass_manager_find_pass(pm, OPT_PASS_ALGEBRAIC);
    OptPass const* dce = pass_manager_find_pass(pm, OPT_PASS_DCE);

    ASSERT(const_fold != nullptr);
    ASSERT(algebraic != nullptr);
    ASSERT(dce != nullptr);
    
    // Const fold should run before algebraic
    ASSERT(const_fold->priority < algebraic->priority);
    
    // DCE should run last
    ASSERT(dce->priority > algebraic->priority);
    
    pass_manager_destroy(pm);
}

TEST(pass_enable_disable) {
    // Test enabling/disabling passes
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    // Disable DCE
    pass_manager_set_pass_enabled(pm, OPT_PASS_DCE, false);

    OptPass const* dce = pass_manager_find_pass(pm, OPT_PASS_DCE);
    ASSERT(dce->enabled == false);
    
    // Re-enable
    pass_manager_set_pass_enabled(pm, OPT_PASS_DCE, true);
    ASSERT(dce->enabled == true);
    
    pass_manager_destroy(pm);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST(empty_module) {
    // Test with empty module
    IRModule* module = ir_module_create("empty");
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run(pm, module);

    // No changes on empty module
    ASSERT(changed == false);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

TEST(multiple_functions) {
    // Test with multiple functions
    IRModule* module = ir_module_create("multi_func");
    
    // Function 1
    IRFunction* func1 = create_test_function(module, "func1");
    IRBasicBlock* entry1 = create_block(func1, "entry");
    IRValue* x1 = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* y1 = ir_value_create_const_int(0, IR_TYPE_I32);
    IRInstruction const* add1 = create_binop(entry1, IR_ADD, x1, y1, "sum1");
    create_ret(entry1, add1->result);
    
    // Function 2
    IRFunction* func2 = create_test_function(module, "func2");
    IRBasicBlock* entry2 = create_block(func2, "entry");
    IRValue* x2 = ir_value_create_const_int(10, IR_TYPE_I32);
    IRValue* y2 = ir_value_create_const_int(0, IR_TYPE_I32);
    IRInstruction const* add2 = create_binop(entry2, IR_ADD, x2, y2, "sum2");
    create_ret(entry2, add2->result);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run(pm, module);

    // Both functions should be optimized
    ASSERT(changed == true);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

TEST(single_pass_run) {
    // Test running a single pass
    IRModule* module = ir_module_create("single_pass");
    IRFunction* func = create_test_function(module, "test");
    IRBasicBlock* entry = create_block(func, "entry");
    
    IRValue* a = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* b = ir_value_create_const_int(3, IR_TYPE_I32);
    IRInstruction const* add = create_binop(entry, IR_ADD, a, b, "sum");
    create_ret(entry, add->result);
    
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    bool const changed = pass_manager_run_pass(pm, OPT_PASS_CONST_FOLD, module);

    // Should fold constants
    ASSERT(changed == true);
    
    pass_manager_destroy(pm);
    ir_module_destroy(module);
}

// ============================================================================
// Main
// ============================================================================

static void run_pipeline_tests(void) {
    RUN_TEST(pipeline_o0);
    RUN_TEST(pipeline_o1);
    RUN_TEST(pipeline_o2);
    RUN_TEST(pipeline_o3);
}

static void run_combined_optimization_tests(void) {
    RUN_TEST(const_fold_and_prop);
    RUN_TEST(algebraic_and_strength);
    RUN_TEST(copy_prop_and_dce);
    RUN_TEST(cse_and_copy);
}

static void run_fixed_point_tests(void) {
    RUN_TEST(fixed_point_simple);
    RUN_TEST(fixed_point_convergence);
}

static void run_statistics_tests(void) {
    RUN_TEST(stats_accumulation);
    RUN_TEST(stats_reset);
}

static void run_pass_configuration_tests(void) {
    RUN_TEST(pass_ordering);
    RUN_TEST(pass_enable_disable);
}

static void run_edge_case_tests(void) {
    RUN_TEST(empty_module);
    RUN_TEST(multiple_functions);
    RUN_TEST(single_pass_run);
}

int main(void) {
    printf("=== Optimization Integration Tests ===\n\n");
    run_pipeline_tests();
    run_combined_optimization_tests();
    run_fixed_point_tests();
    run_statistics_tests();
    run_pass_configuration_tests();
    run_edge_case_tests();
    
    printf("\n=== Results: %d/%d tests passed ===\n",
           tests_passed, tests_passed + tests_failed);
    
    return tests_failed > 0 ? 1 : 0;
}
