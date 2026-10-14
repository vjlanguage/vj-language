#pragma once

#include "vj/optimizer.hpp"

namespace vj::codegen {

const char* vj_opt_pass_name_impl(VjOptPass pass);
bool vj_opt_pass_is_ir_impl(VjOptPass pass);
bool vj_opt_pass_is_bytecode_impl(VjOptPass pass);
VjOptimizerConfig vj_optimizer_default_config_impl(void);
VjOptimizerConfig vj_optimizer_config_for_level_impl(VjOptLevel level);
void vj_optimizer_enable_pass_impl(VjOptimizerConfig* config, VjOptPass pass);
void vj_optimizer_disable_pass_impl(VjOptimizerConfig* config, VjOptPass pass);
VjOptimizer* vj_optimizer_create_impl(const VjOptimizerConfig* config);
void vj_optimizer_destroy_impl(VjOptimizer* opt);
void vj_optimizer_reset_impl(VjOptimizer* opt);
bool vj_optimizer_run_ir_impl(VjOptimizer* opt, IRFunction* func);
bool vj_optimizer_run_ir_module_impl(VjOptimizer* opt, IRModule* module);
bool vj_optimizer_run_ir_pass_impl(VjOptimizer* opt, IRFunction* func, VjOptPass pass);
bool vj_optimizer_run_bytecode_impl(VjOptimizer* opt, BCModule* chunk);
bool vj_optimizer_run_bytecode_pass_impl(VjOptimizer* opt, BCModule* chunk, VjOptPass pass);
bool vj_optimize_constant_fold_impl(IRFunction* func);
bool vj_optimize_constant_prop_impl(IRFunction* func);
bool vj_optimize_dead_code_elim_impl(IRFunction* func);
bool vj_optimize_common_subexpr_elim_impl(IRFunction* func);
bool vj_optimize_copy_prop_impl(IRFunction* func);
bool vj_optimize_algebraic_impl(IRFunction* func);
bool vj_optimize_strength_reduce_impl(IRFunction* func);
bool vj_optimize_bc_peephole_impl(BCModule* chunk);
VjOptimizerStats* vj_optimizer_get_stats_impl(VjOptimizer* opt);
void vj_optimizer_print_stats_impl(VjOptimizer* opt);
void vj_optimizer_reset_stats_impl(VjOptimizer* opt);
bool vj_optimizer_has_error_impl(VjOptimizer* opt);
const char* vj_optimizer_get_error_impl(VjOptimizer* opt);
void vj_optimizer_clear_error_impl(VjOptimizer* opt);
size_t vj_optimizer_estimate_code_size_impl(IRFunction* func);
size_t vj_optimizer_estimate_bytecode_size_impl(BCModule* chunk);
bool vj_optimizer_should_inline_impl(IRFunction* caller, IRFunction* callee,
                                     const VjOptimizerConfig* config);

}  // namespace vj::codegen
