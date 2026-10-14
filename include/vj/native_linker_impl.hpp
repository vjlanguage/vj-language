#pragma once

#include "vj/native_codegen.hpp"

namespace vj::codegen {

NativeLinker* native_linker_create_impl(NativePlatform platform);
void native_linker_destroy_impl(NativeLinker* linker);
void native_linker_add_object_impl(NativeLinker* linker, const char* path);
void native_linker_add_archive_impl(NativeLinker* linker, const char* path);
void native_linker_add_shared_lib_impl(NativeLinker* linker, const char* name);
void native_linker_add_library_path_impl(NativeLinker* linker, const char* path);
void native_linker_set_output_impl(NativeLinker* linker, const char* path);
void native_linker_set_entry_impl(NativeLinker* linker, const char* symbol);
void native_linker_set_shared_impl(NativeLinker* linker, bool shared);
void native_linker_set_pie_impl(NativeLinker* linker, bool pie);
void native_linker_set_static_impl(NativeLinker* linker, bool static_link);
void native_linker_add_rpath_impl(NativeLinker* linker, const char* path);
void native_linker_set_verbose_impl(NativeLinker* linker, bool verbose);
void native_linker_set_strip_impl(NativeLinker* linker, bool strip);
void native_linker_set_lto_impl(NativeLinker* linker, LTOMode mode);
void native_linker_set_incremental_impl(NativeLinker* linker, bool incremental);
void native_linker_set_cache_dir_impl(NativeLinker* linker, const char* dir);
void native_linker_set_linker_script_impl(NativeLinker* linker, const char* script_path);
void native_linker_set_gc_sections_impl(NativeLinker* linker, bool enable);
void native_linker_set_print_gc_stats_impl(NativeLinker* linker, bool enable);
void native_linker_set_debug_info_impl(NativeLinker* linker, DebugInfoLevel level);
void native_linker_set_split_debug_impl(NativeLinker* linker, bool enable);
void native_linker_set_dwarf_version_impl(NativeLinker* linker, int version);
void native_linker_set_stack_protector_impl(NativeLinker* linker, bool enable);
void native_linker_set_relro_impl(NativeLinker* linker, bool full);
void native_linker_set_nx_impl(NativeLinker* linker, bool enable);
void native_linker_set_fortify_impl(NativeLinker* linker, bool enable);
void native_linker_set_soname_impl(NativeLinker* linker, const char* soname);
void native_linker_set_compatibility_version_impl(NativeLinker* linker, const char* version);
void native_linker_set_current_version_impl(NativeLinker* linker, const char* version);
void native_linker_add_framework_impl(NativeLinker* linker, const char* name);
void native_linker_add_framework_path_impl(NativeLinker* linker, const char* path);
void native_linker_add_architecture_impl(NativeLinker* linker, const char* arch);
void native_linker_set_create_universal_impl(NativeLinker* linker, bool enable);
NativePlatform native_linker_get_platform_impl(NativeLinker* linker);
bool native_linker_link_impl(NativeLinker* linker, char** error_out);
void native_linker_free_error_impl(char* error);
const char** native_linker_get_object_files_impl(NativeLinker* linker, size_t* count);
const char** native_linker_get_archives_impl(NativeLinker* linker, size_t* count);
const char** native_linker_get_shared_libs_impl(NativeLinker* linker, size_t* count);
const char** native_linker_get_library_paths_impl(NativeLinker* linker, size_t* count);
const char** native_linker_get_rpaths_impl(NativeLinker* linker, size_t* count);
const char* native_linker_get_output_path_impl(NativeLinker* linker);
const char* native_linker_get_entry_point_impl(NativeLinker* linker);
bool native_linker_is_shared_impl(NativeLinker* linker);
bool native_linker_is_static_impl(NativeLinker* linker);
bool native_linker_is_pie_impl(NativeLinker* linker);
bool native_linker_is_verbose_impl(NativeLinker* linker);
bool native_linker_is_strip_impl(NativeLinker* linker);
const char* native_linker_get_linker_script_impl(NativeLinker* linker);
const char* native_linker_get_cache_dir_impl(NativeLinker* linker);
const char* native_linker_get_soname_impl(NativeLinker* linker);
const char* native_linker_get_compat_version_impl(NativeLinker* linker);
const char* native_linker_get_current_version_impl(NativeLinker* linker);
const char** native_linker_get_frameworks_impl(NativeLinker* linker, size_t* count);
const char** native_linker_get_framework_paths_impl(NativeLinker* linker, size_t* count);
const char** native_linker_get_architectures_impl(NativeLinker* linker, size_t* count);
LTOMode native_linker_get_lto_mode_impl(NativeLinker* linker);
DebugInfoLevel native_linker_get_debug_info_impl(NativeLinker* linker);
int native_linker_get_dwarf_version_impl(NativeLinker* linker);
bool native_linker_is_incremental_impl(NativeLinker* linker);
bool native_linker_is_gc_sections_impl(NativeLinker* linker);
bool native_linker_is_print_gc_stats_impl(NativeLinker* linker);
bool native_linker_is_split_debug_impl(NativeLinker* linker);
bool native_linker_is_stack_protector_impl(NativeLinker* linker);
bool native_linker_is_relro_full_impl(NativeLinker* linker);
bool native_linker_is_nx_enabled_impl(NativeLinker* linker);
bool native_linker_is_fortify_impl(NativeLinker* linker);
bool native_linker_is_create_universal_impl(NativeLinker* linker);
void native_linker_add_wasm_export_impl(NativeLinker* linker, const char* name);
const char** native_linker_get_wasm_exports_impl(NativeLinker* linker, size_t* count);
void native_linker_add_error_impl(NativeLinker* linker, const char* error);

}  // namespace vj::codegen
