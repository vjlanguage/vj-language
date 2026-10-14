#pragma once
/**
 * @file vj_compress_impl.hpp
 * @brief C++20 bytecode/cache compression implementation hooks.
 *
 * Backing implementation in `src/runtime/vj_compress.cpp`; C callers use
 * `vj_compress_interop.cpp`.
 *
 * @namespace vj::runtime
 */

#include <stddef.h>
#include <stdbool.h>

namespace vj::runtime {

bool compress_available_impl(void);
const char* compress_backend_impl(void);
size_t compress_bound_impl(size_t src_size);
size_t compress_impl(void* dst, size_t dst_cap, const void* src, size_t src_size, int level);
size_t decompress_impl(void* dst, size_t dst_cap, const void* src, size_t src_size);

}  // namespace vj::runtime
