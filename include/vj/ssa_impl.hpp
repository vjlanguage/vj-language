#pragma once

#include "vj/ssa.hpp"

namespace vj::ir {

SSADominanceFrontier* ssa_compute_dominance_frontier_impl(IRBasicBlock* block);
void ssa_compute_dominance_frontiers_impl(IRFunction* func, SSADominanceFrontier* df_out);
SSAVariableInfo* ssa_get_variable_defs_impl(IRFunction* func, IRValue* var);
size_t ssa_get_block_definitions_impl(IRBasicBlock* block, IRValue** vars_out, size_t max_vars);
bool ssa_insert_phi_functions_impl(IRFunction* func, SSADominanceFrontier* df);
IRInstruction* ssa_create_phi_impl(IRBasicBlock* block, IRValue* var, IRValue** incoming_vals,
                                    IRBasicBlock** incoming_blocks, size_t incoming_count);
bool ssa_rename_variables_impl(IRFunction* func);
bool ssa_construct_impl(IRFunction* func);
bool ssa_verify_impl(IRFunction* func);
bool ssa_destruct_impl(IRFunction* func);
bool ssa_replace_phi_with_copies_impl(IRBasicBlock* block);
size_t ssa_get_value_uses_impl(IRValue* value, IRInstruction** uses_out, size_t max_uses);
size_t ssa_get_block_phis_impl(IRBasicBlock* block, IRInstruction** phis_out, size_t max_phis);
bool ssa_is_phi_impl(IRInstruction* inst);
char* ssa_create_value_name_impl(const char* base, uint32_t version);
void ssa_print_function_impl(IRFunction* func);
void ssa_print_dominance_frontier_impl(IRFunction* func, SSADominanceFrontier* df);
void ssa_print_block_phis_impl(IRBasicBlock* block);

}  // namespace vj::ir
