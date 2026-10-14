#pragma once
/**
 * @file vj_hash.hpp
 * @brief Phase 3 — portable 64-bit hash wrapper for VJ Language C++ code
 *
 * When the pinned xxHash GitHub submodule is available (xxHash ≥ 0.8.2) this header
 * delegates to XXH3_64bits for best performance.  Otherwise it falls back to
 * a self-contained 64-bit FNV-1a implementation that is already proven in the
 * VJ codebase (see hashtable.c for the 32-bit variant).
 *
 * The build pins xxHash through third_party/vendor/xxhash; rebuild after
 * initializing submodules.
 */

#include <cstddef>
#include <cstdint>
#include <string_view>

// ---------------------------------------------------------------------------
// Detect whether the xxHash submodule header is available
// ---------------------------------------------------------------------------
#if __has_include("xxhash.h")
#define XXH_INLINE_ALL
#include "xxhash.h"
#define VJ_HASH_BACKEND_XXHASH 1
#else
#define VJ_HASH_BACKEND_FNV64 1
#endif

namespace vj {

// ---------------------------------------------------------------------------
// hash64 — primary API
// ---------------------------------------------------------------------------

/// Hash arbitrary bytes to a 64-bit value.
[[nodiscard]] inline uint64_t hash64(const void* data, size_t len) noexcept {
#if defined(VJ_HASH_BACKEND_XXHASH)
    return XXH3_64bits(data, len);
#else
    // FNV-1a 64-bit
    constexpr uint64_t FNV_OFFSET = 14695981039346656037ULL;
    constexpr uint64_t FNV_PRIME = 1099511628211ULL;
    const auto* p = static_cast<const unsigned char*>(data);
    uint64_t h = FNV_OFFSET;
    for (size_t i = 0; i < len; ++i) {
        h ^= static_cast<uint64_t>(p[i]);
        h *= FNV_PRIME;
    }
    return h;
#endif
}

/// Hash a null-terminated C string.
[[nodiscard]] inline uint64_t hash_cstr(const char* s) noexcept {
    if (!s) {
        return 0;
    }
    size_t len = 0;
    while (s[len]) {
        ++len;
    }
    return hash64(s, len);
}

/// Hash a std::string_view.
[[nodiscard]] inline uint64_t hash_sv(std::string_view sv) noexcept {
    return hash64(sv.data(), sv.size());
}

// ---------------------------------------------------------------------------
// hash_combine — combine two hashes (useful for composite keys)
// ---------------------------------------------------------------------------
[[nodiscard]] inline uint64_t hash_combine(uint64_t a, uint64_t b) noexcept {
    // Boost-style combine adapted for 64-bit
    a ^= b + 0x9e3779b97f4a7c15ULL + (a << 6) + (a >> 2);
    return a;
}

// ---------------------------------------------------------------------------
// Functor for use with std::unordered_map
// ---------------------------------------------------------------------------
struct Hash64 {
    size_t operator()(const void* p, size_t len) const noexcept {
        return static_cast<size_t>(hash64(p, len));
    }
    size_t operator()(std::string_view sv) const noexcept {
        return static_cast<size_t>(hash_sv(sv));
    }
};

}  // namespace vj
