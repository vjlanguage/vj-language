#include "vj/ssa.hpp"
#include "vj/ssa_impl.hpp"

SSADominanceFrontier* ssa_compute_dominance_frontier(IRBasicBlock* block) {
    return vj::ir::ssa_compute_dominance_frontier_impl(block);
}
void ssa_compute_dominance_frontiers(IRFunction* func, SSADominanceFrontier* df_out) {
    vj::ir::ssa_compute_dominance_frontiers_impl(func, df_out);
}
SSAVariableInfo* ssa_get_variable_defs(IRFunction* func, IRValue* var) {
    return vj::ir::ssa_get_variable_defs_impl(func, var);
}
size_t ssa_get_block_definitions(IRBasicBlock* block, IRValue** vars_out, size_t max_vars) {
    return vj::ir::ssa_get_block_definitions_impl(block, vars_out, max_vars);
}
bool ssa_insert_phi_functions(IRFunction* func, SSADominanceFrontier* df) {
    return vj::ir::ssa_insert_phi_functions_impl(func, df);
}
IRInstruction* ssa_create_phi(IRBasicBlock* block, IRValue* var, IRValue** incoming_vals,
                              IRBasicBlock** incoming_blocks, size_t incoming_count) {
    return vj::ir::ssa_create_phi_impl(block, var, incoming_vals, incoming_blocks, incoming_count);
}
bool ssa_rename_variables(IRFunction* func) { return vj::ir::ssa_rename_variables_impl(func); }
bool ssa_construct(IRFunction* func) { return vj::ir::ssa_construct_impl(func); }
bool ssa_verify(IRFunction* func) { return vj::ir::ssa_verify_impl(func); }
bool ssa_destruct(IRFunction* func) { return vj::ir::ssa_destruct_impl(func); }
bool ssa_replace_phi_with_copies(IRBasicBlock* block) {
    return vj::ir::ssa_replace_phi_with_copies_impl(block);
}
size_t ssa_get_value_uses(IRValue* value, IRInstruction** uses_out, size_t max_uses) {
    return vj::ir::ssa_get_value_uses_impl(value, uses_out, max_uses);
}
size_t ssa_get_block_phis(IRBasicBlock* block, IRInstruction** phis_out, size_t max_phis) {
    return vj::ir::ssa_get_block_phis_impl(block, phis_out, max_phis);
}
bool ssa_is_phi(IRInstruction* inst) { return vj::ir::ssa_is_phi_impl(inst); }
char* ssa_create_value_name(const char* base, uint32_t version) {
    return vj::ir::ssa_create_value_name_impl(base, version);
}
void ssa_print_function(IRFunction* func) { vj::ir::ssa_print_function_impl(func); }
void ssa_print_dominance_frontier(IRFunction* func, SSADominanceFrontier* df) {
    vj::ir::ssa_print_dominance_frontier_impl(func, df);
}
void ssa_print_block_phis(IRBasicBlock* block) { vj::ir::ssa_print_block_phis_impl(block); }
