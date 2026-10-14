#!/usr/bin/env python3
"""Wave 4kc: C++ fixups for converted VM .cpp files."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VM = ROOT / "src" / "vm"

FILES = [
    "deopt.cpp",
    "osr.cpp",
    "speculation.cpp",
    "jit.cpp",
    "tier_manager.cpp",
    "jit_optimized.cpp",
    "fast_interp.cpp",
    "compile_opt.cpp",
    "vm.cpp",
    "interpreter.cpp",
]

HEAP_PAT = re.compile(
    r"^(\s*)([\w][\w\s\*]*?)\s+(\w+)\s*=\s*"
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
        m = HEAP_PAT.match(line)
        if m:
            indent, typ, name, func, rest = (
                m.group(1),
                m.group(2).strip(),
                m.group(3),
                m.group(4),
                m.group(5),
            )
            lhs = f"{typ} {name}"
            expr = rest
            while not expr.rstrip().endswith(");") and i + 1 < len(lines):
                i += 1
                expr += "\n" + lines[i]
            inner = expr.rstrip()[:-2]
            out.append(
                f"{indent}{lhs} = static_cast<{typ}>({func}({inner}));"
            )
        else:
            out.append(line)
        i += 1
    return "\n".join(out)


def fix_compound_literal_returns(text: str) -> str:
    # return (Type){ ... }; -> return Type{ ... };
    return re.sub(r"return\s+\(([\w]+)\)\{", r"return \1{", text)


def fix_path(path: Path) -> None:
    text = path.read_text()
    orig = text
    text = fix_compound_literal_returns(text)
    text = fix_heap_assignments(text)
    if text != orig:
        path.write_text(text)
        print(f"  fixed: {path.name}")


def main() -> None:
    for name in FILES:
        p = VM / name
        if p.exists():
            fix_path(p)


if __name__ == "__main__":
    main()
