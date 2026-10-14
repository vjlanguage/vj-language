#!/usr/bin/env python3
"""Wave 4km: C++ fixups for converted test .cpp files."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests"

sys.path.insert(0, str(ROOT / "scripts"))
from wave4kl_convert_project_cpp import fix_heap_assignments  # noqa: E402
from wave4kl_extern_c_fix import fix_file as wrap_vj_includes  # noqa: E402

VOID_STAR_ASSIGN = re.compile(
    r"^(\s*)([\w][\w\s\*]*?\*)\s+(\w+)\s*=\s*(\([^)]+\)|[\w]+(?:->[\w]+|\[[^\]]+\])*)\s*;\s*$"
)


def fix_void_ptr_from_void(expr: str) -> str:
    """Cast common void* sources when assigned to typed pointers."""
    src = expr.strip()
    if src.startswith("static_cast"):
        return src
    if src in {"nullptr", "NULL"}:
        return src.replace("NULL", "nullptr")
    if "->compiled" in src or src.endswith("_alloc(...)"):
        return src
    void_sources = (
        "arena_alloc",
        "vj_alloc",
        "vj_calloc",
        "vj_realloc",
        "malloc",
        "calloc",
        "realloc",
        "hashtable_get",
    )
    if any(s in src for s in void_sources):
        return f"static_cast<{ 'decltype(' + src + ')' if '->' in src else 'auto' }>({src})"
    return src


def fix_typed_assignments(text: str) -> str:
    lines = text.split("\n")
    out: list[str] = []
    for line in lines:
        m = re.match(
            r"^(\s*)([\w][\w\s\*]*?\*)\s+(\w+)\s*=\s*(.+);\s*$",
            line,
        )
        if m and "static_cast" not in line:
            typ, name, rhs = m.group(2).strip(), m.group(3), m.group(4).strip()
            if rhs.startswith("(") and "*" in typ:
                pass
            elif any(
                tok in rhs
                for tok in (
                    "arena_alloc",
                    "vj_alloc",
                    "vj_calloc",
                    "hashtable_get",
                    "malloc",
                    "calloc",
                    "realloc",
                )
            ):
                line = f"{m.group(1)}{typ} {name} = static_cast<{typ}>({rhs});"
        out.append(line)
    return "\n".join(out)


def fix_test_h_includes(text: str) -> str:
    if '"../test.h"' in text or '"test.h"' in text:
        text = text.replace("#include <cstdio>", "#include <cstdio>\n#include <cstdbool>")
        text = text.replace("#include <stdio.h>", "#include <cstdio>\n#include <cstdbool>")
    return text


def process(path: Path) -> None:
    orig = path.read_text()
    text = orig
    text = fix_test_h_includes(text)
    text = fix_heap_assignments(text)
    text = fix_typed_assignments(text)
    text = re.sub(
        r"static TestStats test_stats = \{0, 0, 0\};",
        "static TestStats test_stats = {};",
        text,
    )
    if text != orig:
        path.write_text(text)
        print(f"  fixed {path.relative_to(ROOT)}")
    wrap_vj_includes(path)


def main() -> None:
    for path in sorted(TESTS.rglob("*.cpp")):
        process(path)


if __name__ == "__main__":
    main()
