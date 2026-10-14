#pragma once

#include "vj/pgo.hpp"

namespace vj::codegen {

VjProfileConfig vj_profile_default_config_impl(void);
VjProfileManager* vj_profile_manager_create_impl(void);
VjProfileManager* vj_profile_manager_create_with_config_impl(VjProfileConfig* config);
void vj_profile_manager_destroy_impl(VjProfileManager* mgr);
void vj_profile_start_collection_impl(VjProfileManager* mgr);
void vj_profile_stop_collection_impl(VjProfileManager* mgr);
VjModuleProfile* vj_profile_get_module_impl(VjProfileManager* mgr, BCModule* module);
VjFunctionProfile* vj_profile_get_function_impl(VjProfileManager* mgr, BCModule* module,
                                                  uint32_t func_idx);
VjCallSiteProfile* vj_profile_get_call_site_impl(VjFunctionProfile* profile,
                                                  uint32_t bytecode_offset);
VjBranchProfile* vj_profile_get_branch_impl(VjFunctionProfile* profile,
                                             uint32_t bytecode_offset);
VjLoopProfile* vj_profile_get_loop_impl(VjFunctionProfile* profile,
                                         uint32_t loop_header_offset);
VjTypeProfile* vj_profile_get_type_impl(VjFunctionProfile* profile,
                                         uint32_t bytecode_offset);
void vj_profile_record_invocation_impl(VjProfileManager* mgr, BCModule* module,
                                        uint32_t func_idx);
void vj_profile_record_branch_impl(VjProfileManager* mgr, BCModule* module,
                                    uint32_t func_idx, uint32_t offset, bool taken);
void vj_profile_record_call_impl(VjProfileManager* mgr, BCModule* module,
                                  uint32_t func_idx, uint32_t offset,
                                  uint32_t callee_idx);
void vj_profile_record_type_impl(VjProfileManager* mgr, BCModule* module,
                                  uint32_t func_idx, uint32_t offset,
                                  uint32_t type_id, uint8_t type_kind);
void vj_profile_record_loop_iteration_impl(VjProfileManager* mgr, BCModule* module,
                                            uint32_t func_idx, uint32_t loop_offset);
void vj_profile_record_loop_entry_impl(VjProfileManager* mgr, BCModule* module,
                                        uint32_t func_idx, uint32_t loop_offset);
void vj_profile_record_loop_exit_impl(VjProfileManager* mgr, BCModule* module,
                                       uint32_t func_idx, uint32_t loop_offset,
                                       uint32_t iterations);
void vj_profile_record_value_impl(VjProfileManager* mgr, BCModule* module,
                                   uint32_t func_idx, uint32_t offset, int64_t value);
float vj_profile_branch_probability_impl(VjFunctionProfile* profile,
                                          uint32_t bytecode_offset);
uint64_t vj_profile_call_frequency_impl(VjFunctionProfile* profile,
                                         uint32_t bytecode_offset);
bool vj_profile_is_monomorphic_call_impl(VjFunctionProfile* profile,
                                          uint32_t bytecode_offset,
                                          uint32_t* out_callee_idx);
uint32_t vj_profile_dominant_type_impl(VjFunctionProfile* profile,
                                        uint32_t bytecode_offset,
                                        float* out_confidence);
bool vj_profile_is_constant_impl(VjFunctionProfile* profile,
                                  uint32_t bytecode_offset, int64_t* out_value);
float vj_profile_avg_loop_iterations_impl(VjFunctionProfile* profile,
                                           uint32_t loop_offset);
bool vj_profile_is_hot_function_impl(VjFunctionProfile* profile, uint64_t threshold);
int32_t vj_profile_inlining_score_impl(VjFunctionProfile* profile,
                                        uint32_t call_offset,
                                        uint32_t callee_bytecode_size);
bool vj_profile_save_all_impl(VjProfileManager* mgr);
bool vj_profile_save_module_impl(VjProfileManager* mgr, VjModuleProfile* profile);
VjModuleProfile* vj_profile_load_module_impl(VjProfileManager* mgr,
                                              const char* module_path);
bool vj_profile_load_all_impl(VjProfileManager* mgr);
bool vj_profile_export_impl(VjModuleProfile* profile, FILE* output, bool json);
VjModuleProfile* vj_profile_merge_impl(VjModuleProfile* a, VjModuleProfile* b);
void vj_profile_clear_all_impl(VjProfileManager* mgr);
void vj_profile_clear_module_impl(VjProfileManager* mgr, BCModule* module);
bool vj_profile_validate_impl(VjModuleProfile* profile, BCModule* module);
void vj_profile_print_summary_impl(VjProfileManager* mgr, FILE* output);
void vj_profile_print_function_impl(VjFunctionProfile* profile, FILE* output);

} // namespace vj::codegen
