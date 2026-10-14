#pragma once
/**
 * @file dir_impl.hpp
 * @brief C++20 directory-handle implementation hooks.
 *
 * Backing implementation in `src/runtime/dir.cpp`; C callers use
 * `dir_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stdbool.h>

#include "vj/dir.hpp"

namespace vj::runtime {

VjDir* dir_open_impl(const char* path);
VjDir* dir_open_checked_impl(const char* path, int* native_error);
bool dir_read_impl(VjDir* dir, VjDirEntry* entry);
void dir_close_impl(VjDir* dir);

}  // namespace vj::runtime
