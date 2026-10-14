#pragma once

#include "vj/opt_pass.hpp"

namespace vj::codegen {

PassManagerConfig opt_pass_config_for_level_impl(OptLevel level);
PassManager* pass_manager_create_impl(void);
PassManager* pass_manager_create_with_config_impl(const PassManagerConfig* config);
void pass_manager_destroy_impl(PassManager* pm);
OptPass* opt_pass_create_impl(OptPassId id, const char* name, PassType type);
void opt_pass_destroy_impl(OptPass* pass);
void opt_pass_set_module_fn_impl(OptPass* pass, ModulePassFn* fn);
void opt_pass_set_function_fn_impl(OptPass* pass, FunctionPassFn* fn);
void opt_pass_set_block_fn_impl(OptPass* pass, BlockPassFn* fn);
void opt_pass_set_instruction_fn_impl(OptPass* pass, InstructionPassFn* fn);
void opt_pass_add_dependency_impl(OptPass* pass, OptPassId dependency);
bool pass_manager_register_impl(PassManager* pm, OptPass* pass);
bool pass_manager_register_standard_passes_impl(PassManager* pm);
bool pass_manager_unregister_impl(PassManager* pm, OptPassId id);
OptPass* pass_manager_find_pass_impl(PassManager* pm, OptPassId id);
void pass_manager_set_pass_enabled_impl(PassManager* pm, OptPassId id, bool enabled);
bool pass_manager_run_impl(PassManager* pm, IRModule* module);
bool pass_manager_run_pass_impl(PassManager* pm, OptPassId id, IRModule* module);
bool pass_manager_run_level_impl(PassManager* pm, OptLevel level, IRModule* module);
bool pass_manager_run_iteration_impl(PassManager* pm, IRModule* module);
PassManagerStats pass_manager_get_stats_impl(const PassManager* pm);
void pass_manager_reset_stats_impl(PassManager* pm);
void pass_manager_print_stats_impl(const PassManager* pm);
void opt_pass_print_info_impl(const OptPass* pass);
void pass_manager_print_passes_impl(const PassManager* pm);
const char* opt_pass_get_name_impl(OptPassId id);
const char* opt_level_get_name_impl(OptLevel level);
bool opt_pass_enabled_for_level_impl(OptPassId id, OptLevel level);
bool opt_pass_verify_module_impl(IRModule* module);

} // namespace vj::codegen
