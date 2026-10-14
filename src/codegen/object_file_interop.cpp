#include "vj/object_file.hpp"
#include "vj/object_file_impl.hpp"

ObjectFormat object_file_detect_format(const char* path) {
    return vj::codegen::object_file_detect_format_impl(path);
}
ObjectFileInfo* object_file_read(const char* path) {
    return vj::codegen::object_file_read_impl(path);
}
void object_file_free(ObjectFileInfo* info) { vj::codegen::object_file_free_impl(info); }
void object_file_dump(const ObjectFileInfo* info) { vj::codegen::object_file_dump_impl(info); }
const ObjectSymbol* object_file_find_symbol(const ObjectFileInfo* info, const char* name) {
    return vj::codegen::object_file_find_symbol_impl(info, name);
}
const ObjectSymbol** object_file_get_undefined_symbols(const ObjectFileInfo* info,
                                                       size_t* count_out) {
    return vj::codegen::object_file_get_undefined_symbols_impl(info, count_out);
}
const ObjectSymbol** object_file_get_defined_symbols(const ObjectFileInfo* info,
                                                     size_t* count_out) {
    return vj::codegen::object_file_get_defined_symbols_impl(info, count_out);
}
bool object_file_is_compatible(const ObjectFileInfo* info, ObjectArchitecture target_arch) {
    return vj::codegen::object_file_is_compatible_impl(info, target_arch);
}
ObjectFileInfo* object_file_read_wasm(const char* path) {
    return vj::codegen::object_file_read_wasm_impl(path);
}
const char* object_format_name(ObjectFormat format) {
    return vj::codegen::object_format_name_impl(format);
}
const char* object_arch_name(ObjectArchitecture arch) {
    return vj::codegen::object_arch_name_impl(arch);
}
const char* symbol_type_name(ObjSymbolType type) {
    return vj::codegen::symbol_type_name_impl(type);
}
const char* symbol_binding_name(ObjSymbolBinding binding) {
    return vj::codegen::symbol_binding_name_impl(binding);
}
