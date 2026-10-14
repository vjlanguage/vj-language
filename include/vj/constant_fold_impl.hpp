#pragma once

#include "vj/constant_fold.hpp"

namespace vj::codegen {

ConstFoldConfig const_fold_default_config_impl(void);
ConstFoldConfig const_fold_aggressive_config_impl(void);
ConstFoldConfig const_fold_conservative_config_impl(void);
bool const_fold_function_impl(IRFunction* func, const ConstFoldConfig* config, ConstFoldStats* stats_out);
bool const_fold_module_impl(IRModule* module, const ConstFoldConfig* config, ConstFoldStats* stats_out);
size_t const_fold_iterative_impl(IRFunction* func, const ConstFoldConfig* config, size_t max_iterations);
bool const_fold_instruction_impl(IRInstruction* inst, const ConstFoldConfig* config, IRValue** result_out);
bool const_fold_is_foldable_impl(IRInstruction* inst);
bool const_fold_int_binop_impl(IROpcode opcode, int64_t lhs, int64_t rhs, IRTypeKind type, ConstFoldResult* result);
bool const_fold_float_binop_impl(IROpcode opcode, double lhs, double rhs, bool is_double, ConstFoldResult* result);
bool const_fold_comparison_impl(IROpcode opcode, int64_t lhs, int64_t rhs, bool is_signed, ConstFoldResult* result);
bool const_fold_float_comparison_impl(IROpcode opcode, double lhs, double rhs, ConstFoldResult* result);
bool const_fold_int_unop_impl(IROpcode opcode, int64_t operand, IRTypeKind type, ConstFoldResult* result);
bool const_fold_float_unop_impl(IROpcode opcode, double operand, bool is_double, ConstFoldResult* result);
bool const_fold_type_conversion_impl(IROpcode opcode, const ConstFoldResult* value, IRTypeKind from_type, IRTypeKind to_type, ConstFoldResult* result);
bool const_fold_itof_impl(int64_t value, bool is_signed, IRTypeKind to_type, ConstFoldResult* result);
bool const_fold_ftoi_impl(double value, IRTypeKind to_type, ConstFoldResult* result);
bool const_fold_trunc_impl(int64_t value, IRTypeKind to_type, ConstFoldResult* result);
bool const_fold_extend_impl(int64_t value, IRTypeKind from_type, IRTypeKind to_type, bool sign_extend, ConstFoldResult* result);
bool const_fold_bitwise_impl(IROpcode opcode, uint64_t lhs, uint64_t rhs, int bit_width, ConstFoldResult* result);
bool const_fold_branch_impl(IRInstruction* inst, const ConstFoldConfig* config);
bool const_fold_phi_impl(IRInstruction* inst, IRValue** result_out);
bool const_fold_get_int_impl(IRValue* value, int64_t* out);
bool const_fold_get_uint_impl(IRValue* value, uint64_t* out);
bool const_fold_get_float_impl(IRValue* value, double* out);
bool const_fold_get_bool_impl(IRValue* value, bool* out);
bool const_fold_is_constant_impl(IRValue* value);
IRValue* const_fold_result_to_value_impl(const ConstFoldResult* result);
IRValue* const_fold_make_int_impl(int64_t value, IRTypeKind type);
IRValue* const_fold_make_float_impl(double value, IRTypeKind type);
IRValue* const_fold_make_bool_impl(bool value);
size_t const_fold_replace_uses_impl(IRValue* old_value, IRValue* new_value, IRFunction* func);
bool const_fold_verify_impl(IROpcode opcode, const ConstFoldResult* operands, size_t operand_count, const ConstFoldResult* expected);
void const_fold_print_stats_impl(const ConstFoldStats* stats);

} // namespace vj::codegen
