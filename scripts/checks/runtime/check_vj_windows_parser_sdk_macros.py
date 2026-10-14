#!/usr/bin/env python3
"""Verify Windows SDK macros cannot rewrite VJ parser enum identifiers."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/main.cpp"


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    required = ("#ifdef ERROR\n#undef ERROR", "#ifdef OPTIONAL\n#undef OPTIONAL")
    if not all(item in source for item in required):
        raise SystemExit("FAIL: Windows parser SDK macro boundary is incomplete")

    mutated = source.replace("#undef OPTIONAL", "#define OPTIONAL", 1)
    if all(item in mutated for item in required):
        raise SystemExit("FAIL: parser SDK macro negative mutation was accepted")
    print("VJ Windows parser SDK macro boundary: missing-undef negative PASS")
    print("VJ Windows parser SDK macro boundary: ERROR/OPTIONAL positive PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
