#pragma once

#include "vj/cse.hpp"

namespace vj::codegen {

CSEConfig cse_default_config_impl(void);
CSEConfig cse_aggressive_config_impl(void);
AvailableExpressions* avail_expr_create_impl(size_t size);
void avail_expr_destroy_impl(AvailableExpressions* table);
void avail_expr_clear_impl(AvailableExpressions* table);
uint32_t avail_expr_hash_impl(const ExprKey* key);
bool avail_expr_key_equal_impl(const ExprKey* a, const ExprKey* b);
ExprKey avail_expr_make_key_impl(IRInstruction* inst);
ExprEntry* avail_expr_lookup_impl(AvailableExpressions* table, const ExprKey* key);
bool avail_expr_insert_impl(AvailableExpressions* table, const ExprKey* key, IRValue* value, IRInstruction* def);
void avail_expr_invalidate_impl(AvailableExpressions* table, IRValue* value);
bool cse_is_candidate_impl(IRInstruction* inst);
bool cse_is_commutative_impl(IROpcode opcode);
void cse_normalize_key_impl(ExprKey* key);
bool cse_local_block_impl(IRBasicBlock* block, const CSEConfig* config, CSEStats* stats_out);
bool cse_local_impl(IRFunction* func, const CSEConfig* config, CSEStats* stats_out);
bool cse_global_impl(IRFunction* func, const CSEConfig* config, CSEStats* stats_out);
bool cse_function_impl(IRFunction* func, const CSEConfig* config, CSEStats* stats_out);
bool cse_module_impl(IRModule* module, const CSEConfig* config, CSEStats* stats_out);
void cse_print_stats_impl(const CSEStats* stats);
void cse_print_available_impl(const AvailableExpressions* table);

} // namespace vj::codegen
