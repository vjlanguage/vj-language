#!/usr/bin/env python3
"""One-shot converter: src/package/package.c -> package.cpp (Week 14 Day 69)."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
src = (ROOT / "src/package/package.c").read_text()

header = '''/**
 * @file package.cpp
 * @brief VJ Package Manager (C++20 migration, Week 14 Day 69)
 *
 * Gate: zig build with -Duse_cpp_package=true (default).
 */

extern "C" {
#include "vj/package.hpp"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define PATH_SEPARATOR '\\\\'
#define mkdir(path, mode) _mkdir(path)
#else
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <dirent.h>
#define PATH_SEPARATOR '/'
#endif

extern "C" {

'''

footer = "\n} // extern \"C\"\n"


def fix_heap_assignments(text: str) -> str:
    lines = text.split("\n")
    out: list[str] = []
    i = 0
    heap_pat = re.compile(
        r"^(\s*)([\w]+(?:->[\w]+)*(?:\.\w+)?)\s*=\s*(malloc|calloc|realloc|arena_alloc)\((.*)$"
    )
    while i < len(lines):
        line = lines[i]
        if "static_cast" in line:
            out.append(line)
            i += 1
            continue
        m = heap_pat.match(line)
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


prefix = "// ============================================================================\n// Helper Functions"
if prefix not in src:
    raise SystemExit("unexpected package.c layout")

body = src.split(prefix, 1)[1]
body = prefix + body
body = re.sub(r"/\*\*.*?\*/\s*\n", "", body, count=1, flags=re.DOTALL)

body = re.sub(r"\bNULL\b", "nullptr", body)

body = re.sub(
    r"^(\s*)(char\*)\s+(\w+)\s*=\s*malloc\(([^;]+)\);",
    r"\1\2 \3 = static_cast<\2>(malloc(\4));",
    body,
    flags=re.MULTILINE,
)
body = re.sub(
    r"^(\s*)([\w][\w\s]*?\*+)\s+(\w+)\s*=\s*arena_alloc\(([^;]+)\);",
    r"\1\2 \3 = static_cast<\2>(arena_alloc(\4));",
    body,
    flags=re.MULTILINE,
)
body = fix_heap_assignments(body)

# C++: registry config lives on VJPackageRegistry, not pointer-to-pointer slot
body = body.replace(
    "        VJRegistryConfig* reg = &pm->registries[i];",
    "        if (!pm->registries[i]) continue;\n"
    "        VJRegistryConfig* reg = &pm->registries[i]->config;",
)

body = body.replace("VJVersion installed_ver = {0};", "VJVersion installed_ver = {};")

body = body.replace(
    "(VJVersion){1, 0, 0, nullptr, 0, nullptr, 0}",
    "VJVersion{1, 0, 0, nullptr, 0, nullptr, 0}",
)

body = re.sub(
    r"const char\* command = hashtable_get\(([^)]+)\);",
    r"const char* command = static_cast<const char*>(hashtable_get(\1));",
    body,
)

out = header + body + footer
(ROOT / "src/package/package.cpp").write_text(out)
print(f"wrote src/package/package.cpp ({len(out.splitlines())} lines)")
