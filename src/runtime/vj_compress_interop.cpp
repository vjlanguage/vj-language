/**
 * @file vj_compress_interop.cpp
 * @brief C ABI bridge for the C++20 compression implementation.
 */

#include "vj/runtime/vj_compress_impl.hpp"

#include "vj/vj_compress.hpp"

bool vj_compress_available(void) {
    return vj::runtime::compress_available_impl();
}

const char* vj_compress_backend(void) {
    return vj::runtime::compress_backend_impl();
}

size_t vj_compress_bound(size_t src_size) {
    return vj::runtime::compress_bound_impl(src_size);
}

size_t vj_compress(void* dst, size_t dst_cap, const void* src, size_t src_size, int level) {
    return vj::runtime::compress_impl(dst, dst_cap, src, src_size, level);
}

size_t vj_decompress(void* dst, size_t dst_cap, const void* src, size_t src_size) {
    return vj::runtime::decompress_impl(dst, dst_cap, src, src_size);
}
