#!/usr/bin/env python3
"""Mechanical converter: src/vm/vm_stdlib_<name>.c -> vm_stdlib_<name>.cpp (Week 12 Day 59)."""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]


def convert(name: str) -> None:
    c_path = ROOT / f"src/vm/vm_stdlib_{name}.c"
    cpp_path = ROOT / f"src/vm/vm_stdlib_{name}.cpp"
    if not c_path.is_file():
        raise SystemExit(f"missing {c_path}")

    body = c_path.read_text()
    body = re.sub(r"/\*\*.*?\*/\s*\n", "", body, count=1, flags=re.DOTALL)

    header = f'''/**
 * @file vm_stdlib_{name}.cpp
 * @brief VJ VM Standard Library — {name} (C++20 migration, Week 12 Day 59)
 *
 * Production build selects this via -Duse_cpp_{name}_stdlib=true (default).
 * Rollback: -Duse_cpp_{name}_stdlib=false
 */

'''

    body = re.sub(r"\bNULL\b", "nullptr", body)

    # vj_alloc with static_cast (handles sizeof(...) and simple expressions)
    body = re.sub(
        r"([\w]+\*)\s+(\w+)\s*=\s*vj_alloc\(([^;]+)\);",
        r"\1 \2 = static_cast<\1>(vj_alloc(\3));",
        body,
    )
    body = re.sub(
        r"(char\*)\s+(\w+)\s*=\s*vj_alloc\(([^;]+)\);",
        r"\1 \2 = static_cast<\1>(vj_alloc(\3));",
        body,
    )
    body = re.sub(
        r"(uint8_t\*)\s+(\w+)\s*=\s*vj_alloc\(([^;]+)\);",
        r"\1 \2 = static_cast<\1>(vj_alloc(\3));",
        body,
    )
    body = re.sub(
        r"([\w\[\]]+\.items)\s*=\s*vj_calloc\(([^;]+)\);",
        r"\1 = static_cast<char**>(vj_calloc(\2));",
        body,
    )
    body = re.sub(
        r"(char\*\*)\s+(\w+)\s*=\s*vj_realloc\(([^;]+)\);",
        r"\1 \2 = static_cast<\1>(vj_realloc(\3));",
        body,
    )

    body = patch_cpp_linkage(name, body)

    cpp_path.write_text(header + body)
    print(f"wrote {cpp_path.relative_to(ROOT)} ({len((header + body).splitlines())} lines)")


def patch_cpp_linkage(name: str, body: str) -> str:
    if name == "db":
        return body.replace(
            '#include "vj/db.hpp"\n#include "vj/db_sqlite.hpp"',
            'extern "C" {\n#include "vj/db.hpp"\n#include "vj/db_sqlite.hpp"\n}',
            1,
        )
    if name == "regex":
        marker = "// Implemented in src/stdlib/regex.c\n"
        if marker not in body:
            return body
        prefix, rest = body.split(marker, 1)
        extern_block, tail = rest.split("\n\nstatic VjValue native_regex_new", 1)
        return (
            prefix
            + marker
            + 'extern "C" {\n'
            + extern_block.strip()
            + "\n}\n\nstatic VjValue native_regex_new"
            + tail
        )
    if name == "net":
        hook = "/* ============================================================================\n * Lifecycle helpers"
        insert = (
            'extern "C" {\n'
            "bool vj_net_has_active_ws_servers(void);\n"
            "void vj_net_stop_all_ws_servers(void);\n"
            "}\n\n"
        )
        if hook in body and "vj_net_has_active_ws_servers(void);" not in body.split(hook)[0]:
            body = body.replace(hook, insert + hook, 1)
        body = body.replace(
            "bool vj_net_has_active_servers(void) {\n"
            "    extern bool vj_net_has_active_http_servers(void);\n"
            "    extern bool vj_net_has_active_ws_servers(void);\n",
            'extern "C" bool vj_net_has_active_servers(void) {\n',
            1,
        )
        body = body.replace(
            "int vj_net_poll_active_servers(int timeout_ms) {\n"
            "    extern int vj_net_poll_active_http_servers(int);\n",
            'extern "C" int vj_net_poll_active_servers(int timeout_ms) {\n',
            1,
        )
        body = body.replace(
            "void vj_net_stop_all_servers(void) {\n"
            "    extern void vj_net_stop_all_http_servers(void);\n"
            "    extern void vj_net_stop_all_ws_servers(void);\n",
            'extern "C" void vj_net_stop_all_servers(void) {\n',
            1,
        )
    return body


def main() -> None:
    names = sys.argv[1:] or [
        "dispatch",
        "regex",
        "fs",
        "net",
        "db",
        "collections",
        "crypto",
    ]
    for name in names:
        convert(name)


if __name__ == "__main__":
    main()
