#!/usr/bin/env python3
"""Wave 4kd: convert runtime foundation .c -> .cpp; remove gc/ffi .c twins."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RT = ROOT / "src" / "runtime"

# gc.cpp / ffi.cpp already exist as production C++ implementations
DELETE_C_ONLY = ["gc.c", "ffi.c"]

CONVERT = [
    "memory.c",
    "exceptions.c",
    "runtime.c",
    "allocator.c",
]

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
    "#include <errno.h>": "#include <cerrno>",
}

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


def convert_file(c_path: Path) -> None:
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
    c_path.unlink()
    print(f"  deleted {c_path.name}")


def main() -> None:
    for name in DELETE_C_ONLY:
        c_path = RT / name
        if c_path.exists():
            c_path.unlink()
            print(f"  deleted twin {name} (using .cpp)")
    for name in CONVERT:
        c_path = RT / name
        if not c_path.exists():
            print(f"  skip missing {name}")
            continue
        convert_file(c_path)
    print("Done")


if __name__ == "__main__":
    main()
