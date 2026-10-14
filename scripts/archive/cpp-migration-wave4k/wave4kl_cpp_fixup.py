#!/usr/bin/env python3
"""Wave 4kl: C++ fixups for converted project .cpp files."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"

ARENA_PAT = re.compile(
    r"^(\s*)([\w][\w\s\*]*?)\s+(\w+)\s*=\s*arena_alloc\((.*)$",
    re.MULTILINE,
)
MEMBER_ARENA_PAT = re.compile(
    r"^(\s*)([\w]+(?:->[\w]+)+)\s*=\s*arena_alloc\((.*)$",
    re.MULTILINE,
)
RETURN_ARENA_PAT = re.compile(
    r"^(\s*)return\s+arena_alloc\((.*)$",
    re.MULTILINE,
)


def fix_arena(text: str) -> str:
    lines = text.split("\n")
    out: list[str] = []
    i = 0
    while i < len(lines):
        line = lines[i]
        if "static_cast" in line and "arena_alloc" in line:
            out.append(line)
            i += 1
            continue
        m = ARENA_PAT.match(line) or MEMBER_ARENA_PAT.match(line)
        if m:
            if ARENA_PAT.match(line):
                indent, typ, name, rest = m.group(1), m.group(2).strip(), m.group(3), m.group(4)
                lhs = f"{typ} {name}"
                cast = typ
            else:
                indent, lhs, rest = m.group(1), m.group(2).strip(), m.group(3)
                cast = f"decltype({lhs})"
            expr = rest
            while not expr.rstrip().endswith(");") and i + 1 < len(lines):
                i += 1
                expr += "\n" + lines[i]
            inner = expr.rstrip()[:-2]
            out.append(f"{indent}{lhs} = static_cast<{cast}>(arena_alloc({inner}));")
        elif (m := RETURN_ARENA_PAT.match(line)):
            indent, rest = m.group(1), m.group(2)
            expr = rest
            while not expr.rstrip().endswith(");") and i + 1 < len(lines):
                i += 1
                expr += "\n" + lines[i]
            inner = expr.rstrip()[:-2]
            out.append(f"{indent}return static_cast<decltype(arena_alloc({inner}))>(arena_alloc({inner}));")
        else:
            out.append(line)
        i += 1
    return "\n".join(out)


def wrap_extern_c_impl(text: str) -> str:
    if "extern \"C\" {\n\n// =" in text or "extern \"C\" {\n\nstatic" in text:
        return text
    # If header already in extern C at top, wrap from first non-static function or first function after includes
    marker = "\n\n// =="
    idx = text.find(marker)
    if idx < 0:
        return text
    before = text[:idx]
    after = text[idx:]
    if "extern \"C\" {" in before and before.count("extern \"C\"") == 1:
        return before + "\nextern \"C\" {\n" + after + "\n} // extern \"C\"\n"
    return text


def fix_vj_as_string_time_lib(text: str) -> str:
    return text.replace(
        "const char* format = vj_as_string(args[0]);",
        "VjString* format_str = vj_as_string(args[0]);\n    const char* format = vj_string_cstr(format_str);",
    )


def process_file(path: Path) -> None:
    text = path.read_text()
    orig = text
    text = fix_arena(text)
    if path.name == "time_lib.cpp":
        text = fix_vj_as_string_time_lib(text)
    if path.name in {"module.cpp", "build.cpp", "platform.cpp", "vjpm.cpp"}:
        text = wrap_extern_c_impl(text)
    if text != orig:
        path.write_text(text)
        print(f"  fixed {path.relative_to(ROOT)}")


def main() -> None:
    for path in sorted(SRC.rglob("*.cpp")):
        if "vendor" in path.parts:
            continue
        process_file(path)


if __name__ == "__main__":
    main()
