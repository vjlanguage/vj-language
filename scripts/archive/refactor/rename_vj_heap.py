#!/usr/bin/env python3
"""Rename migrated heap calls to vj_heap_* (avoids collision with vj/memory.hpp)."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3] / "src"
SKIP = {ROOT / "utils" / "arena.cpp", ROOT / "runtime" / "memory.cpp"}

REPLACEMENTS = [
    (re.compile(r"\bvj_strndup\s*\("), "vj_heap_strndup("),
    (re.compile(r"\bvj_strdup\s*\("), "vj_heap_strdup("),
    (re.compile(r"\bvj_realloc\s*\("), "vj_heap_realloc("),
    (re.compile(r"\bvj_calloc\s*\("), "vj_heap_calloc("),
    (re.compile(r"\bvj_free\s*\("), "vj_heap_free("),
    (re.compile(r"\bvj_alloc\s*\("), "vj_heap_alloc("),
]


def should_process(path: Path) -> bool:
    if path.suffix not in {".cpp", ".c"}:
        return False
    if "vendor" in path.parts:
        return False
    if path in SKIP:
        return False
    return True


def main() -> int:
    changed: list[str] = []
    for path in sorted(ROOT.rglob("*")):
        if not path.is_file() or not should_process(path):
            continue
        text = path.read_text()
        new = text
        for pat, repl in REPLACEMENTS:
            new = pat.sub(repl, new)
        if new != text:
            path.write_text(new)
            changed.append(str(path.relative_to(ROOT.parents[0])))
    print(f"Renamed heap calls in {len(changed)} files")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
