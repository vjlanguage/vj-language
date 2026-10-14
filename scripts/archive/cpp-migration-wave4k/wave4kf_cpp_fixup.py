#!/usr/bin/env python3
"""Additional C++ fixes for wave4kf runtime files."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RT = ROOT / "src" / "runtime"

FILES = [
    "leak_detect.cpp",
    "mem_profile.cpp",
    "perf_tracker.cpp",
    "sandbox.cpp",
    "secure_random.cpp",
    "str_compress.cpp",
    "vj_compress.cpp",
]

HEAP_PAT = re.compile(
    r"^(\s*)([\w][\w\s\*]*?)\s+(\w+)\s*=\s*"
    r"(malloc|calloc|realloc|vj_alloc|vj_calloc|vj_realloc)\((.*)$",
    re.MULTILINE,
)

# foo->bar = calloc(...)
MEMBER_HEAP_PAT = re.compile(
    r"^(\s*)([\w]+(?:->[\w]+)+)\s*=\s*"
    r"(malloc|calloc|realloc|vj_alloc|vj_calloc|vj_realloc)\((.*)$",
    re.MULTILINE,
)


def fix_heap_assignments(text: str) -> str:
    lines = text.split("\n")
    out: list[str] = []
    i = 0
    while i < len(lines):
        line = lines[i]
        if "static_cast" in line:
            out.append(line)
            i += 1
            continue
        m = HEAP_PAT.match(line) or MEMBER_HEAP_PAT.match(line)
        if m:
            indent, lhs, func, rest = m.group(1), m.group(2).strip(), m.group(3), m.group(4)
            expr = rest
            while not expr.rstrip().endswith(");") and i + 1 < len(lines):
                i += 1
                expr += "\n" + lines[i]
            inner = expr.rstrip()[:-2]
            out.append(
                f"{indent}{lhs} = static_cast<decltype({lhs})>({func}({inner}));"
            )
        else:
            out.append(line)
        i += 1
    return "\n".join(out)


def fix_file(path: Path) -> None:
    text = path.read_text()
    text = fix_heap_assignments(text)
    text = text.replace(
        "(VjAllocSite){nullptr, 0, nullptr}",
        "VjAllocSite{nullptr, 0, nullptr}",
    )
    path.write_text(text)
    print(f"  fixed: {path.name}")


def main() -> None:
    for name in FILES:
        fix_file(RT / name)


if __name__ == "__main__":
    main()
