#!/usr/bin/env python3
"""Migrate project-owned C/C++ sources from libc heap to vj_alloc/vj_free."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3] / "src"
SKIP_FILES = {
    ROOT / "utils" / "vj_alloc.hpp",
    ROOT / "runtime" / "memory.cpp",
}


def include_for(path: Path) -> str:
    rel = path.relative_to(ROOT)
    depth = len(rel.parts) - 1
    if depth == 1 and rel.parts[0] == "utils":
        return '#include "vj_alloc.hpp"'
    return f'#include "{"../" * depth}utils/vj_alloc.hpp"'


def should_process(path: Path) -> bool:
    if path.suffix not in {".cpp", ".c"}:
        return False
    if "vendor" in path.parts:
        return False
    if path in SKIP_FILES:
        return False
    return True


CALL_REPLACEMENTS = [
    (re.compile(r"(?<![A-Za-z0-9_])std::free\s*\("), "vj_heap_free("),
    (re.compile(r"(?<![A-Za-z0-9_])std::malloc\s*\("), "vj_heap_alloc("),
    (re.compile(r"(?<![A-Za-z0-9_])std::calloc\s*\("), "vj_heap_calloc("),
    (re.compile(r"(?<![A-Za-z0-9_])std::realloc\s*\("), "vj_heap_realloc("),
    (re.compile(r"(?<![A-Za-z0-9_])free\s*\("), "vj_heap_free("),
    (re.compile(r"(?<![A-Za-z0-9_])malloc\s*\("), "vj_heap_alloc("),
    (re.compile(r"(?<![A-Za-z0-9_])calloc\s*\("), "vj_heap_calloc("),
    (re.compile(r"(?<![A-Za-z0-9_])realloc\s*\("), "vj_heap_realloc("),
    (re.compile(r"(?<![A-Za-z0-9_])strdup\s*\("), "vj_heap_strdup("),
]

NEEDS_ALLOC = re.compile(
    r"(?<![A-Za-z0-9_])(std::(?:free|malloc|calloc|realloc)|free|malloc|calloc|realloc|strdup)\s*\("
)


def insert_include(text: str, inc: str) -> str:
    if "vj_alloc.hpp" in text:
        return text
    extern_match = re.search(r'extern\s+"C"\s*\{', text)
    if extern_match:
        pos = extern_match.start()
        prefix = text[:pos]
        suffix = text[pos:]
        if not prefix.endswith("\n"):
            prefix += "\n"
        return prefix + inc + "\n" + suffix
    lines = text.splitlines(keepends=True)
    insert_at = 0
    for i, line in enumerate(lines):
        if line.startswith("#include"):
            insert_at = i + 1
        elif insert_at > 0 and line.strip() and not line.startswith("//"):
            break
    if insert_at == 0:
        for i, line in enumerate(lines):
            stripped = line.strip()
            if stripped and not stripped.startswith("/*") and not stripped.startswith("*"):
                insert_at = i
                break
    lines.insert(insert_at, inc + "\n")
    return "".join(lines)


def migrate_file(path: Path) -> bool:
    text = path.read_text()
    if not NEEDS_ALLOC.search(text):
        return False
    original = text
    for pat, repl in CALL_REPLACEMENTS:
        text = pat.sub(repl, text)
    text = insert_include(text, include_for(path))
    if text == original:
        return False
    path.write_text(text)
    return True


def main() -> int:
    changed: list[str] = []
    for path in sorted(ROOT.rglob("*")):
        if not path.is_file() or not should_process(path):
            continue
        if migrate_file(path):
            changed.append(str(path.relative_to(ROOT.parents[0])))
    print(f"Updated {len(changed)} files")
    for item in changed:
        print(item)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
