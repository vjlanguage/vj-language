#include "vj/optimizer.hpp"
#include "vj/optimizer_view.hpp"
#include "vj/optimizer_impl.hpp"

const char* vj_opt_pass_name(VjOptPass pass) { return vj::codegen::vj_opt_pass_name_impl(pass); }
bool vj_opt_pass_is_ir(VjOptPass pass) { return vj::codegen::vj_opt_pass_is_ir_impl(pass); }
bool vj_opt_pass_is_bytecode(VjOptPass pass) {
    return vj::codegen::vj_opt_pass_is_bytecode_impl(pass);
}
VjOptimizerConfig vj_optimizer_default_config(void) {
    return vj::codegen::vj_optimizer_default_config_impl();
}
VjOptimizerConfig vj_optimizer_config_for_level(VjOptLevel level) {
    return vj::codegen::vj_optimizer_config_for_level_impl(level);
}
void vj_optimizer_enable_pass(VjOptimizerConfig* config, VjOptPass pass) {
    vj::codegen::vj_optimizer_enable_pass_impl(config, pass);
}
void vj_optimizer_disable_pass(VjOptimizerConfig* config, VjOptPass pass) {
    vj::codegen::vj_optimizer_disable_pass_impl(config, pass);
}
VjOptimizer* vj_optimizer_create(const VjOptimizerConfig* config) {
    return vj::codegen::vj_optimizer_create_impl(config);
}
void vj_optimizer_destroy(VjOptimizer* opt) { vj::codegen::vj_optimizer_destroy_impl(opt); }
void vj_optimizer_reset(VjOptimizer* opt) { vj::codegen::vj_optimizer_reset_impl(opt); }
bool vj_optimizer_run_ir(VjOptimizer* opt, IRFunction* func) {
    return vj::codegen::vj_optimizer_run_ir_impl(opt, func);
}
bool vj_optimizer_run_ir_module(VjOptimizer* opt, IRModule* module) {
    return vj::codegen::vj_optimizer_run_ir_module_impl(opt, module);
}
bool vj_optimizer_run_ir_pass(VjOptimizer* opt, IRFunction* func, VjOptPass pass) {
    return vj::codegen::vj_optimizer_run_ir_pass_impl(opt, func, pass);
}
bool vj_optimizer_run_bytecode(VjOptimizer* opt, BCModule* chunk) {
    return vj::codegen::vj_optimizer_run_bytecode_impl(opt, chunk);
}
bool vj_optimizer_run_bytecode_pass(VjOptimizer* opt, BCModule* chunk, VjOptPass pass) {
    return vj::codegen::vj_optimizer_run_bytecode_pass_impl(opt, chunk, pass);
}

const char* vj_opt_pass_name(vj::codegen::OptimizerPass pass) {
    return vj_opt_pass_name(vj::codegen::to_c(pass));
}
bool vj_opt_pass_is_ir(vj::codegen::OptimizerPass pass) {
    return vj_opt_pass_is_ir(vj::codegen::to_c(pass));
}
bool vj_opt_pass_is_bytecode(vj::codegen::OptimizerPass pass) {
    return vj_opt_pass_is_bytecode(vj::codegen::to_c(pass));
}
void vj_optimizer_enable_pass(VjOptimizerConfig* config, vj::codegen::OptimizerPass pass) {
    vj_optimizer_enable_pass(config, vj::codegen::to_c(pass));
}
void vj_optimizer_disable_pass(VjOptimizerConfig* config, vj::codegen::OptimizerPass pass) {
    vj_optimizer_disable_pass(config, vj::codegen::to_c(pass));
}
bool vj_optimizer_run_ir_pass(VjOptimizer* opt, IRFunction* func,
                              vj::codegen::OptimizerPass pass) {
    return vj_optimizer_run_ir_pass(opt, func, vj::codegen::to_c(pass));
}
bool vj_optimizer_run_bytecode_pass(VjOptimizer* opt, BCModule* chunk,
                                    vj::codegen::OptimizerPass pass) {
    return vj_optimizer_run_bytecode_pass(opt, chunk, vj::codegen::to_c(pass));
}
bool vj_optimize_constant_fold(IRFunction* func) {
    return vj::codegen::vj_optimize_constant_fold_impl(func);
}
bool vj_optimize_constant_prop(IRFunction* func) {
    return vj::codegen::vj_optimize_constant_prop_impl(func);
}
bool vj_optimize_dead_code_elim(IRFunction* func) {
    return vj::codegen::vj_optimize_dead_code_elim_impl(func);
}
bool vj_optimize_common_subexpr_elim(IRFunction* func) {
    return vj::codegen::vj_optimize_common_subexpr_elim_impl(func);
}
bool vj_optimize_copy_prop(IRFunction* func) {
    return vj::codegen::vj_optimize_copy_prop_impl(func);
}
bool vj_optimize_algebraic(IRFunction* func) {
    return vj::codegen::vj_optimize_algebraic_impl(func);
}
bool vj_optimize_strength_reduce(IRFunction* func) {
    return vj::codegen::vj_optimize_strength_reduce_impl(func);
}
bool vj_optimize_bc_peephole(BCModule* chunk) {
    return vj::codegen::vj_optimize_bc_peephole_impl(chunk);
}
VjOptimizerStats* vj_optimizer_get_stats(VjOptimizer* opt) {
    return vj::codegen::vj_optimizer_get_stats_impl(opt);
}
void vj_optimizer_print_stats(VjOptimizer* opt) {
    vj::codegen::vj_optimizer_print_stats_impl(opt);
}
void vj_optimizer_reset_stats(VjOptimizer* opt) {
    vj::codegen::vj_optimizer_reset_stats_impl(opt);
}
bool vj_optimizer_has_error(VjOptimizer* opt) {
    return vj::codegen::vj_optimizer_has_error_impl(opt);
}
const char* vj_optimizer_get_error(VjOptimizer* opt) {
    return vj::codegen::vj_optimizer_get_error_impl(opt);
}
void vj_optimizer_clear_error(VjOptimizer* opt) {
    vj::codegen::vj_optimizer_clear_error_impl(opt);
}
size_t vj_optimizer_estimate_code_size(IRFunction* func) {
    return vj::codegen::vj_optimizer_estimate_code_size_impl(func);
}
size_t vj_optimizer_estimate_bytecode_size(BCModule* chunk) {
    return vj::codegen::vj_optimizer_estimate_bytecode_size_impl(chunk);
}
bool vj_optimizer_should_inline(IRFunction* caller, IRFunction* callee,
                                const VjOptimizerConfig* config) {
    return vj::codegen::vj_optimizer_should_inline_impl(caller, callee, config);
}
