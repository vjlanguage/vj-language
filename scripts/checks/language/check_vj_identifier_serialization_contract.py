#!/usr/bin/env python3
"""Check the bounded LT-017.4 identifier serialization contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-identifier-serialization-2026-07-30.md"
CRYPTO_VJ = ROOT / "engine/vj/cpp/std/crypto.vj"
BRIDGE = ROOT / "src/stdlib/modern_uuid_bridge.cpp"
NANOID_H = ROOT / "third_party/vendor/modern-uuid/inc/modern-uuid/nanoid.h"
VM_CRYPTO = ROOT / "src/vm/vm_stdlib_crypto.cpp"

DEFAULT_ALPHABET = (
    "useandom-26T198340PX75pxJACKVERYMINDBUSHWOLF_GQZbfghjklqvwyzrict"
)


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-017.4",
        "VJLANG-LT-017.3",
        "std.crypto.nanoid()",
        "std.crypto.uuid()",
        "21",
        DEFAULT_ALPHABET,
        "lowercase",
        "36-char",
        "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx",
        "RFC 9562",
        "modern_uuid_bridge.cpp",
        "ULID",
        "Uppercase UUID",
        "VJLANG-LT-017.5",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    crypto = CRYPTO_VJ.read_text(encoding="utf-8")
    for phrase in ("export func nanoid(", "export func uuid("):
        if phrase not in crypto:
            errors.append(f"std.crypto missing {phrase}")

    bridge = BRIDGE.read_text(encoding="utf-8")
    for phrase in (
        "vj_nanoid_generate",
        "vj_uuid_v4_generate",
        "muuid::nanoid::generate",
        "muuid::uuid::lowercase",
    ):
        if phrase not in bridge:
            errors.append(f"modern_uuid_bridge.cpp missing {phrase}")

    nanoid_h = NANOID_H.read_text(encoding="utf-8")
    if DEFAULT_ALPHABET not in nanoid_h:
        errors.append("vendor nanoid default alphabet mismatch")
    if "using nanoid = basic_nanoid<nanoid_default_alphabet, 21>;" not in nanoid_h:
        errors.append("vendor nanoid default length is not 21")

    vm = VM_CRYPTO.read_text(encoding="utf-8")
    for phrase in ('"_crypto_nanoid"', '"_crypto_uuid"'):
        if phrase not in vm:
            errors.append(f"vm_stdlib_crypto.cpp missing {phrase}")

    if "| API | Kind | Engine | Serialization |" not in text:
        errors.append("generator table missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ identifiers: NanoID 21-char URL-safe alphabet recorded")
    print("VJ identifiers: UUID v4 lowercase hyphenated form recorded")
    print("VJ identifiers: ULID/uppercase defaults rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
