#pragma once

#include "vj/const_prop.hpp"

namespace vj::codegen {

ConstPropConfig const_prop_default_config_impl(void);
ConstPropConfig const_prop_aggressive_config_impl(void);
bool const_prop_function_impl(IRFunction* func, const ConstPropConfig* config, ConstPropStats* stats_out);
bool const_prop_module_impl(IRModule* module, const ConstPropConfig* config, ConstPropStats* stats_out);
size_t const_prop_iterative_impl(IRFunction* func, size_t max_iterations);
ConstPropState* const_prop_state_create_impl(IRFunction* func);
void const_prop_state_destroy_impl(ConstPropState* state);
void const_prop_state_reset_impl(ConstPropState* state, IRFunction* func);
LatticeValue lattice_top_impl(void);
LatticeValue lattice_bottom_impl(void);
LatticeValue lattice_const_int_impl(int64_t value, IRTypeKind type);
LatticeValue lattice_const_float_impl(double value, IRTypeKind type);
LatticeValue lattice_from_ir_value_impl(IRValue* value);
LatticeValue lattice_meet_impl(const LatticeValue* a, const LatticeValue* b);
bool lattice_equal_impl(const LatticeValue* a, const LatticeValue* b);
bool lattice_is_constant_impl(const LatticeValue* value);
IRValue* lattice_to_ir_value_impl(const LatticeValue* lattice);
LatticeValue const_prop_get_value_impl(ConstPropState* state, IRValue* value);
bool const_prop_set_value_impl(ConstPropState* state, IRValue* value, const LatticeValue* lattice);
bool const_prop_is_reachable_impl(ConstPropState* state, IRBasicBlock* block);
bool const_prop_mark_reachable_impl(ConstPropState* state, IRBasicBlock* block);
LatticeValue const_prop_eval_instruction_impl(IRInstruction* inst, ConstPropState* state);
LatticeValue const_prop_eval_phi_impl(IRInstruction* inst, ConstPropState* state);
void const_prop_eval_branch_impl(IRInstruction* inst, ConstPropState* state, bool* true_executable, bool* false_executable);
void const_prop_add_to_ssa_worklist_impl(ConstPropState* state, IRValue* value);
void const_prop_add_to_cfg_worklist_impl(ConstPropState* state, IRBasicBlock* block);
bool const_prop_process_ssa_worklist_impl(ConstPropState* state);
bool const_prop_process_cfg_worklist_impl(ConstPropState* state);
size_t const_prop_apply_results_impl(ConstPropState* state, ConstPropStats* stats_out);
size_t const_prop_replace_uses_impl(IRValue* old_value, IRValue* constant, IRFunction* func);
void const_prop_print_state_impl(const ConstPropState* state);
void const_prop_print_stats_impl(const ConstPropStats* stats);
bool const_prop_verify_impl(const ConstPropState* state);

} // namespace vj::codegen
