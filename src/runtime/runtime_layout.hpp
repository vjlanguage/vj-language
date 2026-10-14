#pragma once

#include "vj/platform.hpp"

#include <cstddef>

// The installed executable is the anchor for the runtime bundle.  Keep the
// directory policy here so backend loaders do not each re-implement it.
enum class VjRuntimeLibraryLocation {
    Core,
    OptionalBackend,
};

VJ_API bool vj_runtime_resolve_library_path(VjRuntimeLibraryLocation location,
                                            const char* library_name,
                                            char* out_path,
                                            size_t out_path_size);
