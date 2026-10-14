#!/usr/bin/env python3
"""Check the bounded LT-011.3.2 filesystem API contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-filesystem-api-contract-2026-07-29.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-011.3.2",
        "read(path)",
        "write(path, content)",
        "append(path, content)",
        "listDir(path)",
        "mkdirAll(path)",
        "setPermissions(path, mode)",
        "tempFile(prefix, suffix)",
        "tempDir(prefix)",
        "exclusive creation",
        "deterministic lexicographic ordering",
        "do not invoke a shell",
        "no copy/delete fallback",
        "0x100",
        "0x001",
        "resolveWithin",
        "structured errors",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: filesystem API contract is missing: {phrase}")
        return 1

    rows = text.count("| file |") + text.count("| directory |")
    if rows < 8:
        print("ERROR: filesystem API contract does not enumerate the required file/directory surface")
        return 1

    print("VJ filesystem API: file, directory, permission, and temporary-resource contracts recorded")
    print("VJ filesystem API: no shell fallback, recursive-delete default, or implicit cleanup")
    print("VJ filesystem API: portable permission mask and deferred structured errors recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
