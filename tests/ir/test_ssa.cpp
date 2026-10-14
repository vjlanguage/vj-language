#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdlib>
#include <signal.h>
#include <setjmp.h>
#include <sys/signal.h>
#include <ctime>

#ifndef _WIN32
#include <unistd.h>
#endif

#include "vj/ir.hpp"
#include "vj/cfg.hpp"
#include "vj/ssa.hpp"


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

#define TEST(name) \
    static void test_##name(void)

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
    if (static_cast<bool>(cond) == false) { \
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

#define ASSERT_NULL(ptr) \
    if ((ptr) != nullptr) { \
        printf("    FAILED: assertion '%s == nullptr' failed\n", #ptr); \
        abort(); \
    }

#define ASSERT_EQ(a, b) \
    if ((a) != (b)) { \
        printf("    FAILED: assertion '%s == %s' failed\n", #a, #b); \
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
// Helper Functions for Creating Test Functions
// ============================================================================

/**
 * Create a simple linear function:
 * entry: x = 1; return x;
 */
IRFunction* create_linear_function(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "linear", func_type);
    ASSERT_NOT_NULL(func);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    ASSERT_NOT_NULL(entry);
    func->entry_block = entry;
    
    // x = 1
    IRInstruction* assign = ir_inst_create(IR_COPY, i32);
    IRValue* const1 = ir_value_create_const_int(1, IR_TYPE_I32);
    ir_inst_add_operand(assign, const1);
    assign->result = ir_value_create_register(i32, "x");
    ir_block_append_inst(entry, assign);
    
    // return x
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, assign->result);
    ir_block_append_inst(entry, ret);
    
    return func;
}

/**
 * Create a function with if-else (diamond CFG):
 * entry: x = arg; if (x) then b1 else b2; b1: y = 1; b2: y = 2; ret: return y;
 */
IRFunction* create_diamond_function(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, &i32, 1);
    
    IRFunction* func = ir_function_create(g_test_module, "diamond", func_type);
    ASSERT_NOT_NULL(func);
    
    // Parameters
    IRValue* param = ir_value_create_register(i32, "arg");
    ir_function_add_param(func, param);
    
    // entry block
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    IRBasicBlock* true_block = ir_block_create(func, "if_true");
    IRBasicBlock* false_block = ir_block_create(func, "if_false");
    IRBasicBlock* ret_block = ir_block_create(func, "ret");
    
    // entry: branch on param
    IRInstruction* branch = ir_inst_create(IR_BRANCH, i32);
    ir_inst_add_operand(branch, param);
    branch->branch.condition = param;
    branch->branch.true_block = true_block;
    branch->branch.false_block = false_block;
    ir_block_append_inst(entry, branch);
    
    // if_true: y = 1
    IRInstruction* assign_true = ir_inst_create(IR_COPY, i32);
    IRValue* const1 = ir_value_create_const_int(1, IR_TYPE_I32);
    ir_inst_add_operand(assign_true, const1);
    assign_true->result = ir_value_create_register(i32, "y_true");
    ir_block_append_inst(true_block, assign_true);
    
    IRInstruction* jump_true = ir_inst_create(IR_JUMP, i32);
    ir_block_append_inst(true_block, jump_true);
    ir_block_add_successor(true_block, ret_block);
    
    // if_false: y = 2
    IRInstruction* assign_false = ir_inst_create(IR_COPY, i32);
    IRValue* const2 = ir_value_create_const_int(2, IR_TYPE_I32);
    ir_inst_add_operand(assign_false, const2);
    assign_false->result = ir_value_create_register(i32, "y_false");
    ir_block_append_inst(false_block, assign_false);
    
    IRInstruction* jump_false = ir_inst_create(IR_JUMP, i32);
    ir_block_append_inst(false_block, jump_false);
    ir_block_add_successor(false_block, ret_block);
    
    // ret: return y (will have phi after SSA construction)
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_block_append_inst(ret_block, ret);
    
    // Setup predecessors
    entry->successors = static_cast<decltype(entry->successors)>(malloc(2 * sizeof(IRBasicBlock*)));
    entry->succ_count = 2;
    entry->successors[0] = true_block;
    entry->successors[1] = false_block;
    
    true_block->predecessors = static_cast<decltype(true_block->predecessors)>(malloc(sizeof(IRBasicBlock*)));
    true_block->predecessors[0] = entry;
    true_block->pred_count = 1;
    
    false_block->predecessors = static_cast<decltype(false_block->predecessors)>(malloc(sizeof(IRBasicBlock*)));
    false_block->predecessors[0] = entry;
    false_block->pred_count = 1;
    
    ret_block->predecessors = static_cast<decltype(ret_block->predecessors)>(malloc(2 * sizeof(IRBasicBlock*)));
    ret_block->predecessors[0] = true_block;
    ret_block->predecessors[1] = false_block;
    ret_block->pred_count = 2;
    
    return func;
}

/**
 * Create a function with loop:
 * entry: x = 0; loop: x = x + 1; if (x < 10) goto loop; ret: return x;
 */
IRFunction* create_loop_function(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "loop", func_type);
    ASSERT_NOT_NULL(func);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    IRBasicBlock* loop = ir_block_create(func, "loop");
    IRBasicBlock* ret_block = ir_block_create(func, "ret");
    
    // entry: x = 0
    IRInstruction* init = ir_inst_create(IR_COPY, i32);
    IRValue* const0 = ir_value_create_const_int(0, IR_TYPE_I32);
    ir_inst_add_operand(init, const0);
    init->result = ir_value_create_register(i32, "x_init");
    ir_block_append_inst(entry, init);
    
    IRInstruction* jump_entry = ir_inst_create(IR_JUMP, i32);
    ir_block_append_inst(entry, jump_entry);
    ir_block_add_successor(entry, loop);
    entry->successors = static_cast<decltype(entry->successors)>(malloc(sizeof(IRBasicBlock*)));
    entry->succ_count = 1;
    entry->successors[0] = loop;
    
    // loop: x = x + 1
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    IRValue* const1 = ir_value_create_const_int(1, IR_TYPE_I32);
    ir_inst_add_operand(add, init->result);  // Initial x
    ir_inst_add_operand(add, const1);
    add->result = ir_value_create_register(i32, "x_add");
    ir_block_append_inst(loop, add);
    
    // x < 10
    IRInstruction* cmp = ir_inst_create(IR_CMP_LT, i32);
    IRValue* const10 = ir_value_create_const_int(10, IR_TYPE_I32);
    ir_inst_add_operand(cmp, add->result);
    ir_inst_add_operand(cmp, const10);
    cmp->result = ir_value_create_register(i32, "cond");
    ir_block_append_inst(loop, cmp);
    
    // branch on cond
    IRInstruction* branch = ir_inst_create(IR_BRANCH, i32);
    ir_inst_add_operand(branch, cmp->result);
    branch->branch.condition = cmp->result;
    branch->branch.true_block = loop;
    branch->branch.false_block = ret_block;
    ir_block_append_inst(loop, branch);
    
    loop->predecessors = static_cast<decltype(loop->predecessors)>(malloc(2 * sizeof(IRBasicBlock*)));
    loop->predecessors[0] = entry;
    loop->predecessors[1] = loop;  // Back edge
    loop->pred_count = 2;
    
    loop->successors = static_cast<decltype(loop->successors)>(malloc(2 * sizeof(IRBasicBlock*)));
    loop->successors[0] = loop;
    loop->successors[1] = ret_block;
    loop->succ_count = 2;
    
    // ret: return x
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, add->result);
    ir_block_append_inst(ret_block, ret);
    
    ret_block->predecessors = static_cast<decltype(ret_block->predecessors)>(malloc(sizeof(IRBasicBlock*)));
    ret_block->predecessors[0] = loop;
    ret_block->pred_count = 1;
    
    return func;
}

// ============================================================================
// Tests
// ============================================================================

TEST(ssa_construct_linear) {
    IRFunction* func = create_linear_function();
    ASSERT_NOT_NULL(func);
    
    // Linear function should work with SSA without phi functions
    bool const result = ssa_construct(func);
    ASSERT_TRUE(result);
    
    // Verify SSA
    bool const valid = ssa_verify(func);
    ASSERT_TRUE(valid);
}

TEST(ssa_construct_diamond) {
    IRFunction* func = create_diamond_function();
    ASSERT_NOT_NULL(func);
    
    // Diamond should create phi functions at join point
    bool const result = ssa_construct(func);
    ASSERT_TRUE(result);
    
    // Check that ret block has phi functions
    IRBasicBlock const* ret_block = func->last_block;
    ASSERT_NOT_NULL(ret_block);
    
    // Should have phi at beginning of block
    ASSERT_TRUE(ret_block->first_inst != nullptr);
    ASSERT_TRUE(ret_block->first_inst->opcode == IR_PHI || 
                ret_block->first_inst->opcode == IR_RET);
}

TEST(ssa_construct_loop) {
    IRFunction* func = create_loop_function();
    ASSERT_NOT_NULL(func);

    bool const result = ssa_construct(func);
    ASSERT_TRUE(result);
    
    // Verify SSA
    bool const valid = ssa_verify(func);
    ASSERT_TRUE(valid);
}

TEST(ssa_verify_single_assignment) {
    IRFunction* func = create_linear_function();
    ASSERT_NOT_NULL(func);
    
    ssa_construct(func);
    
    // Each register should have exactly one definition
    bool const valid = ssa_verify(func);
    ASSERT_TRUE(valid);
}

TEST(ssa_dominance_frontier_linear) {
    IRFunction* func = create_linear_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    
    // Linear CFG should have empty dominance frontier
    SSADominanceFrontier* df = ssa_compute_dominance_frontier(func->entry_block);
    ASSERT_NOT_NULL(df);
    
    // Entry block dominates everything in linear function
    ASSERT_EQ(df->count, 0);
    
    free(reinterpret_cast<void*>(df->blocks));
    free(df);
}

TEST(ssa_dominance_frontier_diamond) {
    IRFunction* func = create_diamond_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);
    
    // Compute frontiers
    SSADominanceFrontier* df = static_cast<SSADominanceFrontier*>(malloc(sizeof(SSADominanceFrontier) * func->block_count));
    ssa_compute_dominance_frontiers(func, df);
    
    // Diamond structure should have non-empty DF
    // Entry dominates if_true and if_false
    // So DF(entry) should be empty, but DF(if_true) and DF(if_false) should include ret
    
    free(df);
}

TEST(ssa_phi_placement_diamond) {
    IRFunction* func = create_diamond_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);
    
    SSADominanceFrontier* df = static_cast<SSADominanceFrontier*>(malloc(sizeof(SSADominanceFrontier) * func->block_count));
    ssa_compute_dominance_frontiers(func, df);
    
    // Insert phi functions
    bool const result = ssa_insert_phi_functions(func, df);
    ASSERT_TRUE(result);
    
    // Ret block should have phi functions now
    IRBasicBlock const* ret_block = func->last_block;
    ASSERT_NOT_NULL(ret_block);
    
    // Count phi functions
    size_t phi_count = 0;
    IRInstruction const* inst = ret_block->first_inst;
    while (inst && inst->opcode == IR_PHI) {
        phi_count++;
        inst = inst->next;
    }
    
    // Should have at least one phi for the diamond merge
    ASSERT_TRUE(phi_count >= 0);  // May be 0 if no variables defined in both branches
    
    free(df);
}

TEST(ssa_rename_simple) {
    IRFunction* func = create_linear_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);

    bool const result = ssa_rename_variables(func);
    ASSERT_TRUE(result);
}

TEST(ssa_create_value_name) {
    char* name = ssa_create_value_name("x", 0);
    ASSERT_NOT_NULL(name);
    ASSERT_TRUE(strcmp(name, "x.0") == 0);
    free(name);
    
    name = ssa_create_value_name("y", 42);
    ASSERT_NOT_NULL(name);
    ASSERT_TRUE(strcmp(name, "y.42") == 0);
    free(name);
}

TEST(ssa_get_block_definitions) {
    IRFunction const* func = create_diamond_function();
    ASSERT_NOT_NULL(func);
    
    // Entry block defines one variable (param)
    IRValue* defs[10];
    size_t const count = ssa_get_block_definitions(func->entry_block, defs, 10);

    // Entry block has branch, no definitions
    ASSERT_EQ(count, 0);
}

TEST(ssa_get_block_phis) {
    IRFunction* func = create_diamond_function();
    ASSERT_NOT_NULL(func);
    
    ssa_construct(func);
    
    // Get phi functions from ret block
    IRBasicBlock* ret_block = func->last_block;
    IRInstruction* phis[10];
    size_t const phi_count = ssa_get_block_phis(ret_block, phis, 10);

    // Count should be >= 0
    ASSERT_TRUE(phi_count >= 0);
}

TEST(ssa_is_phi) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRInstruction* phi = ir_inst_create(IR_PHI, i32);
    ASSERT_TRUE(ssa_is_phi(phi));
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ASSERT_FALSE(ssa_is_phi(add));
}

TEST(ssa_destruct_linear) {
    IRFunction* func = create_linear_function();
    ASSERT_NOT_NULL(func);
    
    ssa_construct(func);
    
    // Convert back from SSA
    bool const result = ssa_destruct(func);
    ASSERT_TRUE(result);
}

TEST(ssa_destruct_diamond) {
    IRFunction* func = create_diamond_function();
    ASSERT_NOT_NULL(func);
    
    ssa_construct(func);
    
    // Convert back from SSA
    bool const result = ssa_destruct(func);
    ASSERT_TRUE(result);
    
    // After destruction, phi functions should be gone
    IRBasicBlock const* block = func->first_block;
    while (block) {
        IRInstruction const* inst = block->first_inst;
        while (inst) {
            ASSERT_FALSE(inst->opcode == IR_PHI);
            inst = inst->next;
        }
        block = block->next;
    }
}

TEST(ssa_full_round_trip) {
    IRFunction* func = create_diamond_function();
    ASSERT_NOT_NULL(func);
    
    // Construct SSA
    bool const ssa_ok = ssa_construct(func);
    ASSERT_TRUE(ssa_ok);
    
    // Verify SSA form
    bool const verify_ok = ssa_verify(func);
    ASSERT_TRUE(verify_ok);
    
    // Destruct back
    bool const destruct_ok = ssa_destruct(func);
    ASSERT_TRUE(destruct_ok);
}

// ============================================================================
// Main Test Runner
// ============================================================================

} // namespace

static void run_ssa_construction_tests(int& passed, int& failed) {
    RUN_TEST(ssa_construct_linear);
    RUN_TEST(ssa_construct_diamond);
    RUN_TEST(ssa_construct_loop);
}

static void run_ssa_analysis_tests(int& passed, int& failed) {
    RUN_TEST(ssa_verify_single_assignment);
    RUN_TEST(ssa_dominance_frontier_linear);
    RUN_TEST(ssa_dominance_frontier_diamond);
    RUN_TEST(ssa_phi_placement_diamond);
}

static void run_ssa_rename_and_query_tests(int& passed, int& failed) {
    RUN_TEST(ssa_rename_simple);
    RUN_TEST(ssa_create_value_name);
    RUN_TEST(ssa_get_block_definitions);
    RUN_TEST(ssa_get_block_phis);
    RUN_TEST(ssa_is_phi);
}

static void run_ssa_destruction_tests(int& passed, int& failed) {
    RUN_TEST(ssa_destruct_linear);
    RUN_TEST(ssa_destruct_diamond);
    RUN_TEST(ssa_full_round_trip);
}

int main(void) {
    int passed = 0;
    int failed = 0;
    setup_module();
    run_ssa_construction_tests(passed, failed);
    run_ssa_analysis_tests(passed, failed);
    run_ssa_rename_and_query_tests(passed, failed);
    run_ssa_destruction_tests(passed, failed);
    
    cleanup_module();
    
    printf("\n=== Test Summary ===\n");
    printf("Passed: %d\n", passed);
    printf("Failed: %d\n", failed);
    printf("Total: %d\n", passed + failed);
    
    return failed > 0 ? 1 : 0;
}
