#!/usr/bin/env python3
"""Remove self-implemented VJ_USE_LIBSODIUM=false fallback from crypto.c."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
path = ROOT / "src/stdlib/crypto.c"
text = path.read_text()
lines = text.splitlines(keepends=True)

SKIP_SECTION_MARKERS = (
    "// Utility Macros",
    "// MD5 Implementation (fallback",
    "// AES Implementation (fallback",
)

out: list[str] = []
i = 0
while i < len(lines):
    line = lines[i]
    if any(m in line for m in SKIP_SECTION_MARKERS):
        while i < len(lines) and "#endif /* !VJ_USE_LIBSODIUM */" not in lines[i]:
            i += 1
        if i < len(lines):
            i += 1
        continue
    out.append(line)
    i += 1

text = "".join(out)

# Drop #ifdef VJ_USE_LIBSODIUM wrappers and their #else branches.
def strip_libsodium_ifdef(src: str) -> str:
    lines = src.splitlines(keepends=True)
    result: list[str] = []
    i = 0
    while i < len(lines):
        stripped = lines[i].strip()
        if stripped == "#ifdef VJ_USE_LIBSODIUM":
            i += 1
            while i < len(lines):
                s = lines[i].strip()
                if s == "#else":
                    depth = 1
                    i += 1
                    while i < len(lines) and depth > 0:
                        t = lines[i].strip()
                        if t.startswith("#if"):
                            depth += 1
                        elif t == "#endif":
                            depth -= 1
                        i += 1
                    break
                if s == "#endif /* VJ_USE_LIBSODIUM */" or s == "#endif":
                    i += 1
                    break
                result.append(lines[i])
                i += 1
            continue
        result.append(lines[i])
        i += 1
    return "".join(result)

text = strip_libsodium_ifdef(text)

# Remove fallback-only helpers and base64 tables.
text = re.sub(
    r"\n#ifndef VJ_USE_LIBSODIUM\nstatic const char hex_chars\[\].*?#endif\n",
    "\n",
    text,
    count=1,
    flags=re.DOTALL,
)
text = re.sub(
    r"\n#ifndef VJ_USE_LIBSODIUM\nstatic int hex_char_value.*?#endif\n",
    "\n",
    text,
    count=1,
    flags=re.DOTALL,
)
text = re.sub(
    r"// ============================================================================\n"
    r"// Base64 Encoding/Decoding\n"
    r"// ============================================================================\n\n"
    r"static const char base64_chars\[\] =.*?"
    r"};\n\n",
    "// ============================================================================\n"
    "// Base64 Encoding/Decoding\n"
    "// ============================================================================\n\n",
    text,
    count=1,
    flags=re.DOTALL,
)

header = '''/**
 * @file crypto.c
 * @brief VJ Cryptography Library — routing layer (libsodium + mbedTLS backends).
 *
 * Primitive implementations live in crypto_third_party.c and crypto_mbedtls.c.
 * Requires vendored libsodium and mbedTLS (scripts/build/tooling/vendor_phase92.sh).
 */

#include "vj/crypto.hpp"
#include <stdlib.h>
#include "../utils/vj_alloc.hpp"
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>

#include "sodium.h"
#include "crypto_sodium_internal.hpp"
#include "crypto_third_party_internal.hpp"
#include "crypto_mbedtls_internal.hpp"

'''

# Replace old header through first blank line after includes block
text = re.sub(r"^/\*\*.*?#endif\n\n", header, text, count=1, flags=re.DOTALL)

# vj_pbkdf2_hmac: mbedtls-only now
text = text.replace(
    "bool vj_pbkdf2_hmac(VjHashAlgorithm algo, const uint8_t* password, size_t password_len,\n"
    "                    const uint8_t* salt, size_t salt_len, uint32_t iterations,\n"
    "                    uint8_t* key, size_t key_len) {\n"
    "#if defined(VJ_USE_MBEDTLS)\n"
    "    return vj_mb_pbkdf2_hmac(algo, password, password_len, salt, salt_len,\n"
    "                             iterations, key, key_len);\n"
    "#else\n"
    "    return vj_pbkdf2(algo, password, password_len, salt, salt_len, iterations, key, key_len);\n"
    "#endif\n"
    "}",
    "bool vj_pbkdf2_hmac(VjHashAlgorithm algo, const uint8_t* password, size_t password_len,\n"
    "                    const uint8_t* salt, size_t salt_len, uint32_t iterations,\n"
    "                    uint8_t* key, size_t key_len) {\n"
    "    return vj_mb_pbkdf2_hmac(algo, password, password_len, salt, salt_len,\n"
    "                             iterations, key, key_len);\n"
    "}",
)

path.write_text(text)
print(f"stripped {path} ({len(text.splitlines())} lines)")
