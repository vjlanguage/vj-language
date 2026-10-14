#pragma once

#include "vj/escape.hpp"

namespace vj::codegen {

EscapeConfig escape_default_config_impl(void);
EscapeConfig escape_aggressive_config_impl(void);
void escape_context_init_impl(EscapeContext* ctx, IRFunction* func, const EscapeConfig* config);
void escape_context_free_impl(EscapeContext* ctx);
EscapeState escape_analyze_value_impl(EscapeContext* ctx, IRValue* value);
void escape_analyze_function_impl(EscapeContext* ctx);
bool escape_does_escape_impl(EscapeContext* ctx, IRValue* value);
EscapeState escape_get_state_impl(EscapeContext* ctx, IRInstruction* alloc);
bool escape_promote_to_stack_impl(IRFunction* func, EscapeContext* ctx, EscapeStats* stats);
bool escape_scalar_replacement_impl(IRFunction* func, EscapeContext* ctx, EscapeStats* stats);
bool escape_optimize_impl(IRFunction* func, const EscapeConfig* config, EscapeStats* stats);
bool escape_optimize_module_impl(IRModule* module, const EscapeConfig* config, EscapeStats* stats);
void escape_analyze_only_impl(IRFunction* func, const EscapeConfig* config, EscapeStats* stats);
void escape_print_results_impl(EscapeContext* ctx, FILE* out);

} // namespace vj::codegen
