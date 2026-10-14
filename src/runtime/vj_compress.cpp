/**
 * @file vj_compress.cpp
 * @brief Bytecode and cache compression — zstd backend
 *
 * Compiled with -DVJ_USE_ZSTD=1 (zig build -Dzstd=true) to activate zstd.
 * Without the flag, all functions compile to safe no-op stubs that return
 * uncompressed data so the rest of the runtime continues to work.
 */

#include "vj/runtime/vj_compress_impl.hpp"

#include <cstdint>
#include <cstring>

#ifdef VJ_USE_ZSTD
#  include <zstd.h>
#endif

namespace vj::runtime {

bool compress_available_impl(void) {
#ifdef VJ_USE_ZSTD
    return true;
#else
    return false;
#endif
}

const char* compress_backend_impl(void) {
#ifdef VJ_USE_ZSTD
    return "zstd";
#else
    return "none";
#endif
}

size_t compress_bound_impl(size_t src_size) {
#ifdef VJ_USE_ZSTD
    return ZSTD_compressBound(src_size);
#else
    return src_size + 1;
#endif
}

size_t compress_impl(void* dst, size_t dst_cap, const void* src, size_t src_size, int level) {
    if (!dst || !src || src_size == 0 || dst_cap == 0) return 0;

#ifdef VJ_USE_ZSTD
    size_t const result = ZSTD_compress(dst, dst_cap, src, src_size, level);
    if (ZSTD_isError(result)) return 0;
    return result;
#else
    (void)level;
    if (dst_cap < src_size + 1) return 0;
    static_cast<uint8_t*>(dst)[0] = 0x00;
    memcpy(static_cast<uint8_t*>(dst) + 1, src, src_size);
    return src_size + 1;
#endif
}

size_t decompress_impl(void* dst, size_t dst_cap, const void* src, size_t src_size) {
    if (!dst || !src || src_size == 0 || dst_cap == 0) return 0;

#ifdef VJ_USE_ZSTD
    size_t const result = ZSTD_decompress(dst, dst_cap, src, src_size);
    if (ZSTD_isError(result)) return 0;
    return result;
#else
    if (src_size < 1) return 0;
    if (static_cast<const uint8_t*>(src)[0] != 0x00) return 0;
    size_t const payload = src_size - 1;
    if (payload > dst_cap) return 0;
    memcpy(dst, static_cast<const uint8_t*>(src) + 1, payload);
    return payload;
#endif
}

}  // namespace vj::runtime
