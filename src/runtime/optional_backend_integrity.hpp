#pragma once

#include "vj/platform.hpp"

#include <string>

// Verifies that a package-relative optional module matches its MODULES.sha256
// record. This runs before dlopen so a modified module never executes code.
VJ_API bool vj_verify_optional_backend_integrity(const char* module_path,
                                                 const char* module_name,
                                                 std::string* out_error);
