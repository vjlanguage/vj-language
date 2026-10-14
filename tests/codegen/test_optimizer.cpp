/**
 * @file test_optimizer.cpp
 * @brief Tests for Unified Optimizer Interface
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include "vj/bytecode.hpp"
#include "vj/ir.hpp"
#include "vj/inline.hpp"
#include "vj/optimizer.hpp"
#include "vj_alloc.hpp"

// Test counters
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Running %s... ", #name); \
    fflush(stdout); \
    tests_run++; \
    test_##name(); \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n    Assertion failed: %s\n    at %s:%d\n", \
               #cond, __FILE__, __LINE__); \
        tests_failed++; \
        tests_passed--; \
        return; \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_TRUE(x) ASSERT((x))
#define ASSERT_FALSE(x) ASSERT(!(x))
#define ASSERT_NULL(x) ASSERT((x) == nullptr)
#define ASSERT_NOT_NULL(x) ASSERT((x) != nullptr)
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)

// ============================================================================
// Optimization Level Tests
// ============================================================================

TEST(opt_level_values) {
    ASSERT_EQ(VJ_OPT_O0, 0);
    ASSERT_EQ(VJ_OPT_O1, 1);
    ASSERT_EQ(VJ_OPT_O2, 2);
    ASSERT_EQ(VJ_OPT_O3, 3);
    ASSERT_EQ(VJ_OPT_OS, 4);
    ASSERT_EQ(VJ_OPT_OZ, 5);
}

// ============================================================================
// Pass Name Tests
// ============================================================================

TEST(pass_names) {
    struct PassName {
        VjOptPass pass;
        const char* name;
    };
    PassName const expected[] = {
        {VJ_PASS_CONSTANT_FOLD, "constant-fold"},
        {VJ_PASS_CONSTANT_PROP, "constant-prop"},
        {VJ_PASS_DEAD_CODE_ELIM, "dce"},
        {VJ_PASS_COMMON_SUBEXPR_ELIM, "cse"},
        {VJ_PASS_COPY_PROP, "copy-prop"},
        {VJ_PASS_ALGEBRAIC_SIMP, "algebraic"},
        {VJ_PASS_STRENGTH_REDUCE, "strength-reduce"},
        {VJ_PASS_INLINE, "inline"},
        {VJ_PASS_LOOP_INVARIANT, "loop-invariant"},
        {VJ_PASS_LOOP_UNROLL, "loop-unroll"},
        {VJ_PASS_TAIL_CALL, "tail-call"},
        {VJ_PASS_MEM2REG, "mem2reg"},
        {VJ_PASS_BC_PEEPHOLE, "bc-peephole"},
        {VJ_PASS_BC_JUMP_OPT, "bc-jump-opt"},
        {VJ_PASS_BC_CONST_POOL, "bc-const-pool"},
    };
    for (PassName const& item : expected) {
        ASSERT_STR_EQ(vj_opt_pass_name(item.pass), item.name);
    }
}

TEST(pass_name_unknown) {
    const char* name = vj_opt_pass_name(VJ_PASS_COUNT);
    ASSERT_STR_EQ(name, "unknown");
}

// ============================================================================
// Pass Type Tests
// ============================================================================

TEST(pass_is_ir) {
    VjOptPass const ir_passes[] = {
        VJ_PASS_CONSTANT_FOLD, VJ_PASS_CONSTANT_PROP, VJ_PASS_DEAD_CODE_ELIM,
        VJ_PASS_COMMON_SUBEXPR_ELIM, VJ_PASS_COPY_PROP, VJ_PASS_ALGEBRAIC_SIMP,
        VJ_PASS_STRENGTH_REDUCE, VJ_PASS_INLINE, VJ_PASS_LOOP_INVARIANT,
        VJ_PASS_LOOP_UNROLL, VJ_PASS_TAIL_CALL, VJ_PASS_MEM2REG,
    };
    for (VjOptPass const pass : ir_passes) {
        ASSERT_TRUE(vj_opt_pass_is_ir(pass));
    }
    VjOptPass const bytecode_passes[] = {
        VJ_PASS_BC_PEEPHOLE, VJ_PASS_BC_JUMP_OPT, VJ_PASS_BC_CONST_POOL,
    };
    for (VjOptPass const pass : bytecode_passes) {
        ASSERT_FALSE(vj_opt_pass_is_ir(pass));
    }
}

TEST(pass_is_bytecode) {
    // Bytecode passes
    ASSERT_TRUE(vj_opt_pass_is_bytecode(VJ_PASS_BC_PEEPHOLE));
    ASSERT_TRUE(vj_opt_pass_is_bytecode(VJ_PASS_BC_JUMP_OPT));
    ASSERT_TRUE(vj_opt_pass_is_bytecode(VJ_PASS_BC_CONST_POOL));

    // IR passes are not bytecode passes
    ASSERT_FALSE(vj_opt_pass_is_bytecode(VJ_PASS_CONSTANT_FOLD));
    ASSERT_FALSE(vj_opt_pass_is_bytecode(VJ_PASS_DEAD_CODE_ELIM));
    ASSERT_FALSE(vj_opt_pass_is_bytecode(VJ_PASS_INLINE));
}

// ============================================================================
// Configuration Tests
// ============================================================================

TEST(default_config) {
    VjOptimizerConfig const config = vj_optimizer_default_config();

    ASSERT_EQ(config.level, VJ_OPT_O2);
    ASSERT_FALSE(config.verify_ir);
    ASSERT_FALSE(config.print_passes);
    ASSERT_FALSE(config.print_ir_before);
    ASSERT_FALSE(config.print_ir_after);
    ASSERT_FALSE(config.time_passes);
    ASSERT_EQ(config.max_total_iterations, 10);
    ASSERT_EQ(config.max_inline_size, 100);
    ASSERT_EQ(config.max_unroll_count, 4);
}

TEST(config_for_o0) {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O0);

    ASSERT_EQ(config.level, VJ_OPT_O0);

    // O0 should have all passes disabled
    for (int i = 0; i < VJ_PASS_COUNT; i++) {
        ASSERT_FALSE(config.passes[i].enabled);
    }
}

TEST(config_for_o1) {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O1);

    ASSERT_EQ(config.level, VJ_OPT_O1);
    
    // O1 should have basic passes enabled
    ASSERT_TRUE(config.passes[VJ_PASS_CONSTANT_FOLD].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_DEAD_CODE_ELIM].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_BC_PEEPHOLE].enabled);
    
    // But not aggressive passes
    ASSERT_FALSE(config.passes[VJ_PASS_INLINE].enabled);
    ASSERT_FALSE(config.passes[VJ_PASS_LOOP_UNROLL].enabled);
}

TEST(config_for_o2) {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O2);

    ASSERT_EQ(config.level, VJ_OPT_O2);
    
    // O2 should have more passes enabled
    ASSERT_TRUE(config.passes[VJ_PASS_CONSTANT_FOLD].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_CONSTANT_PROP].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_DEAD_CODE_ELIM].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_COMMON_SUBEXPR_ELIM].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_COPY_PROP].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_ALGEBRAIC_SIMP].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_STRENGTH_REDUCE].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_INLINE].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_BC_PEEPHOLE].enabled);
}

TEST(config_for_o3) {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O3);

    ASSERT_EQ(config.level, VJ_OPT_O3);
    
    // O3 enables the wired inlining pass as well as the other optimizing passes.
    ASSERT_TRUE(config.passes[VJ_PASS_INLINE].enabled);
    ASSERT_FALSE(config.passes[VJ_PASS_DEVIRTUALIZE].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_LOOP_INVARIANT].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_LOOP_UNROLL].enabled);
    ASSERT_TRUE(config.passes[VJ_PASS_TAIL_CALL].enabled);
    
    // O3 should have larger limits
    ASSERT_EQ(config.max_inline_size, 100);
    ASSERT_EQ(config.max_unroll_count, 8);
}

TEST(config_for_os) {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_OS);

    ASSERT_EQ(config.level, VJ_OPT_OS);
    
    // Size optimization should have smaller limits
    ASSERT_EQ(config.max_inline_size, 20);
    ASSERT_EQ(config.max_unroll_count, 2);
    
    // Should optimize for size
    ASSERT_TRUE(config.size_speed_tradeoff < 0.1F);
}

TEST(enable_disable_pass) {
    VjOptimizerConfig config = vj_optimizer_config_for_level(VJ_OPT_O0);
    
    // All passes disabled at O0
    ASSERT_FALSE(config.passes[VJ_PASS_CONSTANT_FOLD].enabled);
    
    // Enable a pass
    vj_optimizer_enable_pass(&config, VJ_PASS_CONSTANT_FOLD);
    ASSERT_TRUE(config.passes[VJ_PASS_CONSTANT_FOLD].enabled);
    
    // Disable it
    vj_optimizer_disable_pass(&config, VJ_PASS_CONSTANT_FOLD);
    ASSERT_FALSE(config.passes[VJ_PASS_CONSTANT_FOLD].enabled);
}

// ============================================================================
// Optimizer Lifecycle Tests
// ============================================================================

TEST(create_destroy) {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    ASSERT_NOT_NULL(opt);
    
    vj_optimizer_destroy(opt);
}

TEST(create_with_config) {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O3);

    VjOptimizer* opt = vj_optimizer_create(&config);
    ASSERT_NOT_NULL(opt);
    ASSERT_EQ(opt->config.level, VJ_OPT_O3);
    
    vj_optimizer_destroy(opt);
}

TEST(reset) {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    ASSERT_NOT_NULL(opt);
    
    // Simulate some stats
    opt->stats.total_passes_run = 10;
    opt->stats.total_transformations = 5;
    
    vj_optimizer_reset(opt);
    
    ASSERT_EQ(opt->stats.total_passes_run, 0);
    ASSERT_EQ(opt->stats.total_transformations, 0);
    ASSERT_FALSE(opt->has_error);
    
    vj_optimizer_destroy(opt);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST(get_stats) {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    ASSERT_NOT_NULL(opt);

    VjOptimizerStats const* stats = vj_optimizer_get_stats(opt);
    ASSERT_NOT_NULL(stats);
    ASSERT_EQ(stats->total_passes_run, 0);
    ASSERT_EQ(stats->total_transformations, 0);
    
    vj_optimizer_destroy(opt);
}

TEST(reset_stats) {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    ASSERT_NOT_NULL(opt);
    
    opt->stats.total_passes_run = 100;
    opt->stats.total_transformations = 50;
    opt->stats.bytecode_before = 1000;
    opt->stats.bytecode_after = 800;
    
    vj_optimizer_reset_stats(opt);
    
    ASSERT_EQ(opt->stats.total_passes_run, 0);
    ASSERT_EQ(opt->stats.total_transformations, 0);
    ASSERT_EQ(opt->stats.bytecode_before, 0);
    ASSERT_EQ(opt->stats.bytecode_after, 0);
    
    // Pass names should be preserved
    ASSERT_STR_EQ(opt->stats.pass_stats[VJ_PASS_CONSTANT_FOLD].name, "constant-fold");
    
    vj_optimizer_destroy(opt);
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST(error_handling) {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    ASSERT_NOT_NULL(opt);
    
    ASSERT_FALSE(vj_optimizer_has_error(opt));
    
    // Simulate an error
    opt->has_error = true;
    snprintf(opt->error_message, sizeof(opt->error_message), "Test error");
    
    ASSERT_TRUE(vj_optimizer_has_error(opt));
    ASSERT_STR_EQ(vj_optimizer_get_error(opt), "Test error");
    
    vj_optimizer_clear_error(opt);
    ASSERT_FALSE(vj_optimizer_has_error(opt));
    
    vj_optimizer_destroy(opt);
}

TEST(error_null_optimizer) {
    const char* err = vj_optimizer_get_error(nullptr);
    ASSERT_STR_EQ(err, "NULL optimizer");
}

TEST(inline_ir_pass_is_available) {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    ASSERT_NOT_NULL(opt);
    IRFunction function = {};

    // An empty function is a valid no-op for the pass.  The pass itself must
    // be accepted by the unified pipeline rather than reported as unavailable.
    ASSERT_TRUE(vj_optimizer_run_ir_pass(opt, &function, VJ_PASS_INLINE));
    ASSERT_FALSE(vj_optimizer_has_error(opt));

    ASSERT_FALSE(vj_optimizer_run_ir_pass(opt, &function, VJ_PASS_PARTIAL_EVAL));
    ASSERT_TRUE(vj_optimizer_has_error(opt));
    ASSERT(strstr(vj_optimizer_get_error(opt), "not available") != nullptr);

    vj_optimizer_destroy(opt);
}

TEST(inline_straight_line_value_return) {
    IRModule* module = ir_module_create("inline-value-return");
    ASSERT_NOT_NULL(module);

    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    ASSERT_NOT_NULL(i64);
    IRType* callee_parameters[] = {i64};
    IRType* callee_type = ir_type_create_function(i64, callee_parameters, 1);
    IRType* caller_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* callee = ir_function_create(module, "addOne", callee_type);
    IRFunction* caller = ir_function_create(module, "caller", caller_type);
    ASSERT_NOT_NULL(callee);
    ASSERT_NOT_NULL(caller);

    IRBasicBlock* callee_block = ir_block_create(callee, "entry");
    IRBasicBlock* caller_block = ir_block_create(caller, "entry");
    ASSERT_NOT_NULL(callee_block);
    ASSERT_NOT_NULL(caller_block);

    IRValue* parameter = ir_value_create_register(i64, "value");
    ir_function_add_param(callee, parameter);
    IRValue* increment = ir_value_create_const_int(1, IR_TYPE_I64);
    IRInstruction* add = ir_inst_create(IR_ADD, i64);
    add->result = ir_value_create_register(i64, "incremented");
    add->result->reg.def = add;
    ir_inst_add_operand(add, parameter);
    ir_inst_add_operand(add, increment);
    ir_block_append_inst(callee_block, add);

    IRInstruction* callee_return = ir_inst_create(IR_RET, nullptr);
    ir_inst_add_operand(callee_return, add->result);
    ir_block_append_inst(callee_block, callee_return);

    IRInstruction* call = ir_inst_create(IR_CALL, i64);
    call->result = ir_value_create_register(i64, "result");
    call->result->reg.def = call;
    call->call.arg_count = 1;
    call->call.args = static_cast<IRValue**>(calloc(1, sizeof(IRValue*)));
    call->call.args[0] = ir_value_create_const_int(41, IR_TYPE_I64);
    ir_block_append_inst(caller_block, call);

    IRInstruction* caller_return = ir_inst_create(IR_RET, nullptr);
    ir_inst_add_operand(caller_return, call->result);
    ir_block_append_inst(caller_block, caller_return);

    ASSERT_TRUE(inline_call(call, callee));
    ASSERT_EQ(call->opcode, IR_JUMP);
    ASSERT_EQ(caller_return->operands[0]->kind, IR_VALUE_REGISTER);
    ASSERT_NE(caller_return->operands[0], call->result);

    ir_module_destroy(module);
}

TEST(inline_module_converges_when_callee_follows_caller) {
    IRModule* module = ir_module_create("inline-module-convergence");
    ASSERT_NOT_NULL(module);

    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    ASSERT_NOT_NULL(i64);
    IRType* callee_type = ir_type_create_function(i64, nullptr, 0);
    IRType* caller_type = ir_type_create_function(i64, nullptr, 0);
    // Create the caller first to model imported bodies appended after their
    // users during module construction.
    IRFunction* caller = ir_function_create(module, "caller", caller_type);
    IRFunction* callee = ir_function_create(module, "callee", callee_type);
    ASSERT_NOT_NULL(caller);
    ASSERT_NOT_NULL(callee);

    IRBasicBlock* caller_block = ir_block_create(caller, "entry");
    IRBasicBlock* callee_block = ir_block_create(callee, "entry");
    ASSERT_NOT_NULL(caller_block);
    ASSERT_NOT_NULL(callee_block);

    IRInstruction* callee_return = ir_inst_create(IR_RET, i64);
    IRValue* callee_value = ir_value_create_const_int(7, IR_TYPE_I64);
    ASSERT_NOT_NULL(callee_return);
    ASSERT_NOT_NULL(callee_value);
    ir_inst_add_operand(callee_return, callee_value);
    ir_block_append_inst(callee_block, callee_return);

    IRValue* callee_ref = ir_value_create_register(callee_type, "callee");
    ASSERT_NOT_NULL(callee_ref);
    callee_ref->kind = IR_VALUE_FUNCTION;
    callee_ref->name = vj_heap_strdup("callee");

    IRInstruction* call = ir_inst_create(IR_CALL, i64);
    IRInstruction* caller_return = ir_inst_create(IR_RET, i64);
    ASSERT_NOT_NULL(call);
    ASSERT_NOT_NULL(caller_return);
    call->call.function = callee_ref;
    call->call.arg_count = 0;
    call->call.args = nullptr;
    call->result = ir_value_create_register(i64, "result");
    ASSERT_NOT_NULL(call->result);
    call->result->reg.def = call;
    ir_block_append_inst(caller_block, call);
    ir_inst_add_operand(caller_return, call->result);
    ir_block_append_inst(caller_block, caller_return);

    InlineConfig config = inline_default_config();
    InlineStats stats = {};
    ASSERT_TRUE(inline_optimize_module(module, &config, &stats));
    ASSERT_EQ(call->opcode, IR_JUMP);
    ASSERT_NE(caller_return->operands[0], call->result);
    ASSERT_TRUE(stats.calls_inlined >= 1);

    ir_module_destroy(module);
}

TEST(inline_preserves_exported_function_boundary) {
    IRModule* module = ir_module_create("inline-export-boundary");
    ASSERT_NOT_NULL(module);

    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    ASSERT_NOT_NULL(i64);
    IRType* function_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* caller = ir_function_create(module, "caller", function_type);
    IRFunction* callee = ir_function_create(module, "exported", function_type);
    ASSERT_NOT_NULL(caller);
    ASSERT_NOT_NULL(callee);
    callee->is_exported = true;

    IRBasicBlock* caller_block = ir_block_create(caller, "entry");
    IRBasicBlock* callee_block = ir_block_create(callee, "entry");
    ASSERT_NOT_NULL(caller_block);
    ASSERT_NOT_NULL(callee_block);

    IRInstruction* callee_return = ir_inst_create(IR_RET, i64);
    IRValue* callee_value = ir_value_create_const_int(7, IR_TYPE_I64);
    ASSERT_NOT_NULL(callee_return);
    ASSERT_NOT_NULL(callee_value);
    ir_inst_add_operand(callee_return, callee_value);
    ir_block_append_inst(callee_block, callee_return);

    IRValue* callee_ref = ir_value_create_register(function_type, "exported");
    ASSERT_NOT_NULL(callee_ref);
    callee_ref->kind = IR_VALUE_FUNCTION;
    callee_ref->name = vj_heap_strdup("exported");
    IRInstruction* call = ir_inst_create(IR_CALL, i64);
    IRInstruction* caller_return = ir_inst_create(IR_RET, i64);
    ASSERT_NOT_NULL(call);
    ASSERT_NOT_NULL(caller_return);
    call->call.function = callee_ref;
    call->result = ir_value_create_register(i64, "result");
    ASSERT_NOT_NULL(call->result);
    call->result->reg.def = call;
    ir_block_append_inst(caller_block, call);
    ir_inst_add_operand(caller_return, call->result);
    ir_block_append_inst(caller_block, caller_return);

    InlineConfig config = inline_default_config();
    InlineStats stats = {};
    ASSERT_FALSE(inline_optimize_module(module, &config, &stats));
    ASSERT_EQ(call->opcode, IR_CALL);
    ASSERT_EQ(stats.calls_skipped, 1U);

    ir_module_destroy(module);
}

TEST(unavailable_bytecode_pass_fails_explicitly) {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    ASSERT_NOT_NULL(opt);
    BCModule module = {};

    ASSERT_FALSE(vj_optimizer_run_bytecode_pass(opt, &module, VJ_PASS_BC_JUMP_OPT));
    ASSERT_TRUE(vj_optimizer_has_error(opt));
    ASSERT(strstr(vj_optimizer_get_error(opt), "not available") != nullptr);

    vj_optimizer_destroy(opt);
}

// ============================================================================
// Pass Enum Value Tests
// ============================================================================

TEST(pass_enum_values) {
    VjOptPass const expected[] = {
        VJ_PASS_CONSTANT_FOLD, VJ_PASS_CONSTANT_PROP, VJ_PASS_DEAD_CODE_ELIM,
        VJ_PASS_COMMON_SUBEXPR_ELIM, VJ_PASS_COPY_PROP, VJ_PASS_ALGEBRAIC_SIMP,
        VJ_PASS_STRENGTH_REDUCE, VJ_PASS_INLINE, VJ_PASS_LOOP_INVARIANT,
        VJ_PASS_LOOP_UNROLL, VJ_PASS_TAIL_CALL, VJ_PASS_ESCAPE_ANALYSIS,
        VJ_PASS_DEVIRTUALIZE, VJ_PASS_PARTIAL_EVAL, VJ_PASS_MEM2REG,
        VJ_PASS_BC_PEEPHOLE, VJ_PASS_BC_JUMP_OPT, VJ_PASS_BC_CONST_POOL,
    };
    for (size_t index = 0; index < sizeof(expected) / sizeof(expected[0]); ++index) {
        ASSERT_EQ(expected[index], static_cast<VjOptPass>(index));
    }
    ASSERT_EQ(VJ_PASS_COUNT, static_cast<VjOptPass>(sizeof(expected) / sizeof(expected[0])));
}

// ============================================================================
// Pass Order Tests
// ============================================================================

TEST(pass_order_count) {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    ASSERT_NOT_NULL(opt);
    
    // Default is O2, should have several passes enabled
    ASSERT_TRUE(opt->pass_count > 0);
    ASSERT_TRUE(opt->pass_count <= VJ_PASS_COUNT);
    
    vj_optimizer_destroy(opt);
}

TEST(pass_order_o0) {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O0);
    VjOptimizer* opt = vj_optimizer_create(&config);
    ASSERT_NOT_NULL(opt);
    
    // O0 should have no passes
    ASSERT_EQ(opt->pass_count, 0);
    
    vj_optimizer_destroy(opt);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST(estimate_code_size_null) {
    size_t const size = vj_optimizer_estimate_code_size(nullptr);
    ASSERT_EQ(size, 0);
}

TEST(estimate_bytecode_size_null) {
    size_t const size = vj_optimizer_estimate_bytecode_size(nullptr);
    ASSERT_EQ(size, 0);
}

TEST(should_inline_null) {
    VjOptimizerConfig const config = vj_optimizer_default_config();

    ASSERT_FALSE(vj_optimizer_should_inline(nullptr, nullptr, &config));
    ASSERT_FALSE(vj_optimizer_should_inline(nullptr, nullptr, nullptr));
}

// ============================================================================
// Test Main
// ============================================================================

static void run_optimizer_basic_tests() {
    RUN_TEST(opt_level_values);
    RUN_TEST(pass_names);
    RUN_TEST(pass_name_unknown);
    RUN_TEST(pass_is_ir);
    RUN_TEST(pass_is_bytecode);
}

static void run_optimizer_configuration_tests() {
    RUN_TEST(default_config);
    RUN_TEST(config_for_o0);
    RUN_TEST(config_for_o1);
    RUN_TEST(config_for_o2);
    RUN_TEST(config_for_o3);
    RUN_TEST(config_for_os);
    RUN_TEST(enable_disable_pass);
    RUN_TEST(create_destroy);
    RUN_TEST(create_with_config);
    RUN_TEST(reset);
}

static void run_optimizer_result_tests() {
    RUN_TEST(get_stats);
    RUN_TEST(reset_stats);
    RUN_TEST(error_handling);
    RUN_TEST(error_null_optimizer);
    RUN_TEST(inline_ir_pass_is_available);
    RUN_TEST(inline_straight_line_value_return);
    RUN_TEST(inline_module_converges_when_callee_follows_caller);
    RUN_TEST(inline_preserves_exported_function_boundary);
    RUN_TEST(unavailable_bytecode_pass_fails_explicitly);
    RUN_TEST(pass_enum_values);
    RUN_TEST(pass_order_count);
    RUN_TEST(pass_order_o0);
    RUN_TEST(estimate_code_size_null);
    RUN_TEST(estimate_bytecode_size_null);
    RUN_TEST(should_inline_null);
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;

    printf("\n");
    printf("================================================\n");
    printf("        VJ Language Optimizer Tests\n");
    printf("================================================\n\n");
    
    run_optimizer_basic_tests();
    run_optimizer_configuration_tests();
    run_optimizer_result_tests();

    // Summary
    printf("================================================\n");
    printf("                  Summary\n");
    printf("================================================\n");
    printf("  Tests run:    %d\n", tests_run);
    printf("  Tests passed: %d\n", tests_passed);
    printf("  Tests failed: %d\n", tests_failed);
    printf("================================================\n\n");
    
    return tests_failed > 0 ? 1 : 0;
}
