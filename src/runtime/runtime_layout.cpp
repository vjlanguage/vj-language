#include "runtime/runtime_layout.hpp"

#include "vj/platform.hpp"
#include "utils/vj_alloc.hpp"

#include <cstdio>
#include <cstdlib>

namespace {

bool runtime_root(char* out_root, size_t out_root_size) {
    if (!out_root || out_root_size == 0) return false;

    const char* configured_root = std::getenv("VJ_ARTIFACT_ROOT");
    if (configured_root && configured_root[0] != '\0') {
        const int configured_written = std::snprintf(out_root, out_root_size, "%s",
                                                     configured_root);
        return configured_written > 0 && static_cast<size_t>(configured_written) < out_root_size;
    }

    const char* executable = vj_platform_get_exe_path();
    if (!executable || executable[0] == '\0') return false;

    char* executable_dir = vj_platform_path_dirname(executable);
    if (!executable_dir) return false;
    char* root = vj_platform_path_dirname(executable_dir);
    vj_heap_free(executable_dir);
    if (!root) return false;

    const int written = std::snprintf(out_root, out_root_size, "%s", root);
    vj_heap_free(root);
    return written > 0 && static_cast<size_t>(written) < out_root_size;
}

} // namespace

bool vj_runtime_resolve_library_path(VjRuntimeLibraryLocation location,
                                     const char* library_name,
                                     char* out_path,
                                     size_t out_path_size) {
    if (!library_name || library_name[0] == '\0' || !out_path || out_path_size == 0) {
        return false;
    }

    char root[4096] = {};
    if (!runtime_root(root, sizeof(root))) return false;

    int written = 0;
    if (location == VjRuntimeLibraryLocation::OptionalBackend) {
        written = std::snprintf(out_path, out_path_size, "%s%s%s%s%s%s%s",
                                root, VJ_PATH_SEP_STR, "lib", VJ_PATH_SEP_STR, "vj",
                                VJ_PATH_SEP_STR, library_name);
    } else {
        written = std::snprintf(out_path, out_path_size, "%s%s%s%s%s",
                                root, VJ_PATH_SEP_STR, "lib", VJ_PATH_SEP_STR,
                                library_name);
    }
    return written > 0 && static_cast<size_t>(written) < out_path_size;
}
