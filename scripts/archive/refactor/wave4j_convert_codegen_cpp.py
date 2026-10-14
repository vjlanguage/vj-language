#!/usr/bin/env python3
"""Wave 4j: convert remaining codegen .c -> .cpp twins."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CODEGEN = ROOT / "src" / "codegen"

FILES = sorted(CODEGEN.glob("*.c"))

HEADER_MAP = {
    "#include <stdlib.h>": "#include <cstdlib>",
    "#include <string.h>": "#include <cstring>",
    "#include <stdio.h>": "#include <cstdio>",
    "#include <stdarg.h>": "#include <cstdarg>",
    "#include <assert.h>": "#include <cassert>",
    "#include <ctype.h>": "#include <cctype>",
    "#include <time.h>": "#include <ctime>",
    "#include <math.h>": "#include <cmath>",
    "#include <stdint.h>": "#include <cstdint>",
    "#include <stdbool.h>": "#include <cstdbool>",
    "#include <limits.h>": "#include <climits>",
    "#include <errno.h>": "#include <cerrno>",
}

HEAP_PAT = re.compile(
    r"^(\s*)([\w]+(?:->[\w]+)*(?:\.\w+)?|\*[\w]+)\s*=\s*(malloc|calloc|realloc|arena_alloc)\((.*)$",
    re.MULTILINE,
)
ARENA_PAT = re.compile(
    r"^(\s*)([\w][\w\s]*?\*+)\s+(\w+)\s*=\s*arena_alloc\(([^;]+)\);",
    re.MULTILINE,
)
MALLOC_PAT = re.compile(
    r"^(\s*)(char\*)\s+(\w+)\s*=\s*malloc\(([^;]+)\);",
    re.MULTILINE,
)
CALLOC_PAT = re.compile(
    r"^(\s*)([\w][\w\s]*?\*+)\s+(\w+)\s*=\s*calloc\(([^;]+)\);",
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


def convert_file(c_path: Path) -> None:
    src = c_path.read_text()
    cpp_name = c_path.name.replace(".c", ".cpp")
    body = src
    body = re.sub(r"@file\s+\S+\.c", f"@file {cpp_name}", body, count=1)
    for old, new in HEADER_MAP.items():
        body = body.replace(old, new)
    body = re.sub(r"\bNULL\b", "nullptr", body)
    body = MALLOC_PAT.sub(r"\1\2 \3 = static_cast<\2>(malloc(\4));", body)
    body = CALLOC_PAT.sub(r"\1\2 \3 = static_cast<\2>(calloc(\4));", body)
    body = ARENA_PAT.sub(
        r"\1\2 \3 = static_cast<\2>(arena_alloc(\4));",
        body,
    )
    body = fix_heap_assignments(body)
    body = re.sub(r"\(([A-Za-z_][\w]*)\)\{", r"\1{", body)
    out_path = c_path.with_suffix(".cpp")
    out_path.write_text(body)
    print(f"wrote {out_path.relative_to(ROOT)} ({len(body.splitlines())} lines)")


def main() -> None:
    if not FILES:
        raise SystemExit("no codegen .c files found")
    for path in FILES:
        convert_file(path)


if __name__ == "__main__":
    main()
