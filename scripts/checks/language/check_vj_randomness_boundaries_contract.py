#!/usr/bin/env python3
"""Check the bounded LT-017.3 seeded vs cryptographic randomness contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-randomness-boundaries-2026-07-30.md"
CRYPTO_VJ = ROOT / "engine/vj/cpp/std/crypto.vj"
MATH_VJ = ROOT / "engine/vj/cpp/std/math.vj"
MATH_LIB = ROOT / "src/stdlib/math_lib.cpp"
CRYPTO_CPP = ROOT / "src/stdlib/crypto.cpp"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-017.3",
        "VJLANG-LT-017.4",
        "Seeded PRNG",
        "Cryptographic randomness",
        "std.crypto.nanoid()",
        "std.crypto.uuid()",
        "randomBytes",
        "no VJ-facing seed for CSPRNG",
        "Forbidden uses",
        "session tokens",
        "Silent fallback",
        "std.random",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    crypto = CRYPTO_VJ.read_text(encoding="utf-8")
    for phrase in ("export func nanoid(", "export func uuid(", "export func randomBytes("):
        if phrase not in crypto:
            errors.append(f"std.crypto missing {phrase}")

    math = MATH_VJ.read_text(encoding="utf-8")
    for phrase in ("export func seed(", "export func random(", "export func randomInt("):
        if phrase not in math:
            errors.append(f"std.math missing {phrase}")

    math_lib = MATH_LIB.read_text(encoding="utf-8")
    for phrase in ("vj_math_random", "vj_math_randomInt", "vj_math_seed", "srand", "rand("):
        if phrase not in math_lib:
            errors.append(f"math_lib.cpp missing {phrase}")

    crypto_cpp = CRYPTO_CPP.read_text(encoding="utf-8")
    if "randombytes_buf" not in crypto_cpp and "vj_random_bytes" not in crypto_cpp:
        errors.append("crypto.cpp missing CSPRNG bytes path")

    if "| Source | Class | Public today | Engine / notes |" not in text:
        errors.append("inventory table missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ randomness: seeded PRNG vs CSPRNG boundary recorded")
    print("VJ randomness: crypto uuid/nanoid/randomBytes shipped; math seed/random/randomInt shipped")
    print("VJ randomness: security misuse of rand/seed rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
