#!/usr/bin/env python3
"""Wave 4kb: convert VM core .c -> .cpp (stack, value, shape). callframe uses existing .cpp."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VM = ROOT / "src" / "vm"

FILES = ["stack.c", "value.c", "shape.c"]

HEADER_MAP = {
    "#include <stdlib.h>": "#include <cstdlib>",
    "#include <string.h>": "#include <cstring>",
    "#include <stdio.h>": "#include <cstdio>",
    "#include <stdarg.h>": "#include <cstdarg>",
    "#include <assert.h>": "#include <cassert>",
    "#include <ctype.h>": "#include <cctype>",
    "#include <math.h>": "#include <cmath>",
    "#include <stdint.h>": "#include <cstdint>",
    "#include <stdbool.h>": "#include <cstdbool>",
    "#include <limits.h>": "#include <climits>",
}

HEAP_PAT = re.compile(
    r"^(\s*)([\w]+(?:->[\w]+)*(?:\.\w+)?|\*[\w]+)\s*=\s*(malloc|calloc|realloc|vj_alloc|vj_calloc|vj_realloc)\((.*)$",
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
            indent, lhs, func, rest = m.group(1), m.group(2), m.group(3), m.group(4)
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


def convert_file(c_path: Path) -> Path:
    src = c_path.read_text()
    cpp_name = c_path.name.replace(".c", ".cpp")
    body = re.sub(r"@file\s+\S+\.c", f"@file {cpp_name}", src, count=1)
    for old, new in HEADER_MAP.items():
        body = body.replace(old, new)
    body = re.sub(r"\bNULL\b", "nullptr", body)
    body = re.sub(r"\{0\}", "{}", body)
    body = fix_heap_assignments(body)
    cpp_path = c_path.with_suffix(".cpp")
    cpp_path.write_text(body)
    print(f"  converted {c_path.name} -> {cpp_path.name}")
    return cpp_path


def main() -> None:
    for name in FILES:
        c_path = VM / name
        if not c_path.exists():
            print(f"  skip missing {name}")
            continue
        convert_file(c_path)
        c_path.unlink()
        print(f"  deleted {name}")
    # callframe.c twin removed; existing callframe.cpp is canonical
    cf = VM / "callframe.c"
    if cf.exists():
        cf.unlink()
        print("  deleted callframe.c (using callframe.cpp)")


if __name__ == "__main__":
    main()
