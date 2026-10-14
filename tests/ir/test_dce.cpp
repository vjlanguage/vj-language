/**
 * @file test_dce.cpp
 * @brief Tests for Dead Code Elimination (DCE)
 */

#include <cstdlib>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "vj/ir.hpp"
#include "vj/dce.hpp"


// ============================================================================
// Test Infrastructure (simplified - no timeout for cross-platform compatibility)
// ============================================================================

static int passed = 0;
static int failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)

#define RUN_TEST(name) \
    do { \
        printf("Running test_%s...\n", #name); \
        test_##name(); \
        printf("  ✓ test_%s passed\n", #name); \
        passed++; \
    } while(0)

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
    g_module = ir_module_create("test_dce");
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
    DCEConfig const cfg = dce_default_config();

    ASSERT_TRUE(cfg.remove_unreachable_blocks);
    ASSERT_FALSE(cfg.remove_dead_stores);
    ASSERT_TRUE(cfg.remove_dead_branches);
    ASSERT_TRUE(cfg.preserve_side_effects);
    ASSERT_FALSE(cfg.aggressive_mode);
}

TEST(config_aggressive) {
    DCEConfig const cfg = dce_aggressive_config();

    ASSERT_TRUE(cfg.remove_unreachable_blocks);
    ASSERT_TRUE(cfg.remove_dead_stores);
    ASSERT_TRUE(cfg.remove_dead_branches);
    ASSERT_TRUE(cfg.preserve_side_effects);
    ASSERT_TRUE(cfg.aggressive_mode);
}

// ============================================================================
// Test: Liveness Analysis
// ============================================================================

TEST(liveness_create_destroy) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    entry->id = 0;
    
    LivenessInfo* info = liveness_create(func);
    ASSERT_NOT_NULL(info);
    
    liveness_destroy(info);
    cleanup_module();
}

TEST(liveness_mark_live) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    ir_block_create(func, "entry");
    
    LivenessInfo* info = liveness_create(func);
    ASSERT_NOT_NULL(info);
    
    IRValue* v = ir_value_create_register(i32, "x");
    
    ASSERT_FALSE(liveness_is_live(info, v));
    liveness_mark_live(info, v);
    ASSERT_TRUE(liveness_is_live(info, v));
    
    // Marking again should be idempotent
    liveness_mark_live(info, v);
    ASSERT_TRUE(liveness_is_live(info, v));
    ASSERT_EQ(info->live_count, 1);
    
    liveness_destroy(info);
    cleanup_module();
}

TEST(liveness_block_reachability) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    entry->id = 0;
    
    LivenessInfo* info = liveness_create(func);
    ASSERT_NOT_NULL(info);
    
    ASSERT_FALSE(liveness_is_reachable(info, entry));
    liveness_mark_reachable(info, entry);
    ASSERT_TRUE(liveness_is_reachable(info, entry));
    
    liveness_destroy(info);
    cleanup_module();
}

// ============================================================================
// Test: Instruction Properties
// ============================================================================

TEST(has_side_effects) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ASSERT_FALSE(dce_has_side_effects(add));
    
    IRInstruction* store = ir_inst_create(IR_STORE, nullptr);
    ASSERT_TRUE(dce_has_side_effects(store));
    
    IRInstruction* call = ir_inst_create(IR_CALL, i32);
    ASSERT_TRUE(dce_has_side_effects(call));
    
    IRInstruction* ret = ir_inst_create(IR_RET, nullptr);
    ASSERT_TRUE(dce_has_side_effects(ret));
}

TEST(is_terminator) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ASSERT_FALSE(dce_is_terminator(add));
    
    IRInstruction* ret = ir_inst_create(IR_RET, nullptr);
    ASSERT_TRUE(dce_is_terminator(ret));
    
    IRInstruction* jump = ir_inst_create(IR_JUMP, nullptr);
    ASSERT_TRUE(dce_is_terminator(jump));
    
    IRInstruction* branch = ir_inst_create(IR_BRANCH, nullptr);
    ASSERT_TRUE(dce_is_terminator(branch));
}

TEST(is_critical) {
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    ASSERT_FALSE(dce_is_critical(add));
    
    IRInstruction* ret = ir_inst_create(IR_RET, nullptr);
    ASSERT_TRUE(dce_is_critical(ret));
    
    IRInstruction* store = ir_inst_create(IR_STORE, nullptr);
    ASSERT_TRUE(dce_is_critical(store));
}

TEST(result_is_used) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // %x = add 1, 2 (dead)
    // %y = mul 3, 4 (live, used in return)
    // ret %y
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "x");
    add->result->id = 0;
    ir_inst_add_operand(add, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_inst_add_operand(add, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry, add);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = ir_value_create_register(i32, "y");
    mul->result->id = 1;
    ir_inst_add_operand(mul, ir_value_create_const_int(3, IR_TYPE_I32));
    ir_inst_add_operand(mul, ir_value_create_const_int(4, IR_TYPE_I32));
    ir_block_append_inst(entry, mul);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, mul->result);
    ir_block_append_inst(entry, ret);
    
    ASSERT_FALSE(dce_result_is_used(add, func));
    ASSERT_TRUE(dce_result_is_used(mul, func));
    
    cleanup_module();
}

// ============================================================================
// Test: Simple DCE
// ============================================================================

TEST(simple_dce_removes_dead_code) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // %dead = add 1, 2 (dead)
    // %live = mul 3, 4 (live)
    // ret %live
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "dead");
    add->result->id = 0;
    ir_inst_add_operand(add, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_inst_add_operand(add, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry, add);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = ir_value_create_register(i32, "live");
    mul->result->id = 1;
    ir_inst_add_operand(mul, ir_value_create_const_int(3, IR_TYPE_I32));
    ir_inst_add_operand(mul, ir_value_create_const_int(4, IR_TYPE_I32));
    ir_block_append_inst(entry, mul);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, mul->result);
    ir_block_append_inst(entry, ret);
    
    ASSERT_EQ(entry->inst_count, 3);
    
    DCEStats stats = {};
    bool const changed = dce_simple(func, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_EQ(stats.instructions_removed, 1);
    ASSERT_EQ(entry->inst_count, 2);
    
    cleanup_module();
}

TEST(simple_dce_preserves_side_effects) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* ptr = ir_type_create_pointer(i32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // store 42, ptr (has side effects, should not be removed)
    // ret 0
    
    IRInstruction* store = ir_inst_create(IR_STORE, nullptr);
    ir_inst_add_operand(store, ir_value_create_const_int(42, IR_TYPE_I32));
    ir_inst_add_operand(store, ir_value_create_register(ptr, "ptr"));
    ir_block_append_inst(entry, store);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, ir_value_create_const_int(0, IR_TYPE_I32));
    ir_block_append_inst(entry, ret);
    
    ASSERT_EQ(entry->inst_count, 2);
    
    DCEStats stats = {};
    bool const changed = dce_simple(func, nullptr, &stats);

    ASSERT_FALSE(changed);
    ASSERT_EQ(stats.instructions_removed, 0);
    ASSERT_EQ(entry->inst_count, 2);
    
    cleanup_module();
}

TEST(simple_dce_chain_elimination) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // %a = add 1, 2  (dead - only used by dead b)
    // %b = mul %a, 3 (dead - only used by dead c)
    // %c = sub %b, 4 (dead - not used)
    // ret 0
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "a");
    add->result->id = 0;
    ir_inst_add_operand(add, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_inst_add_operand(add, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry, add);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = ir_value_create_register(i32, "b");
    mul->result->id = 1;
    ir_inst_add_operand(mul, add->result);
    ir_inst_add_operand(mul, ir_value_create_const_int(3, IR_TYPE_I32));
    ir_block_append_inst(entry, mul);
    
    IRInstruction* sub = ir_inst_create(IR_SUB, i32);
    sub->result = ir_value_create_register(i32, "c");
    sub->result->id = 2;
    ir_inst_add_operand(sub, mul->result);
    ir_inst_add_operand(sub, ir_value_create_const_int(4, IR_TYPE_I32));
    ir_block_append_inst(entry, sub);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, ir_value_create_const_int(0, IR_TYPE_I32));
    ir_block_append_inst(entry, ret);
    
    ASSERT_EQ(entry->inst_count, 4);
    
    DCEStats stats = {};
    bool const changed = dce_simple(func, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_EQ(stats.instructions_removed, 3);
    ASSERT_EQ(entry->inst_count, 1);
    
    cleanup_module();
}

// ============================================================================
// Test: Aggressive DCE
// ============================================================================

TEST(aggressive_dce_removes_dead_code) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    func->entry_block = entry;
    
    // %dead1 = add 1, 2
    // %dead2 = mul %dead1, 3
    // %live = sub 10, 5
    // ret %live
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "dead1");
    add->result->id = 0;
    ir_inst_add_operand(add, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_inst_add_operand(add, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry, add);
    
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = ir_value_create_register(i32, "dead2");
    mul->result->id = 1;
    ir_inst_add_operand(mul, add->result);
    ir_inst_add_operand(mul, ir_value_create_const_int(3, IR_TYPE_I32));
    ir_block_append_inst(entry, mul);
    
    IRInstruction* sub = ir_inst_create(IR_SUB, i32);
    sub->result = ir_value_create_register(i32, "live");
    sub->result->id = 2;
    ir_inst_add_operand(sub, ir_value_create_const_int(10, IR_TYPE_I32));
    ir_inst_add_operand(sub, ir_value_create_const_int(5, IR_TYPE_I32));
    ir_block_append_inst(entry, sub);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, sub->result);
    ir_block_append_inst(entry, ret);
    
    ASSERT_EQ(entry->inst_count, 4);
    
    DCEStats stats = {};
    bool const changed = dce_aggressive(func, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_EQ(stats.instructions_removed, 2);
    ASSERT_EQ(entry->inst_count, 2);
    
    cleanup_module();
}

// ============================================================================
// Test: Unreachable Code
// ============================================================================

TEST(compute_reachable) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* reachable = ir_block_create(func, "reachable");
    IRBasicBlock* unreachable = ir_block_create(func, "unreachable");
    entry->id = 0;
    reachable->id = 1;
    unreachable->id = 2;
    func->entry_block = entry;
    
    // entry: jump to reachable
    IRInstruction* jump = ir_inst_create(IR_JUMP, nullptr);
    IRValue* target_val = static_cast<IRValue*>(calloc(1, sizeof(IRValue)));
    target_val->kind = IR_VALUE_BASIC_BLOCK;
    target_val->bb.block = reachable;
    ir_inst_add_operand(jump, target_val);
    ir_block_append_inst(entry, jump);
    
    // reachable: return
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, ir_value_create_const_int(0, IR_TYPE_I32));
    ir_block_append_inst(reachable, ret);
    
    // unreachable: return (but never reached)
    IRInstruction* ret2 = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret2, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_block_append_inst(unreachable, ret2);
    
    LivenessInfo* info = liveness_create(func);
    ASSERT_NOT_NULL(info);
    
    dce_compute_reachable(func, info);
    
    ASSERT_TRUE(liveness_is_reachable(info, entry));
    ASSERT_TRUE(liveness_is_reachable(info, reachable));
    ASSERT_FALSE(liveness_is_reachable(info, unreachable));
    
    liveness_destroy(info);
    cleanup_module();
}

TEST(remove_unreachable_blocks) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    
    IRBasicBlock* entry = ir_block_create(func, "entry");
    IRBasicBlock* unreachable = ir_block_create(func, "unreachable");
    entry->id = 0;
    unreachable->id = 1;
    func->entry_block = entry;
    
    // entry: return (no path to unreachable)
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, ir_value_create_const_int(0, IR_TYPE_I32));
    ir_block_append_inst(entry, ret);
    
    ASSERT_EQ(func->block_count, 2);
    
    DCEStats stats = {};
    size_t const removed = dce_remove_unreachable_blocks(func, &stats);

    ASSERT_EQ(removed, 1);
    ASSERT_EQ(stats.blocks_removed, 1);
    ASSERT_EQ(func->block_count, 1);
    
    cleanup_module();
}

// ============================================================================
// Test: Module-Level DCE
// ============================================================================

TEST(dce_module) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    
    IRFunction* func1 = ir_function_create(g_module, "func1", func_type);
    IRBasicBlock* entry1 = ir_block_create(func1, "entry");
    entry1->id = 0;
    func1->entry_block = entry1;
    
    // %dead = add 1, 2
    // ret 0
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "dead");
    add->result->id = 0;
    ir_inst_add_operand(add, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_inst_add_operand(add, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry1, add);
    
    IRInstruction* ret1 = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret1, ir_value_create_const_int(0, IR_TYPE_I32));
    ir_block_append_inst(entry1, ret1);
    
    IRFunction* func2 = ir_function_create(g_module, "func2", func_type);
    IRBasicBlock* entry2 = ir_block_create(func2, "entry");
    entry2->id = 0;
    func2->entry_block = entry2;
    
    // %dead = mul 3, 4
    // ret 0
    IRInstruction* mul = ir_inst_create(IR_MUL, i32);
    mul->result = ir_value_create_register(i32, "dead");
    mul->result->id = 0;
    ir_inst_add_operand(mul, ir_value_create_const_int(3, IR_TYPE_I32));
    ir_inst_add_operand(mul, ir_value_create_const_int(4, IR_TYPE_I32));
    ir_block_append_inst(entry2, mul);
    
    IRInstruction* ret2 = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret2, ir_value_create_const_int(0, IR_TYPE_I32));
    ir_block_append_inst(entry2, ret2);
    
    DCEStats stats = {};
    bool const changed = dce_module(g_module, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_EQ(stats.instructions_removed, 2);
    
    cleanup_module();
}

// ============================================================================
// Test: Edge Cases
// ============================================================================

TEST(null_inputs) {
    ASSERT_FALSE(dce_function(nullptr, nullptr, nullptr));
    ASSERT_FALSE(dce_module(nullptr, nullptr, nullptr));
    ASSERT_FALSE(dce_simple(nullptr, nullptr, nullptr));
    ASSERT_FALSE(dce_aggressive(nullptr, nullptr, nullptr));
    
    ASSERT_NULL(liveness_create(nullptr));
    liveness_destroy(nullptr);  // Should not crash
    
    ASSERT_FALSE(liveness_is_live(nullptr, nullptr));
    ASSERT_FALSE(liveness_is_reachable(nullptr, nullptr));
}

TEST(empty_function) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "empty", func_type);
    
    DCEStats stats = {};
    bool const changed = dce_function(func, nullptr, &stats);

    ASSERT_FALSE(changed);
    
    cleanup_module();
}

TEST(no_dead_code) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    entry->id = 0;
    func->entry_block = entry;
    
    // %x = add 1, 2
    // ret %x
    
    IRInstruction* add = ir_inst_create(IR_ADD, i32);
    add->result = ir_value_create_register(i32, "x");
    add->result->id = 0;
    ir_inst_add_operand(add, ir_value_create_const_int(1, IR_TYPE_I32));
    ir_inst_add_operand(add, ir_value_create_const_int(2, IR_TYPE_I32));
    ir_block_append_inst(entry, add);
    
    IRInstruction* ret = ir_inst_create(IR_RET, i32);
    ir_inst_add_operand(ret, add->result);
    ir_block_append_inst(entry, ret);
    
    DCEStats stats = {};
    bool const changed = dce_function(func, nullptr, &stats);

    ASSERT_FALSE(changed);
    ASSERT_EQ(stats.instructions_removed, 0);
    
    cleanup_module();
}

// ============================================================================
// Test: Debug Output
// ============================================================================

TEST(print_stats) {
    DCEStats const stats = {.instructions_removed = 10,
                            .blocks_removed = 2,
                            .branches_simplified = 3,
                            .phi_operands_removed = 5};

    dce_print_stats(&stats);
    dce_print_stats(nullptr);  // Should not crash
}

TEST(print_liveness) {
    setup_module();
    
    IRType* i32 = ir_type_create_primitive(IR_TYPE_I32);
    IRType* func_type = ir_type_create_function(i32, nullptr, 0);
    IRFunction* func = ir_function_create(g_module, "test", func_type);
    IRBasicBlock* entry = ir_block_create(func, "entry");
    entry->id = 0;
    
    LivenessInfo* info = liveness_create(func);
    liveness_mark_reachable(info, entry);
    
    dce_print_liveness(info);
    dce_print_liveness(nullptr);  // Should not crash
    
    liveness_destroy(info);
    cleanup_module();
}

// ============================================================================
// Main
// ============================================================================

static void run_dce_configuration_tests(void) {
    printf("--- Configuration Tests ---\n");
    RUN_TEST(config_defaults);
    RUN_TEST(config_aggressive);
}

static void run_liveness_tests(void) {
    printf("\n--- Liveness Analysis Tests ---\n");
    RUN_TEST(liveness_create_destroy);
    RUN_TEST(liveness_mark_live);
    RUN_TEST(liveness_block_reachability);
}

static void run_instruction_property_tests(void) {
    printf("\n--- Instruction Property Tests ---\n");
    RUN_TEST(has_side_effects);
    RUN_TEST(is_terminator);
    RUN_TEST(is_critical);
    RUN_TEST(result_is_used);
}

static void run_simple_dce_tests(void) {
    printf("\n--- Simple DCE Tests ---\n");
    RUN_TEST(simple_dce_removes_dead_code);
    RUN_TEST(simple_dce_preserves_side_effects);
    RUN_TEST(simple_dce_chain_elimination);
}

static void run_aggressive_dce_tests(void) {
    printf("\n--- Aggressive DCE Tests ---\n");
    RUN_TEST(aggressive_dce_removes_dead_code);
}

static void run_unreachable_code_tests(void) {
    printf("\n--- Unreachable Code Tests ---\n");
    RUN_TEST(compute_reachable);
    RUN_TEST(remove_unreachable_blocks);
}

static void run_module_level_tests(void) {
    printf("\n--- Module-Level Tests ---\n");
    RUN_TEST(dce_module);
}

static void run_dce_edge_case_tests(void) {
    printf("\n--- Edge Case Tests ---\n");
    RUN_TEST(null_inputs);
    RUN_TEST(empty_function);
    RUN_TEST(no_dead_code);
}

static void run_dce_debug_output_tests(void) {
    printf("\n--- Debug Output Tests ---\n");
    RUN_TEST(print_stats);
    RUN_TEST(print_liveness);
}

int main(void) {
    printf("========================================\n");
    printf("Dead Code Elimination Tests\n");
    printf("========================================\n\n");
    run_dce_configuration_tests();
    run_liveness_tests();
    run_instruction_property_tests();
    run_simple_dce_tests();
    run_aggressive_dce_tests();
    run_unreachable_code_tests();
    run_module_level_tests();
    run_dce_edge_case_tests();
    run_dce_debug_output_tests();
    
    printf("\n========================================\n");
    printf("Results: Passed: %d, Failed: %d, Total: %d\n", passed, failed, passed + failed);
    printf("========================================\n");
    
    return failed > 0 ? 1 : 0;
}
