/**
 * @file test_cfg.cpp
 * @brief Tests for Control Flow Graph (CFG) analysis
 */

#include "../../include/vj/ir.hpp"
#include "../../include/vj/cfg.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <signal.h>
#include <setjmp.h>
#include <sys/signal.h>

#ifndef _WIN32
#include <unistd.h>
#endif

// Test timeout mechanism
static jmp_buf timeout_jump;
static volatile sig_atomic_t test_timed_out = 0;

#ifndef _WIN32
static void timeout_handler(int sig) {
    (void)sig;
    test_timed_out = 1;
    longjmp(timeout_jump, 1); /* NOLINT(cert-err52-cpp) test harness */
}

static void setup_timeout(unsigned int seconds) {
    test_timed_out = 0;
    signal(SIGALRM, timeout_handler);
    alarm(seconds);
}

static void cancel_timeout(void) {
    alarm(0);
    signal(SIGALRM, SIG_DFL);
}
#else
static void setup_timeout(unsigned int seconds) { (void)seconds; test_timed_out = 0; }
static void cancel_timeout(void) {}
#endif

// Test framework macros
#define TEST(name) [[maybe_unused]] static void test_##name(void)

#ifdef _WIN32
#define RUN_TEST(name) do { \
    printf("Running test_%s...\n", #name); \
    test_##name(); \
    printf("  ✓ test_%s passed\n", #name); \
    tests_passed++; \
} while(0)
#else
#define RUN_TEST(name) do { \
    printf("Running test_%s...\n", #name); \
    if (setjmp(timeout_jump) /* NOLINT(cert-err52-cpp) test harness */ == 0) { \
        setup_timeout(5); \
        test_##name(); \
        cancel_timeout(); \
        printf("  ✓ test_%s passed\n", #name); \
        tests_passed++; \
    } else { \
        cancel_timeout(); \
        fprintf(stderr, "  ✗ test_%s TIMEOUT (exceeded 5 seconds)\n", #name); \
        tests_failed++; \
    } \
} while(0)
#endif

#define ASSERT(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "  ✗ Assertion failed: %s\n", msg); \
        fprintf(stderr, "    at %s:%d\n", __FILE__, __LINE__); \
        longjmp(timeout_jump, 2); /* NOLINT(cert-err52-cpp) test harness */ \
    } \
} while(0)

#define ASSERT_EQ(a, b, msg) ASSERT((a) == (b), msg)
#define ASSERT_NE(a, b, msg) ASSERT((a) != (b), msg)
#define ASSERT_NULL(ptr, msg) ASSERT((ptr) == nullptr, msg)
#define ASSERT_NOT_NULL(ptr, msg) ASSERT((ptr) != nullptr, msg)
#define ASSERT_TRUE(cond, msg) ASSERT((cond) == true, msg)
#define ASSERT_FALSE(cond, msg) ASSERT((cond) == false, msg)

static int tests_passed = 0;
static int tests_failed = 0;
static IRModule* g_test_module = nullptr;

// ============================================================================
// Helper Functions
// ============================================================================

/**
 * Create a simple linear CFG with N blocks in sequence.
 */
static IRFunction* create_linear_cfg(int block_count) {
    if (g_test_module) ir_module_destroy(g_test_module);
    g_test_module = ir_module_create("test_linear");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "linear", func_type);
    
    IRBasicBlock** blocks = (IRBasicBlock**)malloc(block_count * sizeof(IRBasicBlock*));
    for (int i = 0; i < block_count; i++) {
        char name[32];
        snprintf(name, sizeof(name), "bb%d", i);
        blocks[i] = ir_block_create(func, name);
    }
    
    // Connect blocks linearly
    for (int i = 0; i < block_count - 1; i++) {
        IRInstruction* jump = ir_inst_create(IR_JUMP, nullptr);
        ir_block_append_inst(blocks[i], jump);
        ir_block_add_successor(blocks[i], blocks[i + 1]);
    }
    
    // Last block has return
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(blocks[block_count - 1], ret);
    
    free(reinterpret_cast<void*>(blocks));
    return func;
}

/**
 * Create a diamond CFG (entry -> if -> true/false -> merge -> exit).
 */
static IRFunction* create_diamond_cfg(void) {
    if (g_test_module) ir_module_destroy(g_test_module);
    g_test_module = ir_module_create("test_diamond");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "diamond", func_type);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* true_bb = ir_block_create(func, "true_block");
    IRBasicBlock* false_bb = ir_block_create(func, "false_block");
    IRBasicBlock* merge = ir_block_create(func, "merge");
    
    // Entry block: branch
    IRValue* cond = ir_value_create_const_int(1, IR_TYPE_I1);
    IRInstruction* branch = ir_inst_create(IR_BRANCH, nullptr);
    ir_inst_add_operand(branch, cond);
    branch->branch.true_block = true_bb;
    branch->branch.false_block = false_bb;
    ir_block_append_inst(entry, branch);
    ir_block_add_successor(entry, true_bb);
    ir_block_add_successor(entry, false_bb);
    
    // True block: jump to merge
    IRInstruction* jump1 = ir_inst_create(IR_JUMP, nullptr);
    ir_block_append_inst(true_bb, jump1);
    ir_block_add_successor(true_bb, merge);
    
    // False block: jump to merge
    IRInstruction* jump2 = ir_inst_create(IR_JUMP, nullptr);
    ir_block_append_inst(false_bb, jump2);
    ir_block_add_successor(false_bb, merge);
    
    // Merge block: return
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(merge, ret);
    
    return func;
}

/**
 * Create a loop CFG (entry -> loop_header -> loop_body -> loop_header -> exit).
 */
static IRFunction* create_loop_cfg(void) {
    if (g_test_module) ir_module_destroy(g_test_module);
    g_test_module = ir_module_create("test_loop");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(g_test_module, "loop", func_type);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* loop_header = ir_block_create(func, "loop_header");
    IRBasicBlock* loop_body = ir_block_create(func, "loop_body");
    IRBasicBlock* exit = ir_block_create(func, "exit");
    
    // Entry: jump to loop header
    IRInstruction* jump_entry = ir_inst_create(IR_JUMP, nullptr);
    ir_block_append_inst(entry, jump_entry);
    ir_block_add_successor(entry, loop_header);
    
    // Loop header: conditional branch (exit if condition false)
    IRValue* loop_cond = ir_value_create_const_int(1, IR_TYPE_I1);
    IRInstruction* loop_branch = ir_inst_create(IR_BRANCH, nullptr);
    ir_inst_add_operand(loop_branch, loop_cond);
    loop_branch->branch.true_block = loop_body;
    loop_branch->branch.false_block = exit;
    ir_block_append_inst(loop_header, loop_branch);
    ir_block_add_successor(loop_header, loop_body);
    ir_block_add_successor(loop_header, exit);
    
    // Loop body: jump back to header (back edge)
    IRInstruction* jump_back = ir_inst_create(IR_JUMP, nullptr);
    ir_block_append_inst(loop_body, jump_back);
    ir_block_add_successor(loop_body, loop_header);
    
    // Exit: return
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(exit, ret);
    
    return func;
}

// ============================================================================
// CFG Construction Tests
// ============================================================================

TEST(cfg_build_linear) {
    IRFunction* func = create_linear_cfg(3);
    bool const result = cfg_build(func);
    ASSERT_TRUE(result, "CFG build should succeed");
}

TEST(cfg_build_diamond) {
    IRFunction* func = create_diamond_cfg();
    bool const result = cfg_build(func);
    ASSERT_TRUE(result, "CFG build should succeed for diamond");
}

TEST(cfg_build_loop) {
    IRFunction* func = create_loop_cfg();
    bool const result = cfg_build(func);
    ASSERT_TRUE(result, "CFG build should succeed for loop");
}

// ============================================================================
// CFG Verification Tests
// ============================================================================

TEST(cfg_verify_linear) {
    IRFunction* func = create_linear_cfg(3);
    bool const valid = cfg_verify(func);
    ASSERT_TRUE(valid, "Linear CFG should be valid");
}

TEST(cfg_verify_diamond) {
    IRFunction* func = create_diamond_cfg();
    bool const valid = cfg_verify(func);
    ASSERT_TRUE(valid, "Diamond CFG should be valid");
}

TEST(cfg_split_block_rewrites_edges_and_terminator) {
    IRFunction* func = create_linear_cfg(3);
    IRBasicBlock* original = func->first_block->next;
    ASSERT_NOT_NULL(original, "Split source block should exist");
    IRBasicBlock* successor = original->successors[0];
    IRInstruction* moved = original->first_inst;
    ASSERT_NOT_NULL(successor, "Split source successor should exist");
    ASSERT_NOT_NULL(moved, "Split instruction should exist");

    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRInstruction* phi = ir_inst_create(IR_PHI, i64);
    IRValue* phi_value = ir_value_create_const_int(7, IR_TYPE_I64);
    ASSERT_NOT_NULL(phi, "Successor PHI should be created");
    ASSERT_NOT_NULL(phi_value, "PHI incoming value should be created");
    phi->phi.incoming_count = 1;
    phi->phi.values = static_cast<IRValue**>(malloc(sizeof(IRValue*)));
    phi->phi.blocks = static_cast<IRBasicBlock**>(malloc(sizeof(IRBasicBlock*)));
    ASSERT_NOT_NULL(phi->phi.values, "PHI values should be allocated");
    ASSERT_NOT_NULL(phi->phi.blocks, "PHI blocks should be allocated");
    phi->phi.values[0] = phi_value;
    phi->phi.blocks[0] = original;
    ir_block_prepend_inst(successor, phi);

    IRBasicBlock* split = cfg_split_block(original, moved);
    ASSERT_NOT_NULL(split, "Block split should succeed");
    ASSERT_EQ(original->succ_count, 1, "Original block should jump to split block");
    ASSERT_EQ(original->successors[0], split,
              "Original block successor should be the split block");
    ASSERT_EQ(split->pred_count, 1, "Split block should have one predecessor");
    ASSERT_EQ(split->predecessors[0], original,
              "Split block predecessor should be original block");
    ASSERT_EQ(split->succ_count, 1, "Split block should retain its old successor");
    ASSERT_EQ(split->successors[0], successor,
              "Split block should retain the old successor");
    ASSERT_EQ(successor->predecessors[0], split,
              "Old successor predecessor should be rewritten");
    ASSERT_EQ(phi->phi.blocks[0], split,
              "Successor PHI predecessor should be rewritten");
    ASSERT_EQ(original->last_inst->opcode, IR_JUMP,
              "Original block should receive an explicit jump");
    ASSERT_EQ(original->last_inst->branch.true_block, split,
              "Split jump should target the new block");
    ASSERT_EQ(split->first_inst, moved,
              "Moved instruction should become the first split instruction");
    ASSERT_TRUE(cfg_verify(func), "Split CFG should remain valid");
}

// ============================================================================
// Basic Block Analysis Tests
// ============================================================================

TEST(cfg_block_is_empty) {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test", func_type);
    
    IRBasicBlock* empty_block = ir_block_create(func, "empty");
    IRBasicBlock* filled_block = ir_block_create(func, "filled");
    
    // Add instruction to filled block
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(filled_block, ret);
    
    ASSERT_TRUE(cfg_block_is_empty(empty_block), "Empty block should be empty");
    ASSERT_FALSE(cfg_block_is_empty(filled_block), "Filled block should not be empty");
    
    ir_module_destroy(module);
}

TEST(cfg_block_has_terminator) {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test", func_type);
    
    IRBasicBlock* no_term = ir_block_create(func, "no_term");
    IRBasicBlock* with_term = ir_block_create(func, "with_term");
    
    // Add terminator to with_term
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(with_term, ret);
    
    ASSERT_FALSE(cfg_block_has_terminator(no_term), "Block without terminator");
    ASSERT_TRUE(cfg_block_has_terminator(with_term), "Block with terminator");
    
    ir_module_destroy(module);
}

TEST(cfg_block_get_terminator) {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test", func_type);
    
    IRBasicBlock* block = ir_block_create(func, "test");
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(block, ret);

    IRInstruction const* term = cfg_block_get_terminator(block);
    ASSERT_NOT_NULL(term, "Should return terminator");
    ASSERT_EQ(term->opcode, IR_RET_VOID, "Should be RET_VOID");
    
    ir_module_destroy(module);
}

// ============================================================================
// Dominance Analysis Tests
// ============================================================================

TEST(cfg_compute_dominators_linear) {
    IRFunction* func = create_linear_cfg(3);
    cfg_compute_dominators(func);
    ASSERT_NOT_NULL(func->entry_block, "Entry block should exist");
    ASSERT_EQ(func->entry_block->idom, func->entry_block, "Entry should dominate itself");
}

TEST(cfg_compute_dominators_diamond) {
    IRFunction* func = create_diamond_cfg();
    cfg_compute_dominators(func);
    ASSERT_NOT_NULL(func->entry_block, "Entry block should exist");
    ASSERT_EQ(func->entry_block->idom, func->entry_block, "Entry should dominate itself");
}

TEST(cfg_dominators_unreachable_predecessor) {
    IRFunction* func = create_diamond_cfg();
    IRBasicBlock* entry = func->entry_block;
    IRBasicBlock* merge = func->last_block;
    IRBasicBlock* dead = ir_block_create(func, "unreachable_exception_path");
    // Sparse IDs and an unreachable predecessor must not index beyond the
    // dominator arrays derived from the reachable traversal.
    dead->id = 4096;
    ir_block_add_successor(dead, merge);
    dead->idom = entry; // Simulate analysis state from an earlier CFG shape.
    cfg_compute_dominators(func);
    ASSERT_EQ(merge->idom, entry, "Unreachable predecessor cannot change merge dominance");
    ASSERT_NULL(dead->idom, "Reanalysis must clear unreachable dominance state");
    ASSERT_EQ(entry->idom, entry, "Entry remains its own dominator");
    dead->id = 0;
    dead->idom = merge;
    cfg_compute_dominators(func);
    ASSERT_EQ(merge->idom, entry, "Low-ID unreachable predecessor is also ignored");
    ASSERT_NULL(dead->idom, "Low-ID unreachable analysis state is cleared");
}

TEST(cfg_dominates) {
    IRFunction* func = create_linear_cfg(3);
    cfg_compute_dominators(func);
    IRBasicBlock* entry = func->entry_block;
    ASSERT_NOT_NULL(entry, "Should have entry block");
    ASSERT_TRUE(cfg_dominates(entry, entry), "Entry should dominate itself");
}

TEST(cfg_strictly_dominates) {
    IRFunction* func = create_linear_cfg(3);
    cfg_compute_dominators(func);
    IRBasicBlock* entry = func->entry_block;
    ASSERT_NOT_NULL(entry, "Should have entry block");
    ASSERT_FALSE(cfg_strictly_dominates(entry, entry), "Block doesn't strictly dominate itself");
}

TEST(cfg_build_dominator_tree) {
    IRFunction* func = create_diamond_cfg();
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);
    ASSERT_NOT_NULL(func->entry_block, "Should have entry block");
}

// ============================================================================
// Main
// ============================================================================

static void run_cfg_build_tests(void) {
    // CFG construction tests
    RUN_TEST(cfg_build_linear);
    RUN_TEST(cfg_build_diamond);
    RUN_TEST(cfg_build_loop);
}

static void run_cfg_verify_tests(void) {
    // CFG verification tests
    RUN_TEST(cfg_verify_linear);
    RUN_TEST(cfg_verify_diamond);
    RUN_TEST(cfg_split_block_rewrites_edges_and_terminator);
}

static void run_cfg_analysis_tests(void) {
    // Basic block analysis tests
    RUN_TEST(cfg_block_is_empty);
    RUN_TEST(cfg_block_has_terminator);
    RUN_TEST(cfg_block_get_terminator);
}

static void run_cfg_dominance_tests(void) {
    // Dominance analysis tests
    RUN_TEST(cfg_compute_dominators_linear);
    RUN_TEST(cfg_compute_dominators_diamond);
    RUN_TEST(cfg_dominators_unreachable_predecessor);
    RUN_TEST(cfg_dominates);
    RUN_TEST(cfg_strictly_dominates);
    RUN_TEST(cfg_build_dominator_tree);
}

int main(void) {
    printf("=== Control Flow Graph (CFG) Tests ===\n\n");
    run_cfg_build_tests();
    run_cfg_verify_tests();
    run_cfg_analysis_tests();
    run_cfg_dominance_tests();
    
    printf("\n=== Test Summary ===\n");
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);
    printf("Total:  %d\n", tests_passed + tests_failed);
    
    // Cleanup
    if (g_test_module) {
        ir_module_destroy(g_test_module);
    }
    
    return tests_failed > 0 ? 1 : 0;
}
