/**
 * @file dir_interop.cpp
 * @brief C ABI bridge for the C++20 directory-handle implementation.
 */

#include "vj/runtime/dir_impl.hpp"

#include "vj/dir.hpp"

VjDir* vj_dir_open(const char* path) {
    return vj::runtime::dir_open_impl(path);
}

VjDir* vj_dir_open_checked(const char* path, int* native_error) {
    return vj::runtime::dir_open_checked_impl(path, native_error);
}

bool vj_dir_read(VjDir* dir, VjDirEntry* entry) {
    return vj::runtime::dir_read_impl(dir, entry);
}

void vj_dir_close(VjDir* dir) {
    vj::runtime::dir_close_impl(dir);
}
