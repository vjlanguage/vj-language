/**
 * SSA Edge Cases Test Suite
 * 
 * Tests SSA construction for edge cases including:
 * - Unreachable code blocks
 * - Empty blocks
 * - Multiple predecessors
 * - Complex control flow patterns
 * - Roundtrip conversion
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
#include "vj/cfg.hpp"
#include "vj/ssa.hpp"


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
            if (test_timed_out) { printf("  ✗ test_%s TIMEOUT\n", #name); failed++; } \
            else { printf("  ✓ test_%s passed\n", #name); passed++; } \
        } else { \
            alarm(0); printf("  ✗ test_%s TIMEOUT\n", #name); failed++; \
        } \
    } while(0)
#endif

#define ASSERT_TRUE(cond) if (!(cond)) { printf("    FAILED: %s\n", #cond); abort(); }
#define ASSERT_NOT_NULL(ptr) if ((ptr) == nullptr) { printf("    FAILED: %s is nullptr\n", #ptr); abort(); }

// ============================================================================
// Global Module
// ============================================================================

static IRModule* g_test_module = nullptr;

static void setup_module(void) {
    g_test_module = ir_module_create("test_module");
    ASSERT_NOT_NULL(g_test_module);
}

static void cleanup_module(void) {
    if (g_test_module) {
        ir_module_destroy(g_test_module);
        g_test_module = nullptr;
    }
}

// ============================================================================
// Helper Functions - Test Function Creators
// ============================================================================

/**
 * Create a simple function with unreachable code block.
 * entry -> return  (exit_dead is unreachable)
 */
static IRFunction* create_unreachable_function(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "unreachable_test", func_type);
    ASSERT_NOT_NULL(func);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* exit_dead = ir_block_create(func, "exit_dead");
    func->entry_block = entry;
    
    // Entry: return 42
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, ir_value_create_const_int(42, IR_TYPE_I32));
    ir_block_append_inst(entry, ret);
    
    // Dead block (unreachable)
    IRInstruction* ret_dead = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret_dead, ir_value_create_const_int(100, IR_TYPE_I32));
    ir_block_append_inst(exit_dead, ret_dead);
    
    // Setup blocks
    entry->next = exit_dead;
    exit_dead->prev = entry;
    
    func->first_block = entry;
    func->last_block = exit_dead;
    func->block_count = 2;
    
    return func;
}

/**
 * Create a simple function with empty blocks.
 * entry -> jump -> empty_block -> return
 */
static IRFunction* create_empty_blocks_function(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "empty_blocks_test", func_type);
    ASSERT_NOT_NULL(func);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* empty = ir_block_create(func, "empty");
    IRBasicBlock* exit_block = ir_block_create(func, "exit");
    func->entry_block = entry;
    
    // Entry: jump to empty
    IRInstruction* jmp1 = ir_inst_create(IR_JUMP, i32);
    ir_block_append_inst(entry, jmp1);
    entry->successors = static_cast<decltype(entry->successors)>(malloc(sizeof(IRBasicBlock*)));
    entry->successors[0] = empty;
    entry->succ_count = 1;
    
    // Empty: jump to exit (no other instructions)
    IRInstruction* jmp2 = ir_inst_create(IR_JUMP, i32);
    ir_block_append_inst(empty, jmp2);
    empty->successors = static_cast<decltype(empty->successors)>(malloc(sizeof(IRBasicBlock*)));
    empty->successors[0] = exit_block;
    empty->succ_count = 1;
    empty->predecessors = static_cast<decltype(empty->predecessors)>(malloc(sizeof(IRBasicBlock*)));
    empty->predecessors[0] = entry;
    empty->pred_count = 1;
    
    // Exit: return
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, ir_value_create_const_int(0, IR_TYPE_I32));
    ir_block_append_inst(exit_block, ret);
    exit_block->predecessors = static_cast<decltype(exit_block->predecessors)>(malloc(sizeof(IRBasicBlock*)));
    exit_block->predecessors[0] = empty;
    exit_block->pred_count = 1;
    exit_block->successors = nullptr;
    exit_block->succ_count = 0;
    
    entry->next = empty;
    empty->prev = entry;
    empty->next = exit_block;
    exit_block->prev = empty;
    
    func->first_block = entry;
    func->last_block = exit_block;
    func->block_count = 3;
    
    return func;
}

/**
 * Create a function with complex control flow (multiple paths).
 * entry -> (branch) -> block_a, block_b
 * block_a -> merge
 * block_b -> merge  
 * merge -> exit
 */
static IRFunction* create_diamond_function(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "diamond_test", func_type);
    ASSERT_NOT_NULL(func);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* block_a = ir_block_create(func, "block_a");
    IRBasicBlock* block_b = ir_block_create(func, "block_b");
    IRBasicBlock* merge = ir_block_create(func, "merge");
    IRBasicBlock* exit_block = ir_block_create(func, "exit");
    func->entry_block = entry;
    
    // Entry: branch
    IRValue* cond = ir_value_create_const_int(1, IR_TYPE_I1);
    IRInstruction* branch = ir_inst_create(IR_BRANCH, i32);
    ir_inst_add_operand(branch, cond);
    branch->branch.condition = cond;
    branch->branch.true_block = block_a;
    branch->branch.false_block = block_b;
    ir_block_append_inst(entry, branch);
    entry->successors = static_cast<decltype(entry->successors)>(malloc(2 * sizeof(IRBasicBlock*)));
    entry->successors[0] = block_a;
    entry->successors[1] = block_b;
    entry->succ_count = 2;
    
    // Block A: jump to merge
    IRInstruction* jmp_a = ir_inst_create(IR_JUMP, i32);
    ir_block_append_inst(block_a, jmp_a);
    block_a->successors = static_cast<decltype(block_a->successors)>(malloc(sizeof(IRBasicBlock*)));
    block_a->successors[0] = merge;
    block_a->succ_count = 1;
    block_a->predecessors = static_cast<decltype(block_a->predecessors)>(malloc(sizeof(IRBasicBlock*)));
    block_a->predecessors[0] = entry;
    block_a->pred_count = 1;
    
    // Block B: jump to merge
    IRInstruction* jmp_b = ir_inst_create(IR_JUMP, i32);
    ir_block_append_inst(block_b, jmp_b);
    block_b->successors = static_cast<decltype(block_b->successors)>(malloc(sizeof(IRBasicBlock*)));
    block_b->successors[0] = merge;
    block_b->succ_count = 1;
    block_b->predecessors = static_cast<decltype(block_b->predecessors)>(malloc(sizeof(IRBasicBlock*)));
    block_b->predecessors[0] = entry;
    block_b->pred_count = 1;
    
    // Merge: jump to exit
    IRInstruction* jmp_merge = ir_inst_create(IR_JUMP, i32);
    ir_block_append_inst(merge, jmp_merge);
    merge->successors = static_cast<decltype(merge->successors)>(malloc(sizeof(IRBasicBlock*)));
    merge->successors[0] = exit_block;
    merge->succ_count = 1;
    merge->predecessors = static_cast<decltype(merge->predecessors)>(malloc(2 * sizeof(IRBasicBlock*)));
    merge->predecessors[0] = block_a;
    merge->predecessors[1] = block_b;
    merge->pred_count = 2;
    
    // Exit: return
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, ir_value_create_const_int(0, IR_TYPE_I32));
    ir_block_append_inst(exit_block, ret);
    exit_block->predecessors = static_cast<decltype(exit_block->predecessors)>(malloc(sizeof(IRBasicBlock*)));
    exit_block->predecessors[0] = merge;
    exit_block->pred_count = 1;
    exit_block->successors = nullptr;
    exit_block->succ_count = 0;
    
    entry->next = block_a;
    block_a->prev = entry;
    block_a->next = block_b;
    block_b->prev = block_a;
    block_b->next = merge;
    merge->prev = block_b;
    merge->next = exit_block;
    exit_block->prev = merge;
    
    func->first_block = entry;
    func->last_block = exit_block;
    func->block_count = 5;
    
    return func;
}

/**
 * Create a function with a loop (back edge).
 * entry -> loop
 * loop -> (branch) -> loop (back), exit
 * exit -> return
 */
static IRFunction* create_loop_function(void) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func = ir_function_create(g_test_module, "loop_test", func_type);
    ASSERT_NOT_NULL(func);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* loop = ir_block_create(func, "loop");
    IRBasicBlock* exit_block = ir_block_create(func, "exit");
    func->entry_block = entry;
    
    // Entry: jump to loop
    IRInstruction* jmp_entry = ir_inst_create(IR_JUMP, i32);
    ir_block_append_inst(entry, jmp_entry);
    entry->successors = static_cast<decltype(entry->successors)>(malloc(sizeof(IRBasicBlock*)));
    entry->successors[0] = loop;
    entry->succ_count = 1;
    
    // Loop: branch back to self or exit
    IRValue* cond = ir_value_create_const_int(1, IR_TYPE_I1);
    IRInstruction* branch = ir_inst_create(IR_BRANCH, i32);
    ir_inst_add_operand(branch, cond);
    branch->branch.condition = cond;
    branch->branch.true_block = loop;
    branch->branch.false_block = exit_block;
    ir_block_append_inst(loop, branch);
    loop->successors = static_cast<decltype(loop->successors)>(malloc(2 * sizeof(IRBasicBlock*)));
    loop->successors[0] = loop;  // Back edge
    loop->successors[1] = exit_block;
    loop->succ_count = 2;
    loop->predecessors = static_cast<decltype(loop->predecessors)>(malloc(2 * sizeof(IRBasicBlock*)));
    loop->predecessors[0] = entry;
    loop->predecessors[1] = loop;  // Self-loop
    loop->pred_count = 2;
    
    // Exit: return
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, ir_value_create_const_int(0, IR_TYPE_I32));
    ir_block_append_inst(exit_block, ret);
    exit_block->predecessors = static_cast<decltype(exit_block->predecessors)>(malloc(sizeof(IRBasicBlock*)));
    exit_block->predecessors[0] = loop;
    exit_block->pred_count = 1;
    exit_block->successors = nullptr;
    exit_block->succ_count = 0;
    
    entry->next = loop;
    loop->prev = entry;
    loop->next = exit_block;
    exit_block->prev = loop;
    
    func->first_block = entry;
    func->last_block = exit_block;
    func->block_count = 3;
    
    return func;
}

// ============================================================================
// Test Cases - Edge Cases for SSA
// ============================================================================

/**
 * Test SSA construction with unreachable code.
 */
TEST(ssa_edge_unreachable_code) {
    IRFunction* func = create_unreachable_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);

    bool const result = ssa_construct(func);
    ASSERT_TRUE(result);

    bool const valid = ssa_verify(func);
    ASSERT_TRUE(valid);
}

/**
 * Test SSA construction with empty blocks.
 */
TEST(ssa_edge_empty_blocks) {
    IRFunction* func = create_empty_blocks_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);

    bool const result = ssa_construct(func);
    ASSERT_TRUE(result);

    bool const valid = ssa_verify(func);
    ASSERT_TRUE(valid);
}

/**
 * Test SSA construction with diamond (multiple paths).
 */
TEST(ssa_edge_diamond_pattern) {
    IRFunction* func = create_diamond_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);

    bool const result = ssa_construct(func);
    ASSERT_TRUE(result);

    bool const valid = ssa_verify(func);
    ASSERT_TRUE(valid);
}

/**
 * Test SSA construction with loop (back edge).
 */
TEST(ssa_edge_loop_back_edge) {
    IRFunction* func = create_loop_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);

    bool const result = ssa_construct(func);
    ASSERT_TRUE(result);

    bool const valid = ssa_verify(func);
    ASSERT_TRUE(valid);
}

/**
 * Test SSA roundtrip: construct then destruct.
 */
TEST(ssa_edge_roundtrip_unreachable) {
    IRFunction* func = create_unreachable_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);
    
    ssa_construct(func);
    ASSERT_TRUE(ssa_verify(func));

    bool const result = ssa_destruct(func);
    ASSERT_TRUE(result);
}

/**
 * Test SSA roundtrip with diamond pattern.
 */
TEST(ssa_edge_roundtrip_diamond) {
    IRFunction* func = create_diamond_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);
    
    ssa_construct(func);
    ASSERT_TRUE(ssa_verify(func));

    bool const result = ssa_destruct(func);
    ASSERT_TRUE(result);
}

/**
 * Test SSA roundtrip with loop.
 */
TEST(ssa_edge_roundtrip_loop) {
    IRFunction* func = create_loop_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);
    
    ssa_construct(func);
    ASSERT_TRUE(ssa_verify(func));

    bool const result = ssa_destruct(func);
    ASSERT_TRUE(result);
}

/**
 * Test dominance frontier computation with unreachable blocks.
 */
TEST(ssa_edge_dominance_frontier_unreachable) {
    IRFunction* func = create_unreachable_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);
    
    SSADominanceFrontier* df = ssa_compute_dominance_frontier(func->entry_block);
    ASSERT_NOT_NULL(df);
    
    free(reinterpret_cast<void*>(df->blocks));
    free(df);
}

/**
 * Test dominance frontier with diamond pattern.
 */
TEST(ssa_edge_dominance_frontier_diamond) {
    IRFunction* func = create_diamond_function();
    ASSERT_NOT_NULL(func);
    
    cfg_build(func);
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);
    
    SSADominanceFrontier* df_array = static_cast<SSADominanceFrontier*>(malloc(sizeof(SSADominanceFrontier) * func->block_count));
    ssa_compute_dominance_frontiers(func, df_array);
    
    free(df_array);
}

// ============================================================================
// Main Test Runner
// ============================================================================

static void run_ssa_edge_cfg_tests(int& passed, int& failed) {
    RUN_TEST(ssa_edge_unreachable_code);
    RUN_TEST(ssa_edge_empty_blocks);
    RUN_TEST(ssa_edge_diamond_pattern);
    RUN_TEST(ssa_edge_loop_back_edge);
}

static void run_ssa_edge_roundtrip_tests(int& passed, int& failed) {
    RUN_TEST(ssa_edge_roundtrip_unreachable);
    RUN_TEST(ssa_edge_roundtrip_diamond);
    RUN_TEST(ssa_edge_roundtrip_loop);
}

static void run_ssa_edge_dominance_tests(int& passed, int& failed) {
    RUN_TEST(ssa_edge_dominance_frontier_unreachable);
    RUN_TEST(ssa_edge_dominance_frontier_diamond);
}

int main(void) {
    int passed = 0;
    int failed = 0;
    setup_module();
    run_ssa_edge_cfg_tests(passed, failed);
    run_ssa_edge_roundtrip_tests(passed, failed);
    run_ssa_edge_dominance_tests(passed, failed);
    
    cleanup_module();
    
    printf("\n");
    printf("Passed: %d\n", passed);
    printf("Failed: %d\n", failed);
    printf("Total:  %d\n", passed + failed);
    
    return (failed == 0) ? 0 : 1;
}
