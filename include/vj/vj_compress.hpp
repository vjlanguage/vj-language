/**
 * @file vj_compress.h
 * @brief Bytecode and cache compression API for VJ Language
 *
 * Provides compress/decompress for bytecode cache and snapshots.
 * Backend: zstd (when -Dzstd=true) or no-op passthrough.
 *
 * Usage:
 *   size_t bound = vj_compress_bound(src_size);
 *   void* dst = malloc(bound);
 *   size_t csize = vj_compress(dst, bound, src, src_size, VJ_COMPRESS_DEFAULT);
 *   // csize == 0 on error
 *
 *   void* out = malloc(src_size);
 *   size_t dsize = vj_decompress(out, src_size, dst, csize);
 *   // dsize == 0 on error
 */

#ifndef VJ_COMPRESS_HPP
#define VJ_COMPRESS_HPP

#include <stddef.h>
#include <stdbool.h>

// ============================================================================
// Compression levels (maps to zstd levels 1-22 when backend=zstd)
// ============================================================================

/** Compression level: fast, low ratio */
#define VJ_COMPRESS_FAST      1
/** Compression level: default (zstd level 3) */
#define VJ_COMPRESS_DEFAULT   3
/** Compression level: high ratio (slower) */
#define VJ_COMPRESS_HIGH      9

// ============================================================================
// API
// ============================================================================

/**
 * Returns whether compression is available at runtime.
 * Always true when linked with -Dzstd=true.
 */
bool vj_compress_available(void);

/**
 * Returns the backend name: "zstd" or "none".
 */
const char* vj_compress_backend(void);

/**
 * Returns the upper bound for compress output buffer size.
 * @param src_size  Number of bytes to compress.
 * @return Upper bound on compressed size (safe to allocate).
 */
size_t vj_compress_bound(size_t src_size);

/**
 * Compress src_size bytes from src into dst.
 * @param dst       Output buffer (must be >= vj_compress_bound(src_size)).
 * @param dst_cap   Capacity of dst buffer.
 * @param src       Input buffer.
 * @param src_size  Number of bytes to compress.
 * @param level     Compression level (VJ_COMPRESS_FAST/DEFAULT/HIGH).
 * @return Compressed size on success, 0 on error.
 */
size_t vj_compress(void* dst, size_t dst_cap,
                   const void* src, size_t src_size,
                   int level);

/**
 * Decompress csize bytes from src into dst.
 * @param dst       Output buffer (must be >= original size).
 * @param dst_cap   Capacity of dst buffer (original uncompressed size).
 * @param src       Compressed input.
 * @param src_size  Size of compressed data.
 * @return Decompressed size on success, 0 on error.
 */
size_t vj_decompress(void* dst, size_t dst_cap,
                     const void* src, size_t src_size);

#endif /* VJ_COMPRESS_H */
