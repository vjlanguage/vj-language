#!/usr/bin/env python3
"""Check the required distinctions in the LT-011.2 path contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-path-semantics-2026-07-29.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "normalize(path)",
        "resolveWithin(root, child)",
        "normalize` is not a security boundary",
        "never follows symlinks",
        "absolute child",
        "component-aware",
        "leading `..`",
        "Windows drive roots and UNC roots",
        "missing final component",
        "prefix comparison",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: path semantics contract is missing: {phrase}")
        return 1
    print("VJ path semantics: lexical normalization and filesystem-aware containment are distinct")
    print("VJ path semantics: POSIX, Windows drive/UNC, symlink, traversal, and error boundaries recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
