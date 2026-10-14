#pragma once

#include "vj/native.hpp"

namespace vj::codegen {

VjNativeConfig vj_native_default_config_impl(void);
VjTargetTriple vj_native_host_target_impl(void);
const char* vj_native_target_name_impl(VjNativeTarget target);
const char* vj_native_os_name_impl(VjNativeOS os);
VjNativeCodeGen* vj_native_create_impl(const VjNativeConfig* config);
void vj_native_destroy_impl(VjNativeCodeGen* gen);
void vj_native_reset_impl(VjNativeCodeGen* gen);
bool vj_native_compile_ir_impl(VjNativeCodeGen* gen, IRFunction* func);
bool vj_native_compile_module_impl(VjNativeCodeGen* gen, IRModule* module);
bool vj_native_compile_bytecode_impl(VjNativeCodeGen* gen, BCModule* chunk);
uint32_t vj_native_add_symbol_impl(VjNativeCodeGen* gen, const VjNativeSymbol* symbol);
VjNativeSymbol* vj_native_find_symbol_impl(VjNativeCodeGen* gen, const char* name);
bool vj_native_export_symbol_impl(VjNativeCodeGen* gen, const char* name);
bool vj_native_add_relocation_impl(VjNativeCodeGen* gen, const VjRelocation* reloc);
bool vj_native_apply_relocations_impl(VjNativeCodeGen* gen, uint64_t base_address);
VjNativeSection* vj_native_get_section_impl(VjNativeCodeGen* gen, VjSectionType type);
size_t vj_native_section_size_impl(VjNativeCodeGen* gen, VjSectionType type);
bool vj_native_emit_object_impl(VjNativeCodeGen* gen, const char* filename);
bool vj_native_emit_assembly_impl(VjNativeCodeGen* gen, const char* filename);
uint8_t* vj_native_get_code_impl(VjNativeCodeGen* gen, size_t* size);
bool vj_native_has_error_impl(VjNativeCodeGen* gen);
const char* vj_native_get_error_impl(VjNativeCodeGen* gen);
void vj_native_clear_error_impl(VjNativeCodeGen* gen);
void vj_native_print_stats_impl(VjNativeCodeGen* gen);

}  // namespace vj::codegen
