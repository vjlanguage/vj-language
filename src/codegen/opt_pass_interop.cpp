#include "vj/opt_pass.hpp"
#include "vj/opt_pass_impl.hpp"

extern "C" {

#define VJ_OPT_PASS_INTEROP(ret, name, args, call) \
    ret name args { return vj::codegen::name##_impl call; }

VJ_OPT_PASS_INTEROP(PassManagerConfig, opt_pass_config_for_level, (OptLevel level), (level))
VJ_OPT_PASS_INTEROP(PassManager*, pass_manager_create, (void), ())
VJ_OPT_PASS_INTEROP(PassManager*, pass_manager_create_with_config,
                    (const PassManagerConfig* config), (config))
VJ_OPT_PASS_INTEROP(void, pass_manager_destroy, (PassManager* pm), (pm))
VJ_OPT_PASS_INTEROP(OptPass*, opt_pass_create,
                    (OptPassId id, const char* name, PassType type), (id, name, type))
VJ_OPT_PASS_INTEROP(void, opt_pass_destroy, (OptPass* pass), (pass))
VJ_OPT_PASS_INTEROP(void, opt_pass_set_module_fn,
                    (OptPass* pass, ModulePassFn* fn), (pass, fn))
VJ_OPT_PASS_INTEROP(void, opt_pass_set_function_fn,
                    (OptPass* pass, FunctionPassFn* fn), (pass, fn))
VJ_OPT_PASS_INTEROP(void, opt_pass_set_block_fn,
                    (OptPass* pass, BlockPassFn* fn), (pass, fn))
VJ_OPT_PASS_INTEROP(void, opt_pass_set_instruction_fn,
                    (OptPass* pass, InstructionPassFn* fn), (pass, fn))
VJ_OPT_PASS_INTEROP(void, opt_pass_add_dependency,
                    (OptPass* pass, OptPassId dependency), (pass, dependency))
VJ_OPT_PASS_INTEROP(bool, pass_manager_register,
                    (PassManager* pm, OptPass* pass), (pm, pass))
VJ_OPT_PASS_INTEROP(bool, pass_manager_register_standard_passes, (PassManager* pm), (pm))
VJ_OPT_PASS_INTEROP(bool, pass_manager_unregister,
                    (PassManager* pm, OptPassId id), (pm, id))
VJ_OPT_PASS_INTEROP(OptPass*, pass_manager_find_pass,
                    (PassManager* pm, OptPassId id), (pm, id))
VJ_OPT_PASS_INTEROP(void, pass_manager_set_pass_enabled,
                    (PassManager* pm, OptPassId id, bool enabled), (pm, id, enabled))
VJ_OPT_PASS_INTEROP(bool, pass_manager_run,
                    (PassManager* pm, IRModule* module), (pm, module))
VJ_OPT_PASS_INTEROP(bool, pass_manager_run_pass,
                    (PassManager* pm, OptPassId id, IRModule* module), (pm, id, module))
VJ_OPT_PASS_INTEROP(bool, pass_manager_run_level,
                    (PassManager* pm, OptLevel level, IRModule* module), (pm, level, module))
VJ_OPT_PASS_INTEROP(bool, pass_manager_run_iteration,
                    (PassManager* pm, IRModule* module), (pm, module))
VJ_OPT_PASS_INTEROP(PassManagerStats, pass_manager_get_stats,
                    (const PassManager* pm), (pm))
VJ_OPT_PASS_INTEROP(void, pass_manager_reset_stats, (PassManager* pm), (pm))
VJ_OPT_PASS_INTEROP(void, pass_manager_print_stats, (const PassManager* pm), (pm))
VJ_OPT_PASS_INTEROP(void, opt_pass_print_info, (const OptPass* pass), (pass))
VJ_OPT_PASS_INTEROP(void, pass_manager_print_passes, (const PassManager* pm), (pm))
VJ_OPT_PASS_INTEROP(const char*, opt_pass_get_name, (OptPassId id), (id))
VJ_OPT_PASS_INTEROP(const char*, opt_level_get_name, (OptLevel level), (level))
VJ_OPT_PASS_INTEROP(bool, opt_pass_enabled_for_level,
                    (OptPassId id, OptLevel level), (id, level))
VJ_OPT_PASS_INTEROP(bool, opt_pass_verify_module, (IRModule* module), (module))

#undef VJ_OPT_PASS_INTEROP

}  // extern "C"
