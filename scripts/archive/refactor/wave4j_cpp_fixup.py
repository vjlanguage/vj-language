#!/usr/bin/env python3
"""Wave 4j: common C++ fixes for codegen .cpp files."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CODEGEN = ROOT / "src" / "codegen"

REALLOC = re.compile(
    r"^(\s*)([\w][\w\s*\[\]]*?\*+)\s+(\w+)\s*=\s*realloc\(([^;]+)\);\s*$",
    re.MULTILINE,
)
MALLOC_VOID = re.compile(
    r"^(\s*)([\w][\w\s*\[\]]*?\*+)\s+(\w+)\s*=\s*malloc\(([^;]+)\);\s*$",
    re.MULTILINE,
)
CALLOC_VOID = re.compile(
    r"^(\s*)([\w][\w\s*\[\]]*?\*+)\s+(\w+)\s*=\s*calloc\(([^;]+)\);\s*$",
    re.MULTILINE,
)


def fix_file(path: Path) -> bool:
    text = path.read_text()
    orig = text
    text = re.sub(r"=\s*\{0\};", "= {};", text)
    text = REALLOC.sub(
        r"\1\2 \3 = static_cast<\2>(realloc(\4));",
        text,
    )
    text = MALLOC_VOID.sub(
        r"\1\2 \3 = static_cast<\2>(malloc(\4));",
        text,
    )
    text = CALLOC_VOID.sub(
        r"\1\2 \3 = static_cast<\2>(calloc(\4));",
        text,
    )
    if text != orig:
        path.write_text(text)
        print(f"fixed {path.name}")
        return True
    return False


def main() -> None:
    n = 0
    for path in sorted(CODEGEN.glob("*.cpp")):
        if fix_file(path):
            n += 1
    print(f"updated {n} files")


if __name__ == "__main__":
    main()
