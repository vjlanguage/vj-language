#!/usr/bin/env python3
"""Wave 4kl: additional C++ fixups after project-wide .c -> .cpp conversion."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"

HPP_EXTERN_C_FILES = [
    "src/semantic/type_environment.cpp",
    "src/semantic/type_interner.cpp",
    "src/semantic/semantic.cpp",
    "src/utils/arena.cpp",
    "src/utils/buffer.cpp",
    "src/utils/debug.cpp",
    "src/utils/hashtable.cpp",
    "src/utils/vector.cpp",
]


def strip_extern_c_hpp(text: str) -> str:
    return re.sub(
        r'extern "C" \{\s*\n(#include "[^"]+\.hpp")\s*\n\}\s*\n',
        r"\1\n",
        text,
        count=1,
    )


def fix_time_lib(text: str) -> str:
    return text.replace(
        "const char* format = vj_string_cstr(format_str);",
        "const char* format = format_str ? format_str->chars : nullptr;",
    )


def fix_io_lib(text: str) -> str:
    text = text.replace(
        "    VjFileMode flags = 0;",
        "    VjFileMode flags = static_cast<VjFileMode>(0);",
    )
    text = re.sub(
        r"flags \|= (VJ_FILE_\w+(?:\s*\|\s*VJ_FILE_\w+)*)",
        r"flags = static_cast<VjFileMode>(static_cast<int>(flags) | (\1))",
        text,
    )
    return text


def fix_crypto_mbedtls(text: str) -> str:
    return text.replace(
        "mbedtls_cipher_setkey(&ctx->u.cipher, key, key_bits, cipher_op)",
        "mbedtls_cipher_setkey(&ctx->u.cipher, key, static_cast<int>(key_bits), "
        "static_cast<mbedtls_operation_t>(cipher_op))",
    )


def fix_crypto_jwt(text: str) -> str:
    return text.replace(
        "vj_rsa_modulus_bytes(key)",
        "vj_rsa_modulus_bytes(reinterpret_cast<const VjRSAPublicKey*>(key))",
    )


def fix_build(text: str) -> str:
    text = re.sub(
        r"(VJCacheEntry\* entry = )hashtable_get\(([^;]+)\);",
        r"\1static_cast<VJCacheEntry*>(hashtable_get(\2));",
        text,
    )
    text = text.replace(
        "dep_hashes = arena_alloc(ctx->bs->arena, sizeof(uint64_t) * sf->dependency_count);",
        "dep_hashes = static_cast<uint64_t*>(arena_alloc(ctx->bs->arena, "
        "sizeof(uint64_t) * sf->dependency_count));",
    )
    return text


def fix_module(text: str) -> str:
    text = text.replace(
        "return hashtable_get(module->symbol_table, key);",
        "return static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, key));",
    )
    text = text.replace(
        "return hashtable_get(cache->modules, resolved_path);",
        "return static_cast<VJModule*>(hashtable_get(cache->modules, resolved_path));",
    )
    text = text.replace(
        "    size_t initial_count = hashtable_size(module->symbol_table);\n\n",
        "",
    )
    return text


def fix_db_sqlite(text: str) -> str:
    text = text.replace(
        "tables = vj_realloc(tables, capacity * sizeof(VjDbTableInfo));",
        "tables = static_cast<VjDbTableInfo*>(vj_realloc(tables, capacity * sizeof(VjDbTableInfo)));",
    )
    text = text.replace(
        "columns = vj_realloc(columns, capacity * sizeof(VjDbColumnInfo));",
        "columns = static_cast<VjDbColumnInfo*>(vj_realloc(columns, capacity * sizeof(VjDbColumnInfo)));",
    )
    return text


def fix_db(text: str) -> str:
    return text.replace(
        "val.blob_val.data = vj_alloc(length);",
        "val.blob_val.data = static_cast<uint8_t*>(vj_alloc(length));",
    )


FIXERS: dict[str, object] = {
    "time_lib.cpp": fix_time_lib,
    "io_lib.cpp": fix_io_lib,
    "crypto_mbedtls.cpp": fix_crypto_mbedtls,
    "crypto_jwt.cpp": fix_crypto_jwt,
    "build.cpp": fix_build,
    "module.cpp": fix_module,
    "db_sqlite.cpp": fix_db_sqlite,
    "db.cpp": fix_db,
}


def main() -> None:
    for rel in HPP_EXTERN_C_FILES:
        path = ROOT / rel
        if not path.exists():
            continue
        text = path.read_text()
        new = strip_extern_c_hpp(text)
        if new != text:
            path.write_text(new)
            print(f"  stripped extern C: {rel}")

    for path in sorted(SRC.rglob("*.cpp")):
        if "vendor" in path.parts:
            continue
        fixer = FIXERS.get(path.name)
        if not fixer:
            continue
        text = path.read_text()
        new = fixer(text)
        if new != text:
            path.write_text(new)
            print(f"  fixed {path.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
