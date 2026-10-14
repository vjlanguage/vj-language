#!/usr/bin/env python3
"""One-shot converter: src/stdlib/crypto.c -> src/stdlib/crypto.cpp (C++20 migration)."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
src = (ROOT / "src/stdlib/crypto.c").read_text()

header = '''/**
 * @file crypto.cpp
 * @brief VJ Cryptography Library (C++20 migration)
 *
 * Routing layer over libsodium + mbedTLS backends (crypto_third_party.c, crypto_mbedtls.c).
 * Gate: zig build test-cpp20-runtime -Dcpp20_runtime=true
 */

extern "C" {
#include "vj/crypto.hpp"
#include "../utils/vj_alloc.hpp"
}

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <span>
#include <unistd.h>

extern "C" {
#include "sodium.h"
}
#include "crypto_sodium_internal.hpp"
#include "crypto_third_party_internal.hpp"
#include "crypto_mbedtls_internal.hpp"

namespace vj::crypto {

inline std::span<const std::uint8_t> byte_span(const std::uint8_t* data, std::size_t len) {
    return std::span<const std::uint8_t>(data, len);
}

inline bool constant_time_equal(std::span<const std::uint8_t> a,
                                std::span<const std::uint8_t> b) {
    if (a.size() != b.size()) {
        return false;
    }
    if (a.empty()) {
        return true;
    }
    return sodium_memcmp(a.data(), b.data(), a.size()) == 0;
}

} // namespace vj::crypto

'''

marker = "// ============================================================================\n// Generic Hash Functions"
if marker not in src:
    raise SystemExit("unexpected crypto.c layout: missing Generic Hash Functions section")

body = src.split(marker, 1)[1]
body = marker + body

old_compare = """bool vj_crypto_compare(const uint8_t* a, const uint8_t* b, size_t len) {
    if (!a || !b) return false;

    vj_sodium_init_once();
    /* sodium_memcmp: 0 == equal, -1 != equal (constant-time, timing-safe) */
    return sodium_memcmp(a, b, len) == 0;
}"""

new_compare = """bool vj_crypto_compare(const uint8_t* a, const uint8_t* b, size_t len) {
    if (!a || !b) return false;
    vj_sodium_init_once();
    return vj::crypto::constant_time_equal(
        vj::crypto::byte_span(a, len),
        vj::crypto::byte_span(b, len));
}"""

if old_compare not in body:
    raise SystemExit("vj_crypto_compare block not found")
body = body.replace(old_compare, new_compare)

body = re.sub(r"\bNULL\b", "nullptr", body)

alloc_casts = [
    ("VjCryptoRandom* rng = vj_alloc(sizeof(VjCryptoRandom));",
     "VjCryptoRandom* rng = static_cast<VjCryptoRandom*>(vj_alloc(sizeof(VjCryptoRandom)));"),
    ("char* output = vj_alloc(output_size);",
     "char* output = static_cast<char*>(vj_alloc(output_size));"),
    ("uint8_t* output = vj_alloc(expected + 1);",
     "uint8_t* output = static_cast<uint8_t*>(vj_alloc(expected + 1));"),
    ("char* output = vj_alloc(len * 2 + 1);",
     "char* output = static_cast<char*>(vj_alloc(len * 2 + 1));"),
    ("uint8_t* output = vj_alloc(len);",
     "uint8_t* output = static_cast<uint8_t*>(vj_alloc(len));"),
    ("uint8_t* buffer = vj_alloc(salt_len + 4);",
     "uint8_t* buffer = static_cast<uint8_t*>(vj_alloc(salt_len + 4));"),
]
for old, new in alloc_casts:
    if old in body:
        body = body.replace(old, new)

out = header + body
(ROOT / "src/stdlib/crypto.cpp").write_text(out)
print(f"wrote src/stdlib/crypto.cpp ({len(out.splitlines())} lines)")
