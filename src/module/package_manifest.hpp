#pragma once

#include <cstddef>

// Read a string field from a package manifest. The resolver owns the
// package-root and path-safety policy; this module owns manifest syntax.
bool vj_package_manifest_read_string(const char* manifest_path,
                                     const char* field_name,
                                     char* out_value,
                                     size_t out_value_size);

// Read the VJ source entry declared by a package manifest.
// Supported fields are `vjMain` (npm transition) and `main` (vj.json).
bool vj_package_manifest_read_entry(const char* manifest_path,
                                    char* out_entry,
                                    size_t out_entry_size);
