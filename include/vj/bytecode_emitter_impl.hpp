#pragma once

#include "vj/bytecode.hpp"

struct IRModule;

namespace vj::codegen {

// Compiler-owned invocation contracts, without executable bytecode or debug tables.
// This is not a replacement for full-profile reflection/debug emission.
BCModule* bc_emit_call_contracts_impl(IRModule* ir_module);
BCModule* bc_emit_metadata_with_profile_impl(IRModule* ir_module,
                                             BCMetadataProfile profile);
BCModule* bc_emit_module_with_metadata_profile_impl(IRModule* ir_module, BCMetadataProfile profile);
BCModule* bc_emit_module_impl(IRModule* ir_module);
BCModule* bc_emit_lazy_module_impl(IRModule* ir_module, uint32_t eager_function_index);
BCModule* bc_emit_lazy_module_with_eager_names_impl(
    IRModule* ir_module, const char* const* eager_function_names,
    size_t eager_function_name_count);
bool bc_materialize_function_body_impl(BCModule* module, IRModule* ir_module,
                                       uint32_t function_index);
void bc_begin_function_impl(BCModule* module, const char* name, uint8_t param_count, uint16_t max_stack);
void bc_end_function_impl(BCModule* module);
void bc_emit_load_int_impl(BCModule* module, int64_t value);
void bc_emit_load_float_impl(BCModule* module, double value);
void bc_emit_load_string_impl(BCModule* module, const char* str);
void bc_emit_call_impl(BCModule* module, uint16_t func_idx, uint8_t arg_count);
void bc_emit_return_impl(BCModule* module);
void bc_emit_return_void_impl(BCModule* module);

} // namespace vj::codegen
