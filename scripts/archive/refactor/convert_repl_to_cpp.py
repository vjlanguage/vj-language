#!/usr/bin/env python3
"""Mechanical converter: src/repl/*.c -> *.cpp (Week 14 Day 67)."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
REPL_DIR = ROOT / "src/repl"

MODULES = [
    "repl",
    "linenoise",
    "repl_completion",
    "repl_highlight",
    "repl_help",
    "repl_session",
    "repl_magic",
]

ANCHORS: dict[str, str] = {
    "repl": "// Default configuration values",
    "linenoise": "// Constants",
    "repl_completion": "// =============================================================================\n// Keyword and Built-in Tables",
    "repl_highlight": "#define HINT_COLOR_DEFAULT",
    "repl_help": "// =============================================================================\n// Help Text Tables",
    "repl_session": "// =============================================================================\n// JSON Helper Functions",
    "repl_magic": "// =============================================================================\n// Magic Command Parsing",
}

CPP_STD = {
    "stdio.h": "cstdio",
    "stdlib.h": "cstdlib",
    "string.h": "cstring",
    "ctype.h": "cctype",
    "time.h": "ctime",
    "errno.h": "cerrno",
    "unistd.h": "unistd.h",
    "termios.h": "termios.h",
    "sys/ioctl.h": "sys/ioctl.h",
    "sys/stat.h": "sys/stat.h",
    "fcntl.h": "fcntl.h",
    "dirent.h": "dirent.h",
    "pwd.h": "pwd.h",
    "direct.h": "direct.h",
    "windows.h": "windows.h",
    "io.h": "io.h",
    "conio.h": "conio.h",
}


def fix_heap_assignments(text: str) -> str:
    """Cast malloc/calloc/realloc assignment sites for C++ strictness."""
    lines = text.split("\n")
    out: list[str] = []
    i = 0
    heap_pat = re.compile(
        r"^(\s*)([\w]+(?:->[\w]+)*(?:\.\w+)?)\s*=\s*(malloc|calloc|realloc)\((.*)$"
    )
    deref_pat = re.compile(
        r"^(\s*)(\*\w+)\s*=\s*(malloc|calloc|realloc)\((.*)$"
    )
    while i < len(lines):
        line = lines[i]
        if "static_cast" in line:
            out.append(line)
            i += 1
            continue
        m = deref_pat.match(line) or heap_pat.match(line)
        if m:
            indent, lhs, func, rest = m.group(1), m.group(2), m.group(3), m.group(4)
            expr = rest
            while not expr.rstrip().endswith(");") and i + 1 < len(lines):
                i += 1
                expr += "\n" + lines[i]
            inner = expr.rstrip()[:-2]
            if m.re is deref_pat:
                cast = "char*"
            else:
                cast = f"decltype({lhs})"
            out.append(
                f"{indent}{lhs} = static_cast<{cast}>({func}({inner}));"
            )
        else:
            out.append(line)
        i += 1
    return "\n".join(out)


def apply_cpp_fixes(body: str) -> str:
    body = re.sub(r"\bNULL\b", "nullptr", body)
    body = re.sub(
        r"\(char\*\)malloc\(([^)]+)\)",
        r"static_cast<char*>(malloc(\1))",
        body,
    )
    body = re.sub(
        r"^(\s*)(char\*)\s+(\w+)\s*=\s*malloc\(([^;]+)\);",
        r"\1\2 \3 = static_cast<\2>(malloc(\4));",
        body,
        flags=re.MULTILINE,
    )
    body = re.sub(
        r"^(\s*)(char\*\*)\s+(\w+)\s*=\s*realloc\(([^;]+)\);",
        r"\1\2 \3 = static_cast<\2>(realloc(\4));",
        body,
        flags=re.MULTILINE,
    )
    body = re.sub(
        r"^(\s*)(char\*)\s+(\w+)\s*=\s*realloc\(([^;]+)\);",
        r"\1\2 \3 = static_cast<\2>(realloc(\4));",
        body,
        flags=re.MULTILINE,
    )
    body = re.sub(
        r"^(\s*)(char\*\*)\s+(\w+)\s*=\s*malloc\(([^;]+)\);",
        r"\1\2 \3 = static_cast<\2>(malloc(\4));",
        body,
        flags=re.MULTILINE,
    )
    body = re.sub(
        r"^(\s*)([\w][\w\s]*?\*+)\s+(\w+)\s*=\s*calloc\(([^;]+)\);",
        r"\1\2 \3 = static_cast<\2>(calloc(\4));",
        body,
        flags=re.MULTILINE,
    )
    body = re.sub(
        r"^(\s*)([\w][\w\s]*?\*+)\s+(\w+)\s*=\s*arena_alloc\(([^;]+)\);",
        r"\1\2 \3 = static_cast<\2>(arena_alloc(\4));",
        body,
        flags=re.MULTILINE,
    )
    body = re.sub(
        r"char\* new_buf = realloc\(([^;]+)\);",
        r"char* new_buf = static_cast<char*>(realloc(\1));",
        body,
    )
    body = re.sub(
        r"REPLCompletion\* new_items = realloc\(([^;]+)\);",
        r"REPLCompletion* new_items = static_cast<REPLCompletion*>(realloc(\1));",
        body,
    )
    body = fix_heap_assignments(body)
    return body


def parse_preamble(preamble: str) -> tuple[list[str], list[str], str]:
    vj: list[str] = []
    cpp_sys: list[str] = []
    platform = ""
    in_platform = False
    for line in preamble.splitlines():
        if not in_platform and (
            line.strip().startswith("// Platform")
            or line.strip().startswith("#ifdef")
        ):
            in_platform = True
        if in_platform:
            platform += line + "\n"
            continue
        if '#include "vj/' in line:
            vj.append(line.strip())
        elif m := re.match(r'#include <([^>]+)>', line.strip()):
            hdr = m.group(1)
            if hdr in CPP_STD and CPP_STD[hdr].startswith("c"):
                mapped = f"#include <{CPP_STD[hdr]}>"
                if mapped not in cpp_sys:
                    cpp_sys.append(mapped)
            else:
                platform += line + "\n"
        elif line.strip():
            platform += line + "\n"
    return vj, cpp_sys, platform.rstrip()


def convert(name: str) -> None:
    c_path = REPL_DIR / f"{name}.c"
    cpp_path = REPL_DIR / f"{name}.cpp"
    src = c_path.read_text()
    src = re.sub(r"/\*\*.*?\*/\s*\n", "", src, count=1, flags=re.DOTALL)

    anchor = ANCHORS[name]
    if anchor not in src:
        raise SystemExit(f"anchor not found in {c_path.name}: {anchor!r}")

    preamble, body = src.split(anchor, 1)
    body = anchor + body
    body = apply_cpp_fixes(body)

    vj_includes, cpp_sys, platform = parse_preamble(preamble)

    header = f'''/**
 * @file {name}.cpp
 * @brief VJ REPL — {name} (C++20 migration, Week 14 Day 67)
 *
 * Gate: zig build with -Duse_cpp_repl=true (default).
 */

extern "C" {{
{chr(10).join(vj_includes)}
}}

{chr(10).join(cpp_sys)}

'''
    if platform:
        header += platform + "\n\n"

    out = header + 'extern "C" {\n\n' + body + '\n} // extern "C"\n'
    cpp_path.write_text(out)
    print(f"wrote {cpp_path.relative_to(ROOT)} ({len(out.splitlines())} lines)")


def main() -> None:
    for name in MODULES:
        convert(name)


if __name__ == "__main__":
    main()
