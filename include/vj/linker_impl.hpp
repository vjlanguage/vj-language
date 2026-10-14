#pragma once

#include "vj/linker.hpp"

namespace vj::codegen {

Linker* linker_create_impl(Arena* arena);
void linker_set_options_impl(Linker* linker, LinkerOptions options);
int linker_add_module_impl(Linker* linker, BCModule* module, const char* name);
int linker_add_module_file_impl(Linker* linker, const char* filename);
BCModule* linker_link_impl(Linker* linker);
const char** linker_get_errors_impl(Linker* linker, size_t* count_out);
bool linker_has_errors_impl(Linker* linker);
void linker_free_impl(Linker* linker);
LinkerOptions linker_options_default_impl(void);
bool linker_link_files_impl(const char** filenames, size_t file_count, const char* output_file,
                            LinkerOptions options);

}  // namespace vj::codegen
