#include "vj/native_codegen.hpp"
#include "vj/native_linker_impl.hpp"

NativeLinker* native_linker_create(NativePlatform p) { return vj::codegen::native_linker_create_impl(p); }
void native_linker_destroy(NativeLinker* l) { vj::codegen::native_linker_destroy_impl(l); }
void native_linker_add_object(NativeLinker* l, const char* p) { vj::codegen::native_linker_add_object_impl(l, p); }
void native_linker_add_archive(NativeLinker* l, const char* p) { vj::codegen::native_linker_add_archive_impl(l, p); }
void native_linker_add_shared_lib(NativeLinker* l, const char* n) { vj::codegen::native_linker_add_shared_lib_impl(l, n); }
void native_linker_add_library_path(NativeLinker* l, const char* p) { vj::codegen::native_linker_add_library_path_impl(l, p); }
void native_linker_set_output(NativeLinker* l, const char* p) { vj::codegen::native_linker_set_output_impl(l, p); }
void native_linker_set_entry(NativeLinker* l, const char* s) { vj::codegen::native_linker_set_entry_impl(l, s); }
void native_linker_set_shared(NativeLinker* l, bool v) { vj::codegen::native_linker_set_shared_impl(l, v); }
void native_linker_set_pie(NativeLinker* l, bool v) { vj::codegen::native_linker_set_pie_impl(l, v); }
void native_linker_set_static(NativeLinker* l, bool v) { vj::codegen::native_linker_set_static_impl(l, v); }
void native_linker_add_rpath(NativeLinker* l, const char* p) { vj::codegen::native_linker_add_rpath_impl(l, p); }
void native_linker_set_verbose(NativeLinker* l, bool v) { vj::codegen::native_linker_set_verbose_impl(l, v); }
void native_linker_set_strip(NativeLinker* l, bool v) { vj::codegen::native_linker_set_strip_impl(l, v); }
void native_linker_set_lto(NativeLinker* l, LTOMode v) { vj::codegen::native_linker_set_lto_impl(l, v); }
void native_linker_set_incremental(NativeLinker* l, bool v) { vj::codegen::native_linker_set_incremental_impl(l, v); }
void native_linker_set_cache_dir(NativeLinker* l, const char* p) { vj::codegen::native_linker_set_cache_dir_impl(l, p); }
void native_linker_set_linker_script(NativeLinker* l, const char* p) { vj::codegen::native_linker_set_linker_script_impl(l, p); }
void native_linker_set_gc_sections(NativeLinker* l, bool v) { vj::codegen::native_linker_set_gc_sections_impl(l, v); }
void native_linker_set_print_gc_stats(NativeLinker* l, bool v) { vj::codegen::native_linker_set_print_gc_stats_impl(l, v); }
void native_linker_set_debug_info(NativeLinker* l, DebugInfoLevel v) { vj::codegen::native_linker_set_debug_info_impl(l, v); }
void native_linker_set_split_debug(NativeLinker* l, bool v) { vj::codegen::native_linker_set_split_debug_impl(l, v); }
void native_linker_set_dwarf_version(NativeLinker* l, int v) { vj::codegen::native_linker_set_dwarf_version_impl(l, v); }
void native_linker_set_stack_protector(NativeLinker* l, bool v) { vj::codegen::native_linker_set_stack_protector_impl(l, v); }
void native_linker_set_relro(NativeLinker* l, bool v) { vj::codegen::native_linker_set_relro_impl(l, v); }
void native_linker_set_nx(NativeLinker* l, bool v) { vj::codegen::native_linker_set_nx_impl(l, v); }
void native_linker_set_fortify(NativeLinker* l, bool v) { vj::codegen::native_linker_set_fortify_impl(l, v); }
void native_linker_set_soname(NativeLinker* l, const char* v) { vj::codegen::native_linker_set_soname_impl(l, v); }
void native_linker_set_compatibility_version(NativeLinker* l, const char* v) { vj::codegen::native_linker_set_compatibility_version_impl(l, v); }
void native_linker_set_current_version(NativeLinker* l, const char* v) { vj::codegen::native_linker_set_current_version_impl(l, v); }
void native_linker_add_framework(NativeLinker* l, const char* v) { vj::codegen::native_linker_add_framework_impl(l, v); }
void native_linker_add_framework_path(NativeLinker* l, const char* v) { vj::codegen::native_linker_add_framework_path_impl(l, v); }
void native_linker_add_architecture(NativeLinker* l, const char* v) { vj::codegen::native_linker_add_architecture_impl(l, v); }
void native_linker_set_create_universal(NativeLinker* l, bool v) { vj::codegen::native_linker_set_create_universal_impl(l, v); }
NativePlatform native_linker_get_platform(NativeLinker* l) { return vj::codegen::native_linker_get_platform_impl(l); }
bool native_linker_link(NativeLinker* l, char** e) { return vj::codegen::native_linker_link_impl(l, e); }
void native_linker_free_error(char* e) { vj::codegen::native_linker_free_error_impl(e); }
const char** native_linker_get_object_files(NativeLinker* l, size_t* c) { return vj::codegen::native_linker_get_object_files_impl(l, c); }
const char** native_linker_get_archives(NativeLinker* l, size_t* c) { return vj::codegen::native_linker_get_archives_impl(l, c); }
const char** native_linker_get_shared_libs(NativeLinker* l, size_t* c) { return vj::codegen::native_linker_get_shared_libs_impl(l, c); }
const char** native_linker_get_library_paths(NativeLinker* l, size_t* c) { return vj::codegen::native_linker_get_library_paths_impl(l, c); }
const char** native_linker_get_rpaths(NativeLinker* l, size_t* c) { return vj::codegen::native_linker_get_rpaths_impl(l, c); }
const char* native_linker_get_output_path(NativeLinker* l) { return vj::codegen::native_linker_get_output_path_impl(l); }
const char* native_linker_get_entry_point(NativeLinker* l) { return vj::codegen::native_linker_get_entry_point_impl(l); }
bool native_linker_is_shared(NativeLinker* l) { return vj::codegen::native_linker_is_shared_impl(l); }
bool native_linker_is_static(NativeLinker* l) { return vj::codegen::native_linker_is_static_impl(l); }
bool native_linker_is_pie(NativeLinker* l) { return vj::codegen::native_linker_is_pie_impl(l); }
bool native_linker_is_verbose(NativeLinker* l) { return vj::codegen::native_linker_is_verbose_impl(l); }
bool native_linker_is_strip(NativeLinker* l) { return vj::codegen::native_linker_is_strip_impl(l); }
const char* native_linker_get_linker_script(NativeLinker* l) { return vj::codegen::native_linker_get_linker_script_impl(l); }
const char* native_linker_get_cache_dir(NativeLinker* l) { return vj::codegen::native_linker_get_cache_dir_impl(l); }
const char* native_linker_get_soname(NativeLinker* l) { return vj::codegen::native_linker_get_soname_impl(l); }
const char* native_linker_get_compat_version(NativeLinker* l) { return vj::codegen::native_linker_get_compat_version_impl(l); }
const char* native_linker_get_current_version(NativeLinker* l) { return vj::codegen::native_linker_get_current_version_impl(l); }
const char** native_linker_get_frameworks(NativeLinker* l, size_t* c) { return vj::codegen::native_linker_get_frameworks_impl(l, c); }
const char** native_linker_get_framework_paths(NativeLinker* l, size_t* c) { return vj::codegen::native_linker_get_framework_paths_impl(l, c); }
const char** native_linker_get_architectures(NativeLinker* l, size_t* c) { return vj::codegen::native_linker_get_architectures_impl(l, c); }
LTOMode native_linker_get_lto_mode(NativeLinker* l) { return vj::codegen::native_linker_get_lto_mode_impl(l); }
DebugInfoLevel native_linker_get_debug_info(NativeLinker* l) { return vj::codegen::native_linker_get_debug_info_impl(l); }
int native_linker_get_dwarf_version(NativeLinker* l) { return vj::codegen::native_linker_get_dwarf_version_impl(l); }
bool native_linker_is_incremental(NativeLinker* l) { return vj::codegen::native_linker_is_incremental_impl(l); }
bool native_linker_is_gc_sections(NativeLinker* l) { return vj::codegen::native_linker_is_gc_sections_impl(l); }
bool native_linker_is_print_gc_stats(NativeLinker* l) { return vj::codegen::native_linker_is_print_gc_stats_impl(l); }
bool native_linker_is_split_debug(NativeLinker* l) { return vj::codegen::native_linker_is_split_debug_impl(l); }
bool native_linker_is_stack_protector(NativeLinker* l) { return vj::codegen::native_linker_is_stack_protector_impl(l); }
bool native_linker_is_relro_full(NativeLinker* l) { return vj::codegen::native_linker_is_relro_full_impl(l); }
bool native_linker_is_nx_enabled(NativeLinker* l) { return vj::codegen::native_linker_is_nx_enabled_impl(l); }
bool native_linker_is_fortify(NativeLinker* l) { return vj::codegen::native_linker_is_fortify_impl(l); }
bool native_linker_is_create_universal(NativeLinker* l) { return vj::codegen::native_linker_is_create_universal_impl(l); }
void native_linker_add_wasm_export(NativeLinker* l, const char* n) { vj::codegen::native_linker_add_wasm_export_impl(l, n); }
const char** native_linker_get_wasm_exports(NativeLinker* l, size_t* c) { return vj::codegen::native_linker_get_wasm_exports_impl(l, c); }
void native_linker_add_error(NativeLinker* l, const char* e) { vj::codegen::native_linker_add_error_impl(l, e); }
