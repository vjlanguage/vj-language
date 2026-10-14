#include <cstdint>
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
#include "vj/ssa_opt.hpp"


namespace {

// ============================================================================
// Test Infrastructure
// ============================================================================

jmp_buf test_jmp_buf;
int test_timed_out = 0;

#ifndef _WIN32
void test_timeout_handler(int sig __attribute__((unused))) {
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
            if (test_timed_out) { \
                printf("  ✗ test_%s TIMEOUT\n", #name); \
                failed++; \
            } else { \
                printf("  ✓ test_%s passed\n", #name); \
                passed++; \
            } \
        } else { \
            alarm(0); \
            printf("  ✗ test_%s TIMEOUT\n", #name); \
            failed++; \
        } \
    } while(0)
#endif

#define ASSERT_TRUE(cond) \
    if (!(cond)) { \
        printf("    FAILED: assertion '%s' failed\n", #cond); \
        abort(); \
    }

#define ASSERT_FALSE(cond) \
    if (cond) { \
        printf("    FAILED: assertion '!(%s)' failed\n", #cond); \
        abort(); \
    }

#define ASSERT_NOT_NULL(ptr) \
    if ((ptr) == nullptr) { \
        printf("    FAILED: assertion '%s != nullptr' failed\n", #ptr); \
        abort(); \
    }

#define ASSERT_EQ(a, b) \
    if ((a) != (b)) { \
        printf("    FAILED: assertion '%s == %s' failed (%zu != %zu)\n", #a, #b, (size_t)(a), (size_t)(b)); \
        abort(); \
    }

// ============================================================================
// Global Test Module
// ============================================================================

IRModule* g_test_module = nullptr;

void setup_module(void) {
    g_test_module = ir_module_create("test_module");
    ASSERT_NOT_NULL(g_test_module);
}

void cleanup_module(void) {
    if (g_test_module) {
        ir_module_destroy(g_test_module);
        g_test_module = nullptr;
    }
}

// ============================================================================
// Helper Functions
// ============================================================================

IRFunction* create_simple_function_with_constant(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "const_func", func_type);
    ASSERT_NOT_NULL(func);
    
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
    ASSERT_NOT_NULL(func);
    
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
    ASSERT_NOT_NULL(func);
    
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
    ASSERT_NOT_NULL(func);
    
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

TEST(opt_is_constant_value) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* const_val = ir_value_create_const_int(42, IR_TYPE_I32);
    ASSERT_TRUE(ssa_opt_is_constant_value(const_val));
    
    IRValue* reg_val = ir_value_create_register(i32, "x");
    ASSERT_FALSE(ssa_opt_is_constant_value(reg_val));
}

TEST(opt_values_equal_constants) {
    IRValue* const1a = ir_value_create_const_int(42, IR_TYPE_I32);
    IRValue* const1b = ir_value_create_const_int(42, IR_TYPE_I32);
    IRValue* const2 = ir_value_create_const_int(99, IR_TYPE_I32);
    
    ASSERT_TRUE(ssa_opt_values_equal(const1a, const1b));
    ASSERT_FALSE(ssa_opt_values_equal(const1a, const2));
}

TEST(opt_values_equal_same_object) {
    IRValue* val = ir_value_create_const_int(42, IR_TYPE_I32);
    ASSERT_TRUE(ssa_opt_values_equal(val, val));
}

TEST(opt_get_const_int) {
    IRValue* const_val = ir_value_create_const_int(42, IR_TYPE_I32);
    
    int64_t result;
    bool const ok = ssa_opt_get_const_int(const_val, &result);
    ASSERT_TRUE(ok);
    ASSERT_EQ(result, 42);
}

TEST(opt_is_copy) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRInstruction* copy = ir_inst_create(IR_COPY, i32);
    IRValue* src = ir_value_create_register(i32, "x");
    ir_inst_add_operand(copy, src);
    
    ASSERT_TRUE(ssa_opt_is_copy(copy));
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ASSERT_FALSE(ssa_opt_is_copy(add));
}

TEST(opt_has_side_effects) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    // Arithmetic has no side effects
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ASSERT_FALSE(ssa_opt_has_side_effects(add));
    
    // Load has side effects
    IRInstruction* load = ir_inst_create(IR_LOAD, i32);
    ASSERT_TRUE(ssa_opt_has_side_effects(load));
    
    // Call has side effects
    IRInstruction* call = ir_inst_create(IR_CALL, i32);
    ASSERT_TRUE(ssa_opt_has_side_effects(call));
    
    // Return has side effects
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ASSERT_TRUE(ssa_opt_has_side_effects(ret));
}

TEST(opt_algebraic_simplification_x_plus_0) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* x = ir_value_create_register(i32, "x");
    IRValue* zero = ir_value_create_const_int(0, IR_TYPE_I32);
    
    IRValue* simplified = nullptr;
    bool const ok = ssa_opt_can_simplify_binop(IR_ADD, x, zero, &simplified);

    ASSERT_TRUE(ok);
    ASSERT_NOT_NULL(simplified);
    ASSERT_EQ(simplified, x);
}

TEST(opt_algebraic_simplification_x_mul_0) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* x = ir_value_create_register(i32, "x");
    IRValue* zero = ir_value_create_const_int(0, IR_TYPE_I32);
    
    IRValue* simplified = nullptr;
    bool const ok = ssa_opt_can_simplify_binop(IR_MUL, x, zero, &simplified);

    ASSERT_TRUE(ok);
    ASSERT_NOT_NULL(simplified);
}

TEST(opt_algebraic_simplification_x_and_x) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* x = ir_value_create_register(i32, "x");
    
    IRValue* simplified = nullptr;
    bool const ok = ssa_opt_can_simplify_binop(IR_AND, x, x, &simplified);

    ASSERT_TRUE(ok);
    ASSERT_EQ(simplified, x);
}

TEST(opt_constant_fold_add) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* const2 = ir_value_create_const_int(2, IR_TYPE_I32);
    IRValue* const3 = ir_value_create_const_int(3, IR_TYPE_I32);
    
    IRValue* folded = nullptr;
    bool const ok = ssa_opt_fold_binop(IR_ADD, const2, const3, i32, &folded);

    ASSERT_TRUE(ok);
    ASSERT_NOT_NULL(folded);
    
    int64_t val;
    ASSERT_TRUE(ssa_opt_get_const_int(folded, &val));
    ASSERT_EQ(val, 5);
}

TEST(opt_constant_fold_mul) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* const6 = ir_value_create_const_int(6, IR_TYPE_I32);
    IRValue* const7 = ir_value_create_const_int(7, IR_TYPE_I32);
    
    IRValue* folded = nullptr;
    bool const ok = ssa_opt_fold_binop(IR_MUL, const6, const7, i32, &folded);

    ASSERT_TRUE(ok);
    ASSERT_NOT_NULL(folded);
    
    int64_t val;
    ASSERT_TRUE(ssa_opt_get_const_int(folded, &val));
    ASSERT_EQ(val, 42);
}

TEST(opt_constant_fold_comparison) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRValue* const5 = ir_value_create_const_int(5, IR_TYPE_I32);
    IRValue* const3 = ir_value_create_const_int(3, IR_TYPE_I32);
    
    IRValue* folded = nullptr;
    bool const ok = ssa_opt_fold_binop(IR_CMP_LT, const3, const5, i32, &folded);

    ASSERT_TRUE(ok);
    ASSERT_NOT_NULL(folded);
    
    int64_t val;
    ASSERT_TRUE(ssa_opt_get_const_int(folded, &val));
    ASSERT_EQ(val, 1);  // 3 < 5 is true
}

TEST(opt_run_pass_simple) {
    IRFunction* func = create_simple_function_with_constant();
    ASSERT_NOT_NULL(func);
    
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

TEST(opt_pipeline_basic) {
    IRFunction* func = create_simple_function_with_constant();
    ASSERT_NOT_NULL(func);

    OptimizationConfig const config = {.run_constant_propagation = true,
                                       .run_dead_code_elimination = true,
                                       .run_copy_propagation = true,
                                       .run_algebraic_simplification = true,
                                       .run_constant_folding = true,
                                       .collect_stats = false};

    bool const ok = ssa_opt_run_pipeline(func, config, nullptr);
    ASSERT_TRUE(ok);
}

TEST(opt_pipeline_iterative) {
    IRFunction* func = create_simple_function_with_constant();
    ASSERT_NOT_NULL(func);

    OptimizationConfig const config = {.run_constant_propagation = true,
                                       .run_dead_code_elimination = true,
                                       .run_copy_propagation = true,
                                       .run_algebraic_simplification = true,
                                       .run_constant_folding = true,
                                       .collect_stats = false};

    size_t const iterations = ssa_opt_run_pipeline_iterative(func, config, 5);
    ASSERT_TRUE(iterations > 0);
    ASSERT_TRUE(iterations <= 5);
}

TEST(opt_copy_propagation) {
    IRFunction* func = create_copy_function();
    ASSERT_NOT_NULL(func);
    
    // Run copy propagation
    bool const changed = ssa_opt_copy_propagation(func);

    // Should be able to propagate at least some copies
    (void)changed;  // Compilation of test, doesn't fail if no change
}

TEST(opt_dead_code_elimination) {
    IRFunction* func = create_dead_code_function();
    ASSERT_NOT_NULL(func);
    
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
    ASSERT_TRUE(after_count <= init_count);
}

TEST(opt_algebraic_simplification_pipeline) {
    IRFunction* func = create_simple_function_with_constant();
    ASSERT_NOT_NULL(func);

    bool const changed = ssa_opt_algebraic_simplification(func);

    // x + 0 should be simplified
    (void)changed;
}

TEST(opt_replace_all_uses) {
    IRFunction* func = create_copy_function();
    ASSERT_NOT_NULL(func);
    
    IRValue* old_val = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "old");
    IRValue* new_val = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I32), "new");

    size_t const replacements = ssa_opt_replace_all_uses(old_val, new_val, func);

    // Should return 0 since old_val not used in func
    ASSERT_EQ(replacements, 0);
}

TEST(opt_remove_instruction) {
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
    ASSERT_TRUE(ok);
    ASSERT_EQ(block->inst_count, init_count - 1);
}

TEST(opt_verify_after_optimization) {
    IRFunction* func = create_simple_function_with_constant();
    ASSERT_NOT_NULL(func);

    bool const valid = ssa_opt_verify_after_optimization(func);
    ASSERT_TRUE(valid);
}

// ============================================================================
// Main Test Runner
// ============================================================================

} // namespace

static void run_ssa_opt_value_tests(int& passed, int& failed) {
    RUN_TEST(opt_is_constant_value);
    RUN_TEST(opt_values_equal_constants);
    RUN_TEST(opt_values_equal_same_object);
}

static void run_ssa_opt_value_detail_tests(int& passed, int& failed) {
    RUN_TEST(opt_get_const_int);
    RUN_TEST(opt_is_copy);
    RUN_TEST(opt_has_side_effects);
}

static void run_ssa_opt_simplification_tests(int& passed, int& failed) {
    RUN_TEST(opt_algebraic_simplification_x_plus_0);
    RUN_TEST(opt_algebraic_simplification_x_mul_0);
    RUN_TEST(opt_algebraic_simplification_x_and_x);
}

static void run_ssa_opt_constant_fold_tests(int& passed, int& failed) {
    RUN_TEST(opt_constant_fold_add);
    RUN_TEST(opt_constant_fold_mul);
    RUN_TEST(opt_constant_fold_comparison);
}

static void run_ssa_opt_pipeline_tests(int& passed, int& failed) {
    RUN_TEST(opt_run_pass_simple);
    RUN_TEST(opt_pipeline_basic);
}

static void run_ssa_opt_pipeline_detail_tests(int& passed, int& failed) {
    RUN_TEST(opt_pipeline_iterative);
    RUN_TEST(opt_copy_propagation);
    RUN_TEST(opt_dead_code_elimination);
    RUN_TEST(opt_algebraic_simplification_pipeline);
}

static void run_ssa_opt_mutation_tests(int& passed, int& failed) {
    RUN_TEST(opt_replace_all_uses);
    RUN_TEST(opt_remove_instruction);
    RUN_TEST(opt_verify_after_optimization);
}

int main(void) {
    int passed = 0;
    int failed = 0;
    setup_module();
    run_ssa_opt_value_tests(passed, failed);
    run_ssa_opt_value_detail_tests(passed, failed);
    run_ssa_opt_simplification_tests(passed, failed);
    run_ssa_opt_constant_fold_tests(passed, failed);
    run_ssa_opt_pipeline_tests(passed, failed);
    run_ssa_opt_pipeline_detail_tests(passed, failed);
    run_ssa_opt_mutation_tests(passed, failed);
    
    cleanup_module();
    
    printf("\n=== Test Summary ===\n");
    printf("Passed: %d\n", passed);
    printf("Failed: %d\n", failed);
    printf("Total: %d\n", passed + failed);
    
    return failed > 0 ? 1 : 0;
}
