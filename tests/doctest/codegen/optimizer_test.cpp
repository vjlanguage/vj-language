#include <doctest/doctest.h>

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

// Optimization Level Tests
// ============================================================================

TEST_CASE("opt_level_values") {
    do { REQUIRE(static_cast<bool>(((VJ_OPT_O0) == (0)))); } while (false);
    do { REQUIRE(static_cast<bool>(((VJ_OPT_O1) == (1)))); } while (false);
    do { REQUIRE(static_cast<bool>(((VJ_OPT_O2) == (2)))); } while (false);
    do { REQUIRE(static_cast<bool>(((VJ_OPT_O3) == (3)))); } while (false);
    do { REQUIRE(static_cast<bool>(((VJ_OPT_OS) == (4)))); } while (false);
    do { REQUIRE(static_cast<bool>(((VJ_OPT_OZ) == (5)))); } while (false);
}

// ============================================================================
// Pass Name Tests
// ============================================================================

TEST_CASE("pass_names") {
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
        do { REQUIRE(static_cast<bool>((std::strcmp((vj_opt_pass_name(item.pass)), (item.name)) == 0))); } while (false);
    }
}

TEST_CASE("pass_name_unknown") {
    const char* name = vj_opt_pass_name(VJ_PASS_COUNT);
    do { REQUIRE(static_cast<bool>((std::strcmp((name), ("unknown")) == 0))); } while (false);
}

// ============================================================================
// Pass Type Tests
// ============================================================================

TEST_CASE("pass_is_ir") {
    VjOptPass const ir_passes[] = {
        VJ_PASS_CONSTANT_FOLD, VJ_PASS_CONSTANT_PROP, VJ_PASS_DEAD_CODE_ELIM,
        VJ_PASS_COMMON_SUBEXPR_ELIM, VJ_PASS_COPY_PROP, VJ_PASS_ALGEBRAIC_SIMP,
        VJ_PASS_STRENGTH_REDUCE, VJ_PASS_INLINE, VJ_PASS_LOOP_INVARIANT,
        VJ_PASS_LOOP_UNROLL, VJ_PASS_TAIL_CALL, VJ_PASS_MEM2REG,
    };
    for (VjOptPass const pass : ir_passes) {
        do { REQUIRE(static_cast<bool>((vj_opt_pass_is_ir(pass)))); } while (false);
    }
    VjOptPass const bytecode_passes[] = {
        VJ_PASS_BC_PEEPHOLE, VJ_PASS_BC_JUMP_OPT, VJ_PASS_BC_CONST_POOL,
    };
    for (VjOptPass const pass : bytecode_passes) {
        do { REQUIRE(static_cast<bool>((!(vj_opt_pass_is_ir(pass))))); } while (false);
    }
}

TEST_CASE("pass_is_bytecode") {
    // Bytecode passes
    do { REQUIRE(static_cast<bool>((vj_opt_pass_is_bytecode(VJ_PASS_BC_PEEPHOLE)))); } while (false);
    do { REQUIRE(static_cast<bool>((vj_opt_pass_is_bytecode(VJ_PASS_BC_JUMP_OPT)))); } while (false);
    do { REQUIRE(static_cast<bool>((vj_opt_pass_is_bytecode(VJ_PASS_BC_CONST_POOL)))); } while (false);

    // IR passes are not bytecode passes
    do { REQUIRE(static_cast<bool>((!(vj_opt_pass_is_bytecode(VJ_PASS_CONSTANT_FOLD))))); } while (false);
    do { REQUIRE(static_cast<bool>((!(vj_opt_pass_is_bytecode(VJ_PASS_DEAD_CODE_ELIM))))); } while (false);
    do { REQUIRE(static_cast<bool>((!(vj_opt_pass_is_bytecode(VJ_PASS_INLINE))))); } while (false);
}

// ============================================================================
// Configuration Tests
// ============================================================================

TEST_CASE("default_config") {
    VjOptimizerConfig const config = vj_optimizer_default_config();

    do { REQUIRE(static_cast<bool>(((config.level) == (VJ_OPT_O2)))); } while (false);
    do { REQUIRE(static_cast<bool>((!(config.verify_ir)))); } while (false);
    do { REQUIRE(static_cast<bool>((!(config.print_passes)))); } while (false);
    do { REQUIRE(static_cast<bool>((!(config.print_ir_before)))); } while (false);
    do { REQUIRE(static_cast<bool>((!(config.print_ir_after)))); } while (false);
    do { REQUIRE(static_cast<bool>((!(config.time_passes)))); } while (false);
    do { REQUIRE(static_cast<bool>(((config.max_total_iterations) == (10)))); } while (false);
    do { REQUIRE(static_cast<bool>(((config.max_inline_size) == (100)))); } while (false);
    do { REQUIRE(static_cast<bool>(((config.max_unroll_count) == (4)))); } while (false);
}

TEST_CASE("config_for_o0") {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O0);

    do { REQUIRE(static_cast<bool>(((config.level) == (VJ_OPT_O0)))); } while (false);

    // O0 should have all passes disabled
    for (int i = 0; i < VJ_PASS_COUNT; i++) {
        do { REQUIRE(static_cast<bool>((!(config.passes[i].enabled)))); } while (false);
    }
}

TEST_CASE("config_for_o1") {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O1);

    do { REQUIRE(static_cast<bool>(((config.level) == (VJ_OPT_O1)))); } while (false);
    
    // O1 should have basic passes enabled
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_CONSTANT_FOLD].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_DEAD_CODE_ELIM].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_BC_PEEPHOLE].enabled))); } while (false);
    
    // But not aggressive passes
    do { REQUIRE(static_cast<bool>((!(config.passes[VJ_PASS_INLINE].enabled)))); } while (false);
    do { REQUIRE(static_cast<bool>((!(config.passes[VJ_PASS_LOOP_UNROLL].enabled)))); } while (false);
}

TEST_CASE("config_for_o2") {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O2);

    do { REQUIRE(static_cast<bool>(((config.level) == (VJ_OPT_O2)))); } while (false);
    
    // O2 should have more passes enabled
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_CONSTANT_FOLD].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_CONSTANT_PROP].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_DEAD_CODE_ELIM].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_COMMON_SUBEXPR_ELIM].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_COPY_PROP].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_ALGEBRAIC_SIMP].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_STRENGTH_REDUCE].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_INLINE].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_BC_PEEPHOLE].enabled))); } while (false);
}

TEST_CASE("config_for_o3") {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O3);

    do { REQUIRE(static_cast<bool>(((config.level) == (VJ_OPT_O3)))); } while (false);
    
    // O3 enables the wired inlining pass as well as the other optimizing passes.
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_INLINE].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((!(config.passes[VJ_PASS_DEVIRTUALIZE].enabled)))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_LOOP_INVARIANT].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_LOOP_UNROLL].enabled))); } while (false);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_TAIL_CALL].enabled))); } while (false);
    
    // O3 should have larger limits
    do { REQUIRE(static_cast<bool>(((config.max_inline_size) == (100)))); } while (false);
    do { REQUIRE(static_cast<bool>(((config.max_unroll_count) == (8)))); } while (false);
}

TEST_CASE("config_for_os") {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_OS);

    do { REQUIRE(static_cast<bool>(((config.level) == (VJ_OPT_OS)))); } while (false);
    
    // Size optimization should have smaller limits
    do { REQUIRE(static_cast<bool>(((config.max_inline_size) == (20)))); } while (false);
    do { REQUIRE(static_cast<bool>(((config.max_unroll_count) == (2)))); } while (false);
    
    // Should optimize for size
    do { REQUIRE(static_cast<bool>((config.size_speed_tradeoff < 0.1F))); } while (false);
}

TEST_CASE("enable_disable_pass") {
    VjOptimizerConfig config = vj_optimizer_config_for_level(VJ_OPT_O0);
    
    // All passes disabled at O0
    do { REQUIRE(static_cast<bool>((!(config.passes[VJ_PASS_CONSTANT_FOLD].enabled)))); } while (false);
    
    // Enable a pass
    vj_optimizer_enable_pass(&config, VJ_PASS_CONSTANT_FOLD);
    do { REQUIRE(static_cast<bool>((config.passes[VJ_PASS_CONSTANT_FOLD].enabled))); } while (false);
    
    // Disable it
    vj_optimizer_disable_pass(&config, VJ_PASS_CONSTANT_FOLD);
    do { REQUIRE(static_cast<bool>((!(config.passes[VJ_PASS_CONSTANT_FOLD].enabled)))); } while (false);
}

// ============================================================================
// Optimizer Lifecycle Tests
// ============================================================================

TEST_CASE("create_destroy") {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    do { REQUIRE(static_cast<bool>(((opt) != nullptr))); } while (false);
    
    vj_optimizer_destroy(opt);
}

TEST_CASE("create_with_config") {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O3);

    VjOptimizer* opt = vj_optimizer_create(&config);
    do { REQUIRE(static_cast<bool>(((opt) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((opt->config.level) == (VJ_OPT_O3)))); } while (false);
    
    vj_optimizer_destroy(opt);
}

TEST_CASE("reset") {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    do { REQUIRE(static_cast<bool>(((opt) != nullptr))); } while (false);
    
    // Simulate some stats
    opt->stats.total_passes_run = 10;
    opt->stats.total_transformations = 5;
    
    vj_optimizer_reset(opt);
    
    do { REQUIRE(static_cast<bool>(((opt->stats.total_passes_run) == (0)))); } while (false);
    do { REQUIRE(static_cast<bool>(((opt->stats.total_transformations) == (0)))); } while (false);
    do { REQUIRE(static_cast<bool>((!(opt->has_error)))); } while (false);
    
    vj_optimizer_destroy(opt);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("get_stats") {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    do { REQUIRE(static_cast<bool>(((opt) != nullptr))); } while (false);

    VjOptimizerStats const* stats = vj_optimizer_get_stats(opt);
    do { REQUIRE(static_cast<bool>(((stats) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->total_passes_run) == (0)))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->total_transformations) == (0)))); } while (false);
    
    vj_optimizer_destroy(opt);
}

TEST_CASE("reset_stats") {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    do { REQUIRE(static_cast<bool>(((opt) != nullptr))); } while (false);
    
    opt->stats.total_passes_run = 100;
    opt->stats.total_transformations = 50;
    opt->stats.bytecode_before = 1000;
    opt->stats.bytecode_after = 800;
    
    vj_optimizer_reset_stats(opt);
    
    do { REQUIRE(static_cast<bool>(((opt->stats.total_passes_run) == (0)))); } while (false);
    do { REQUIRE(static_cast<bool>(((opt->stats.total_transformations) == (0)))); } while (false);
    do { REQUIRE(static_cast<bool>(((opt->stats.bytecode_before) == (0)))); } while (false);
    do { REQUIRE(static_cast<bool>(((opt->stats.bytecode_after) == (0)))); } while (false);
    
    // Pass names should be preserved
    do { REQUIRE(static_cast<bool>((std::strcmp((opt->stats.pass_stats[VJ_PASS_CONSTANT_FOLD].name), ("constant-fold")) == 0))); } while (false);
    
    vj_optimizer_destroy(opt);
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST_CASE("error_handling") {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    do { REQUIRE(static_cast<bool>(((opt) != nullptr))); } while (false);
    
    do { REQUIRE(static_cast<bool>((!(vj_optimizer_has_error(opt))))); } while (false);
    
    // Simulate an error
    opt->has_error = true;
    snprintf(opt->error_message, sizeof(opt->error_message), "Test error");
    
    do { REQUIRE(static_cast<bool>((vj_optimizer_has_error(opt)))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((vj_optimizer_get_error(opt)), ("Test error")) == 0))); } while (false);
    
    vj_optimizer_clear_error(opt);
    do { REQUIRE(static_cast<bool>((!(vj_optimizer_has_error(opt))))); } while (false);
    
    vj_optimizer_destroy(opt);
}

TEST_CASE("error_null_optimizer") {
    const char* err = vj_optimizer_get_error(nullptr);
    do { REQUIRE(static_cast<bool>((std::strcmp((err), ("NULL optimizer")) == 0))); } while (false);
}

TEST_CASE("inline_ir_pass_is_available") {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    do { REQUIRE(static_cast<bool>(((opt) != nullptr))); } while (false);
    IRFunction function = {};

    // An empty function is a valid no-op for the pass.  The pass itself must
    // be accepted by the unified pipeline rather than reported as unavailable.
    do { REQUIRE(static_cast<bool>((vj_optimizer_run_ir_pass(opt, &function, VJ_PASS_INLINE)))); } while (false);
    do { REQUIRE(static_cast<bool>((!(vj_optimizer_has_error(opt))))); } while (false);

    do { REQUIRE(static_cast<bool>((!(vj_optimizer_run_ir_pass(opt, &function, VJ_PASS_PARTIAL_EVAL))))); } while (false);
    do { REQUIRE(static_cast<bool>((vj_optimizer_has_error(opt)))); } while (false);
    do { REQUIRE(static_cast<bool>(strstr(vj_optimizer_get_error(opt), "not available") != nullptr)); } while (false);

    vj_optimizer_destroy(opt);
}

TEST_CASE("inline_straight_line_value_return") {
    IRModule* module = ir_module_create("inline-value-return");
    do { REQUIRE(static_cast<bool>(((module) != nullptr))); } while (false);

    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    do { REQUIRE(static_cast<bool>(((i64) != nullptr))); } while (false);
    IRType* callee_parameters[] = {i64};
    IRType* callee_type = ir_type_create_function(i64, callee_parameters, 1);
    IRType* caller_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* callee = ir_function_create(module, "addOne", callee_type);
    IRFunction* caller = ir_function_create(module, "caller", caller_type);
    do { REQUIRE(static_cast<bool>(((callee) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((caller) != nullptr))); } while (false);

    IRBasicBlock* callee_block = ir_block_create(callee, "entry");
    IRBasicBlock* caller_block = ir_block_create(caller, "entry");
    do { REQUIRE(static_cast<bool>(((callee_block) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((caller_block) != nullptr))); } while (false);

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

    do { REQUIRE(static_cast<bool>((inline_call(call, callee)))); } while (false);
    do { REQUIRE(static_cast<bool>(((call->opcode) == (IR_JUMP)))); } while (false);
    do { REQUIRE(static_cast<bool>(((caller_return->operands[0]->kind) == (IR_VALUE_REGISTER)))); } while (false);
    do { REQUIRE(static_cast<bool>(((caller_return->operands[0]) != (call->result)))); } while (false);

    ir_module_destroy(module);
}

TEST_CASE("inline_module_converges_when_callee_follows_caller") {
    IRModule* module = ir_module_create("inline-module-convergence");
    do { REQUIRE(static_cast<bool>(((module) != nullptr))); } while (false);

    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    do { REQUIRE(static_cast<bool>(((i64) != nullptr))); } while (false);
    IRType* callee_type = ir_type_create_function(i64, nullptr, 0);
    IRType* caller_type = ir_type_create_function(i64, nullptr, 0);
    // Create the caller first to model imported bodies appended after their
    // users during module construction.
    IRFunction* caller = ir_function_create(module, "caller", caller_type);
    IRFunction* callee = ir_function_create(module, "callee", callee_type);
    do { REQUIRE(static_cast<bool>(((caller) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((callee) != nullptr))); } while (false);

    IRBasicBlock* caller_block = ir_block_create(caller, "entry");
    IRBasicBlock* callee_block = ir_block_create(callee, "entry");
    do { REQUIRE(static_cast<bool>(((caller_block) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((callee_block) != nullptr))); } while (false);

    IRInstruction* callee_return = ir_inst_create(IR_RET, i64);
    IRValue* callee_value = ir_value_create_const_int(7, IR_TYPE_I64);
    do { REQUIRE(static_cast<bool>(((callee_return) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((callee_value) != nullptr))); } while (false);
    ir_inst_add_operand(callee_return, callee_value);
    ir_block_append_inst(callee_block, callee_return);

    IRValue* callee_ref = ir_value_create_register(callee_type, "callee");
    do { REQUIRE(static_cast<bool>(((callee_ref) != nullptr))); } while (false);
    callee_ref->kind = IR_VALUE_FUNCTION;
    callee_ref->name = vj_heap_strdup("callee");

    IRInstruction* call = ir_inst_create(IR_CALL, i64);
    IRInstruction* caller_return = ir_inst_create(IR_RET, i64);
    do { REQUIRE(static_cast<bool>(((call) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((caller_return) != nullptr))); } while (false);
    call->call.function = callee_ref;
    call->call.arg_count = 0;
    call->call.args = nullptr;
    call->result = ir_value_create_register(i64, "result");
    do { REQUIRE(static_cast<bool>(((call->result) != nullptr))); } while (false);
    call->result->reg.def = call;
    ir_block_append_inst(caller_block, call);
    ir_inst_add_operand(caller_return, call->result);
    ir_block_append_inst(caller_block, caller_return);

    InlineConfig config = inline_default_config();
    InlineStats stats = {};
    do { REQUIRE(static_cast<bool>((inline_optimize_module(module, &config, &stats)))); } while (false);
    do { REQUIRE(static_cast<bool>(((call->opcode) == (IR_JUMP)))); } while (false);
    do { REQUIRE(static_cast<bool>(((caller_return->operands[0]) != (call->result)))); } while (false);
    do { REQUIRE(static_cast<bool>((stats.calls_inlined >= 1))); } while (false);

    ir_module_destroy(module);
}

TEST_CASE("inline_preserves_exported_function_boundary") {
    IRModule* module = ir_module_create("inline-export-boundary");
    do { REQUIRE(static_cast<bool>(((module) != nullptr))); } while (false);

    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    do { REQUIRE(static_cast<bool>(((i64) != nullptr))); } while (false);
    IRType* function_type = ir_type_create_function(i64, nullptr, 0);
    IRFunction* caller = ir_function_create(module, "caller", function_type);
    IRFunction* callee = ir_function_create(module, "exported", function_type);
    do { REQUIRE(static_cast<bool>(((caller) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((callee) != nullptr))); } while (false);
    callee->is_exported = true;

    IRBasicBlock* caller_block = ir_block_create(caller, "entry");
    IRBasicBlock* callee_block = ir_block_create(callee, "entry");
    do { REQUIRE(static_cast<bool>(((caller_block) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((callee_block) != nullptr))); } while (false);

    IRInstruction* callee_return = ir_inst_create(IR_RET, i64);
    IRValue* callee_value = ir_value_create_const_int(7, IR_TYPE_I64);
    do { REQUIRE(static_cast<bool>(((callee_return) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((callee_value) != nullptr))); } while (false);
    ir_inst_add_operand(callee_return, callee_value);
    ir_block_append_inst(callee_block, callee_return);

    IRValue* callee_ref = ir_value_create_register(function_type, "exported");
    do { REQUIRE(static_cast<bool>(((callee_ref) != nullptr))); } while (false);
    callee_ref->kind = IR_VALUE_FUNCTION;
    callee_ref->name = vj_heap_strdup("exported");
    IRInstruction* call = ir_inst_create(IR_CALL, i64);
    IRInstruction* caller_return = ir_inst_create(IR_RET, i64);
    do { REQUIRE(static_cast<bool>(((call) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((caller_return) != nullptr))); } while (false);
    call->call.function = callee_ref;
    call->result = ir_value_create_register(i64, "result");
    do { REQUIRE(static_cast<bool>(((call->result) != nullptr))); } while (false);
    call->result->reg.def = call;
    ir_block_append_inst(caller_block, call);
    ir_inst_add_operand(caller_return, call->result);
    ir_block_append_inst(caller_block, caller_return);

    InlineConfig config = inline_default_config();
    InlineStats stats = {};
    do { REQUIRE(static_cast<bool>((!(inline_optimize_module(module, &config, &stats))))); } while (false);
    do { REQUIRE(static_cast<bool>(((call->opcode) == (IR_CALL)))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats.calls_skipped) == (1U)))); } while (false);

    ir_module_destroy(module);
}

TEST_CASE("unavailable_bytecode_pass_fails_explicitly") {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    do { REQUIRE(static_cast<bool>(((opt) != nullptr))); } while (false);
    BCModule module = {};

    do { REQUIRE(static_cast<bool>((!(vj_optimizer_run_bytecode_pass(opt, &module, VJ_PASS_BC_JUMP_OPT))))); } while (false);
    do { REQUIRE(static_cast<bool>((vj_optimizer_has_error(opt)))); } while (false);
    do { REQUIRE(static_cast<bool>(strstr(vj_optimizer_get_error(opt), "not available") != nullptr)); } while (false);

    vj_optimizer_destroy(opt);
}

// ============================================================================
// Pass Enum Value Tests
// ============================================================================

TEST_CASE("pass_enum_values") {
    VjOptPass const expected[] = {
        VJ_PASS_CONSTANT_FOLD, VJ_PASS_CONSTANT_PROP, VJ_PASS_DEAD_CODE_ELIM,
        VJ_PASS_COMMON_SUBEXPR_ELIM, VJ_PASS_COPY_PROP, VJ_PASS_ALGEBRAIC_SIMP,
        VJ_PASS_STRENGTH_REDUCE, VJ_PASS_INLINE, VJ_PASS_LOOP_INVARIANT,
        VJ_PASS_LOOP_UNROLL, VJ_PASS_TAIL_CALL, VJ_PASS_ESCAPE_ANALYSIS,
        VJ_PASS_DEVIRTUALIZE, VJ_PASS_PARTIAL_EVAL, VJ_PASS_MEM2REG,
        VJ_PASS_BC_PEEPHOLE, VJ_PASS_BC_JUMP_OPT, VJ_PASS_BC_CONST_POOL,
    };
    for (size_t index = 0; index < sizeof(expected) / sizeof(expected[0]); ++index) {
        do { REQUIRE(static_cast<bool>(((expected[index]) == (static_cast<VjOptPass>(index))))); } while (false);
    }
    do { REQUIRE(static_cast<bool>(((VJ_PASS_COUNT) == (static_cast<VjOptPass>(sizeof(expected) / sizeof(expected[0])))))); } while (false);
}

// ============================================================================
// Pass Order Tests
// ============================================================================

TEST_CASE("pass_order_count") {
    VjOptimizer* opt = vj_optimizer_create(nullptr);
    do { REQUIRE(static_cast<bool>(((opt) != nullptr))); } while (false);
    
    // Default is O2, should have several passes enabled
    do { REQUIRE(static_cast<bool>((opt->pass_count > 0))); } while (false);
    do { REQUIRE(static_cast<bool>((opt->pass_count <= VJ_PASS_COUNT))); } while (false);
    
    vj_optimizer_destroy(opt);
}

TEST_CASE("pass_order_o0") {
    VjOptimizerConfig const config = vj_optimizer_config_for_level(VJ_OPT_O0);
    VjOptimizer* opt = vj_optimizer_create(&config);
    do { REQUIRE(static_cast<bool>(((opt) != nullptr))); } while (false);
    
    // O0 should have no passes
    do { REQUIRE(static_cast<bool>(((opt->pass_count) == (0)))); } while (false);
    
    vj_optimizer_destroy(opt);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST_CASE("estimate_code_size_null") {
    size_t const size = vj_optimizer_estimate_code_size(nullptr);
    do { REQUIRE(static_cast<bool>(((size) == (0)))); } while (false);
}

TEST_CASE("estimate_bytecode_size_null") {
    size_t const size = vj_optimizer_estimate_bytecode_size(nullptr);
    do { REQUIRE(static_cast<bool>(((size) == (0)))); } while (false);
}

TEST_CASE("should_inline_null") {
    VjOptimizerConfig const config = vj_optimizer_default_config();

    do { REQUIRE(static_cast<bool>((!(vj_optimizer_should_inline(nullptr, nullptr, &config))))); } while (false);
    do { REQUIRE(static_cast<bool>((!(vj_optimizer_should_inline(nullptr, nullptr, nullptr))))); } while (false);
}

// ============================================================================
