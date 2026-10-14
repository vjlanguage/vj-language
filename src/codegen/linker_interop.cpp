#include "vj/linker.hpp"
#include "vj/linker_impl.hpp"

Linker* linker_create(Arena* arena) { return vj::codegen::linker_create_impl(arena); }
void linker_set_options(Linker* linker, LinkerOptions options) {
    vj::codegen::linker_set_options_impl(linker, options);
}
int linker_add_module(Linker* linker, BCModule* module, const char* name) {
    return vj::codegen::linker_add_module_impl(linker, module, name);
}
int linker_add_module_file(Linker* linker, const char* filename) {
    return vj::codegen::linker_add_module_file_impl(linker, filename);
}
BCModule* linker_link(Linker* linker) { return vj::codegen::linker_link_impl(linker); }
const char** linker_get_errors(Linker* linker, size_t* count_out) {
    return vj::codegen::linker_get_errors_impl(linker, count_out);
}
bool linker_has_errors(Linker* linker) { return vj::codegen::linker_has_errors_impl(linker); }
void linker_free(Linker* linker) { vj::codegen::linker_free_impl(linker); }
LinkerOptions linker_options_default(void) {
    return vj::codegen::linker_options_default_impl();
}
bool linker_link_files(const char** filenames, size_t file_count, const char* output_file,
                       LinkerOptions options) {
    return vj::codegen::linker_link_files_impl(filenames, file_count, output_file, options);
}
