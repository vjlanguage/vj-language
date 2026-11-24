/**
 * @file test_cfg.cpp
 * @brief Tests for Control Flow Graph (CFG) analysis
 */

#include "vj/ir.hpp"
#include "vj/cfg.hpp"
#include <doctest/doctest.h>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

static IRModule* g_test_module = nullptr;

class IRCaseTimeout {
public:
    IRCaseTimeout() : watchdog_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        changed_.wait_for(lock, stop, std::chrono::seconds(5), [] { return false; });
        if (!stop.stop_requested()) std::_Exit(124);
    }) {}

    ~IRCaseTimeout() {
        watchdog_.request_stop();
        changed_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable_any changed_;
    std::jthread watchdog_;
};

struct CFGTestFixture {
    IRCaseTimeout timeout;

    ~CFGTestFixture() {
        if (g_test_module) {
            ir_module_destroy(g_test_module);
            g_test_module = nullptr;
        }
    }
};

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

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_build_linear") {
    IRFunction* func = create_linear_cfg(3);
    bool const result = cfg_build(func);
    REQUIRE_MESSAGE(((result) == true), "CFG build should succeed");
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_build_diamond") {
    IRFunction* func = create_diamond_cfg();
    bool const result = cfg_build(func);
    REQUIRE_MESSAGE(((result) == true), "CFG build should succeed for diamond");
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_build_loop") {
    IRFunction* func = create_loop_cfg();
    bool const result = cfg_build(func);
    REQUIRE_MESSAGE(((result) == true), "CFG build should succeed for loop");
}

// ============================================================================
// CFG Verification Tests
// ============================================================================

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_verify_linear") {
    IRFunction* func = create_linear_cfg(3);
    bool const valid = cfg_verify(func);
    REQUIRE_MESSAGE(((valid) == true), "Linear CFG should be valid");
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_verify_diamond") {
    IRFunction* func = create_diamond_cfg();
    bool const valid = cfg_verify(func);
    REQUIRE_MESSAGE(((valid) == true), "Diamond CFG should be valid");
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_split_block_rewrites_edges_and_terminator") {
    IRFunction* func = create_linear_cfg(3);
    IRBasicBlock* original = func->first_block->next;
    REQUIRE_MESSAGE(((original) != nullptr), "Split source block should exist");
    IRBasicBlock* successor = original->successors[0];
    IRInstruction* moved = original->first_inst;
    REQUIRE_MESSAGE(((successor) != nullptr), "Split source successor should exist");
    REQUIRE_MESSAGE(((moved) != nullptr), "Split instruction should exist");

    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRInstruction* phi = ir_inst_create(IR_PHI, i64);
    IRValue* phi_value = ir_value_create_const_int(7, IR_TYPE_I64);
    REQUIRE_MESSAGE(((phi) != nullptr), "Successor PHI should be created");
    REQUIRE_MESSAGE(((phi_value) != nullptr), "PHI incoming value should be created");
    phi->phi.incoming_count = 1;
    phi->phi.values = static_cast<IRValue**>(malloc(sizeof(IRValue*)));
    phi->phi.blocks = static_cast<IRBasicBlock**>(malloc(sizeof(IRBasicBlock*)));
    REQUIRE_MESSAGE(((phi->phi.values) != nullptr), "PHI values should be allocated");
    REQUIRE_MESSAGE(((phi->phi.blocks) != nullptr), "PHI blocks should be allocated");
    phi->phi.values[0] = phi_value;
    phi->phi.blocks[0] = original;
    ir_block_prepend_inst(successor, phi);

    IRBasicBlock* split = cfg_split_block(original, moved);
    REQUIRE_MESSAGE(((split) != nullptr), "Block split should succeed");
    REQUIRE_MESSAGE(((original->succ_count) == (1)), "Original block should jump to split block");
    REQUIRE_MESSAGE(((original->successors[0]) == (split)), "Original block successor should be the split block");
    REQUIRE_MESSAGE(((split->pred_count) == (1)), "Split block should have one predecessor");
    REQUIRE_MESSAGE(((split->predecessors[0]) == (original)), "Split block predecessor should be original block");
    REQUIRE_MESSAGE(((split->succ_count) == (1)), "Split block should retain its old successor");
    REQUIRE_MESSAGE(((split->successors[0]) == (successor)), "Split block should retain the old successor");
    REQUIRE_MESSAGE(((successor->predecessors[0]) == (split)), "Old successor predecessor should be rewritten");
    REQUIRE_MESSAGE(((phi->phi.blocks[0]) == (split)), "Successor PHI predecessor should be rewritten");
    REQUIRE_MESSAGE(((original->last_inst->opcode) == (IR_JUMP)), "Original block should receive an explicit jump");
    REQUIRE_MESSAGE(((original->last_inst->branch.true_block) == (split)), "Split jump should target the new block");
    REQUIRE_MESSAGE(((split->first_inst) == (moved)), "Moved instruction should become the first split instruction");
    REQUIRE_MESSAGE(((cfg_verify(func)) == true), "Split CFG should remain valid");
}

// ============================================================================
// Basic Block Analysis Tests
// ============================================================================

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_block_is_empty") {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test", func_type);
    
    IRBasicBlock* empty_block = ir_block_create(func, "empty");
    IRBasicBlock* filled_block = ir_block_create(func, "filled");
    
    // Add instruction to filled block
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(filled_block, ret);
    
    REQUIRE_MESSAGE(((cfg_block_is_empty(empty_block)) == true), "Empty block should be empty");
    REQUIRE_MESSAGE(((cfg_block_is_empty(filled_block)) == false), "Filled block should not be empty");
    
    ir_module_destroy(module);
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_block_has_terminator") {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test", func_type);
    
    IRBasicBlock* no_term = ir_block_create(func, "no_term");
    IRBasicBlock* with_term = ir_block_create(func, "with_term");
    
    // Add terminator to with_term
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(with_term, ret);
    
    REQUIRE_MESSAGE(((cfg_block_has_terminator(no_term)) == false), "Block without terminator");
    REQUIRE_MESSAGE(((cfg_block_has_terminator(with_term)) == true), "Block with terminator");
    
    ir_module_destroy(module);
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_block_get_terminator") {
    IRModule* module = ir_module_create("test");
    IRType* func_type = ir_type_create_function(
        ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    IRFunction* func = ir_function_create(module, "test", func_type);
    
    IRBasicBlock* block = ir_block_create(func, "test");
    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(block, ret);

    IRInstruction const* term = cfg_block_get_terminator(block);
    REQUIRE_MESSAGE(((term) != nullptr), "Should return terminator");
    REQUIRE_MESSAGE(((term->opcode) == (IR_RET_VOID)), "Should be RET_VOID");
    
    ir_module_destroy(module);
}

// ============================================================================
// Dominance Analysis Tests
// ============================================================================

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_compute_dominators_linear") {
    IRFunction* func = create_linear_cfg(3);
    cfg_compute_dominators(func);
    REQUIRE_MESSAGE(((func->entry_block) != nullptr), "Entry block should exist");
    REQUIRE_MESSAGE(((func->entry_block->idom) == (func->entry_block)), "Entry should dominate itself");
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_compute_dominators_diamond") {
    IRFunction* func = create_diamond_cfg();
    cfg_compute_dominators(func);
    REQUIRE_MESSAGE(((func->entry_block) != nullptr), "Entry block should exist");
    REQUIRE_MESSAGE(((func->entry_block->idom) == (func->entry_block)), "Entry should dominate itself");
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_dominators_unreachable_predecessor") {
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
    REQUIRE_MESSAGE(((merge->idom) == (entry)), "Unreachable predecessor cannot change merge dominance");
    REQUIRE_MESSAGE(((dead->idom) == nullptr), "Reanalysis must clear unreachable dominance state");
    REQUIRE_MESSAGE(((entry->idom) == (entry)), "Entry remains its own dominator");
    dead->id = 0;
    dead->idom = merge;
    cfg_compute_dominators(func);
    REQUIRE_MESSAGE(((merge->idom) == (entry)), "Low-ID unreachable predecessor is also ignored");
    REQUIRE_MESSAGE(((dead->idom) == nullptr), "Low-ID unreachable analysis state is cleared");
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_dominates") {
    IRFunction* func = create_linear_cfg(3);
    cfg_compute_dominators(func);
    IRBasicBlock* entry = func->entry_block;
    REQUIRE_MESSAGE(((entry) != nullptr), "Should have entry block");
    REQUIRE_MESSAGE(((cfg_dominates(entry, entry)) == true), "Entry should dominate itself");
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_strictly_dominates") {
    IRFunction* func = create_linear_cfg(3);
    cfg_compute_dominators(func);
    IRBasicBlock* entry = func->entry_block;
    REQUIRE_MESSAGE(((entry) != nullptr), "Should have entry block");
    REQUIRE_MESSAGE(((cfg_strictly_dominates(entry, entry)) == false), "Block doesn't strictly dominate itself");
}

TEST_CASE_FIXTURE(CFGTestFixture, "cfg_build_dominator_tree") {
    IRFunction* func = create_diamond_cfg();
    cfg_compute_dominators(func);
    cfg_build_dominator_tree(func);
    REQUIRE_MESSAGE(((func->entry_block) != nullptr), "Should have entry block");
}

