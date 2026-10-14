#pragma once

#include "vj/object_file.hpp"

namespace vj::codegen {

ObjectFormat object_file_detect_format_impl(const char* path);
ObjectFileInfo* object_file_read_impl(const char* path);
void object_file_free_impl(ObjectFileInfo* info);
void object_file_dump_impl(const ObjectFileInfo* info);
const ObjectSymbol* object_file_find_symbol_impl(const ObjectFileInfo* info, const char* name);
const ObjectSymbol** object_file_get_undefined_symbols_impl(const ObjectFileInfo* info,
                                                            size_t* count_out);
const ObjectSymbol** object_file_get_defined_symbols_impl(const ObjectFileInfo* info,
                                                         size_t* count_out);
bool object_file_is_compatible_impl(const ObjectFileInfo* info, ObjectArchitecture target_arch);
ObjectFileInfo* object_file_read_wasm_impl(const char* path);
const char* object_format_name_impl(ObjectFormat format);
const char* object_arch_name_impl(ObjectArchitecture arch);
const char* symbol_type_name_impl(ObjSymbolType type);
const char* symbol_binding_name_impl(ObjSymbolBinding binding);

}  // namespace vj::codegen
