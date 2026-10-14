#include "vj/native.hpp"
#include "vj/native_impl.hpp"

VjNativeConfig vj_native_default_config(void) {
    return vj::codegen::vj_native_default_config_impl();
}
VjTargetTriple vj_native_host_target(void) {
    return vj::codegen::vj_native_host_target_impl();
}
const char* vj_native_target_name(VjNativeTarget target) {
    return vj::codegen::vj_native_target_name_impl(target);
}
const char* vj_native_os_name(VjNativeOS os) {
    return vj::codegen::vj_native_os_name_impl(os);
}
VjNativeCodeGen* vj_native_create(const VjNativeConfig* config) {
    return vj::codegen::vj_native_create_impl(config);
}
void vj_native_destroy(VjNativeCodeGen* gen) { vj::codegen::vj_native_destroy_impl(gen); }
void vj_native_reset(VjNativeCodeGen* gen) { vj::codegen::vj_native_reset_impl(gen); }
bool vj_native_compile_ir(VjNativeCodeGen* gen, IRFunction* func) {
    return vj::codegen::vj_native_compile_ir_impl(gen, func);
}
bool vj_native_compile_module(VjNativeCodeGen* gen, IRModule* module) {
    return vj::codegen::vj_native_compile_module_impl(gen, module);
}
bool vj_native_compile_bytecode(VjNativeCodeGen* gen, BCModule* chunk) {
    return vj::codegen::vj_native_compile_bytecode_impl(gen, chunk);
}
uint32_t vj_native_add_symbol(VjNativeCodeGen* gen, const VjNativeSymbol* symbol) {
    return vj::codegen::vj_native_add_symbol_impl(gen, symbol);
}
VjNativeSymbol* vj_native_find_symbol(VjNativeCodeGen* gen, const char* name) {
    return vj::codegen::vj_native_find_symbol_impl(gen, name);
}
bool vj_native_export_symbol(VjNativeCodeGen* gen, const char* name) {
    return vj::codegen::vj_native_export_symbol_impl(gen, name);
}
bool vj_native_add_relocation(VjNativeCodeGen* gen, const VjRelocation* reloc) {
    return vj::codegen::vj_native_add_relocation_impl(gen, reloc);
}
bool vj_native_apply_relocations(VjNativeCodeGen* gen, uint64_t base_address) {
    return vj::codegen::vj_native_apply_relocations_impl(gen, base_address);
}
VjNativeSection* vj_native_get_section(VjNativeCodeGen* gen, VjSectionType type) {
    return vj::codegen::vj_native_get_section_impl(gen, type);
}
size_t vj_native_section_size(VjNativeCodeGen* gen, VjSectionType type) {
    return vj::codegen::vj_native_section_size_impl(gen, type);
}
bool vj_native_emit_object(VjNativeCodeGen* gen, const char* filename) {
    return vj::codegen::vj_native_emit_object_impl(gen, filename);
}
bool vj_native_emit_assembly(VjNativeCodeGen* gen, const char* filename) {
    return vj::codegen::vj_native_emit_assembly_impl(gen, filename);
}
uint8_t* vj_native_get_code(VjNativeCodeGen* gen, size_t* size) {
    return vj::codegen::vj_native_get_code_impl(gen, size);
}
bool vj_native_has_error(VjNativeCodeGen* gen) {
    return vj::codegen::vj_native_has_error_impl(gen);
}
const char* vj_native_get_error(VjNativeCodeGen* gen) {
    return vj::codegen::vj_native_get_error_impl(gen);
}
void vj_native_clear_error(VjNativeCodeGen* gen) {
    vj::codegen::vj_native_clear_error_impl(gen);
}
void vj_native_print_stats(VjNativeCodeGen* gen) {
    vj::codegen::vj_native_print_stats_impl(gen);
}
