#include "vj/pgo.hpp"
#include "vj/pgo_impl.hpp"

#define VJ_PGO_INTEROP(ret, name, args, call) \
    ret name args { return vj::codegen::name##_impl call; }

VJ_PGO_INTEROP(VjProfileConfig, vj_profile_default_config, (void), ())
VJ_PGO_INTEROP(VjProfileManager*, vj_profile_manager_create, (void), ())
VJ_PGO_INTEROP(VjProfileManager*, vj_profile_manager_create_with_config,
               (VjProfileConfig* config), (config))
VJ_PGO_INTEROP(void, vj_profile_manager_destroy, (VjProfileManager* mgr), (mgr))
VJ_PGO_INTEROP(void, vj_profile_start_collection, (VjProfileManager* mgr), (mgr))
VJ_PGO_INTEROP(void, vj_profile_stop_collection, (VjProfileManager* mgr), (mgr))
VJ_PGO_INTEROP(VjModuleProfile*, vj_profile_get_module,
               (VjProfileManager* mgr, BCModule* module), (mgr, module))
VJ_PGO_INTEROP(VjFunctionProfile*, vj_profile_get_function,
               (VjProfileManager* mgr, BCModule* module, uint32_t func_idx),
               (mgr, module, func_idx))
VJ_PGO_INTEROP(VjCallSiteProfile*, vj_profile_get_call_site,
               (VjFunctionProfile* profile, uint32_t bytecode_offset),
               (profile, bytecode_offset))
VJ_PGO_INTEROP(VjBranchProfile*, vj_profile_get_branch,
               (VjFunctionProfile* profile, uint32_t bytecode_offset),
               (profile, bytecode_offset))
VJ_PGO_INTEROP(VjLoopProfile*, vj_profile_get_loop,
               (VjFunctionProfile* profile, uint32_t loop_header_offset),
               (profile, loop_header_offset))
VJ_PGO_INTEROP(VjTypeProfile*, vj_profile_get_type,
               (VjFunctionProfile* profile, uint32_t bytecode_offset),
               (profile, bytecode_offset))
VJ_PGO_INTEROP(void, vj_profile_record_invocation,
               (VjProfileManager* mgr, BCModule* module, uint32_t func_idx),
               (mgr, module, func_idx))
VJ_PGO_INTEROP(void, vj_profile_record_branch,
               (VjProfileManager* mgr, BCModule* module, uint32_t func_idx,
                uint32_t offset, bool taken), (mgr, module, func_idx, offset, taken))
VJ_PGO_INTEROP(void, vj_profile_record_call,
               (VjProfileManager* mgr, BCModule* module, uint32_t func_idx,
                uint32_t offset, uint32_t callee_idx),
               (mgr, module, func_idx, offset, callee_idx))
VJ_PGO_INTEROP(void, vj_profile_record_type,
               (VjProfileManager* mgr, BCModule* module, uint32_t func_idx,
                uint32_t offset, uint32_t type_id, uint8_t type_kind),
               (mgr, module, func_idx, offset, type_id, type_kind))
VJ_PGO_INTEROP(void, vj_profile_record_loop_iteration,
               (VjProfileManager* mgr, BCModule* module, uint32_t func_idx,
                uint32_t loop_offset), (mgr, module, func_idx, loop_offset))
VJ_PGO_INTEROP(void, vj_profile_record_loop_entry,
               (VjProfileManager* mgr, BCModule* module, uint32_t func_idx,
                uint32_t loop_offset), (mgr, module, func_idx, loop_offset))
VJ_PGO_INTEROP(void, vj_profile_record_loop_exit,
               (VjProfileManager* mgr, BCModule* module, uint32_t func_idx,
                uint32_t loop_offset, uint32_t iterations),
               (mgr, module, func_idx, loop_offset, iterations))
VJ_PGO_INTEROP(void, vj_profile_record_value,
               (VjProfileManager* mgr, BCModule* module, uint32_t func_idx,
                uint32_t offset, int64_t value), (mgr, module, func_idx, offset, value))
VJ_PGO_INTEROP(float, vj_profile_branch_probability,
               (VjFunctionProfile* profile, uint32_t bytecode_offset),
               (profile, bytecode_offset))
VJ_PGO_INTEROP(uint64_t, vj_profile_call_frequency,
               (VjFunctionProfile* profile, uint32_t bytecode_offset),
               (profile, bytecode_offset))
VJ_PGO_INTEROP(bool, vj_profile_is_monomorphic_call,
               (VjFunctionProfile* profile, uint32_t bytecode_offset,
                uint32_t* out_callee_idx), (profile, bytecode_offset, out_callee_idx))
VJ_PGO_INTEROP(uint32_t, vj_profile_dominant_type,
               (VjFunctionProfile* profile, uint32_t bytecode_offset,
                float* out_confidence), (profile, bytecode_offset, out_confidence))
VJ_PGO_INTEROP(bool, vj_profile_is_constant,
               (VjFunctionProfile* profile, uint32_t bytecode_offset, int64_t* out_value),
               (profile, bytecode_offset, out_value))
VJ_PGO_INTEROP(float, vj_profile_avg_loop_iterations,
               (VjFunctionProfile* profile, uint32_t loop_offset), (profile, loop_offset))
VJ_PGO_INTEROP(bool, vj_profile_is_hot_function,
               (VjFunctionProfile* profile, uint64_t threshold), (profile, threshold))
VJ_PGO_INTEROP(int32_t, vj_profile_inlining_score,
               (VjFunctionProfile* profile, uint32_t call_offset,
                uint32_t callee_bytecode_size), (profile, call_offset, callee_bytecode_size))
VJ_PGO_INTEROP(bool, vj_profile_save_all, (VjProfileManager* mgr), (mgr))
VJ_PGO_INTEROP(bool, vj_profile_save_module,
               (VjProfileManager* mgr, VjModuleProfile* profile), (mgr, profile))
VJ_PGO_INTEROP(VjModuleProfile*, vj_profile_load_module,
               (VjProfileManager* mgr, const char* module_path), (mgr, module_path))
VJ_PGO_INTEROP(bool, vj_profile_load_all, (VjProfileManager* mgr), (mgr))
VJ_PGO_INTEROP(bool, vj_profile_export,
               (VjModuleProfile* profile, FILE* output, bool json), (profile, output, json))
VJ_PGO_INTEROP(VjModuleProfile*, vj_profile_merge,
               (VjModuleProfile* a, VjModuleProfile* b), (a, b))
VJ_PGO_INTEROP(void, vj_profile_clear_all, (VjProfileManager* mgr), (mgr))
VJ_PGO_INTEROP(void, vj_profile_clear_module,
               (VjProfileManager* mgr, BCModule* module), (mgr, module))
VJ_PGO_INTEROP(bool, vj_profile_validate,
               (VjModuleProfile* profile, BCModule* module), (profile, module))
VJ_PGO_INTEROP(void, vj_profile_print_summary,
               (VjProfileManager* mgr, FILE* output), (mgr, output))
VJ_PGO_INTEROP(void, vj_profile_print_function,
               (VjFunctionProfile* profile, FILE* output), (profile, output))

#undef VJ_PGO_INTEROP
