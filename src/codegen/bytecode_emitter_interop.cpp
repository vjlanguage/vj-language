/** C ABI facade for the C++20 bytecode emitter implementation. */

#include "vj/bytecode.hpp"
#include "vj/bytecode_emitter_impl.hpp"

BCModule* bc_emit_module_with_metadata_profile(IRModule* ir_module, BCMetadataProfile profile) {
    return vj::codegen::bc_emit_module_with_metadata_profile_impl(ir_module, profile);
}
BCModule* bc_emit_metadata_with_profile(IRModule* ir_module, BCMetadataProfile profile) {
    return vj::codegen::bc_emit_metadata_with_profile_impl(ir_module, profile);
}
BCModule* bc_emit_module(IRModule* ir_module) {
    return vj::codegen::bc_emit_module_impl(ir_module);
}
BCModule* bc_emit_lazy_module(IRModule* ir_module, uint32_t eager_function_index) {
    return vj::codegen::bc_emit_lazy_module_impl(ir_module, eager_function_index);
}

BCModule* bc_emit_lazy_module_with_eager_names(
    IRModule* ir_module, const char* const* eager_function_names,
    size_t eager_function_name_count) {
    return vj::codegen::bc_emit_lazy_module_with_eager_names_impl(
        ir_module, eager_function_names, eager_function_name_count);
}
bool bc_materialize_function_body(BCModule* module, IRModule* ir_module,
                                  uint32_t function_index) {
    return vj::codegen::bc_materialize_function_body_impl(module, ir_module, function_index);
}
void bc_begin_function(BCModule* module, const char* name, uint8_t param_count, uint16_t max_stack) {
    vj::codegen::bc_begin_function_impl(module, name, param_count, max_stack);
}
void bc_end_function(BCModule* module) { vj::codegen::bc_end_function_impl(module); }
void bc_emit_load_int(BCModule* module, int64_t value) { vj::codegen::bc_emit_load_int_impl(module, value); }
void bc_emit_load_float(BCModule* module, double value) { vj::codegen::bc_emit_load_float_impl(module, value); }
void bc_emit_load_string(BCModule* module, const char* str) { vj::codegen::bc_emit_load_string_impl(module, str); }
void bc_emit_call(BCModule* module, uint16_t func_idx, uint8_t arg_count) { vj::codegen::bc_emit_call_impl(module, func_idx, arg_count); }
void bc_emit_return(BCModule* module) { vj::codegen::bc_emit_return_impl(module); }
void bc_emit_return_void(BCModule* module) { vj::codegen::bc_emit_return_void_impl(module); }
